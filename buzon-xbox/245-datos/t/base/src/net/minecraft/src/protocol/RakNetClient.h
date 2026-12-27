#pragma once

#include "java/JavaNetwork.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace protocol
{

constexpr uint8_t kRakNetMagic[16] = {
    0x00, 0xFF, 0xFF, 0x00, 0xFE, 0xFE, 0xFE, 0xFE,
    0xFD, 0xFD, 0xFD, 0xFD, 0x12, 0x34, 0x56, 0x78
};

struct BedrockPongInfo
{
	std::string rawMotd;
	std::string serverName;
	std::string versionName;
	int protocolVersion = 0;
	int onlinePlayers = 0;
	int maxPlayers = 0;
};

struct RakNetSplitBucket
{
	uint32_t totalCount = 0;
	uint32_t receivedCount = 0;
	std::size_t totalBytes = 0;
	std::vector<std::vector<uint8_t>> parts;
};

// Clean-room RakNet v11 reliable UDP session client for Bedrock Edition.
// Supports UnconnectedPing/Pong discovery, MTU negotiation, FrameSet reliable-
// ordered transport, bounded split packet reassembly, and ACK/NACK handling.
class RakNetClient
{
public:
	static bool pingServer(const std::string &host, int port,
	                       BedrockPongInfo &infoOut, long long &pingMsOut,
	                       int timeoutMs = 1500);
	static bool parseBedrockMotd(const std::string &motd, BedrockPongInfo &out);

	static std::vector<uint8_t> encodeFrameSetSingle(uint32_t seqNum,
	                                                 uint8_t reliability,
	                                                 uint32_t reliableIdx,
	                                                 uint32_t orderIdx,
	                                                 const uint8_t *payload,
	                                                 std::size_t len);
	static bool parseFrameSetDatagram(const uint8_t *data, std::size_t len,
	                                  uint32_t &seqNumOut,
	                                  std::vector<std::vector<uint8_t>> &messagesOut,
	                                  std::map<uint16_t, RakNetSplitBucket> &splits,
	                                  std::size_t &splitTotalBytes);

	RakNetClient();
	~RakNetClient();

	bool connect(const std::string &host, int port, int timeoutMs = 6000);
	void close();
	bool isConnected() const { return connected_.load(std::memory_order_acquire); }

	bool sendGameBatch(const uint8_t *batchPayload, std::size_t len);
	// Blocks up to timeoutMs waiting for one assembled RakNet user message
	// (including internal 0xFE Bedrock batch header or Disconnect 0x15).
	bool receiveMessage(std::vector<uint8_t> &msgOut, int timeoutMs = 100);
	void tick();

	uint16_t mtu() const { return mtu_; }

private:
	bool sendControl(const uint8_t *payload, std::size_t len);
	bool sendReliableOrdered(const uint8_t *payload, std::size_t len);
	void sendAck(const std::vector<uint32_t> &seqs);
	void handleInternalMessage(const std::vector<uint8_t> &msg);
	void pumpIncoming(int timeoutMs);

	std::unique_ptr<JavaNetwork::UdpSocket> udp_;
	std::atomic<bool> connected_{false};
	uint64_t clientGuid_ = 0x4F43484552495447ull; // "OCHERITG"
	uint64_t serverGuid_ = 0;
	uint16_t mtu_ = 1400;

	std::mutex sendMutex_;
	std::mutex ackMutex_;
	uint32_t sendSeq_ = 0;
	uint32_t sendReliableIdx_ = 0;
	uint32_t sendOrderIdx_ = 0;
	uint16_t splitId_ = 0;

	std::map<uint32_t, std::vector<uint8_t>> sentDatagrams_;
	std::vector<uint32_t> pendingAcks_;
	std::map<uint16_t, RakNetSplitBucket> splitBuckets_;
	std::size_t splitTotalBytes_ = 0;
	std::deque<std::vector<uint8_t>> inbox_;
};

} // namespace protocol
