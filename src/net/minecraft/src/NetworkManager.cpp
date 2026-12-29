#include "platform/Log.h"
#include "platform/Diagnostics.h"
#include "platform/PlatformConfig.h"
#include "NetworkManager.h"

#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>

#if PLATFORM_WII
#include <unistd.h>
#elif PLATFORM_PS2
#include <delaythread.h>
#include "ps2/system/Ps2ThreadPriority.h"
#elif PLATFORM_XBOX
#include "platform/PlatformCompat.h"
#endif

#include "CryptoStreamBuf189.h"
#include "EncryptionAdapter_189.h"
#include "GuiDownloadTerrain.h"
#include "Minecraft.h"
#include "NetHandler.h"
#include "Packet.h"
#include "ProtocolTranslator340IO.h"
#include "ProtocolVersion.h"
#include "protocol/DnsSrv.h"
#include "protocol/ProtocolAdapter.h"
#include "protocol/ProtocolRegistry.h"
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
#include "CryptoStreamBuf.h"
#include "EncryptionAdapter340.h"
#endif
#include "java/JavaNetwork.h"
#include "java/Arithmetic.h"
#include "java/System.h"

namespace
{

// Thread-safe output proxy passed to erluza's IProtocolAdapter::readTranslated() so
// handshake/encryption/config/keepalive replies emitted on the reader thread
// serialize against the writer thread and flush before AES-128-CFB8 switches on.
class LockedOStreamBuf final : public std::streambuf
{
public:
	LockedOStreamBuf(PlatformMutex &lock, std::atomic_bool &encActive,
	                 std::unique_ptr<std::ostream> &rawOs,
	                 std::unique_ptr<std::ostream> &encOs)
	    : lock_(lock)
	    , encActive_(encActive)
	    , rawOs_(rawOs)
	    , encOs_(encOs)
	{
	}

protected:
	std::streamsize xsputn(const char *s, std::streamsize n) override
	{
		std::lock_guard<PlatformMutex> guard(lock_);
		std::ostream *target = activeStream();
		if (target == nullptr)
			return 0;
		target->write(s, n);
		return target->good() ? n : 0;
	}

	int_type overflow(int_type ch) override
	{
		if (traits_type::eq_int_type(ch, traits_type::eof()))
			return traits_type::not_eof(ch);
		std::lock_guard<PlatformMutex> guard(lock_);
		std::ostream *target = activeStream();
		if (target == nullptr)
			return traits_type::eof();
		target->put(traits_type::to_char_type(ch));
		return target->good() ? ch : traits_type::eof();
	}

	int sync() override
	{
		std::lock_guard<PlatformMutex> guard(lock_);
		std::ostream *target = activeStream();
		if (target == nullptr)
			return -1;
		target->flush();
		return target->good() ? 0 : -1;
	}

private:
	std::ostream *activeStream() const
	{
		if (encActive_.load(std::memory_order_acquire) && encOs_ != nullptr)
			return encOs_.get();
		return rawOs_.get();
	}

	PlatformMutex &lock_;
	std::atomic_bool &encActive_;
	std::unique_ptr<std::ostream> &rawOs_;
	std::unique_ptr<std::ostream> &encOs_;
};

} // namespace

namespace
{
// Java's per-id byte counters have 256 entries because an id was one byte on the wire.
// Packet classes registered above 255 (the 1.7.10-only ones) have no slot: skip them
// instead of writing past the table.
void addPacketBytes(int_t (&table)[256], int_t id, int_t bytes)
{
	if (id >= 0 && id < 256)
		table[id] += bytes;
}
} // namespace

int_t NetworkManager::field_28145_d[256];
int_t NetworkManager::field_28144_e[256];
std::atomic<int_t> NetworkManager::numReadThreads{0};
std::atomic<int_t> NetworkManager::numWriteThreads{0};
std::mutex NetworkManager::threadSyncObject;

