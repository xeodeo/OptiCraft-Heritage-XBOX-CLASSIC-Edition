#pragma once

// ProtocolTranslator189 -- 1.2.5 (protocol 29, pre-Netty) <-> 1.8.9
// (protocol 47, Netty framing) translation core.
//
// Pure byte-level logic with no engine dependencies (no Packet, no zlib,
// no iostream framing): every function here works on byte vectors, so the
// CTest target in tests/ can exercise it without the game. Wire I/O,
// zlib and the NetworkManager hooks live in ProtocolTranslator189IO.
//
// Direction naming follows the proxy this was ported from (proxy/*.py):
// "serverbound" = game client -> 1.8.9 server, "clientbound" = 1.8.9
// server -> game client. Scope: ping/login (offline and online-mode
// 1.8.9 servers), keepalive, chat, movement, chunks, block changes,
// health, respawn, tab list, digging/placing, held slot, use entity,
// animations, entities (players/mobs/objects with their metadata
// converted to the native watcher layout), inventories (windows, slots,
// transactions, enchant/abilities), painting spawns, signs (both
// directions), note blocks, world effects (the port's aux-SFX switch),
// named sound effects, world particles, statistics and explosions.
// 1.8 constructs with no native counterpart degrade to the closest native
// form or are dropped; every 1.8 frame is independent, so drops keep the
// framing in step.

