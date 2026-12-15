#pragma once

#include "platform/Mutex.h"
#include "protocol/ModernEntityTables.h"
#include "protocol/NbtWire.h"
#include "protocol/OcProtoTable.h"
#include "protocol/ProtocolAdapter.h"

#include <atomic>
#include <deque>
#include <istream>
#include <memory>
#include <mutex>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

class EncryptionAdapter_189;

namespace protocol
{

// Clean-room Post-Flattening Java adapter (1.13 - 26.3, protocols 393..777).
// Loads ONLY the active .ocproto table from proto.pak (~20-80 KB) and clips
// vertical world coordinates safely to Heritage's [0..255] chunk storage.
class ModernJavaAdapter final : public IProtocolAdapter
{
public:
	ModernJavaAdapter(int targetProto, const std::string &host, int port,
	                  const std::string &explicitPakPath = "");
	~ModernJavaAdapter() override;

	int targetProtocolId() const override { return targetProto_; }
	ProtocolCapabilities capabilities() const override;

	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override;
	EncryptionAdapter_189 *encryption() override { return encryption_.get(); }
	bool suppressTimeoutKick() const override
	{
		const int st = stage_.load(std::memory_order_acquire);
		return st == static_cast<int>(Stage::Login) ||
		       st == static_cast<int>(Stage::Configuration);
	}

private:
	enum class Stage
	{
		Idle,
		Login,
		Configuration,
		Play
	};

	enum class WindowKind
	{
		Generic,
		Crafting,
		Furnace,
		Enchantment,
		Brewing
	};

	struct PendingObject
	{
		int32_t eid = 0;
		uint8_t nativeObjType = 0;
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		int8_t yaw = 0;
		int8_t pitch = 0;
		int32_t data = 0;
		bool hasVel = false;
		int16_t vx = 0;
		int16_t vy = 0;
		int16_t vz = 0;
	};

	void pushNative(uint8_t id, const std::vector<uint8_t> &payload);
	void pushNative61(uint8_t id, const std::vector<uint8_t> &payload);
	void pushKick(const std::string &msg);
	void ensureTableLoaded();
	void handleLogin(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void handleConfiguration(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void handlePlay(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void writePlay(uint8_t nativeId, const uint8_t *payload, std::size_t len, std::ostream &os);

	bool readWireSlot(ByteCursor &c, int32_t &itemIdOut, int8_t &countOut, int16_t &damageOut);
	void emitNativeSlot(int32_t wireItemId, int8_t count, int16_t damage, ByteWriter &out) const;
	bool skipNativeSlot(ByteCursor &c) const;
	bool writeNativeSlotToWire(ByteCursor &c, ByteWriter &out) const;
	DimensionBounds resolveDimBoundsByName(const std::string &name) const;
	DimensionBounds resolveDimBoundsById(int32_t idx, const std::string &name) const;

	int targetProto_ = 765;
	std::string host_;
	int port_ = 25565;
	std::string explicitPakPath_;
	std::atomic<int> stage_{0};
	std::atomic<int> compressionThreshold_{-1};
	std::atomic<int32_t> entityId_{0};
	std::atomic<int32_t> dimension_{0};
	int32_t currentMinY_ = 0;
	int32_t currentHeight_ = 256;
	double lastX_ = 0.0;
	double lastY_ = 64.0;
	double lastZ_ = 0.0;
	float lastYaw_ = 0.0f;
	float lastPitch_ = 0.0f;
	bool hasSpawnedPos_ = false;
	std::string username_;
	OcProtoTable table_;
	std::unique_ptr<EncryptionAdapter_189> encryption_;
	std::atomic<bool> encryptionActivated_{false};
	std::atomic<bool> encryptionActivationConsumed_{false};
	std::deque<std::unique_ptr<Packet>> pendingNative_;

	mutable PlatformMutex stateLock_;
	std::unordered_map<std::string, DimensionBounds> dimByName_;
	std::vector<DimensionBounds> dimByIndex_;
	std::unordered_map<uint8_t, WindowKind> openWindows_;
	std::unordered_map<int32_t, int32_t> containerStateIds_;
	std::unordered_map<int32_t, PendingObject> pendingObjects_;
	std::unordered_map<int32_t, ModernEntityMapping> entityMappings_;
	std::unordered_map<std::string, std::string> playerNames_;
};

} // namespace protocol