NetworkManager::NetworkManager(const std::string &host, int_t port, const std::string &s, NetHandler *nethandler,
                               int_t protocolVersion)
	: running(true)
	, serverTerminating(false)
	, terminating(false)
	, terminationReason("")
	, netHandler(nethandler)
	, serverHandler(nethandler != nullptr && nethandler->isServerHandler())
	, chunkDataSendCounter(0)
	, timeSinceLastRead(0)
	, sendQueueByteLength(0)
	, readQueueByteLength(0)
	, field_20100_w(50)
	, activeProtocolVersion(protocolVersion)
{
	const long freeBeforeKb = platformHeapFreeKb();
	const std::string protoName = ProtocolVersions::displayName(protocolVersion);
	MC_LOG_INFO("proto", "connect start: proto=%d (%s) port=%d freeRamKb=%ld\n",
	            static_cast<int>(protocolVersion), protoName.c_str(), static_cast<int>(port), freeBeforeKb);

	const char *modeLabel = "native";
	if (protocol::isBedrockProtocol(static_cast<int>(protocolVersion)))
	{
		// Bedrock uses RakNet over UDP (no TCP socket).
		modeLabel = "erluza-bedrock-udp";
		protocolAdapter_ = protocol::createProtocolAdapter(
		    static_cast<int>(protocolVersion), host, static_cast<int>(port));
		if (protocolAdapter_ == nullptr ||
		    !protocolAdapter_->openConnection(host, static_cast<int>(port)))
		{
			MC_LOG_WARN("proto", "bedrock connect failed: proto=%d port=%d\n",
			            static_cast<int>(protocolVersion), static_cast<int>(port));
			throw std::runtime_error("Connection refused (Bedrock UDP): " + host + ":" + std::to_string(port));
		}
		remoteSocketAddress = host + ":" + std::to_string(port);
	}
	else
	{
		// Keep native proto 29 direct; resolve DNS SRV for translated Java protocols while
		// preserving original host:port for Netty handshake (BungeeCord/Velocity forced hosts).
		std::string connectHost = host;
		int connectPort = static_cast<int>(port);
		if (!protocol::isNativeWireProtocol(static_cast<int>(protocolVersion)))
		{
			const protocol::SrvResolution srv =
			    protocol::resolveMinecraftSrv(host, static_cast<int>(port));
			connectHost = srv.host;
			connectPort = srv.port;
		}

		networkSocket = JavaNetwork::createSocket();
		if (networkSocket == nullptr || !networkSocket->connect(connectHost, connectPort))
		{
			MC_LOG_WARN("proto", "tcp connect failed: proto=%d port=%d\n",
			            static_cast<int>(protocolVersion), connectPort);
			throw std::runtime_error("Connection refused: " + connectHost + ":" + std::to_string(connectPort));
		}

		if (protocolVersion == translator340::kTargetProtocol)
		{
			// Keep Xbox/PS2 compressed chunk-windowing 1.12.2 translator + AdminModeMod OP + PS2 TLS.
			modeLabel = "translator340";
			translatorConn.reset(new Translator340Connection(host, static_cast<int>(port)));
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
			translatorConn->setCancelFlag(&terminating);
#endif
		}
		else if (!protocol::isNativeWireProtocol(static_cast<int>(protocolVersion)) &&
		         protocolVersion != protocol::kAutoProtocol)
		{
			modeLabel = "erluza-adapter";
			protocolAdapter_ = protocol::createProtocolAdapter(
			    static_cast<int>(protocolVersion), host, static_cast<int>(port));
			if (protocolAdapter_ == nullptr)
			{
				networkSocket->close();
				throw std::runtime_error("Unsupported protocol version: " + std::to_string(protocolVersion));
			}
		}

		remoteSocketAddress = networkSocket->getRemoteSocketAddress();
		socketInputStream = JavaNetwork::createInputStream(*networkSocket);
		socketOutputStream = JavaNetwork::createOutputStream(*networkSocket);
		if (socketInputStream == nullptr || socketOutputStream == nullptr)
			throw std::runtime_error("Could not create network streams");
		socketOutputStream->exceptions(std::ios::badbit | std::ios::failbit);
	}

	// Wire dialect for the Packet classes: native 1.6.4 talks 78, native 1.5.2 and the
	// translators talk 61 bytes (see Packet::wireProtocol), except the 1.7 adapter, which
	// asks for 78 (IProtocolAdapter::wireDialect). Set before the network
	// threads start and before ThreadConnectToServer queues the first packet.
	Packet::setWireProtocol(
	    protocolVersion == protocol::kNative164Protocol ? protocol::kNative164Protocol
	    : protocolAdapter_ != nullptr                ? protocolAdapter_->wireDialect()
	                                                 : protocol::kNative152Protocol);
	// The 1.12.2 translator and the Java adapters that know horses add the 78 horse fields
	// on top of 61 (Packet::hasHorseWire); native servers, Bedrock and pre-Netty do not.
	{
		int horseWire = 0;
		if (translatorConn != nullptr)
			horseWire = 2; // 1.12.2: the client drives the mount (Vehicle Move)
		else if (protocolAdapter_ != nullptr)
			horseWire = protocolAdapter_->horseWire();
		Packet::setTranslatorHorses(horseWire != 0, horseWire == 2);
	}
	Packet::setJava17(protocolAdapter_ != nullptr && protocolAdapter_->java17());

	const long freeAfterKb = platformHeapFreeKb();
	MC_LOG_INFO("proto", "connect ready: proto=%d mode=%s wire=%d horses=%d/%d freeRamKb=%ld deltaKb=%ld\n",
	            static_cast<int>(protocolVersion), modeLabel, static_cast<int>(Packet::wireProtocol()),
	            Packet::hasHorseWire() ? 1 : 0, Packet::clientDrivesVehicle() ? 1 : 0, freeAfterKb,
	            (freeBeforeKb >= 0 && freeAfterKb >= 0) ? (freeAfterKb - freeBeforeKb) : 0L);

#if PLATFORM_WII || PLATFORM_PS2 || PLATFORM_XBOX
#if PLATFORM_PS2
	constexpr int kNetworkThreadPriority = Ps2ThreadPriority::kNetwork;
	// 1.12.2 and native 1.5.2 (61) run mbedTLS RSA/AES/X.509 on the network threads.
	const std::size_t readStackSize =
		(protocolVersion == translator340::kTargetProtocol ||
		 protocol::isNativeWireProtocol(static_cast<int>(protocolVersion))) ? (64 * 1024) : (32 * 1024);
	constexpr std::size_t writeStackSize = 32 * 1024;
#elif PLATFORM_WII || PLATFORM_XBOX
	constexpr int kNetworkThreadPriority = 64;
	// RSA/AES handshake + zlib + erluza protocol adapters run on the reader thread;
	// 32 KB is too tight once mbedTLS + inflate state are live together.
	constexpr std::size_t readStackSize = 96 * 1024;
	constexpr std::size_t writeStackSize = 96 * 1024;
#endif
	if (!platformReadThread.start(&NetworkManager::platformReadThreadEntry, this, readStackSize, kNetworkThreadPriority))
	{
		if (networkSocket != nullptr) networkSocket->close();
		if (protocolAdapter_ != nullptr) protocolAdapter_->closeConnection();
		throw std::runtime_error("Could not create network read thread");
	}
	if (!platformWriteThread.start(&NetworkManager::platformWriteThreadEntry, this, writeStackSize, kNetworkThreadPriority))
	{
		running = false;
		if (networkSocket != nullptr) networkSocket->close();
		if (protocolAdapter_ != nullptr) protocolAdapter_->closeConnection();
		platformReadThread.join();
		throw std::runtime_error("Could not create network write thread");
	}
#else
	try
	{
		readThread = std::thread(&NetworkManager::readThreadRun, this);
		writeThread = std::thread(&NetworkManager::writeThreadRun, this);
	}
	catch (...)
	{
		running = false;
		if (networkSocket != nullptr)
			networkSocket->close();
		wakeThreads();
		if (readThread.joinable())
			readThread.join();
		throw;
	}
#endif
	(void)s;
}

