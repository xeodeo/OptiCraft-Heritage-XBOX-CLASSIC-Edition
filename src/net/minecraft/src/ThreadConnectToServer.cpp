#include "ThreadConnectToServer.h"

#include "platform/Log.h"
#ifdef PS2_PLATFORM
#include "ps2/system/Ps2ThreadPriority.h"
#endif
#include <exception>
#include <iostream>
#include <stdexcept>

#include "GuiConnecting.h"
#include "GuiMultiplayer.h"
#include "ProtocolVersion.h"
#include "protocol/ProtocolRegistry.h"
#include "Minecraft.h"
#include "NetClientHandler.h"
#include "Packet2Handshake.h"
#include "Session.h"
#include "java/String.h"

ThreadConnectToServer::ThreadConnectToServer(GuiConnecting *guiconnecting, Minecraft *minecraft, const std::string &s, int_t i,
                                             int_t protocolVersion)
	: mc(minecraft)
	, hostName(s)
	, port(i)
	, protocol(protocolVersion)
{
	(void)guiconnecting;
}

ThreadConnectToServer::~ThreadConnectToServer()
{
	cancel();
	if (worker.joinable() && !worker.isCurrent())
		worker.join();
	std::lock_guard<PlatformMutex> guard(resultLock);
	if (resultHandler != nullptr)
	{
		resultHandler->disconnect();
		delete resultHandler;
		resultHandler = nullptr;
	}
}

void ThreadConnectToServer::start()
{
#ifdef PS2_PLATFORM
	constexpr int kConnectPriority = Ps2ThreadPriority::kNetwork;
#else
	constexpr int kConnectPriority = 64;
#endif
	if (!worker.start(&ThreadConnectToServer::wiiThreadEntry, this, 32 * 1024, kConnectPriority))
		throw std::runtime_error("Could not create connection thread");
}

void ThreadConnectToServer::cancel()
{
	cancelled.store(true);
}

NetClientHandler *ThreadConnectToServer::takeHandler()
{
	std::lock_guard<PlatformMutex> guard(resultLock);
	NetClientHandler *handler = resultHandler;
	resultHandler = nullptr;
	return handler;
}

bool ThreadConnectToServer::takeError(std::string &message)
{
	std::lock_guard<PlatformMutex> guard(resultLock);
	if (!errorPending)
		return false;
	message = resultError;
	errorPending = false;
	return true;
}

void *ThreadConnectToServer::wiiThreadEntry(void *argument)
{
	static_cast<ThreadConnectToServer *>(argument)->run();
	return nullptr;
}

void ThreadConnectToServer::run()
{
	try
	{
		MC_LOG_INFO("proto", "connect worker start: reqProto=%d port=%d\n",
		            static_cast<int>(protocol), static_cast<int>(port));
		McLog::flush();
		if (protocol == ProtocolVersions::kAutoVersion)
		{
			// Unified multi-era auto-detect (Netty 1.7-26.3, Pre-Netty b1.7.3-1.6.4, Bedrock UDP).
			std::string motd;
			int online = 0, maximum = 0, detected = 0;
			long long lag = 0;
			bool ok = protocol::pollServerUnified(hostName, static_cast<int>(port),
			                                      protocol::kAutoProtocol, detected,
			                                      motd, online, maximum, lag, nullptr);
			if ((!ok || detected <= 0) && port == 25565)
			{
				// Bare hostname with default port: also try Bedrock's default UDP port 19132.
				if (protocol::pollServerUnified(hostName, 19132, protocol::kBedrockAutoProtocol,
				                                detected, motd, online, maximum, lag, nullptr) &&
				    detected > 0)
				{
					port = 19132;
					ok = true;
				}
			}
			protocol = (ok && detected > 0)
			    ? ProtocolVersions::resolveSupported(static_cast<int_t>(detected))
			    : ProtocolVersions::kNativeVersion;
			MC_LOG_INFO("proto", "auto-detect result: detected=%d -> using=%d (%s) port=%d\n",
			            detected, static_cast<int>(protocol),
			            ProtocolVersions::displayName(protocol).c_str(), static_cast<int>(port));
			if (cancelled.load())
				return;
		}
		NetClientHandler *handler = new NetClientHandler(mc, hostName, port, static_cast<int>(protocol));
		if (cancelled.load())
		{
			handler->disconnect();
			delete handler;
			return;
		}
		handler->addToSendQueue(new Packet2Handshake(mc->session->username));
		std::lock_guard<PlatformMutex> guard(resultLock);
		resultHandler = handler;
	}
	catch (std::exception &exception)
	{
		if (cancelled.load())
			return;
		MC_LOG_ERROR("game", "%s\n", exception.what());
		std::lock_guard<PlatformMutex> guard(resultLock);
		resultError = exception.what();
		errorPending = true;
	}
}
