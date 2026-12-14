#pragma once

#include "protocol/ProtocolAdapter.h"

#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

class EncryptionAdapter_189;

namespace protocol
{

// Unified adapter for Pre-Flattening Netty Java protocols:
//   - Java 1.7.2 - 1.7.10 (4, 5)
//   - Java 1.9 - 1.12.2 (107, 108, 109, 110, 210, 315, 316, 335, 338, 340)
class PreFlatteningAdapter final : public IProtocolAdapter
{
public:
	PreFlatteningAdapter(int targetProto, const std::string &host, int port);
	~PreFlatteningAdapter() override;

	int targetProtocolId() const override { return targetProto_; }
	ProtocolCapabilities capabilities() const override;

	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override;
	EncryptionAdapter_189 *encryption() override { return encryption_.get(); }

private:
	enum class Stage
	{
		Idle,
		Login,
		Play
	};

	enum class WindowKind
	{
		Other,
		Furnace,
		Enchantment
	};

	struct PendingObj
	{
		bool item = true;
		int32_t x = 0;
		int32_t y = 0;
		int32_t z = 0;
		bool hasVel = false;
		int16_t vx = 0;
		int16_t vy = 0;
		int16_t vz = 0;
	};

	void handlePlay17(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void handlePlay19(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void writePlay17(uint8_t nativeId, const uint8_t *payload, std::size_t len, std::ostream &os);
	void writePlay19(uint8_t nativeId, const uint8_t *payload, std::size_t len, std::ostream &os);

	void pushNative(uint8_t id, const std::vector<uint8_t> &payload);
	void pushKick(const std::string &msg);
	bool convertChunkSections17(uint16_t bitmask, uint16_t addMask, const uint8_t *data,
	                            std::size_t len, bool skylight, bool groundUp,
	                            int32_t cx, int32_t cz);

	int targetProto_ = 5;
	std::string host_;
	int port_ = 25565;
	std::atomic<int> stage_{static_cast<int>(Stage::Idle)};
	std::atomic<int> compressionThreshold_{-1};
	std::atomic<int32_t> entityId_{-1};
	std::atomic<int> dimension_{0};
	std::string username_;

	std::unique_ptr<EncryptionAdapter_189> encryption_;
	bool encryptionActivated_ = false;

	std::deque<std::unique_ptr<Packet>> pending_;
	std::map<uint8_t, WindowKind> openWindows_;
	std::map<std::string, std::string> playerNames_;
	std::map<int32_t, PendingObj> pendingObjects_;
	std::map<int32_t, int> entityKinds_; // 0=unknown, 1=item, 2=potion, 3=dragon

	std::mutex posMutex_;
	double posX_ = 0.0;
	double posY_ = 0.0;
	double posZ_ = 0.0;
	float yaw_ = 0.0f;
	float pitch_ = 0.0f;
	double lastSentX_ = 0.0;
	double lastSentY_ = 0.0;
	double lastSentZ_ = 0.0;
};

} // namespace protocol