NetworkManager::~NetworkManager()
{
	networkShutdown("disconnect.closed", std::vector<std::string>());
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	if (platformReadThread.joinable() && !platformReadThread.isCurrent()) platformReadThread.join();
	if (platformWriteThread.joinable() && !platformWriteThread.isCurrent()) platformWriteThread.join();
#else
	if (closeThread.joinable() && closeThread.get_id() != std::this_thread::get_id())
		closeThread.join();
	if (readThread.joinable() && readThread.get_id() != std::this_thread::get_id())
		readThread.join();
	if (writeThread.joinable() && writeThread.get_id() != std::this_thread::get_id())
		writeThread.join();
#endif
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
	// Detach crypto streambufs before destroying them or the underlying streams.
	if (socketInputStream != nullptr && rawInputBuf != nullptr)
		socketInputStream->rdbuf(rawInputBuf);
	if (socketOutputStream != nullptr && rawOutputBuf != nullptr)
		socketOutputStream->rdbuf(rawOutputBuf);
	cryptoInputBuf.reset();
	cryptoOutputBuf.reset();
#endif
	// Explicitly release adapter tables (.ocproto), packet queues, crypto streams, and socket
	// after both threads have joined so freeRamKb reflects actual post-disconnect RAM recovery.
	{
		std::lock_guard<PlatformMutex> guard(readQueueLock);
		readPackets.clear();
		readQueueByteLength = 0;
	}
	{
		std::lock_guard<PlatformMutex> guard(sendQueueLock);
		dataPackets.clear();
		chunkDataPackets.clear();
		sendQueueByteLength = 0;
	}
	protocolAdapter_.reset();
	translatorConn.reset();
	nativeCryptoInStream_.reset();
	nativeCryptoOutStream_.reset();
	nativeCryptoInBuf_.reset();
	nativeCryptoOutBuf_.reset();
	nativeEncryption_.reset();
	adapterCryptoInStream_.reset();
	adapterCryptoOutStream_.reset();
	adapterCryptoInBuf_.reset();
	adapterCryptoOutBuf_.reset();
	socketInputStream.reset();
	socketOutputStream.reset();
	networkSocket.reset();
	MC_LOG_INFO("proto", "cleanup done: proto=%d freeRamKb=%ld\n",
	            static_cast<int>(activeProtocolVersion), platformHeapFreeKb());
}

void NetworkManager::addToSendQueue(Packet *packet)
{
	std::unique_ptr<Packet> ownedPacket(packet);
	if (ownedPacket == nullptr || serverTerminating || terminating || !running)
		return;

	std::lock_guard<PlatformMutex> guard(sendQueueLock);
	sendQueueByteLength += ownedPacket->getPacketSize() + 1;
	if (ownedPacket->isChunkDataPacket)
		chunkDataPackets.emplace_back(std::move(ownedPacket));
	else
		dataPackets.emplace_back(std::move(ownedPacket));
	wakeThreads();
}

void NetworkManager::setNativeEncryption(std::unique_ptr<EncryptionAdapter_189> enc)
{
	std::lock_guard<PlatformMutex> streamGuard(writeStreamLock_);
	nativeEncryption_ = std::move(enc);
}

void NetworkManager::enableAdapterEncryption()
{
	std::lock_guard<PlatformMutex> streamGuard(writeStreamLock_);
	if (adapterEncryptionActive_.load(std::memory_order_acquire) ||
	    protocolAdapter_ == nullptr ||
	    protocolAdapter_->encryption() == nullptr ||
	    socketInputStream == nullptr || socketOutputStream == nullptr)
		return;

	adapterCryptoInBuf_ = std::make_unique<CryptoIStreamBuf189>(
	    socketInputStream->rdbuf(), protocolAdapter_->encryption());
	adapterCryptoOutBuf_ = std::make_unique<CryptoOStreamBuf189>(
	    socketOutputStream->rdbuf(), protocolAdapter_->encryption());
	adapterCryptoInStream_ = std::make_unique<std::istream>(adapterCryptoInBuf_.get());
	adapterCryptoOutStream_ = std::make_unique<std::ostream>(adapterCryptoOutBuf_.get());
	adapterEncryptionActive_.store(true, std::memory_order_release);
	MC_LOG_INFO("proto", "stream encryption enabled: proto=%d\n", static_cast<int>(activeProtocolVersion));
}