#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace translator189
{

constexpr int kNativeProtocol = 61;
constexpr int kTargetProtocol = 47;

// 1.8.9 play packet ids we translate (S->C).
enum ServerPlay : uint32_t
{
	kKeepAlive = 0x00,
	kJoinGame = 0x01,
	kChat = 0x02,
	kTimeUpdate = 0x03,
	kSpawnPosition = 0x05,
	kUpdateHealth = 0x06,
	kRespawn = 0x07,
	kPlayerPosLook = 0x08,
	kHeldItemChange = 0x09,
	kEntityEquipment = 0x04,
	kSpawnPlayer = 0x0C,
	kCollectItem = 0x0D,
	kSpawnObject = 0x0E,
	kSpawnMob = 0x0F,
	kSpawnPainting = 0x10,
	kSpawnExperienceOrb = 0x11,
	kEntityVelocity = 0x12,
	kDestroyEntities = 0x13,
	kEntityRelMove = 0x15,
	kEntityLook = 0x16,
	kEntityRelMoveLook = 0x17,
	kEntityTeleport = 0x18,
	kEntityHeadLook = 0x19,
	kEntityStatus = 0x1A,
	kAttachEntity = 0x1B,
	kEntityMetadata = 0x1C,
	kEntityProperties = 0x20, // horses only (encargo 214)
	kEntityEffect = 0x1D,
	kRemoveEntityEffect = 0x1E,
	kSetExperience = 0x1F,
	kWindowOpen = 0x2D,
	kWindowClose = 0x2E,
	kSetSlot = 0x2F,
	kWindowItems = 0x30,
	kUpdateProgressBar = 0x31,
	kTransaction = 0x32,
	kAnimation = 0x0B,
	kChunkData = 0x21,
	kMultiBlockChange = 0x22,
	kBlockChange = 0x23,
	kBlockAction = 0x24,
	kExplosion = 0x27,
	kWorldEvent = 0x28,
	kNamedSoundEffect = 0x29,
	kWorldParticles = 0x2A,
	kMapChunkBulk = 0x26,
	kStatistics = 0x37,
	kUpdateSign = 0x33,
	kTileEntityData = 0x35,
	kOpenSignEntity = 0x36,
	kPlayerList = 0x38,
	kPlayerAbilities = 0x39,
	kPluginMessage = 0x3F,
	kDisconnect = 0x40,
	kServerDifficulty = 0x41,
	kPlaySetCompression = 0x46,
	kResourcePackSend = 0x48,
};

// 1.8.9 login packet ids (S->C).
enum ServerLogin : uint32_t
{
	kLoginDisconnect = 0x00,
	kEncryptionRequest = 0x01,
	kLoginSuccess = 0x02,
	kSetCompression = 0x03,
};

// Native 1.2.5 packet ids we synthesize or consume.
enum Native125 : uint8_t
{
	kNKeepAlive = 0x00,
	kNLogin = 0x01,
	kNHandshake = 0x02,
	kNChat = 0x03,
	kNTime = 0x04,
	kNPlayerInventory = 0x05,
	kNSpawnPos = 0x06,
	kNUseEntity = 0x07,
	kNHealth = 0x08,
	kNRespawn = 0x09,
	kNFlying = 0x0A,
	kNPos = 0x0B,
	kNLook = 0x0C,
	kNPosLook = 0x0D,
	kNDig = 0x0E,
	kNPlace = 0x0F,
	kNHeld = 0x10,
	kNAnimation = 0x12,
	kNEntityAction = 0x13,
	kNNamedEntitySpawn = 0x14,
	kNPickupSpawn = 0x15,
	kNCollect = 0x16,
	kNVehicleSpawn = 0x17,
	kNMobSpawn = 0x18,
	kNEntityPainting = 0x19,
	kNEntityExpOrb = 0x1A,
	kNEntityVelocity = 0x1C,
	kNDestroyEntity = 0x1D,
	kNEntity = 0x1E,
	kNEntityRelMove = 0x1F,
	kNEntityLook = 0x20,
	kNEntityRelMoveLook = 0x21,
	kNEntityTeleport = 0x22,
	kNEntityHeadRotation = 0x23,
	kNEntityStatus = 0x26,
	kNAttachEntity = 0x27,
	kNEntityMetadata = 0x28,
	kNEntityEffect = 0x29,
	kNRemoveEntityEffect = 0x2A,
	kNExperience = 0x2B,
	kNAttributes = 0x2C,  // Java 1.6.4 Packet44UpdateAttributes (horses, encargo 214)
	kNPlayerInput = 0x1B, // Java 1.6.4 Packet27PlayerInput (riding, encargo 214)
	kNPlayNoteBlock = 0x36,
	kNDoorChange = 0x3D,
	kNExplosion = 0x3C,
	kNOpenWindow = 0x64,
	kNCloseWindow = 0x65,
	kNWindowClick = 0x66,
	kNSetSlot = 0x67,
	kNWindowItems = 0x68,
	kNUpdateProgressBar = 0x69,
	kNTransaction = 0x6A,
	kNCreativeSetSlot = 0x6B,
	kNEnchantItem = 0x6C,
	kNUpdateSign = 0x82,
	kNPreChunk = 0x32,
	kNMapChunk = 0x33,
	kNMultiBlock = 0x34,
	kNBlockChange = 0x35,
	kNStatistic = 0xC8,
	kNPlayerList = 0xC9,
	kNAbilities = 0xCA,
	kNClientCommand = 0xCD,
	kNPlugin = 0xFA,
	kNSharedKey = 0xFC,
	kNKick = 0xFF,
};

struct Cursor
{
	const uint8_t *p;
	std::size_t left;
	bool ok = true;

	Cursor(const uint8_t *data, std::size_t len) : p(data), left(len) {}

	uint8_t u8();
	int8_t i8();
	uint16_t u16();
	int16_t i16();
	int32_t i32();
	int64_t i64();
	float f32();
	double f64();
	uint32_t varint(); // unsigned (ids, counts, keepalive echo)
	int32_t svarint(); // signed
	// 1.2.5 string: short char count + UTF-16BE, returned as UTF-8.
	std::string str125(std::size_t maxChars);
	// 1.8 string: VarInt byte count + UTF-8.
	std::string str189();
	void skip(std::size_t n);
};

struct Writer
{
	std::vector<uint8_t> b;
	void u8(uint8_t v);
	void i8(int8_t v);
	void u16(uint16_t v);
	void i16(int16_t v);
	void i32(int32_t v);
	void i64(int64_t v);
	void f32(float v);
	void f64(double v);
	void varint(uint32_t v);
	void raw(const uint8_t *data, std::size_t len);
	void raw(const std::vector<uint8_t> &v);
	// 1.2.5 string from UTF-8, truncated to maxChars UTF-16 units.
	void str125(const std::string &utf8, std::size_t maxChars);
	// 1.8 string from UTF-8 (bytes used as-is).
	void str189(const std::string &utf8);
};

// 1.8 64-bit Position: x(26) | y(12) | z(26).
int64_t encodePosition(int32_t x, int32_t y, int32_t z);
void decodePosition(int64_t v, int32_t &x, int32_t &y, int32_t &z);

// 1.8 JSON chat -> plain text, legacy section codes preserved.
std::string chatToText(const std::string &json);
// MOTD sanitizer for the 1.2.5 ping reply (no section char/newlines).
std::string sanitizeMotd(const std::string &text);
// Truncate UTF-8 to at most maxCodePoints Unicode code points.
std::string truncateUtf8(const std::string &text, std::size_t maxCodePoints);

// Skip one 1.8 NBT blob starting at p (leading 0x00 = empty). Returns the
// blob length, 0 on malformed input.
std::size_t skipNbt(const uint8_t *p, std::size_t len);

// 1.8 slot -> 1.2.5 slot field writer (id, count, damage, NBT re-wrapped
// with the native short length prefix). The 1.8 tail is a single 0x00 byte
// when the item carries no NBT and an uncompressed named compound otherwise;
// the native form wants it gzip'd (g_gzipCompress). Returns false on
// malformed input.
bool convertSlot189To125(Cursor &c, Writer &w);
// 1.2.5 slot -> 1.8 slot (the reverse: the native gzip'd tail becomes the
// bare 0x00-or-NBT form 1.8.9 writes).
bool convertSlot125To189(Cursor &c, Writer &w);

// 1.8 section layout -> 1.2.5 ground-up raw (UNCOMPRESSED; the IO layer
// compresses with zlib because the native Packet51 decoder inflates).
// `data` holds exactly the section bytes of one column (biome split off by
// the caller) in the 1.8 order: every present section's 8192-byte block
// plane (little-endian block states) first, then the block light planes,
// then (skylight) the sky light planes. The native form mirrors that
// plane-major grouping: all id arrays, all metadata arrays, all block
// light arrays, all sky light arrays, then the Add arrays for sections
// above id 255. skylight=false (nether/end) fills 0xFF sky arrays.
bool convertChunkSections(uint16_t bitmask, const uint8_t *data, std::size_t len,
                          bool skylight, uint16_t &primaryOut, uint16_t &addOut,
                          std::vector<uint8_t> &rawOut);

// One converted 1.8 chunk column (raw, uncompressed). `raw` follows the
// native Packet51 layout produced by convertChunkSections.
struct ConvertedChunk
{
	int32_t x = 0;
	int32_t z = 0;
	bool groundUp = false;
	uint16_t primary = 0;
	uint16_t add = 0;
	std::vector<uint8_t> raw;   // converted 1.2.5 section bytes
	std::vector<uint8_t> biome; // 256 bytes iff groundUp, else empty
};

// A synthesized native 1.2.5 packet: id byte + wire payload (no framing).
struct NativePacket
{
	uint8_t id = 0;
	std::vector<uint8_t> payload;
};

// -- entities, inventories and spawn conversion (spec 013) ------------------

// Optional native item-registry probes installed by the game-side IO
// layer; unit tests leave them null. `g_nativeItemExists` returns false
// when the 1.8 item id has no 1.2.5 counterpart (the slot then becomes
// empty). `g_nativeItemWantsNbt` mirrors the native reader's rule for the
// conditional slot NBT field (isDamagable() || func_46056_k()); without
// the probe the field is assumed present.
extern bool (*g_nativeItemExists)(int16_t id189);
extern bool (*g_nativeItemWantsNbt)(int16_t id125);

// Optional gzip hooks installed by the game-side IO layer (zlib lives
// there, not in this core: the CTest target links no zlib). Protocol 47
// carries a slot's NBT as a bare 0x00 marker when the item has none and as
// an UNCOMPRESSED named compound otherwise, while the native 1.2.5 form
// wants the GZIP'd compound behind a short length prefix. Without them the
// slot conversions emit the "no NBT" form, which keeps every later slot in
// the same packet in sync.
extern bool (*g_gzipCompress)(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);
extern bool (*g_gzipDecompress)(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out);

// Metadata families the 1.8 -> 1.2.5 converter understands; anything else
// converts only the two generic Entity fields (flags, air).
enum class EntityKind : uint8_t
{
	Unknown = 0,
	Player,
	Living,
	Ageable,
	Wolf,
	Ocelot,
	Simple16,
	Villager,
	Creeper,
	Enderman,
	Dragon,
	Boat,
	Minecart,
	Crystal,
	Item,
	Potion,
	// Java 1.6.4 EntityHorse (native mob 100): horse, donkey, mule, zombie and skeleton
	// horse. Its metadata is written in the 1.6.4 layout (the client skips the 61 remap
	// for horses, see Packet::hasHorseWire), encargo 214.
	Horse,
};

// A 1.8 spawn whose native form needs the follow-up metadata payload:
// items carry their ItemStack there, potions their item damage.
struct PendingObject
{
	bool item = true; // false: potion (Packet23 with the damage)
	int32_t x = 0;
	int32_t y = 0;
	int32_t z = 0;
	bool hasVel = false;
	int16_t vx = 0;
	int16_t vy = 0;
	int16_t vz = 0;
};

// 1.8 metadata -> native watcher stream (terminator included). Returns
// false on malformed input; the packet is then dropped whole. `harvest`
// reports the item slot carried by item/potion entities.
struct MetaHarvest
{
	bool gotSlot = false;
	int16_t id189 = -1;
	uint8_t count = 0;
	int16_t damage = 0;
	int horseType = -1; // EntityHorse type seen in metadata 19 (EntityKind::Horse)
};
bool convertEntityMetadata189To125(Cursor &c, EntityKind kind, Writer &w,
                                   MetaHarvest &harvest);

// 1.8 spawn_object mapping. defer=true: the native spawn is emitted when
// the follow-up metadata arrives (see PendingObject).
struct ObjectPlan
{
	bool drop = false;
	bool defer = false;
	uint8_t nativeType = 0;
	bool potion = false;
};
ObjectPlan planObject189(uint8_t type189, int32_t data);

// 1.8 spawn_entity_living mapping (unsupported mobs degrade to the
// closest native counterpart; see the .cpp for the table).
struct MobPlan
{
	bool drop = false;
	uint8_t nativeType = 0;
	EntityKind kind = EntityKind::Unknown;
};
MobPlan planMob189(uint32_t type189);

// 1.8 painting titles unknown to the native EnumArt set would leave the
// native painting without art; substitute a known one.
std::string sanitizePaintingTitle189(const std::string &title);

// Per-connection translation state. Written by the reader thread
// (threshold, eid, stage) and the writer thread (player position);
// atomics cover the former, a mutex the latter.
struct Session189
{
	enum class Stage
	{
		Idle,     // native handshake not seen yet
		Login,    // 1.8 Login Start sent, awaiting Login Success
		Play,     // translating gameplay
	};

	enum class WindowKind189
	{
		Other,
		Chest,
		Workbench,
		Furnace,
		Dispenser,
		Enchantment,
		Brewing
	};

	std::atomic<int> stage{static_cast<int>(Stage::Idle)};
	std::atomic<int> compressionThreshold{-1};
	std::atomic<int32_t> entityId{-1};
	std::atomic<int> dimension{0};
	std::string username;
	// Entity & container bookkeeping: kind per tracked entity, deferred
	// spawns waiting for metadata, uuid -> profile name map, open window types.
	std::map<int32_t, EntityKind> entityKinds;
	std::map<int32_t, PendingObject> pendingObjects;
	std::map<std::string, std::string> playerNames;
	std::map<uint8_t, WindowKind189> openWindows;
	// Horse type (Java 1.6.4 EntityHorse type, metadata 19) per horse entity: the horse
	// inventory window is titled from it (encargo 214).
	std::map<int32_t, uint8_t> horseTypes;
	std::mutex posMutex;
	double posX = 0.0;
	double posY = 0.0;
	double posZ = 0.0;
	float yaw = 0.0f;
	float pitch = 0.0f;
};

// Complete 1.8 frames (length-prefixed) for the login open.
std::vector<uint8_t> encodeHandshake189(const std::string &host, uint16_t port,
                                        uint32_t nextState);
std::vector<uint8_t> encodeLoginStart189(const std::string &username);

// Serverbound: native 1.2.5 packet (id + payload, no framing) -> zero or
// more complete 1.8 frames. Returns false when the packet must be dropped
// (login swallowed, quit, unmapped) with no error; throws on malformed.
bool translateServerbound(Session189 &s, uint8_t nativeId,
                          const uint8_t *payload, std::size_t len,
                          std::vector<std::vector<uint8_t>> &framesOut);

// Clientbound: one 1.8 packet (id + payload, length already stripped) ->
// zero or more native 1.2.5 packets. Unmapped/error packets are dropped
// (never throw for unknown play ids: framing already consumed them).
// Each converted column yields two packets in order: prechunk first, then
// mapchunk (raw inside ConvertedChunk, still uncompressed). Map Chunk Bulk
// contributes one ConvertedChunk per column it carries.
struct ClientboundOut
{
	std::vector<NativePacket> packets;
	std::vector<ConvertedChunk> chunks;
	// Length-prefixed 1.8.9 C->S auto-reply frames (e.g. ResourcePackStatus).
	std::vector<std::vector<uint8_t>> replyFrames;
};
void translateClientbound(Session189 &s, uint32_t id189,
                          const uint8_t *payload, std::size_t len,
                          ClientboundOut &out);

// 1.8 status JSON -> 1.2.5 ping fields. When playerNamesOut is non-null it
// receives the players.sample names the server chose to publish (empty when
// the server does not include them).
// faviconOut (Java 1.7 ServerStatusResponse.favicon) receives the base64 PNG after
// "data:image/png;base64,", or empty.
bool statusTo125(const std::string &statusJson, std::string &motdOut,
                 int &onlineOut, int &maxOut,
                 std::vector<std::string> *playerNamesOut = nullptr,
                 std::string *faviconOut = nullptr);

} // namespace translator189
