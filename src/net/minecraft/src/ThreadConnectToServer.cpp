#include "ThreadConnectToServer.h"

#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#if PLATFORM_PS2
#include "MicrosoftAccount.h"
#include "ps2/system/Ps2ThreadPriority.h"
#endif
#if PLATFORM_XBOX
#include "xbox/system/XboxNetwork.h"
#endif
#include <exception>
#include <iostream>
#include <stdexcept>

#include "GuiConnecting.h"
#include "GuiMultiplayer.h"
#include "ProtocolTranslator340IO.h"
#include "ProtocolVersion.h"
#include "protocol/ProtocolRegistry.h"
#include "platform/NetCodeSection.h"
#include "Minecraft.h"
#include "NetClientHandler.h"
#include "Packet2ClientProtocol.h"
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
#if PLATFORM_PS2
	constexpr int kConnectPriority = Ps2ThreadPriority::kNetwork;
	// 64 KiB for 1.5.2 native (61), 1.12.2, and Auto so Mbed TLS RSA/AES/X.509 has full stack headroom.
	const std::size_t stackBytes = 64 * 1024;
#else
	constexpr int kConnectPriority = 64;
	const std::size_t stackBytes = 32 * 1024;
#endif
	if (!worker.start(&ThreadConnectToServer::wiiThreadEntry, this, stackBytes, kConnectPriority))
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

#if PLATFORM_XBOX
namespace
{
bool connectCancelledFlag(void *context)
{
	return static_cast<std::atomic<bool> *>(context)->load();
}

// The worker's connects stop as soon as the screen cancels (see XboxNetwork).
struct XboxConnectCancelScope
{
	explicit XboxConnectCancelScope(std::atomic<bool> &flag) { XboxNetwork::setThreadConnectCancel(&connectCancelledFlag, &flag); }
	~XboxConnectCancelScope() { XboxNetwork::setThreadConnectCancel(nullptr, nullptr); }
};
}
#endif

void ThreadConnectToServer::run()
{
#if PLATFORM_XBOX
	XboxConnectCancelScope cancelScope(cancelled);
#endif
	try
	{
		// The detection pings and the handshake run in the OCPROTO section
		// (platform/NetCodeSection.h); hold it until the handler holds its own.
		NetCodeSection::Ref netCode;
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
			    : ProtocolVersions::kDefaultVersion; // Java 1.7.10 would just try its own
			MC_LOG_INFO("proto", "auto-detect result: detected=%d -> using=%d (%s) port=%d\n",
			            detected, static_cast<int>(protocol),
			            ProtocolVersions::displayName(protocol).c_str(), static_cast<int>(port));
			if (cancelled.load())
				return;
		}
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
		// Consoles with a dead RTC battery boot at year 2000, so refresh the saved
		// Microsoft token proactively once per boot BEFORE opening the game TCP
		// socket (avoids burning the server's 30 s login timeout on readThread).
		if (protocol == translator340::kTargetProtocol &&
		    MicrosoftAccounts::hasAccount() &&
		    !MicrosoftAccounts::isTokenFreshThisBoot())
		{
			std::string refreshErr;
			const bool ok = MicrosoftAccounts::ensureFreshToken(refreshErr, &cancelled, true);
			if (cancelled.load())
				return;
			if (!ok && MicrosoftAccounts::isKnownOnlineModeHost(hostName, port))
				throw std::runtime_error(refreshErr);
		}
#endif
		NetClientHandler *handler = new NetClientHandler(mc, hostName, port, static_cast<int>(protocol));
		if (cancelled.load())
		{
			handler->disconnect();
			delete handler;
			return;
		}
		// Open login with Packet2ClientProtocol(proto, user, host, port): 78 to a native 1.6.4
		// server, 61 to a native 1.5.2 one, and 61 for every adapter/translator (they speak
		// 1.5.2 bytes; legacy adapters turn it back into Packet2Handshake(user)).
		const int_t helloProto = protocol::isNativeWireProtocol(static_cast<int>(protocol))
		    ? protocol : static_cast<int_t>(protocol::kNative152Protocol);
		handler->addToSendQueue(new Packet2ClientProtocol(
		    helloProto, mc->session->username, hostName, port));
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