bool NetworkManager::sendPacket()
{
	bool flag = false;
	try
	{
		const bool customTransport =
		    protocolAdapter_ != nullptr && protocolAdapter_->capabilities().usesCustomTransport;
		if (!customTransport && socketOutputStream == nullptr)
			return false;

#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
		// Online-mode 1.12.2: flush plaintext Encryption Response, then switch output stream to AES-128-CFB8.
		if (translatorConn != nullptr && translatorConn->hasReadyEncryptionResponse())
		{
			if (EncryptionAdapter340 *enc = translatorConn->writeEncryptionResponse(*socketOutputStream))
			{
				socketOutputStream->flush();
				if (!socketOutputStream->good())
					throw std::runtime_error("Failed to flush encryption response");
				rawOutputBuf = socketOutputStream->rdbuf();
				cryptoOutputBuf.reset(new CryptoOStreamBuf(rawOutputBuf, enc));
				socketOutputStream->rdbuf(cryptoOutputBuf.get());
				flag = true;
			}
		}
#endif

		std::unique_ptr<Packet> packet;
		{
			std::lock_guard<PlatformMutex> guard(sendQueueLock);
			if (!dataPackets.empty() && (chunkDataSendCounter == 0 || JavaArithmetic::longSub(System::currentTimeMillis(), dataPackets[0]->creationTimeMillis) >= chunkDataSendCounter))
			{
				packet = std::move(dataPackets.front());
				dataPackets.pop_front();
				sendQueueByteLength -= packet->getPacketSize() + 1;
			}
		}
		if (translatorConn != nullptr && translatorConn->flushInjected(*socketOutputStream))
			flag = true;
		if (packet != nullptr)
		{
			std::lock_guard<PlatformMutex> streamGuard(writeStreamLock_);
			std::ostringstream dummyOut;
			std::ostream &writeOs = customTransport
			    ? static_cast<std::ostream &>(dummyOut)
			    : (adapterEncryptionActive_.load(std::memory_order_acquire)
			           ? *adapterCryptoOutStream_
			           : (nativeOutputEncrypted_.load(std::memory_order_acquire)
			                  ? *nativeCryptoOutStream_
			                  : *socketOutputStream));
			const int_t sentId = packet->getPacketId();
			if (translatorConn != nullptr)
				translatorConn->writeTranslated(packet.get(), writeOs);
			else if (protocolAdapter_ != nullptr)
				protocolAdapter_->writeTranslated(packet.get(), writeOs);
			else
				Packet::writePacket(packet.get(), writeOs);
			if (!customTransport && !writeOs.good())
				throw std::runtime_error("Failed to write network packet");
			// Java 1.5.2 TcpConnection.java:105-110: flush plaintext Packet252SharedKey C->S,
			// then wrap the output stream in AES-128-CFB8 so all subsequent packets go encrypted.
			if (!customTransport && translatorConn == nullptr && protocolAdapter_ == nullptr &&
			    sentId == 252 && nativeEncryption_ != nullptr &&
			    !nativeOutputEncrypted_.load(std::memory_order_acquire))
			{
				writeOs.flush();
				if (!writeOs.good())
					throw std::runtime_error("Failed to flush native Packet252SharedKey");
				nativeCryptoOutBuf_ = std::make_unique<CryptoOStreamBuf189>(
				    socketOutputStream->rdbuf(), nativeEncryption_.get());
				nativeCryptoOutStream_ = std::make_unique<std::ostream>(nativeCryptoOutBuf_.get());
				nativeOutputEncrypted_.store(true, std::memory_order_release);
				MC_LOG_INFO("proto", "native %d output encryption enabled\n", static_cast<int>(Packet::wireProtocol()));
			}
			addPacketBytes(field_28144_e, sentId, packet->getPacketSize() + 1);
			flag = true;
		}

		std::unique_ptr<Packet> packet1;
		{
			std::lock_guard<PlatformMutex> guard(sendQueueLock);
			if (field_20100_w-- <= 0 && !chunkDataPackets.empty() && (chunkDataSendCounter == 0 || JavaArithmetic::longSub(System::currentTimeMillis(), chunkDataPackets[0]->creationTimeMillis) >= chunkDataSendCounter))
			{
				packet1 = std::move(chunkDataPackets.front());
				chunkDataPackets.pop_front();
				sendQueueByteLength -= packet1->getPacketSize() + 1;
			}
		}
		if (packet1 != nullptr)
		{
			std::lock_guard<PlatformMutex> streamGuard(writeStreamLock_);
			std::ostringstream dummyOut;
			std::ostream &writeOs = customTransport
			    ? static_cast<std::ostream &>(dummyOut)
			    : (adapterEncryptionActive_.load(std::memory_order_acquire)
			           ? *adapterCryptoOutStream_
			           : (nativeOutputEncrypted_.load(std::memory_order_acquire)
			                  ? *nativeCryptoOutStream_
			                  : *socketOutputStream));
			if (translatorConn != nullptr)
				translatorConn->writeTranslated(packet1.get(), writeOs);
			else if (protocolAdapter_ != nullptr)
				protocolAdapter_->writeTranslated(packet1.get(), writeOs);
			else
				Packet::writePacket(packet1.get(), writeOs);
			if (!customTransport && !writeOs.good())
				throw std::runtime_error("Failed to write chunk packet");
			addPacketBytes(field_28144_e, packet1->getPacketId(), packet1->getPacketSize() + 1);
			field_20100_w = 0;
			flag = true;
		}
	}
	catch (std::exception &exception)
	{
		if (!terminating)
			onNetworkError(exception);
		return false;
	}
	return flag;
}

