#pragma once

#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <string>
#include <thread>
#include <vector>
#include <atomic>
#include <iosfwd>

#include "platform/Thread.h"
#include "platform/Mutex.h"
#include "platform/PlatformConfig.h"

#include "java/Type.h"

namespace JavaNetwork
{
class Socket;
}

class NetHandler;
class Packet;
class Translator340Connection;
class EncryptionAdapter_189;
class CryptoIStreamBuf189;
class CryptoOStreamBuf189;
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
class CryptoIStreamBuf;
class CryptoOStreamBuf;
class EncryptionAdapter340;
#endif

namespace protocol
{
class IProtocolAdapter;
}

// net.minecraft.src.NetworkManager
class NetworkManager
{
public:
	// protocolVersion: 61 = native Java 1.5.2 framing; 340 = 1.12.2 via
	// ProtocolTranslator340; any other supported ID uses erluza's
	// protocol::IProtocolAdapter (decided before the threads start).
	NetworkManager(const std::string &host, int_t port, const std::string &s, NetHandler *nethandler,
	               int_t protocolVersion = 61);
	~NetworkManager();

	void addToSendQueue(Packet *packet);
	// Protocol 61 native AES-128-CFB8 key exchange (TcpConnection.java:105,190):
	// installs shared-secret cipher before Packet252SharedKey C->S is queued; output
	// encrypts after flushing Packet252 C->S and input decrypts after reading Packet252 S->C.
	void setNativeEncryption(std::unique_ptr<EncryptionAdapter_189> enc);
	void processReadPackets();
	void wakeThreads();
	void networkShutdown(const std::string &s, const std::vector<std::string> &aobj);
	void serverShutdown() { closeConnection(); }
	void closeConnection();
	void flushQueue() { closeConnection(); }

	unsigned int getReceivedEntityPacketCount() const { return receivedEntityPackets.load(std::memory_order_relaxed); }
	std::size_t getReadQueuePacketCount();
	std::size_t getReadQueueByteLength();
	std::size_t getSocketReceivedByteCount() const;
	std::size_t getSocketSentByteCount() const;
	bool isReadThreadActive() const;
	bool isWriteThreadActive() const;
	bool needsOnlineReconnect() const;
	// True when connected through erluza's multi-version protocol adapter (e.g. Java 1.13..26.3
	// or Bedrock), whose .ocproto tables in 1.5.2 can map modern blocks onto NewFeatures (516..923).
	bool usesProtocolAdapter() const { return protocolAdapter_ != nullptr; }
	bool usesTranslator340() const { return translatorConn != nullptr; }

	static bool isRunning(NetworkManager *networkmanager);
	static bool isServerTerminating(NetworkManager *networkmanager);
	static bool readNetworkPacket(NetworkManager *networkmanager);
	static bool sendNetworkPacket(NetworkManager *networkmanager);
	static bool isTerminating(NetworkManager *networkmanager);
	static void handleNetworkException(NetworkManager *networkmanager, std::exception &exception);
	static std::thread *getReadThread(NetworkManager *networkmanager);
	static std::thread *getWriteThread(NetworkManager *networkmanager);

	static std::mutex threadSyncObject;
	static std::ostream *getSocketOutputStream(NetworkManager *networkmanager);

	static int_t field_28145_d[256];
	static int_t field_28144_e[256];
	static std::atomic<int_t> numReadThreads;
	static std::atomic<int_t> numWriteThreads;

	int_t chunkDataSendCounter;

private:
	bool readPacket();
	bool sendPacket();
	void enableAdapterEncryption();
	void onNetworkError(std::exception &exception);
	void readThreadRun();
	void writeThreadRun();
	void sleepThread();
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	static void *platformReadThreadEntry(void *argument);
	static void *platformWriteThreadEntry(void *argument);
#endif

	PlatformMutex sendQueueLock;
	PlatformMutex readQueueLock;
	PlatformMutex shutdownLock;
#if !defined(WII_PLATFORM) && !defined(PS2_PLATFORM) && !defined(XBOX_PLATFORM)
	std::mutex threadSleepLock;
	std::condition_variable threadSleepCondition;
#endif
	std::unique_ptr<JavaNetwork::Socket> networkSocket;
	std::unique_ptr<std::istream> socketInputStream;
	std::unique_ptr<std::ostream> socketOutputStream;
	std::string remoteSocketAddress;
	std::atomic_bool running;
	std::atomic_bool serverTerminating;
	std::atomic_bool terminating;
	std::string terminationReason;
	std::vector<std::string> field_20101_t;
	std::deque<std::unique_ptr<Packet>> readPackets;
	std::deque<std::unique_ptr<Packet>> dataPackets;
	std::deque<std::unique_ptr<Packet>> chunkDataPackets;
	NetHandler *netHandler;
	bool serverHandler;
	std::thread readThread;
	std::thread writeThread;
#if !defined(WII_PLATFORM) && !defined(PS2_PLATFORM) && !defined(XBOX_PLATFORM)
	std::thread closeThread;
#endif
#if defined(WII_PLATFORM) || defined(PS2_PLATFORM) || defined(XBOX_PLATFORM)
	PlatformThread platformReadThread;
	PlatformThread platformWriteThread;
#endif
	int_t timeSinceLastRead;
	int_t sendQueueByteLength;
	std::size_t readQueueByteLength;
	std::atomic<unsigned int> receivedEntityPackets{0};
	int_t field_20100_w;
	int_t activeProtocolVersion;
	std::unique_ptr<Translator340Connection> translatorConn;
	// Erluza multi-version adapter + AES-128-CFB8 stream wrappers (unused for native 29 and 340).
	std::unique_ptr<protocol::IProtocolAdapter> protocolAdapter_;
	PlatformMutex writeStreamLock_;
	std::atomic_bool adapterEncryptionActive_{false};
	std::unique_ptr<CryptoIStreamBuf189> adapterCryptoInBuf_;
	std::unique_ptr<CryptoOStreamBuf189> adapterCryptoOutBuf_;
	std::unique_ptr<std::istream> adapterCryptoInStream_;
	std::unique_ptr<std::ostream> adapterCryptoOutStream_;
	// Native Java 1.5.2 (protocol 61) asymmetric stream encryption (TcpConnection.java:105,190).
	std::unique_ptr<EncryptionAdapter_189> nativeEncryption_;
	std::atomic_bool nativeInputEncrypted_{false};
	std::atomic_bool nativeOutputEncrypted_{false};
	std::unique_ptr<CryptoIStreamBuf189> nativeCryptoInBuf_;
	std::unique_ptr<CryptoOStreamBuf189> nativeCryptoOutBuf_;
	std::unique_ptr<std::istream> nativeCryptoInStream_;
	std::unique_ptr<std::ostream> nativeCryptoOutStream_;
#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS
	std::streambuf *rawInputBuf = nullptr;
	std::streambuf *rawOutputBuf = nullptr;
	std::unique_ptr<CryptoIStreamBuf> cryptoInputBuf;
	std::unique_ptr<CryptoOStreamBuf> cryptoOutputBuf;
#endif
};
