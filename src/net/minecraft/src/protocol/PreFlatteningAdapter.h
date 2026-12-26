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
struct ByteCursor;
}

namespace protocol
{

// Unified adapter for Pre-Flattening Netty Java protocols:
//   - Java 1.7.2 - 1.7.10 (4, 5)
//   - Java 1.9 - 1.12.2 (107, 108, 109, 110, 210, 315, 316, 335, 338, 340)
class PreFlatteningAdapter final : public IProtocolAdapter
{
	using ByteCursorRef = ByteCursor &;

public:
	PreFlatteningAdapter(int targetProto, const std::string &host, int port);
	~PreFlatteningAdapter() override;

	int targetProtocolId() const override { return targetProto_; }
	ProtocolCapabilities capabilities() const override;

	void writeTranslated(Packet *packet, std::ostream &os) override;
	std::unique_ptr<Packet> readTranslated(std::istream &is, std::ostream &os) override;
	bool pollEncryptionActivated() override;
	EncryptionAdapter_189 *encryption() override { return encryption_.get(); }

	// Horses, leads and the horse inventory (encargo 214, see Packet::hasHorseWire). A 1.7
	// server moves the mount it is steered like 1.6.4's; a 1.9+ one leaves a mount ridden by
	// a player to that client, which then sends Vehicle Move.
	int horseWire() const override { return targetProto_ <= 5 ? 1 : 2; }

	// Java 1.7's entity metadata, attributes, float health and float speeds are Java 1.6.4's,
	// so 1.7 goes through the 78 dialect nearly untouched. In the 61 one the metadata of every
	// mob and player had to be dropped (sheep colour, babies, names, sneaking).
	int wireDialect() const override { return targetProto_ <= 5 ? 78 : 61; }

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

	// Java 1.6.4 EntityHorse state of a server horse/donkey/mule/zombie or skeleton horse
	// (llamas as mules): the bits that arrive in separate entries go into one 1.6.4 int.
	struct HorseState
	{
		uint8_t horseType = 0; // Java 1.6.4 EntityHorse type (metadata 19)
		uint8_t flags = 0;     // server status byte (1.11+ layout shifts the bits, HorseWire.h)
		bool chested = false;  // 1.11+ separate chest boolean of donkeys/mules/llamas
		bool fromId = false;   // 1.11+: the type comes from the entity id, not the metadata
	};

	// 1.9+ entity position bookkeeping: relative moves come in 1/4096 block, the native
	// client wants 1/32 (or a teleport when the step does not fit a byte).
	enum class TrackKind : uint8_t
	{
		Other,
		Horse,
		Boat,
	};
	struct Track
	{
		TrackKind kind = TrackKind::Other;
		int64_t x = 0, y = 0, z = 0;    // exact, 1/4096 block
		int32_t nx = 0, ny = 0, nz = 0; // what the native client holds, 1/32 block
		int8_t yaw = 0, pitch = 0;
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
	void handlePlay17Effects(uint32_t id, ByteCursorRef c);
	void handlePlay19(uint32_t id, const uint8_t *payload, std::size_t len, std::ostream &os);
	void writePlay17(uint8_t nativeId, const uint8_t *payload, std::size_t len, std::ostream &os);
	void writePlay19(uint8_t nativeId, const uint8_t *payload, std::size_t len, std::ostream &os);

	void pushNative(uint8_t id, const std::vector<uint8_t> &payload);
	void clearEntities();
	void forgetEntity(int32_t eid);
	// 1.9+ movement
	void trackEntity19(int32_t eid, TrackKind kind, int32_t nx, int32_t ny, int32_t nz, double x, double y,
	                   double z, int8_t yaw, int8_t pitch);
	void relMove19(int32_t eid, int16_t dx, int16_t dy, int16_t dz, bool look, int8_t yaw, int8_t pitch);
	// Horse metadata -> Java 1.6.4 EntityHorse watcher (terminator included).
	// 1.7 metadata of any entity (h: horse state to track, or null) -> 78 dialect.
	bool convertMeta17(ByteCursorRef c, HorseState *h, std::vector<uint8_t> &out);
	bool convertHorseMeta19(ByteCursorRef c, HorseState &h, std::vector<uint8_t> &out);
	// Entity Properties -> Java 1.6.4 Packet44: any entity on 1.7 (is17), horses on 1.9+.
	void pushAttributes(ByteCursorRef c, bool is17);
	bool pushHorseWindow(uint8_t wid, uint8_t slots, int32_t horseId);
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
	// Horses and movement (encargo 214); reader thread only, like the maps above.
	std::map<int32_t, HorseState> horses_;
	std::map<int32_t, Track> tracks_;
	std::map<int32_t, std::vector<int32_t>> passengers_; // 1.9+ Set Passengers, per vehicle
	// Vehicle the local player rides (-1 none). The client drives horses and boats on a 1.9+
	// server (Packet::clientDrivesVehicle), so the server's moves of it are dropped.
	int32_t selfVehicle_ = -1;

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