void NetworkManager::wakeThreads()
{
#if !defined(WII_PLATFORM) && !defined(PS2_PLATFORM) && !defined(XBOX_PLATFORM)
	threadSleepCondition.notify_all();
#endif
}

bool NetworkManager::readPacket()
{
	#if defined(PS2_PLATFORM)
	// The PS2 has 32 MB total RAM shared with the rest of the client. Bound a
	// bursty server before queued packets can consume the heap used by chunks.
	constexpr std::size_t MAX_READ_QUEUE_BYTES = 2 * 1024 * 1024;
	constexpr std::size_t MAX_READ_QUEUE_PACKETS = 1024;
	#elif defined(WII_PLATFORM)
	constexpr std::size_t MAX_READ_QUEUE_BYTES = 4 * 1024 * 1024;
	constexpr std::size_t MAX_READ_QUEUE_PACKETS = 2048;
	#elif defined(XBOX_PLATFORM)
	// 64 MB console: 1.12.2 columns arrive already decoded (~50 KB each, see
	// ProtocolTranslator340), so bound the backlog; TCP backpressure does the rest.
	constexpr std::size_t MAX_READ_QUEUE_BYTES = 6 * 1024 * 1024;
	constexpr std::size_t MAX_READ_QUEUE_PACKETS = 4096;
	#else
	constexpr std::size_t MAX_READ_QUEUE_BYTES = 32 * 1024 * 1024;
	constexpr std::size_t MAX_READ_QUEUE_PACKETS = 8192;
	#endif
	bool flag = false;
	try
	{
		const bool customTransport =
		    protocolAdapter_ != nullptr && protocolAdapter_->capabilities().usesCustomTransport;
		std::unique_ptr<Packet> packet;
		const bool encryptedBeforeRead = adapterEncryptionActive_.load(std::memory_order_acquire);

		if (customTransport)
		{
			std::istringstream dummyIn;
			std::ostringstream dummyOut;
			packet = protocolAdapter_->readTranslated(dummyIn, dummyOut);
		}
		else
		{
			if (socketInputStream == nullptr)
				return false;

			std::istream &readIs = encryptedBeforeRead
			    ? *adapterCryptoInStream_
			    : (nativeInputEncrypted_.load(std::memory_order_acquire)
			           ? *nativeCryptoInStream_
			           : *socketInputStream);
			if (translatorConn != nullptr)
			{
				packet = translatorConn->readOneTranslated(readIs);
			}
			else if (protocolAdapter_ != nullptr)
			{
				LockedOStreamBuf lockedWriteBuf(
				    writeStreamLock_, adapterEncryptionActive_, socketOutputStream, adapterCryptoOutStream_);
				std::ostream lockedWriteOs(&lockedWriteBuf);
				packet = protocolAdapter_->readTranslated(readIs, lockedWriteOs);
				if (protocolAdapter_->pollEncryptionActivated())
					enableAdapterEncryption();
				if (packet == nullptr && !encryptedBeforeRead &&
				    adapterEncryptionActive_.load(std::memory_order_acquire))
					return true;
			}
			else
			{
				packet = Packet::readPacket(readIs, serverHandler);
				// Java 1.5.2 TcpConnection.java:190-195: server sends Packet252SharedKey in
				// plaintext and switches its output to AES-128-CFB8 immediately after.
				if (packet != nullptr && packet->getPacketId() == 252 &&
				    nativeEncryption_ != nullptr &&
				    !nativeInputEncrypted_.load(std::memory_order_acquire))
				{
					nativeCryptoInBuf_ = std::make_unique<CryptoIStreamBuf189>(
					    socketInputStream->rdbuf(), nativeEncryption_.get());
					nativeCryptoInStream_ = std::make_unique<std::istream>(nativeCryptoInBuf_.get());
					nativeInputEncrypted_.store(true, std::memory_order_release);
					MC_LOG_INFO("proto", "native %d input encryption enabled\n", static_cast<int>(Packet::wireProtocol()));
				}
			}
		}
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
		if (packet == nullptr && translatorConn != nullptr)
		{
			if (translatorConn->needsOnlineReconnect())
				return false;
			if (EncryptionAdapter340 *enc = translatorConn->takeInputEncryption())
			{
				// Wrap input stream FIRST (server waits for Encryption Response before
				// sending encrypted bytes), then release Encryption Response to writeThread.
				rawInputBuf = socketInputStream->rdbuf();
				cryptoInputBuf.reset(new CryptoIStreamBuf(rawInputBuf, enc));
				socketInputStream->rdbuf(cryptoInputBuf.get());
				translatorConn->releaseEncryptionResponse();
				wakeThreads();
				return true;
			}
		}
#endif
		if (packet != nullptr)
		{
			const int_t packetBytesSigned = packet->getPacketSize() + 1;
			if (packetBytesSigned <= 0)
				throw std::runtime_error("Invalid incoming packet size");
			const std::size_t packetBytes = static_cast<std::size_t>(packetBytesSigned);
			addPacketBytes(field_28145_d, packet->getPacketId(), packetBytesSigned);
#if PLATFORM_PS2
			if (packet->getPacketId() >= 20 && packet->getPacketId() <= 42)
				receivedEntityPackets.fetch_add(1, std::memory_order_relaxed);
#endif
			if (packetBytes > MAX_READ_QUEUE_BYTES)
				throw std::runtime_error("Incoming packet exceeds queue limit");

			for (;;)
			{
				{
					std::lock_guard<PlatformMutex> guard(readQueueLock);
					if (readPackets.size() < MAX_READ_QUEUE_PACKETS &&
					    readQueueByteLength <= MAX_READ_QUEUE_BYTES &&
					    packetBytes <= MAX_READ_QUEUE_BYTES - readQueueByteLength)
					{
						readQueueByteLength += packetBytes;
						readPackets.emplace_back(std::move(packet));
						flag = true;
						break;
					}
				}

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(XBOX_PLATFORM)
				// Do not turn a normal server chunk burst into a disconnect. Holding
				// this one already-decoded packet while the game thread drains the
				// bounded queue applies TCP backpressure and caps the peak at the
				// queue budget plus one protocol-sized packet.
				if (!running || serverTerminating)
					return false;
				sleepThread();
#else
				throw std::runtime_error("Incoming packet queue overflow");
#endif
			}
		}
		else if (!serverTerminating)
		{
			networkShutdown("disconnect.endOfStream", std::vector<std::string>());
		}
	}
	catch (std::exception &exception)
	{
		if (!terminating)
			onNetworkError(exception);
		return false;
	}
	return flag;
}

