#pragma once

#include "protocol/BedrockCrypto.h"
#include "protocol/OcProtoTable.h"
#include "protocol/PalettedSection.h"
#include "protocol/ProtocolAdapter.h"
#include "protocol/RakNetClient.h"

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace protocol
{

// Clean-room Bedrock Edition (RakNet UDP + Offline Self-Signed JWT Auth +
// AES-256-CTR + Snappy/Deflate + bedrock.ocproto palette) adapter.
class BedrockAdapter final : public IProtocolAdapter
{
public:
	BedrockAdapter(int targetProto, const std::string &host, int port,
	               const std::string &explicitPakPath = "");
	~BedrockAdapter() override;

	int targetProtocolId() const override { return targetProto_; }
	ProtocolCapabilities capabilities() const override;

	bool openConnection(const std::string &host, int port) override;
	void closeConnection() override;

	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override { return false; }
	EncryptionAdapter_189 *encryption() override { return nullptr; }
	bool suppressTimeoutKick() const override { return !playReady_; }
	void tick() override;

private:
	bool sendBedrockPacket(uint32_t packetId, const uint8_t *payload, std::size_t len);
	void sendRequestNetworkSettings();
	void sendOfflineLogin();
	void handleGamePacket(uint32_t id, const uint8_t *payload, std::size_t len);
	bool decodeBedrockSubSection(ByteCursor &c, DecodedSectionBlocks &out, bool &allAirOut);
	void emitPendingSectionColumn(int32_t cx, int32_t cz, int32_t worldSec,
	                              const DecodedSectionBlocks &sec);
	void pushNative(uint8_t id, const std::vector<uint8_t> &payload);
	void pushKick(const std::string &msg);

	int targetProto_ = 100000;
	int wireBedrockProto_ = 944;
	std::string wireVersionName_ = "1.26.20";
	std::string host_;
	int port_ = 19132;
	std::string explicitPakPath_;

	std::unique_ptr<RakNetClient> rak_;
	BedrockCrypto crypto_;
	OcProtoTable table_;

	bool compressionEnabled_ = false;
	uint16_t compressionAlg_ = 0xFFFFu; // 0 = zlib(-15), 1 = snappy, 0xFFFF = none
	uint16_t compressionThreshold_ = 1u;
	bool loginSent_ = false;
	bool playReady_ = false;
	std::string username_ = "Steve";

	uint64_t runtimeEntityId_ = 1;
	int32_t dimension_ = 0; // Native 0=overworld, -1=nether, 1=end
	int32_t bedrockDim_ = 0; // Bedrock 0=overworld, 1=nether, 2=end
	double lastX_ = 0.0;
	double lastY_ = 64.0;
	double lastZ_ = 0.0;
	float lastYaw_ = 0.0f;
	float lastPitch_ = 0.0f;
	uint64_t inputTick_ = 0;

	std::unordered_map<uint64_t, std::string> playerNames_;
	std::deque<std::unique_ptr<Packet>> pendingNative_;
};

} // namespace protocol
