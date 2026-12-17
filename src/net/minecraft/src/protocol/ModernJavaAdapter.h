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
	// 1.13+ servers: horses, leads and the horse inventory, and the client drives the
	// mount (Vehicle Move), see Packet::hasHorseWire / Packet::clientDrivesVehicle.
	int horseWire() const override { return 2; }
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

	struct TrackedEntity
	{
		// Exact server coordinates in 1/4096-block units (Java 1.9+ EntityPositionCodec)
		// so repeated relative deltas never drift when projected to 1.5.2's 1/32 units.
		int64_t x4096 = 0;
		int64_t y4096 = 0;
		int64_t z4096 = 0;
		// Last coordinates sent to the 1.5.2 client in 1/32-block units.
		int32_t sentX32 = 0;
		int32_t sentY32 = 0;
		int32_t sentZ32 = 0;
		int8_t yaw = 0;
		int8_t pitch = 0;
		bool spawned = false; // false while deferred in pendingObjects_ (Item/ExpOrb)
		bool skip = false;    // true for ModernEntityKind::Skip
		int64_t lastHurtMs = 0;
	};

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

	void trackEntitySpawn(int32_t eid, double x, double y, double z, int8_t yaw, int8_t pitch,
	                      bool spawned, bool skip);
	void emitEntityRelativeMove(int32_t eid, TrackedEntity &te, int16_t dx4096, int16_t dy4096,
	                            int16_t dz4096, bool hasRot, int8_t yaw, int8_t pitch);
	void emitEntityTeleport(int32_t eid, TrackedEntity &te);
	void emitEntityVelocity(int32_t eid, int16_t vx, int16_t vy, int16_t vz);
	void emitEntityStatus(int32_t eid, int8_t status);
	void emitEntityHurtDedup(int32_t eid);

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
	std::unordered_map<int32_t, TrackedEntity> trackedEntities_;
	std::unordered_map<int32_t, std::vector<int32_t>> vehiclePassengers_;
	std::unordered_map<int32_t, ModernEntityMapping> entityMappings_;
	std::unordered_map<std::string, std::string> playerNames_;
	// Horses (encargo 212), reader thread: the bits that arrive apart (status byte, chest
	// boolean, 1.21.5+ saddle slot) go to the client as one 1.6.4 flags int.
	struct HorseState
	{
		uint8_t flags = 0;
		bool chested = false;
		bool saddleEquip = false;
	};
	std::unordered_map<int32_t, HorseState> horseStates_;
	std::atomic<int32_t> selfVehicle_{-1}; // vehicle the local player rides (-1 none)
	bool selfVehicleDriven_ = false;      // horse or boat: this client drives it
	int lastInputFlags_ = 0;              // writer thread: last 1.21.2+ player_input flags
	void emitHorseFlags(int32_t eid, ByteWriter &out, const HorseState &hs) const;
	OcProtoItem mapWireItem(int32_t wireItemId) const; // ModernItems164 first, then table_
	int64_t selfLastHurtMs_ = 0;
};

} // namespace protocol