void NetworkManager::onNetworkError(std::exception &exception)
{
	MC_LOG_ERROR("game", "%s\n", exception.what());
	MC_LOG_WARN("proto", "error: proto=%d msg=%s\n", static_cast<int>(activeProtocolVersion), exception.what());
	networkShutdown("disconnect.genericReason", std::vector<std::string>{std::string("Internal exception: ") + exception.what()});
}

void NetworkManager::networkShutdown(const std::string &s, const std::vector<std::string> &aobj)
{
	std::lock_guard<PlatformMutex> shutdownGuard(shutdownLock);
	if (!running)
		return;

	// 05-12: a PS2 1.12.2 session ended in GuiConnectFailed with no trace of why.
	MC_LOG_WARN("network", "connection closed: %s %s\n", s.c_str(), aobj.empty() ? "" : aobj[0].c_str());
	MC_LOG_INFO("proto", "disconnect: proto=%d reason=%s rxBytes=%u txBytes=%u freeRamKb=%ld\n",
	            static_cast<int>(activeProtocolVersion), s.c_str(),
	            static_cast<unsigned>(getSocketReceivedByteCount()),
	            static_cast<unsigned>(getSocketSentByteCount()),
	            platformHeapFreeKb());
	terminationReason = s;
	field_20101_t = aobj;
	terminating = true;
	running = false;
	wakeThreads();

	// Drop unsent outgoing packets immediately; nothing can be transmitted after running=false.
	{
		std::lock_guard<PlatformMutex> guard(sendQueueLock);
		dataPackets.clear();
		chunkDataPackets.clear();
		sendQueueByteLength = 0;
	}

	// Only close the socket here so a blocked recv() in the read thread returns
	// and both threads observe running == false and exit. Do NOT free the stream
	// or socket objects: another thread may still be inside is.get()/flush().
	// They are released in the destructor, after both threads have been joined.
	if (networkSocket != nullptr)
		networkSocket->close();
	if (protocolAdapter_ != nullptr && protocolAdapter_->capabilities().usesCustomTransport)
		protocolAdapter_->closeConnection();
}

void NetworkManager::processReadPackets()
{
	#ifdef PS2_PLATFORM
	constexpr int_t MAX_SEND_QUEUE_BYTES = 512 * 1024;
	constexpr int_t MAX_PACKETS_PER_TICK = 128;
	#else
	constexpr int_t MAX_SEND_QUEUE_BYTES = 0x100000;
	constexpr int_t MAX_PACKETS_PER_TICK = 1000;
	#endif

	bool sendQueueOverflow;
	{
		std::lock_guard<PlatformMutex> guard(sendQueueLock);
		sendQueueOverflow = sendQueueByteLength > MAX_SEND_QUEUE_BYTES;
	}
	if (sendQueueOverflow)
		networkShutdown("disconnect.overflow", std::vector<std::string>());

	bool empty;
	{
		std::lock_guard<PlatformMutex> guard(readQueueLock);
		empty = readPackets.empty();
	}

	if (empty)
	{
		if (timeSinceLastRead++ == 1200)
			networkShutdown("disconnect.timeout", std::vector<std::string>());
	}
	else
	{
		timeSinceLastRead = 0;
	}

	// Limit packet dispatch work per game tick on PS2. A large burst remains
	// queued for subsequent ticks instead of monopolizing the EE and causing a
	// visible frame hitch.
#if PLATFORM_XBOX
	// 1000 packets with no time limit put a whole burst of the server in one frame: 239 hitches of
	// about 44 ms on a 1.14.4 server (console, 29-12-2026). The rest waits for the next tick, in
	// order. The limit grows with the backlog so the queue always drains, and there is none while
	// the terrain screen is up, where nobody sees the hitch.
	std::size_t backlogBytes, backlogCount;
	{
		std::lock_guard<PlatformMutex> guard(readQueueLock);
		backlogBytes = readQueueByteLength;
		backlogCount = readPackets.size();
	}
	const Minecraft *const mc = Minecraft::getMinecraft();
	const bool unlimited = terminating || mc == nullptr || mc->thePlayer == nullptr ||
		dynamic_cast<GuiDownloadTerrain *>(mc->currentScreen) != nullptr;
	const std::uint64_t budgetUs = backlogBytes > 512u * 1024u || backlogCount > 600 ? 40000u
		: backlogBytes > 192u * 1024u || backlogCount > 250 ? 20000u : 8000u;
	const std::uint64_t readStartUs = PlatformCompat::getMonotonicMicros();
	std::uint64_t lastUs = readStartUs, slowestUs = 0;
	int slowestId = -1, handled = 0;
#endif
	for (int_t i = MAX_PACKETS_PER_TICK; i-- > 0;)
	{
#if PLATFORM_XBOX
		if (!unlimited && handled > 0 && lastUs - readStartUs >= budgetUs)
			break;
#endif
		std::unique_ptr<Packet> packet;
		{
			std::lock_guard<PlatformMutex> guard(readQueueLock);
			if (readPackets.empty())
				break;
			packet = std::move(readPackets.front());
			readPackets.pop_front();
			const int_t packetBytes = packet != nullptr ? packet->getPacketSize() + 1 : 0;
			if (packetBytes > 0 && static_cast<std::size_t>(packetBytes) <= readQueueByteLength)
				readQueueByteLength -= static_cast<std::size_t>(packetBytes);
			else if (packetBytes > 0)
				readQueueByteLength = 0;
		}
		if (packet != nullptr && netHandler != nullptr)
		{
			try
			{
#if PLATFORM_PS2
				if (packet->getPacketId() >= 20 && packet->getPacketId() <= 42)
					MC_LOG_TRACE("net.entity", "dispatch packet=%d received-total=%u ageMs=%lld\n",
						packet->getPacketId(), getReceivedEntityPacketCount(),
						static_cast<long long>(System::currentTimeMillis() - packet->creationTimeMillis));
#endif
				packet->processPacket(*netHandler);
#if PLATFORM_XBOX
				const std::uint64_t nowUs = PlatformCompat::getMonotonicMicros();
				if (nowUs - lastUs > slowestUs)
				{
					slowestUs = nowUs - lastUs;
					slowestId = packet->getPacketId();
				}
				lastUs = nowUs;
				++handled;
#endif
			}
			catch (std::exception &exception)
			{
				onNetworkError(exception);
				std::lock_guard<PlatformMutex> guard(readQueueLock);
				readPackets.clear();
				readQueueByteLength = 0;
				break;
			}
			catch (...)
			{
				std::runtime_error exception("Unhandled exception while processing network packet");
				onNetworkError(exception);
				std::lock_guard<PlatformMutex> guard(readQueueLock);
				readPackets.clear();
				readQueueByteLength = 0;
				break;
			}
		}
	}

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
	if (lastUs - readStartUs > 12000u)
		MC_LOG_WARN("net.read", "slow read %.1fms: packets=%d slowest id=%d %.1fms | queued before=%u (%uKB) limit=%s\n",
			(lastUs - readStartUs) / 1000.0, handled, slowestId, slowestUs / 1000.0,
			(unsigned)backlogCount, (unsigned)(backlogBytes / 1024u), unlimited ? "none" : "on");
#endif

	wakeThreads();

	{
		std::lock_guard<PlatformMutex> guard(readQueueLock);
		empty = readPackets.empty();
	}
	if (terminating && empty && netHandler != nullptr)
		netHandler->handleErrorMessage(terminationReason, field_20101_t);
}

std::size_t NetworkManager::getReadQueuePacketCount()
{
	std::lock_guard<PlatformMutex> guard(readQueueLock);
	return readPackets.size();
}

std::size_t NetworkManager::getReadQueueByteLength()
{
	std::lock_guard<PlatformMutex> guard(readQueueLock);
	return readQueueByteLength;
}

std::size_t NetworkManager::getSocketReceivedByteCount() const
{
	return networkSocket != nullptr ? networkSocket->getReceivedByteCount() : 0;
}

std::size_t NetworkManager::getSocketSentByteCount() const
{
	return networkSocket != nullptr ? networkSocket->getSentByteCount() : 0;
}

bool NetworkManager::isReadThreadActive() const
{
	return numReadThreads.load(std::memory_order_relaxed) > 0;
}

bool NetworkManager::isWriteThreadActive() const
{
	return numWriteThreads.load(std::memory_order_relaxed) > 0;
}

bool NetworkManager::needsOnlineReconnect() const
{
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
	return translatorConn != nullptr && translatorConn->needsOnlineReconnect();
#else
	return false;
#endif
}

void NetworkManager::closeConnection()
{
	wakeThreads();
	serverTerminating = true;
	if (networkSocket != nullptr)
		networkSocket->interruptRead();

#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	// The writer closes the connection after the queued disconnect packet has
	// been flushed. interruptRead() only shuts down the receive side here.
#else
	// Java can detach this helper safely because the NetworkManager remains GC-reachable.
	// In C++, keep the delayed closer owned by the manager so it cannot outlive `this`.
	if (!closeThread.joinable())
	{
		closeThread = std::thread([this]()
		{
			std::unique_lock<std::mutex> lock(threadSleepLock);
			threadSleepCondition.wait_for(lock, std::chrono::milliseconds(2000), [this]()
			{
				return !running.load();
			});
			lock.unlock();
			if (running.load())
				networkShutdown("disconnect.closed", std::vector<std::string>());
		});
	}
#endif
}

#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
void *NetworkManager::platformReadThreadEntry(void *argument)
{
	try { static_cast<NetworkManager *>(argument)->readThreadRun(); }
	catch (...) { /* Never unwind a C++ exception through the LWP C entry point. */ }
	return nullptr;
}

void *NetworkManager::platformWriteThreadEntry(void *argument)
{
	try { static_cast<NetworkManager *>(argument)->writeThreadRun(); }
	catch (...) { /* Never unwind a C++ exception through the LWP C entry point. */ }
	return nullptr;
}
#endif

void NetworkManager::readThreadRun()
{
	numReadThreads++;
	try
	{
		while (running && !serverTerminating)
		{
			while (running && !serverTerminating && readPacket())
			{
			}
			sleepThread();
		}
	}
	catch (...)
	{
		numReadThreads--;
		throw;
	}
	numReadThreads--;
}

void NetworkManager::writeThreadRun()
{
	numWriteThreads++;
	try
	{
		while (running)
		{
			while (running && sendPacket())
			{
			}
			try
			{
				std::lock_guard<PlatformMutex> streamGuard(writeStreamLock_);
				if (adapterEncryptionActive_.load(std::memory_order_acquire) && adapterCryptoOutStream_ != nullptr)
					adapterCryptoOutStream_->flush();
				else if (socketOutputStream != nullptr)
					socketOutputStream->flush();
			}
			catch (std::exception &exception)
			{
				if (!terminating)
					onNetworkError(exception);
				MC_LOG_ERROR("game", "%s\n", exception.what());
			}
			sleepThread();

			if (serverTerminating && running)
			{
				bool queueEmpty;
				{
					std::lock_guard<PlatformMutex> guard(sendQueueLock);
					queueEmpty = dataPackets.empty() && chunkDataPackets.empty();
				}
				if (queueEmpty)
					networkShutdown("disconnect.closed", std::vector<std::string>());
			}
		}
	}
	catch (...)
	{
		numWriteThreads--;
		throw;
	}
	numWriteThreads--;
}

void NetworkManager::sleepThread()
{
#ifdef WII_PLATFORM
	// A bounded sleep keeps shutdown latency low without std::condition_variable.
	usleep(2000);
#elif defined(PS2_PLATFORM)
	// PS2 libstdc++ does not provide a dependable std::thread/condition_variable
	// backend. Use the EE kernel scheduler directly.
	DelayThread(2000);
#elif defined(XBOX_PLATFORM)
	PlatformCompat::delay(2);
#else
	std::unique_lock<std::mutex> lock(threadSleepLock);
	threadSleepCondition.wait_for(lock, std::chrono::milliseconds(2));
#endif
}

bool NetworkManager::isRunning(NetworkManager *networkmanager)
{
	return networkmanager != nullptr && networkmanager->running;
}

bool NetworkManager::isServerTerminating(NetworkManager *networkmanager)
{
	return networkmanager != nullptr && networkmanager->serverTerminating;
}

bool NetworkManager::readNetworkPacket(NetworkManager *networkmanager)
{
	return networkmanager != nullptr && networkmanager->readPacket();
}

bool NetworkManager::sendNetworkPacket(NetworkManager *networkmanager)
{
	return networkmanager != nullptr && networkmanager->sendPacket();
}

bool NetworkManager::isTerminating(NetworkManager *networkmanager)
{
	return networkmanager != nullptr && networkmanager->terminating;
}

void NetworkManager::handleNetworkException(NetworkManager *networkmanager, std::exception &exception)
{
	if (networkmanager != nullptr)
		networkmanager->onNetworkError(exception);
}

std::thread *NetworkManager::getReadThread(NetworkManager *networkmanager)
{
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	(void)networkmanager;
	return nullptr;
#else
	return networkmanager != nullptr ? &networkmanager->readThread : nullptr;
#endif
}

std::thread *NetworkManager::getWriteThread(NetworkManager *networkmanager)
{
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	(void)networkmanager;
	return nullptr;
#else
	return networkmanager != nullptr ? &networkmanager->writeThread : nullptr;
#endif
}

std::ostream *NetworkManager::getSocketOutputStream(NetworkManager *networkmanager)
{
	return networkmanager != nullptr ? networkmanager->socketOutputStream.get() : nullptr;
}
