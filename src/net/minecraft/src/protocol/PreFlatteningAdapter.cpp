#include "protocol/PreFlatteningAdapter.h"

#include "EncryptionAdapter_189.h"
#include "MicrosoftAccount.h"
#include "Packet.h"
#include "Packet205ClientCommand.h"
#include "Packet2ClientProtocol.h"
#include "protocol/HorseWire.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/PalettedSection.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

// Clean table of wire IDs for 1.9..1.12.2 versions.
struct Wire19Table
{
	// Clientbound Play
	uint32_t cbAddEntity = 0;
	uint32_t cbAddExpOrb = 1;
	uint32_t cbAddMob = 3;
	uint32_t cbAddPainting = 4;
	uint32_t cbAddPlayer = 5;
	uint32_t cbBlockAction = 10;
	uint32_t cbBlockUpdate = 11;
	uint32_t cbChat = 15;
	uint32_t cbMultiBlock = 16;
	uint32_t cbTransaction = 17;
	uint32_t cbWindowClose = 18;
	uint32_t cbWindowOpen = 19;
	uint32_t cbWindowItems = 20;
	uint32_t cbWindowProp = 21;
	uint32_t cbSetSlot = 22;
	uint32_t cbCustomPayload = 24;
	uint32_t cbDisconnect = 26;
	uint32_t cbEntityStatus = 27;
	uint32_t cbExplosion = 28;
	uint32_t cbUnloadChunk = 29;
	uint32_t cbGameEvent = 30;
	uint32_t cbKeepAlive = 31;
	uint32_t cbLevelChunk = 32;
	uint32_t cbWorldEvent = 33;
	uint32_t cbJoinGame = 35;
	uint32_t cbMoveEntity = 40;
	uint32_t cbMovePos = 37;
	uint32_t cbMovePosRot = 38;
	uint32_t cbMoveRot = 39;
	uint32_t cbAbilities = 43;
	uint32_t cbPlayerInfo = 45;
	uint32_t cbPosLook = 46;
	uint32_t cbDestroyEntities = 48;
	uint32_t cbResourcePack = 50;
	uint32_t cbRespawn = 51;
	uint32_t cbHeadLook = 52;
	uint32_t cbCarriedItem = 55;
	uint32_t cbEntityMetadata = 57;
	uint32_t cbAttachEntity = 58;
	uint32_t cbEntityVel = 59;
	uint32_t cbEntityEquip = 60;
	uint32_t cbSetExp = 61;
	uint32_t cbSetHealth = 62;
	uint32_t cbSetPassengers = 64;
	uint32_t cbSpawnPos = 67;
	uint32_t cbSetTime = 68;
	uint32_t cbTakeItem = 73;
	uint32_t cbTeleportEntity = 74;
	// Horses and entity movement (encargo 214; ids from minecraft-data protocol.json).
	uint32_t cbVehicleMove = 41;
	uint32_t cbEntityProperties = 75;

	// Serverbound Play
	uint32_t sbAcceptTeleport = 0;
	uint32_t sbChat = 2;
	uint32_t sbClientCommand = 3;
	uint32_t sbClientInfo = 4;
	uint32_t sbTransaction = 5;
	uint32_t sbEnchantItem = 6;
	uint32_t sbWindowClick = 7;
	uint32_t sbWindowClose = 8;
	uint32_t sbCustomPayload = 9;
	uint32_t sbInteract = 10;
	uint32_t sbKeepAlive = 11;
	uint32_t sbPos = 12;
	uint32_t sbPosRot = 13;
	uint32_t sbRot = 14;
	uint32_t sbFlying = 15;
	uint32_t sbAbilities = 18;
	uint32_t sbPlayerAction = 19;
	uint32_t sbPlayerCommand = 20;
	uint32_t sbResourcePack = 22;
	uint32_t sbHeldItem = 23;
	uint32_t sbCreativeSlot = 24;
	uint32_t sbUpdateSign = 25;
	uint32_t sbSwing = 26;
	uint32_t sbUseItemOn = 28;
	uint32_t sbUseItem = 29;
	uint32_t sbVehicleMove = 16;
	uint32_t sbSteerVehicle = 21;

	bool dimIsIntInJoin = true;
	bool keepAliveIsLong = false;
	bool blockEntityListInChunk = true;
};

Wire19Table tableForProto19(int proto)
{
	Wire19Table t;
	t.dimIsIntInJoin = (proto >= 108);
	t.blockEntityListInChunk = (proto >= 110);
	t.keepAliveIsLong = (proto >= 340);

	if (proto <= 316) // 1.9 .. 1.11.2
	{
		// Exact ordinals verified against ClientboundPackets1_9 / 1_9_3 & ServerboundPackets1_9
		if (proto >= 110)
		{
			t.cbMovePos = 37;
			t.cbMovePosRot = 38;
			t.cbMoveRot = 39;
			t.cbMoveEntity = 40;
			// 1.9.4 dropped Update Sign (0x46): everything after it moved down by one.
			t.cbTakeItem = 72;
			t.cbTeleportEntity = 73;
			t.cbEntityProperties = 74;
		}
		return t;
	}

	if (proto == 335) // 1.12
	{
		t.cbMoveEntity = 37;
		t.cbMovePos = 38;
		t.cbMovePosRot = 39;
		t.cbMoveRot = 40;
		t.cbDestroyEntities = 49;
		t.cbResourcePack = 51;
		t.cbRespawn = 52;
		t.cbHeadLook = 53;
		t.cbCarriedItem = 57;
		t.cbEntityMetadata = 59;
		t.cbAttachEntity = 60;
		t.cbEntityVel = 61;
		t.cbEntityEquip = 62;
		t.cbSetExp = 63;
		t.cbSetHealth = 64;
		t.cbSetPassengers = 66;
		t.cbSpawnPos = 69;
		t.cbSetTime = 70;
		t.cbTakeItem = 74;
		t.cbTeleportEntity = 75;
		t.cbEntityProperties = 77;
		t.sbVehicleMove = 17;
		t.sbSteerVehicle = 22;

		t.sbChat = 3;
		t.sbClientCommand = 4;
		t.sbClientInfo = 5;
		t.sbTransaction = 6;
		t.sbEnchantItem = 7;
		t.sbWindowClick = 8;
		t.sbWindowClose = 9;
		t.sbCustomPayload = 10;
		t.sbInteract = 11;
		t.sbKeepAlive = 12;
		t.sbFlying = 13;
		t.sbPos = 14;
		t.sbPosRot = 15;
		t.sbRot = 16;
		t.sbAbilities = 19;
		t.sbPlayerAction = 20;
		t.sbPlayerCommand = 21;
		t.sbResourcePack = 24;
		t.sbHeldItem = 26;
		t.sbCreativeSlot = 27;
		t.sbUpdateSign = 28;
		t.sbSwing = 29;
		t.sbUseItemOn = 31;
		t.sbUseItem = 32;
		return t;
	}

	// 1.12.1 (338) & 1.12.2 (340)
	t.cbMoveEntity = 37;
	t.cbMovePos = 38;
	t.cbMovePosRot = 39;
	t.cbMoveRot = 40;
	t.cbAbilities = 44;
	t.cbPlayerInfo = 46;
	t.cbPosLook = 47;
	t.cbDestroyEntities = 50;
	t.cbResourcePack = 52;
	t.cbRespawn = 53;
	t.cbHeadLook = 54;
	t.cbCarriedItem = 58;
	t.cbEntityMetadata = 60;
	t.cbAttachEntity = 61;
	t.cbEntityVel = 62;
	t.cbEntityEquip = 63;
	t.cbSetExp = 64;
	t.cbSetHealth = 65;
	t.cbSetPassengers = 67;
	t.cbSpawnPos = 70;
	t.cbSetTime = 71;
	t.cbTakeItem = 75;
	t.cbTeleportEntity = 76;
	t.cbEntityProperties = 78;
	t.sbVehicleMove = 16;
	t.sbSteerVehicle = 22;

	t.sbChat = 2;
	t.sbClientCommand = 3;
	t.sbTransaction = 5;
	t.sbEnchantItem = 6;
	t.sbWindowClick = 7;
	t.sbWindowClose = 8;
	t.sbCustomPayload = 9;
	t.sbInteract = 10;
	t.sbKeepAlive = 11;
	t.sbFlying = 12;
	t.sbPos = 13;
	t.sbPosRot = 14;
	t.sbRot = 15;
	t.sbAbilities = 19;
	t.sbPlayerAction = 20;
	t.sbPlayerCommand = 21;
	t.sbResourcePack = 24;
	t.sbHeldItem = 26;
	t.sbCreativeSlot = 27;
	t.sbUpdateSign = 28;
	t.sbSwing = 29;
	t.sbUseItemOn = 31;
	t.sbUseItem = 32;
	return t;
}

// Reads a slot from 1.7.x (short NBT length) or 1.9..1.12.2 (0x00 or NBT compound)
// and emits native protocol-29 slot bytes.
bool readPreFlatSlotToNative(ByteCursor &c, bool shortNbt, ByteWriter &out)
{
	const int16_t srcId = c.i16();
	if (!c.ok)
		return false;
	if (srcId < 0)
	{
		out.i16(-1);
		return true;
	}
	const uint8_t count = c.u8();
	const int16_t srcDmg = c.i16();
	if (!c.ok)
		return false;

	const uint8_t *nbtPtr = nullptr;
	std::size_t nbtLen = 0;
	bool compressedNbt = false;
	if (shortNbt)
	{
		const int16_t slen = c.i16();
		if (!c.ok || slen < -1)
			return false;
		if (slen > 0)
		{
			if (!c.need(static_cast<std::size_t>(slen)))
				return false;
			nbtPtr = c.p;
			nbtLen = static_cast<std::size_t>(slen);
			compressedNbt = true;
			c.skip(nbtLen);
		}
	}
	else
	{
		nbtPtr = c.p;
		const std::size_t before = c.left;
		if (!skipNbt(c, false))
			return false;
		if (before - c.left > 1)
			nbtLen = before - c.left;
	}

	const MappedItem mapped = mapPreFlatteningItemToNative(srcId, srcDmg, &nativeItemExistsSafe);
	if (mapped.id < 0)
	{
		out.i16(-1);
		return true;
	}
	out.i16(mapped.id);
	out.u8(count);
	out.i16(mapped.damage);
	// Java 1.5.2 (proto 61, Packet.readItemStack): the i16 gzipped-NBT length follows every
	// non-empty stack, not only damageable items as in protocol 29.
	if (compressedNbt && nbtLen > 0)
	{
		out.i16(static_cast<int16_t>(nbtLen));
		out.bytes(nbtPtr, nbtLen);
	}
	else if (!compressedNbt && nbtLen > 0)
	{
		std::vector<uint8_t> gz;
		if (gzipCompressRaw(nbtPtr, nbtLen, gz) && gz.size() <= 32767)
		{
			out.i16(static_cast<int16_t>(gz.size()));
			out.bytes(gz);
		}
		else
		{
			out.i16(-1);
		}
	}
	else
	{
		out.i16(-1);
	}
	return true;
}

bool writeNativeSlotToPreFlat(ByteCursor &c, int targetProto, bool shortNbt, ByteWriter &out)
{
	const int16_t natId = c.i16();
	if (!c.ok)
		return false;
	if (natId < 0)
	{
		out.i16(-1);
		return true;
	}
	const uint8_t count = c.u8();
	const int16_t natDmg = c.i16();
	// Java 1.5.2 (proto 61): the i16 gzipped-NBT length is always present on non-empty slots.
	const uint8_t *nbtPtr = nullptr;
	const int16_t nbtLen = c.i16();
	if (!c.ok || nbtLen < -1)
		return false;
	if (nbtLen > 0)
	{
		if (!c.need(static_cast<std::size_t>(nbtLen)))
			return false;
		nbtPtr = c.p;
		c.skip(static_cast<std::size_t>(nbtLen));
	}
	const MappedItem srv = mapNativeItemToPreFlattening(natId, natDmg, targetProto);
	out.i16(srv.id);
	out.u8(count);
	out.i16(srv.damage);
	if (shortNbt)
	{
		out.i16(nbtLen > 0 ? nbtLen : -1);
		if (nbtLen > 0)
			out.bytes(nbtPtr, static_cast<std::size_t>(nbtLen));
	}
	else
	{
		std::vector<uint8_t> raw;
		if (nbtLen > 0 && gzipDecompressRaw(nbtPtr, static_cast<std::size_t>(nbtLen), raw))
			out.bytes(raw);
		else
			out.u8(0);
	}
	return true;
}

bool skipPreFlatMetadata19(ByteCursor &c, int16_t &itemIdOut,
                                uint8_t &itemCountOut, int16_t &itemDmgOut, bool &gotSlotOut)
{
	gotSlotOut = false;
	// 1.9..1.12.2 metadata: u8 index, 0xFF terminator, VarInt type
	for (;;)
	{
		const uint8_t index = c.u8();
		if (!c.ok) return false;
		if (index == 0xFF) return true;
		const int32_t type = c.varint();
		if (!c.ok) return false;
		switch (type)
		{
		case 0: c.u8(); break;                  // Byte
		case 1: (void)c.varint(); break;        // VarInt
		case 2: (void)c.f32(); break;           // Float
		case 3: (void)c.utf8String(); break;    // String
		case 4: (void)c.utf8String(); break;    // Chat
		case 5:                                 // Slot
		{
			const int16_t sid = c.i16();
			if (sid >= 0)
			{
				const uint8_t cnt = c.u8();
				const int16_t dmg = c.i16();
				if (!skipNbt(c, false)) return false;
				if (index == 5 || index == 6)
				{
					gotSlotOut = true;
					itemIdOut = sid;
					itemCountOut = cnt;
					itemDmgOut = dmg;
				}
			}
			break;
		}
		case 6: c.u8(); break;                  // Boolean
		case 7: c.f32(); c.f32(); c.f32(); break; // Rotation
		case 8: c.i64(); break;                 // Position
		case 9: if (c.u8()) c.i64(); break;     // OptPosition
		case 10: (void)c.varint(); break;       // Direction
		case 11: if (c.u8()) c.skip(16); break; // OptUUID
		case 12: (void)c.varint(); break;       // BlockID
		case 13: if (!skipNbt(c, false)) return false; break; // NBT (1.12+)
		default: return false;
		}
	}
}

// Java 1.5.2 (proto 61, Packet29DestroyEntity): u8 count (max 127) + i32 ids.
void appendDestroy61(std::vector<int32_t> &ids, std::deque<std::unique_ptr<Packet>> &out)
{
	for (std::size_t off = 0; off < ids.size(); off += 127)
	{
		const std::size_t batch = (ids.size() - off) < 127 ? (ids.size() - off) : 127;
		ByteWriter w;
		w.u8(static_cast<uint8_t>(batch));
		for (std::size_t j = 0; j < batch; j++)
			w.i32(ids[off + j]);
		decodeWire61Packet(29, w.buf.data(), w.buf.size(), out);
	}
}

// Java 1.5.2 (proto 61) has no Packet21: a ground item is Packet23(type 2) followed by
// Packet40 with the stack in watcher slot 10 (type 5, full ItemStack).
void appendGroundItem61(int32_t eid, int32_t x, int32_t y, int32_t z, bool hasVel, int16_t vx,
                        int16_t vy, int16_t vz, int16_t itemId, uint8_t count, int16_t damage,
                        std::deque<std::unique_ptr<Packet>> &out)
{
	ByteWriter sp;
	sp.i32(eid);
	sp.u8(2);
	sp.i32(x);
	sp.i32(y);
	sp.i32(z);
	sp.i8(0); // pitch
	sp.i8(0); // yaw
	sp.i32(1); // thrower > 0: the three velocity shorts follow
	sp.i16(hasVel ? vx : 0);
	sp.i16(hasVel ? vy : 0);
	sp.i16(hasVel ? vz : 0);
	decodeWire61Packet(23, sp.buf.data(), sp.buf.size(), out);
	ByteWriter meta;
	meta.i32(eid);
	meta.u8(static_cast<uint8_t>((5u << 5) | 10u));
	meta.i16(itemId);
	meta.u8(count == 0 ? 1 : count);
	meta.i16(damage);
	meta.i16(-1); // no NBT
	meta.u8(0x7F);
	decodeWire61Packet(40, meta.buf.data(), meta.buf.size(), out);
}

// Java 1.5.2 (proto 61, Packet53BlockChange): the block id is a u16, so ids >= 256 no
// longer need the one-entry Packet52 workaround protocol 29 required.
void appendBlockChange61(int32_t x, uint8_t y, int32_t z, const MappedBlock &mb,
                         std::deque<std::unique_ptr<Packet>> &out)
{
	ByteWriter w;
	w.i32(x);
	w.u8(y);
	w.i32(z);
	w.u16(static_cast<uint16_t>(mb.id & 0xFFF));
	w.u8(static_cast<uint8_t>(mb.meta & 0xF));
	decodeWire61Packet(53, w.buf.data(), w.buf.size(), out);
}

// Java 1.5.2 (proto 61, Packet1Login): eid, levelType, mode byte, dimension byte,
// difficulty, unused height, maxPlayers (no username, unlike protocol 29).
void appendLogin61(int32_t eid, const std::string &level, uint8_t mode, int32_t dim, uint8_t diff,
                   uint8_t maxP, std::deque<std::unique_ptr<Packet>> &out)
{
	ByteWriter w;
	w.i32(eid);
	w.str16BE(level.empty() ? "default" : level);
	w.u8(mode == 1 ? 1 : 0);
	w.i8(static_cast<int8_t>(dim));
	w.u8(diff);
	w.u8(128);
	w.u8(maxP);
	decodeWire61Packet(1, w.buf.data(), w.buf.size(), out);
}

uint8_t mapObjectType(uint8_t srcType)
{
	switch (srcType)
	{
	case 50: // primed TNT, missing here, was invisible on 1.7 and 1.9-1.12.1 servers
	case 1: case 2: case 10: case 51: case 60: case 61: case 62:
	case 63: case 64: case 65: case 66: case 70: case 71: case 72:
	case 73: case 75: case 76: case 90:
		return srcType;
	case 77: return 77; // lead knot on a fence (Java 1.6.4 Packet23 type 77, encargo 214)
	case 91: return 60; // spectral_arrow -> arrow
	case 93: return 63; // dragon_fireball -> fireball
	case 94: return 64; // llama_spit -> small fireball
	default: return 0;
	}
}

// 1.11+ gave every horse kind its own entity id (1.7 - 1.10: one horse, 100, with the type
// in metadata). Java 1.6.4 EntityHorse types; a llama shows as a mule, the nearest
// (the user: "burro de 1.12 = burro normal"). encargo 214.
bool horseTypeFromId(int proto, uint32_t srcType, uint8_t &horseType)
{
	using namespace horsewire;
	if (srcType == 100)
	{
		horseType = kHorse;
		return true;
	}
	if (proto < 315)
		return false;
	switch (srcType)
	{
	case 31: horseType = kDonkey; return true;
	case 32: horseType = kMule; return true;
	case 29: horseType = kZombieHorse; return true;
	case 28: horseType = kSkeletonHorse; return true;
	case 103: horseType = kMule; return true;
	default: return false;
	}
}

int32_t toFixed32(double v)
{
	return static_cast<int32_t>(std::floor(v * 32.0));
}

int64_t toFixed4096(double v)
{
	return static_cast<int64_t>(std::floor(v * 4096.0));
}

int32_t floorDiv128(int64_t v)
{
	return static_cast<int32_t>(v >= 0 ? v / 128 : -((-v + 127) / 128));
}

// 1.7 grouped the generic sounds as game.*; the pool has the files under their 1.6.4 names.
std::string soundName164(const std::string &name)
{
	if (name.compare(0, 5, "game.") != 0)
	{
		if (name == "creeper.primed") return "random.fuse";
		if (name == "gui.button.press") return "random.click";
		return name;
	}
	const auto endsWith = [&name](const char *tail) {
		const std::size_t n = std::strlen(tail);
		return name.size() >= n && name.compare(name.size() - n, n, tail) == 0;
	};
	if (name == "game.tnt.primed") return "random.fuse";
	if (name == "game.potion.smash") return "random.glass";
	if (endsWith(".fall.big")) return "damage.fallbig";
	if (endsWith(".fall.small")) return "damage.fallsmall";
	if (endsWith(".swim.splash")) return "liquid.splash";
	if (endsWith(".swim")) return "liquid.swim";
	return "damage.hit"; // game.{player,neutral,hostile}.{hurt,die}
}

// 1.7 particle names carry "_id_meta" for blocks and "_id[_damage]" for items; ours take one id
// and call the block ones tilecrack_. Empty: nothing to show.
std::string particleName164(const std::string &name)
{
	const bool block = name.compare(0, 11, "blockcrack_") == 0 || name.compare(0, 10, "blockdust_") == 0;
	const bool item = name.compare(0, 10, "iconcrack_") == 0;
	if (!block && !item)
		return name;
	const char *p = name.c_str() + name.find('_') + 1;
	char *end = nullptr;
	const long id = std::strtol(p, &end, 10);
	const long meta = (end != nullptr && *end == '_') ? std::strtol(end + 1, nullptr, 10) : 0;
	if (end == p || id <= 0 || id > 32767)
		return {};
	if (block)
	{
		const MappedBlock mb = mapPreFlatteningBlock(static_cast<uint16_t>(id), static_cast<uint8_t>(meta & 0xF));
		return mb.id == 0 ? std::string() : "tilecrack_" + std::to_string(mb.id);
	}
	const MappedItem mi = mapPreFlatteningItemToNative(static_cast<int16_t>(id), static_cast<int16_t>(meta),
	                                                   &nativeItemExistsSafe);
	return mi.id <= 0 ? std::string() : "iconcrack_" + std::to_string(mi.id);
}

uint8_t mapMobType(int proto, uint32_t srcType)
{
	// 1.11 gave horses, zombies and skeletons their own ids, several of them below 69, where
	// the 1.7 - 1.10 ids pass straight through: test them first. They used to pass through
	// too, and the 1.6.4 client has no entity with those ids, so donkeys, mules, zombie and
	// skeleton horses never appeared (encargo 214).
	if (proto >= 315)
	{
		switch (srcType)
		{
		case 28: case 29: case 31: case 32: case 103:
			return horsewire::kNativeHorseMobId; // see horseTypeFromId
		case 4: case 5: case 6: case 23: case 27: case 36:
			return 54; // zombie/skeleton variants -> Zombie
		default:
			break;
		}
	}
	if (srcType <= 68 || (srcType >= 90 && srcType <= 100) || srcType == 120)
		return static_cast<uint8_t>(srcType);
	switch (srcType)
	{
	case 69: return 66; // shulker -> witch
	case 101: return 93; // rabbit -> chicken
	case 102: return 92; // polar bear -> cow
	case 105: return 93; // parrot -> chicken
	default: return 54;
	}
}

} // namespace

PreFlatteningAdapter::PreFlatteningAdapter(int targetProto, const std::string &host, int port)
    : targetProto_(targetProto)
    , host_(host)
    , port_(port)
{
}

PreFlatteningAdapter::~PreFlatteningAdapter() = default;

ProtocolCapabilities PreFlatteningAdapter::capabilities() const
{
	return capabilitiesForProtocol(targetProto_);
}

bool PreFlatteningAdapter::pollEncryptionActivated()
{
	if (!encryptionActivated_)
		return false;
	encryptionActivated_ = false;
	return true;
}

void PreFlatteningAdapter::pushNative(uint8_t id, const std::vector<uint8_t> &payload)
{
	// Every emitter below writes the layout of wireDialect(): Java 1.6.4 (78) for 1.7
	// servers, Java 1.5.2 (61) for 1.9+. They only differ in a handful of packets.
	decodeWire61Packet(id, payload.data(), payload.size(), pending_);
}

void PreFlatteningAdapter::pushKick(const std::string &msg)
{
	ByteWriter w;
	w.str16BE(truncateUtf8Safe(msg.empty() ? "Disconnected" : msg, 180));
	pushNative(255, w.buf);
}

bool PreFlatteningAdapter::convertChunkSections17(uint16_t bitmask, uint16_t addMask,
                                                  const uint8_t *data, std::size_t len,
                                                  bool skylight, bool groundUp,
                                                  int32_t cx, int32_t cz)
{
	if (bitmask == 0)
	{
		// Only Map Chunk Bulk gets here (ChunkData with no sections is handled by the caller): a
		// column with nothing but air, as around the End islands. It is loaded, not unloaded.
		if (groundUp && len >= 256u)
		{
			uint8_t airBiomes[256];
			for (int i = 0; i < 256; ++i)
				airBiomes[i] = mapBiomeTo125(data[i]);
			enqueueChunkColumn61(pending_, cx, cz, true, 0, 0, {}, airBiomes);
		}
		return true;
	}

	int secCount = 0;
	int addCount = 0;
	for (int s = 0; s < 16; ++s)
	{
		if ((bitmask >> s) & 1) ++secCount;
		if ((addMask >> s) & 1) ++addCount;
	}
	const std::size_t blocksSize = static_cast<std::size_t>(secCount) * 4096u;
	const std::size_t metaSize = static_cast<std::size_t>(secCount) * 2048u;
	const std::size_t lightSize = static_cast<std::size_t>(secCount) * 2048u;
	const std::size_t skySize = skylight ? static_cast<std::size_t>(secCount) * 2048u : 0u;
	const std::size_t addSize = static_cast<std::size_t>(addCount) * 2048u;
	const std::size_t biomeSize = groundUp ? 256u : 0u;
	if (len < blocksSize + metaSize + lightSize + skySize + addSize + biomeSize)
		return false;

	// Build remapped plane-major native chunk buffer
	std::vector<uint8_t> remappedBlocks(blocksSize);
	std::vector<uint8_t> remappedMeta(metaSize, 0);
	std::vector<uint8_t> addSecBuf(2048, 0);
	uint16_t outAddMask = 0;
	std::vector<uint8_t> outAddPlanes;

	const uint8_t *srcBlocks = data;
	const uint8_t *srcMeta = data + blocksSize;
	const uint8_t *srcLight = srcMeta + metaSize;
	const uint8_t *srcSky = srcLight + lightSize;
	const uint8_t *srcAdd = srcSky + skySize;

	int addIdx = 0;
	int secIdx = 0;
	for (int sec = 0; sec < 16; ++sec)
	{
		if (!((bitmask >> sec) & 1))
			continue;
		const bool srcHasAdd = ((addMask >> sec) & 1) != 0;
		const uint8_t *secAddPtr = srcHasAdd ? (srcAdd + addIdx * 2048u) : nullptr;
		if (srcHasAdd)
			++addIdx;

		bool dstHasHigh = false;
		std::fill(addSecBuf.begin(), addSecBuf.end(), 0);
		for (int i = 0; i < 4096; ++i)
		{
			const std::size_t g = static_cast<std::size_t>(secIdx) * 4096u + static_cast<std::size_t>(i);
			uint16_t srcId = srcBlocks[g];
			if (secAddPtr != nullptr)
			{
				const uint8_t hi = (i & 1) ? ((secAddPtr[i >> 1] >> 4) & 0xF)
				                           : (secAddPtr[i >> 1] & 0xF);
				srcId |= static_cast<uint16_t>(hi << 8);
			}
			const std::size_t mg = static_cast<std::size_t>(secIdx) * 2048u + static_cast<std::size_t>(i >> 1);
			const uint8_t srcM = (i & 1) ? ((srcMeta[mg] >> 4) & 0xF) : (srcMeta[mg] & 0xF);
			const MappedBlock mb = mapPreFlatteningBlock(srcId, srcM);
			remappedBlocks[g] = static_cast<uint8_t>(mb.id & 0xFF);
			if (i & 1)
				remappedMeta[mg] |= static_cast<uint8_t>((mb.meta & 0xF) << 4);
			else
				remappedMeta[mg] = static_cast<uint8_t>(mb.meta & 0xF);
			if (mb.id > 255)
			{
				dstHasHigh = true;
				const uint8_t hi = static_cast<uint8_t>((mb.id >> 8) & 0xF);
				if (i & 1)
					addSecBuf[i >> 1] |= static_cast<uint8_t>(hi << 4);
				else
					addSecBuf[i >> 1] = hi;
			}
		}
		if (dstHasHigh)
		{
			outAddMask |= static_cast<uint16_t>(1u << sec);
			outAddPlanes.insert(outAddPlanes.end(), addSecBuf.begin(), addSecBuf.end());
		}
		++secIdx;
	}

	std::vector<uint8_t> raw;
	raw.reserve(blocksSize + metaSize + lightSize + static_cast<std::size_t>(secCount) * 2048u + outAddPlanes.size());
	raw.insert(raw.end(), remappedBlocks.begin(), remappedBlocks.end());
	raw.insert(raw.end(), remappedMeta.begin(), remappedMeta.end());
	raw.insert(raw.end(), srcLight, srcLight + lightSize);
	if (skylight)
		raw.insert(raw.end(), srcSky, srcSky + skySize);
	else
		raw.insert(raw.end(), static_cast<std::size_t>(secCount) * 2048u, 0xFF);
	raw.insert(raw.end(), outAddPlanes.begin(), outAddPlanes.end());

	uint8_t biomes[256];
	if (groundUp)
	{
		const uint8_t *srcBiomes = srcAdd + addSize;
		for (int i = 0; i < 256; ++i)
			biomes[i] = mapBiomeTo125(srcBiomes[i]);
	}
	enqueueChunkColumn61(pending_, cx, cz, groundUp, bitmask, outAddMask, raw,
	                     groundUp ? biomes : nullptr);
	return true;
}

std::unique_ptr<Packet> PreFlatteningAdapter::readTranslated(std::istream &is, std::ostream &os)
{
	while (pending_.empty())
	{
		uint32_t id = 0;
		std::vector<uint8_t> body;
		if (!readNettyFrame(is, compressionThreshold_.load(std::memory_order_acquire), id, body))
			return nullptr;

		const int curStage = stage_.load(std::memory_order_acquire);
		if (curStage == static_cast<int>(Stage::Login))
		{
			ByteCursor c(body.data(), body.size());
			if (id == 0x00) // LoginDisconnect
			{
				pushKick(chatJsonToLegacy(c.utf8String()));
				return std::move(pending_.front());
			}
			if (id == 0x01) // EncryptionRequest
			{
				encryption_ = std::make_unique<EncryptionAdapter_189>();
				const bool is17 = (targetProto_ <= 5);
				if (!encryption_->setupEncryption(c.p, c.left, is17))
					throw std::runtime_error("Failed to process encryption request");
				if (!MicrosoftAccounts::hasAccount())
					throw std::runtime_error("Online-mode server requires a signed-in Microsoft account");
				std::string err;
				if (!MicrosoftAccounts::ensureFreshToken(err) ||
				    !MicrosoftAccounts::joinServer(encryption_->sessionHash(), err))
					throw std::runtime_error("Online-mode session join failed: " + err);
				const auto &resp = encryption_->encryptionResponse();
				if (!writeNettyFrame(os, compressionThreshold_.load(std::memory_order_acquire),
				                     0x01, resp.data(), resp.size(), true))
					throw std::runtime_error("Failed to write encryption response");
				encryptionActivated_ = true;
				return nullptr;
			}
			if (id == 0x03 && targetProto_ >= 47) // SetCompression (1.8+)
			{
				compressionThreshold_.store(c.varint(), std::memory_order_release);
				continue;
			}
			if (id == 0x02) // LoginSuccess
			{
				(void)c.utf8String(); // uuid
				(void)c.utf8String(); // name
				// Java 1.5.2 (proto 61): an empty Packet252SharedKey moves NetClientHandler
				// on to Packet205(0); the real login already happened on the modern side.
				ByteWriter w;
				w.i16(0);
				w.i16(0);
				pushNative(252, w.buf);
				stage_.store(static_cast<int>(Stage::Play), std::memory_order_release);
				break;
			}
			continue;
		}

		if (curStage != static_cast<int>(Stage::Play))
			continue;

		if (targetProto_ <= 5)
			handlePlay17(id, body.data(), body.size(), os);
		else
			handlePlay19(id, body.data(), body.size(), os);
	}

	if (pending_.empty())
		return nullptr;
	auto front = std::move(pending_.front());
	pending_.pop_front();
	return front;
}

void PreFlatteningAdapter::writeTranslated(Packet *packet, std::ostream &os)
{
	if (packet == nullptr)
		return;
	const int pid = packet->getPacketId();
	const int st = stage_.load(std::memory_order_acquire);
	if (st == static_cast<int>(Stage::Idle) && pid == 2)
	{
		// Java 1.5.2 (proto 61): the username comes straight from Packet2ClientProtocol.
		std::string name = static_cast<Packet2ClientProtocol *>(packet)->username;
		const std::size_t semi = name.find(';');
		if (semi != std::string::npos)
			name = name.substr(0, semi);
		username_ = name.empty() ? "Player" : name;

		ByteWriter hs;
		hs.varint(targetProto_);
		hs.utf8String(host_);
		hs.u16(static_cast<uint16_t>(port_));
		hs.varint(2); // login
		(void)writeNettyFrame(os, -1, 0x00, hs.buf.data(), hs.buf.size(), false);

		ByteWriter ls;
		ls.utf8String(username_);
		(void)writeNettyFrame(os, -1, 0x00, ls.buf.data(), ls.buf.size(), true);
		stage_.store(static_cast<int>(Stage::Login), std::memory_order_release);
		return;
	}
	if (st != static_cast<int>(Stage::Play))
		return;
	// Proto-61 packets with no counterpart here: tab-complete, client info, shared key,
	// and Packet205(0) (login-ready; the Netty login already happened).
	if (pid == 203 || pid == 204 || pid == 252 || pid == 255)
		return;
	if (pid == 205 && static_cast<Packet205ClientCommand *>(packet)->forceRespawn != 1)
		return;
	std::vector<uint8_t> wire;
	if (!encodePacket61ToWire61Bytes(packet, wire) || wire.empty())
		return;
	const uint8_t nativeId = wire[0];
	const uint8_t *payload = wire.data() + 1;
	const std::size_t len = wire.size() - 1;

	if (targetProto_ <= 5)
		writePlay17(nativeId, payload, len, os);
	else
		writePlay19(nativeId, payload, len, os);
}

// ---------------------------------------------------------------------------
// 1.7.2 - 1.7.10 (Protocols 4, 5)
// ---------------------------------------------------------------------------

void PreFlatteningAdapter::handlePlay17(uint32_t id, const uint8_t *payload, std::size_t len,
                                        std::ostream &os)
{
	ByteCursor c(payload, len);
	switch (id)
	{
	case 0x00: // KeepAlive (i32)
	{
		ByteWriter w;
		w.i32(c.i32());
		if (c.ok) pushNative(0, w.buf);
		break;
	}
	case 0x01: // JoinGame
	{
		const int32_t eid = c.i32();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0xF);
		const int8_t dim = c.i8();
		const uint8_t diff = c.u8();
		const uint8_t maxP = c.u8();
		const std::string level = c.utf8String();
		if (!c.ok) break;
		entityId_.store(eid, std::memory_order_release);
		dimension_.store(dim, std::memory_order_release);
		openWindows_.clear();
		clearEntities();
		{
			// The mode byte is Java 1.6.4's too: game mode plus bit 8 for hardcore.
			ByteWriter w;
			w.i32(eid);
			w.str16BE(level.empty() ? "default" : level);
			w.u8(mode);
			w.i8(dim);
			w.u8(diff);
			w.u8(128);
			w.u8(maxP);
			pushNative(1, w.buf);
		}

		// Emit 1.7.x MC|Brand ("vanilla") + ClientSettings so proxies stream cleanly
		{
			ByteWriter brand;
			brand.utf8String("MC|Brand");
			brand.i16(7);
			brand.bytes(reinterpret_cast<const uint8_t *>("vanilla"), 7);
			(void)writeNettyFrame(os, -1, 0x17, brand.buf.data(), brand.buf.size(), false);

			ByteWriter ci;
			ci.utf8String("en_US");
			ci.i8(6);
			ci.i8(0);
			ci.u8(1);
			ci.i8(static_cast<int8_t>(diff));
			ci.u8(1);
			(void)writeNettyFrame(os, -1, 0x15, ci.buf.data(), ci.buf.size(), true);
		}
		break;
	}
	case 0x02: // Chat
	{
		const std::string json = c.utf8String();
		if (!c.ok) break;
		ByteWriter w;
		// Java 1.7.10 S02PacketChat carries an IChatComponent. The 1.7 client keeps its
		// click/hover events and colours (chat::Component), so hand the JSON through behind
		// a \x01 marker (not a valid chat character) instead of flattening it; the native
		// Packet3Chat reader allows 32767 chars. Over that, fall back to plain text.
		if (json.size() < 32000)
			w.str16BE("\x01" + json);
		else
			w.str16BE(truncateUtf8Safe(chatJsonToLegacy(json), 119));
		pushNative(3, w.buf);
		break;
	}
	case 0x03: // TimeUpdate
	{
		// Java 1.5.2 (proto 61, Packet4UpdateTime): world age + time of day.
		ByteWriter w;
		w.i64(c.i64());
		w.i64(c.i64());
		if (c.ok) pushNative(4, w.buf);
		break;
	}
	case 0x04: // EntityEquipment (i32 eid, i16 slot, Slot17)
	{
		const int32_t eid = c.i32();
		const int16_t slot = c.i16();
		// Java 1.5.2 (proto 61, Packet5PlayerInventory): full ItemStack with count and NBT.
		ByteWriter stack;
		if (!readPreFlatSlotToNative(c, true, stack)) break;
		if (!c.ok || slot < 0 || slot > 4) break;
		ByteWriter w;
		w.i32(eid);
		w.i16(slot);
		w.bytes(stack.buf);
		pushNative(5, w.buf);
		break;
	}
	case 0x05: // SpawnPosition (3x i32)
	{
		ByteWriter w;
		w.i32(c.i32());
		w.i32(c.i32());
		w.i32(c.i32());
		if (c.ok) pushNative(6, w.buf);
		break;
	}
	case 0x06: // UpdateHealth (f32 hp, i16 food, f32 sat)
	{
		const float hp = c.f32();
		const int16_t food = c.i16();
		const float sat = c.f32();
		if (!c.ok) break;
		ByteWriter w;
		w.f32(hp); // rounding it said "dead" below half a point of health
		w.i16(std::max<int16_t>(0, std::min<int16_t>(20, food)));
		w.f32(sat);
		pushNative(8, w.buf);
		break;
	}
	case 0x07: // Respawn
	{
		const int32_t dim = c.i32();
		const uint8_t diff = c.u8();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x7);
		const std::string level = c.utf8String();
		if (!c.ok) break;
		dimension_.store(dim, std::memory_order_release);
		openWindows_.clear();
		clearEntities();
		ByteWriter w;
		w.i32(dim);
		w.u8(diff);
		w.u8(mode);
		w.i16(256);
		w.str16BE(level.empty() ? "default" : level);
		pushNative(9, w.buf);
		break;
	}
	case 0x08: // PlayerPosLook (1.7 sends eye level y!)
	{
		const double x = c.f64();
		const double eyeY = c.f64();
		const double z = c.f64();
		const float yaw = c.f32();
		const float pitch = c.f32();
		const uint8_t onGround = c.u8();
		if (!c.ok) break;
		{
			std::lock_guard<std::mutex> guard(posMutex_);
			posX_ = x;
			posY_ = eyeY - 1.62;
			posZ_ = z;
			yaw_ = yaw;
			pitch_ = pitch;
		}
		ByteWriter w;
		w.f64(x);
		w.f64(eyeY);
		w.f64(eyeY - 1.62);
		w.f64(z);
		w.f32(yaw);
		w.f32(pitch);
		w.u8(onGround);
		pushNative(13, w.buf);
		break;
	}
	case 0x0C: // SpawnPlayer
	{
		const int32_t eid = c.varint();
		(void)c.utf8String(); // uuid
		const std::string name = c.utf8String();
		if (targetProto_ >= 5)
		{
			const int32_t props = c.varint();
			for (int32_t i = 0; i < props && c.ok; ++i)
			{
				(void)c.utf8String();
				(void)c.utf8String();
				(void)c.utf8String();
			}
		}
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t yaw = c.i8(), pitch = c.i8();
		const int16_t curItem = c.i16();
		if (!c.ok) break;
		const MappedItem m = curItem > 0
		    ? mapPreFlatteningItemToNative(curItem, 0, &nativeItemExistsSafe)
		    : MappedItem{0, 0};
		std::vector<uint8_t> meta;
		if (!convertMeta17(c, nullptr, meta)) break;
		ByteWriter w;
		w.i32(eid);
		w.str16BE(name.empty() ? "Player" : truncateUtf8Safe(name, 16));
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i16(m.id > 0 ? m.id : 0);
		w.bytes(meta);
		pushNative(20, w.buf);
		break;
	}
	case 0x0E: // SpawnObject
	{
		const int32_t eid = c.varint();
		const uint8_t objType = c.u8();
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t pitch = c.i8();
		const int8_t yaw = c.i8();
		const int32_t data = c.i32();
		if (!c.ok) break;
		int16_t vx = 0, vy = 0, vz = 0;
		if (data > 0)
		{
			vx = c.i16();
			vy = c.i16();
			vz = c.i16();
			if (!c.ok) break;
		}
		// Ground items (2) and thrown potions (73) are Java 1.6.4's: the stack follows in the
		// metadata, the potion's damage is the data int.
		const uint8_t mappedType = mapObjectType(objType);
		if (mappedType == 0) break;
		// Java 1.5.2 (proto 61, Packet23): pitch/yaw precede the thrower int. 1.7 falling
		// blocks already use 1.5.2's id | meta << 16 data, only the id needs remapping.
		int32_t thrower = mappedType == 77 ? 0 : data; // the knot: block x/y/z * 32, no speed
		if (mappedType == 70)
		{
			const MappedBlock mb = mapPreFlatteningBlock(static_cast<uint16_t>(data & 0xFFF),
			                                             static_cast<uint8_t>((data >> 16) & 0xF));
			thrower = (static_cast<int32_t>(mb.meta & 0xF) << 16) | static_cast<int32_t>(mb.id & 0xFFF);
		}
		ByteWriter w;
		w.i32(eid);
		w.u8(mappedType);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(pitch);
		w.i8(yaw);
		w.i32(thrower);
		if (thrower > 0)
		{
			w.i16(vx);
			w.i16(vy);
			w.i16(vz);
		}
		pushNative(23, w.buf);
		break;
	}
	case 0x0F: // SpawnMob
	{
		const int32_t eid = c.varint();
		const uint8_t mobType = c.u8();
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t yaw = c.i8(), pitch = c.i8(), headYaw = c.i8();
		const int16_t mvx = c.i16(), mvy = c.i16(), mvz = c.i16();
		if (!c.ok) break;
		// Horses are also remembered: their inventory window needs the type (encargo 214).
		std::vector<uint8_t> meta;
		HorseState h;
		if (!convertMeta17(c, mobType == 100 ? &h : nullptr, meta))
			break;
		if (mobType == 100)
			horses_[eid] = h;
		ByteWriter w;
		w.i32(eid);
		w.u8(mapMobType(targetProto_, mobType));
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i8(headYaw);
		// Java 1.5.2 (proto 61, Packet24MobSpawn): velocity shorts precede the watcher.
		w.i16(mvx);
		w.i16(mvy);
		w.i16(mvz);
		w.bytes(meta);
		pushNative(24, w.buf);
		break;
	}
	case 0x12: // EntityVelocity
	{
		ByteWriter w;
		w.i32(c.i32());
		w.i16(c.i16());
		w.i16(c.i16());
		w.i16(c.i16());
		if (c.ok) pushNative(28, w.buf);
		break;
	}
	case 0x13: // DestroyEntities
	{
		const uint8_t count = c.u8();
		std::vector<int32_t> ids;
		for (uint8_t i = 0; i < count && c.ok; ++i)
		{
			const int32_t eid = c.i32();
			if (!c.ok) break;
			forgetEntity(eid);
			ids.push_back(eid);
		}
		appendDestroy61(ids, pending_);
		break;
	}
	case 0x14: case 0x15: case 0x16: case 0x17:
	{
		ByteWriter w;
		w.i32(c.i32());
		uint8_t outId = 30;
		if (id == 0x15) { outId = 31; w.i8(c.i8()); w.i8(c.i8()); w.i8(c.i8()); }
		else if (id == 0x16) { outId = 32; w.i8(c.i8()); w.i8(c.i8()); }
		else if (id == 0x17) { outId = 33; w.i8(c.i8()); w.i8(c.i8()); w.i8(c.i8()); w.i8(c.i8()); w.i8(c.i8()); }
		if (c.ok) pushNative(outId, w.buf);
		break;
	}
	case 0x18: // EntityTeleport
	{
		ByteWriter w;
		w.i32(c.i32()); w.i32(c.i32()); w.i32(c.i32()); w.i32(c.i32());
		w.i8(c.i8()); w.i8(c.i8());
		if (c.ok) pushNative(34, w.buf);
		break;
	}
	case 0x19: // EntityHeadLook
	{
		ByteWriter w;
		w.i32(c.i32()); w.i8(c.i8());
		if (c.ok) pushNative(35, w.buf);
		break;
	}
	case 0x1A: // EntityStatus: 0..18, also villager moods, witch, cured zombie, firework
	{
		const int32_t eid = c.i32();
		const int8_t status = c.i8();
		if (!c.ok || status < 0 || status > 18) break;
		ByteWriter w;
		w.i32(eid);
		w.i8(status);
		pushNative(38, w.buf);
		break;
	}
	case 0x1B: // AttachEntity: riding, and with leash = 1 the lead (encargo 214)
	{
		const int32_t eid = c.i32();
		const int32_t vehicle = c.i32();
		const bool leash = c.u8() != 0;
		if (!c.ok) break;
		ByteWriter w;
		w.i32(eid);
		w.i32(vehicle);
		w.u8(leash ? 1 : 0); // Java 1.6.4 Packet39 attachState (Packet::hasHorseWire)
		pushNative(39, w.buf);
		break;
	}
	case 0x20: // EntityProperties (speed, jump strength, max health)
		pushAttributes(c, true);
		break;
	case 0x1C: // EntityMetadata
	{
		const int32_t eid = c.i32();
		const auto horse = horses_.find(eid);
		std::vector<uint8_t> meta;
		if (!convertMeta17(c, horse != horses_.end() ? &horse->second : nullptr, meta))
			break;
		ByteWriter w;
		w.i32(eid);
		w.bytes(meta);
		pushNative(40, w.buf);
		break;
	}
	case 0x21: // ChunkData (1.7 zlib compressed Anvil column)
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const bool groundUp = c.u8() != 0;
		const uint16_t primary = c.u16();
		const uint16_t addMask = c.u16();
		const int32_t compLen = c.i32();
		if (!c.ok || compLen <= 0 || !c.need(static_cast<std::size_t>(compLen)))
			break;
		if (primary == 0)
		{
			// Java handleChunkData: no sections with groundUp unloads the column; without it
			// there is nothing to change (it used to unload the column too).
			if (groundUp)
				enqueueChunkUnload61(pending_, cx, cz);
			break;
		}
		std::vector<uint8_t> raw;
		if (!zlibDecompressRaw(c.p, static_cast<std::size_t>(compLen), 0, raw))
			break;
		const bool skylight = (dimension_.load(std::memory_order_acquire) == 0);
		(void)convertChunkSections17(primary, addMask, raw.data(), raw.size(), skylight, groundUp, cx, cz);
		break;
	}
	case 0x26: // MapChunkBulk
	{
		const int16_t count = c.i16();
		const int32_t compLen = c.i32();
		const bool skylight = c.u8() != 0;
		if (!c.ok || count <= 0 || count > 64 || compLen <= 0 || !c.need(static_cast<std::size_t>(compLen)))
			break;
		const uint8_t *compPtr = c.p;
		c.skip(static_cast<std::size_t>(compLen));
		struct Meta { int32_t x, z; uint16_t mask, add; };
		std::vector<Meta> metas(static_cast<std::size_t>(count));
		for (int16_t i = 0; i < count; ++i)
		{
			metas[static_cast<std::size_t>(i)] = {c.i32(), c.i32(), c.u16(), c.u16()};
		}
		if (!c.ok) break;
		std::vector<uint8_t> rawAll;
		if (!zlibDecompressRaw(compPtr, static_cast<std::size_t>(compLen), 0, rawAll))
			break;
		std::size_t off = 0;
		for (const auto &m : metas)
		{
			int secC = 0, addC = 0;
			for (int s = 0; s < 16; ++s)
			{
				if ((m.mask >> s) & 1) ++secC;
				if ((m.add >> s) & 1) ++addC;
			}
			const std::size_t colBytes =
			    static_cast<std::size_t>(secC) * (skylight ? 10240u : 8192u) +
			    static_cast<std::size_t>(addC) * 2048u + 256u;
			if (off + colBytes > rawAll.size())
				break;
			(void)convertChunkSections17(m.mask, m.add, rawAll.data() + off, colBytes,
			                             skylight, true, m.x, m.z);
			off += colBytes;
		}
		break;
	}
	case 0x22: // MultiBlockChange
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const int16_t count = c.i16();
		const int32_t dataSize = c.i32();
		if (!c.ok || count <= 0 || count > 4096 || dataSize != count * 4 ||
		    !c.need(static_cast<std::size_t>(dataSize)))
			break;
		ByteWriter w;
		w.i32(cx);
		w.i32(cz);
		w.i16(count);
		w.i32(dataSize);
		for (int16_t i = 0; i < count; ++i)
		{
			const uint16_t coord = c.u16();
			const uint16_t val = c.u16();
			const MappedBlock mb =
			    mapPreFlatteningBlock((val >> 4) & 0xFFF, static_cast<uint8_t>(val & 0xF));
			w.u16(coord);
			w.u16(static_cast<uint16_t>(((mb.id & 0xFFF) << 4) | (mb.meta & 0xF)));
		}
		pushNative(52, w.buf);
		break;
	}
	case 0x23: // BlockChange (i32 x, u8 y, i32 z, varint id, u8 meta)
	{
		const int32_t x = c.i32();
		const uint8_t y = c.u8();
		const int32_t z = c.i32();
		const uint16_t srcId = static_cast<uint16_t>(c.varint());
		const uint8_t srcMeta = c.u8();
		if (!c.ok) break;
		appendBlockChange61(x, y, z, mapPreFlatteningBlock(srcId, srcMeta), pending_);
		break;
	}
	case 0x2D: // OpenWindow
	{
		const uint8_t wid = c.u8();
		const uint8_t type = c.u8();
		const std::string title = c.utf8String();
		const uint8_t slots = c.u8();
		const uint8_t useTitle = c.u8();
		const int32_t horseId = type == 11 ? c.i32() : -1;
		if (!c.ok) break;
		if (type == 11)
		{
			// Horse inventory: same Packet100 type 11 + horse id in 1.6.4 (encargo 214).
			if (!pushHorseWindow(wid, slots, horseId))
			{
				ByteWriter close;
				close.u8(wid);
				(void)writeNettyFrame(os, -1, 0x0D, close.buf.data(), close.buf.size(), true);
			}
			break;
		}
		// 6 villager, 7 beacon, 8 anvil, 9 hopper, 10 dropper: same types and slots in 1.6.4.
		if (type > 10)
		{
			// Not one of vanilla's: close it, or the server keeps the player in that window.
			ByteWriter close;
			close.u8(wid);
			(void)writeNettyFrame(os, -1, 0x0D, close.buf.data(), close.buf.size(), true);
			break;
		}
		openWindows_[wid] = (type == 2) ? WindowKind::Furnace : WindowKind::Other;
		ByteWriter w;
		w.u8(wid);
		w.i8(static_cast<int8_t>(type));
		w.str16BE(truncateUtf8Safe(title, 32));
		w.u8(slots);
		w.u8(useTitle != 0 ? 1 : 0); // Java 1.5.2 (proto 61, Packet100): useProvidedWindowTitle
		pushNative(100, w.buf);
		break;
	}
	case 0x2E:
	{
		const uint8_t wid = c.u8();
		if (!c.ok) break;
		openWindows_.erase(wid);
		ByteWriter w;
		w.i8(static_cast<int8_t>(wid));
		pushNative(101, w.buf);
		break;
	}
	case 0x2F:
	{
		const int8_t wid = c.i8();
		const int16_t slot = c.i16();
		ByteWriter sb;
		if (!readPreFlatSlotToNative(c, true, sb)) break;
		ByteWriter w;
		w.i8(wid);
		w.i16(slot);
		w.bytes(sb.buf);
		pushNative(103, w.buf);
		break;
	}
	case 0x30:
	{
		const uint8_t wid = c.u8();
		const int16_t count = c.i16();
		if (!c.ok || count < 0) break;
		ByteWriter w;
		w.i8(static_cast<int8_t>(wid));
		w.i16(count);
		for (int16_t i = 0; i < count; ++i)
			if (!readPreFlatSlotToNative(c, true, w)) return;
		pushNative(104, w.buf);
		break;
	}
	case 0x31:
	{
		const uint8_t wid = c.u8();
		const int16_t prop = c.i16();
		const int16_t val = c.i16();
		if (!c.ok) break;
		ByteWriter w;
		w.i8(static_cast<int8_t>(wid));
		w.i16(prop);
		w.i16(val);
		pushNative(105, w.buf);
		break;
	}
	case 0x32:
	{
		ByteWriter w;
		w.i8(c.i8());
		w.i16(c.i16());
		w.u8(c.u8());
		if (c.ok) pushNative(106, w.buf);
		break;
	}
	case 0x33:
	{
		const int32_t x = c.i32(), y = c.i16(), z = c.i32();
		std::string l[4];
		for (int i = 0; i < 4; ++i) l[i] = c.utf8String();
		if (!c.ok) break;
		ByteWriter w;
		w.i32(x); w.i16(static_cast<int16_t>(y)); w.i32(z);
		for (int i = 0; i < 4; ++i) w.str16BE(truncateUtf8Safe(l[i], 15));
		pushNative(130, w.buf);
		break;
	}
	case 0x38: // 1.7 PlayerListItem
	{
		const std::string name = c.utf8String();
		const uint8_t online = c.u8();
		const int16_t ping = c.i16();
		if (!c.ok) break;
		ByteWriter w;
		w.str16BE(truncateUtf8Safe(name, 16));
		w.u8(online);
		w.i16(ping);
		pushNative(201, w.buf);
		break;
	}
	case 0x40:
		pushKick(chatJsonToLegacy(c.utf8String()));
		break;
	default:
		handlePlay17Effects(id, c);
		break;
	}
}

// The 1.7 packets that are Java 1.6.4's with a VarInt entity id or UTF-8 strings. Names are cut
// to what the Packet classes read: over the limit they throw, which closes the connection.
// Not here: 0x37 statistics (named, our counters go by number) and 0x3A tab completion (the
// client has no list to show).
void PreFlatteningAdapter::handlePlay17Effects(uint32_t id, ByteCursor &c)
{
	ByteWriter w;
	uint8_t nativeId = 0;
	switch (id)
	{
	case 0x09: // HeldItemChange
		nativeId = 16;
		w.i16(c.i8());
		break;
	case 0x0A: // UseBed
		nativeId = 17;
		w.i32(c.i32());
		w.i8(0);
		w.i32(c.i32());
		w.u8(c.u8());
		w.i32(c.i32());
		break;
	case 0x0B: // Animation: 1.7 renumbered them (0 swing, 1 hurt, 2 wake up, 4 crit, 5 magic crit)
	{
		const int32_t eid = c.varint();
		const uint8_t anim = c.u8();
		static const uint8_t kAnim[6] = {1, 2, 3, 0, 6, 7};
		if (anim >= 6 || kAnim[anim] == 0) return;
		nativeId = 18;
		w.i32(eid);
		w.u8(kAnim[anim]);
		break;
	}
	case 0x0D: // CollectItem
		nativeId = 22;
		w.i32(c.i32());
		w.i32(c.i32());
		break;
	case 0x10: // SpawnPainting
		nativeId = 25;
		w.i32(c.varint());
		w.str16BE(truncateUtf8Safe(c.utf8String(), 13));
		for (int i = 0; i < 4; ++i) w.i32(c.i32());
		break;
	case 0x11: // SpawnExperienceOrb
		nativeId = 26;
		w.i32(c.varint());
		for (int i = 0; i < 3; ++i) w.i32(c.i32());
		w.i16(c.i16());
		break;
	case 0x1D: // EntityEffect
		nativeId = 41;
		w.i32(c.i32());
		w.i8(c.i8());
		w.i8(c.i8());
		w.i16(c.i16());
		break;
	case 0x1E: // RemoveEntityEffect
		nativeId = 42;
		w.i32(c.i32());
		w.u8(c.u8());
		break;
	case 0x1F: // SetExperience
		nativeId = 43;
		w.f32(c.f32());
		w.i16(c.i16());
		w.i16(c.i16());
		break;
	case 0x24: // BlockAction: chest lid, piston, note block
	{
		nativeId = 54;
		w.i32(c.i32());
		w.i16(c.i16());
		w.i32(c.i32());
		w.u8(c.u8());
		w.u8(c.u8());
		const MappedBlock mb = mapPreFlatteningBlock(static_cast<uint16_t>(c.varint() & 0xFFF), 0);
		w.u16(static_cast<uint16_t>(mb.id & 0xFFF));
		break;
	}
	case 0x25: // BlockBreakAnim
		nativeId = 55;
		w.i32(c.varint());
		for (int i = 0; i < 3; ++i) w.i32(c.i32());
		w.u8(c.u8());
		break;
	case 0x27: // Explosion: float centre here, double in 1.6.4
	{
		nativeId = 60;
		for (int i = 0; i < 3; ++i) w.f64(static_cast<double>(c.f32()));
		w.f32(c.f32());
		const int32_t n = c.i32();
		if (!c.ok || n < 0 || n > 8192 || !c.need(static_cast<std::size_t>(n) * 3u)) return;
		w.i32(n);
		w.bytes(c.p, static_cast<std::size_t>(n) * 3u);
		c.skip(static_cast<std::size_t>(n) * 3u);
		for (int i = 0; i < 3; ++i) w.f32(c.f32());
		break;
	}
	case 0x28: // Effect: doors, records, block break...
	{
		nativeId = 61;
		const int32_t type = c.i32();
		w.i32(type);
		w.i32(c.i32());
		w.u8(c.u8());
		w.i32(c.i32());
		int32_t data = c.i32();
		if (type == 2001) // broken block: id | meta << 12
		{
			const MappedBlock mb = mapPreFlatteningBlock(static_cast<uint16_t>(data & 0xFFF),
			                                             static_cast<uint8_t>((data >> 12) & 0xF));
			data = mb.id | (mb.meta << 12);
		}
		w.i32(data);
		w.u8(c.u8() != 0 ? 1 : 0);
		break;
	}
	case 0x29: // SoundEffect
		nativeId = 62;
		w.str16BE(truncateUtf8Safe(soundName164(c.utf8String()), 256));
		for (int i = 0; i < 3; ++i) w.i32(c.i32());
		w.f32(c.f32());
		w.u8(c.u8());
		break;
	case 0x2A: // Particles
	{
		const std::string name = particleName164(c.utf8String());
		if (name.empty()) return;
		nativeId = 63;
		w.str16BE(truncateUtf8Safe(name, 64));
		for (int i = 0; i < 7; ++i) w.f32(c.f32());
		w.i32(c.i32());
		break;
	}
	case 0x2B: // ChangeGameState: bed, rain on/off, game mode, credits, arrow hit
	{
		const uint8_t reason = c.u8();
		const float value = c.f32();
		// 5 demo; 7/8 rain and thunder strength per tick: the client fades them by itself.
		if (reason == 5 || reason > 6) return;
		nativeId = 70;
		w.u8(reason);
		w.i8(static_cast<int8_t>(std::max(0.0f, std::min(100.0f, value)) + 0.5f));
		break;
	}
	case 0x2C: // SpawnGlobalEntity: lightning
		nativeId = 71;
		w.i32(c.varint());
		w.i8(c.i8());
		for (int i = 0; i < 3; ++i) w.i32(c.i32());
		break;
	case 0x34: // Maps
	{
		nativeId = 131;
		w.i16(358);
		w.i16(static_cast<int16_t>(c.varint()));
		const uint16_t n = c.u16();
		if (!c.ok || !c.need(n)) return;
		w.u16(n);
		w.bytes(c.p, n);
		break;
	}
	case 0x35: // UpdateTileEntity: spawner, command block, beacon, skull, flower pot
	{
		nativeId = 132;
		w.i32(c.i32());
		w.i16(c.i16());
		w.i32(c.i32());
		w.u8(c.u8());
		const int16_t n = c.i16(); // gzipped NBT, same as 1.6.4
		w.i16(n);
		if (n > 0)
		{
			if (!c.need(static_cast<std::size_t>(n))) return;
			w.bytes(c.p, static_cast<std::size_t>(n));
		}
		break;
	}
	case 0x36: // SignEditorOpen
		nativeId = 133;
		w.u8(0);
		for (int i = 0; i < 3; ++i) w.i32(c.i32());
		break;
	case 0x3F: // CustomPayload: only the villager's trades are read by the client
	{
		if (c.utf8String() != "MC|TrList") return;
		(void)c.u16(); // length
		ByteWriter t;
		t.i32(c.i32()); // window
		const uint8_t n = c.u8();
		t.u8(n);
		for (uint8_t i = 0; i < n; ++i)
		{
			if (!readPreFlatSlotToNative(c, true, t) || !readPreFlatSlotToNative(c, true, t)) return;
			const uint8_t second = c.u8();
			t.u8(second);
			if (second != 0 && !readPreFlatSlotToNative(c, true, t)) return;
			t.u8(c.u8()); // disabled
		}
		if (!c.ok || t.buf.size() >= 32767) return;
		nativeId = 250;
		w.str16BE("MC|TrList");
		w.i16(static_cast<int16_t>(t.buf.size()));
		w.bytes(t.buf);
		break;
	}
	case 0x39: // PlayerAbilities
		nativeId = 202;
		w.u8(c.u8());
		w.f32(c.f32());
		w.f32(c.f32());
		break;
	case 0x3B: // ScoreboardObjective
		nativeId = 206;
		w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
		w.str16BE(truncateUtf8Safe(c.utf8String(), 32));
		w.u8(c.u8());
		break;
	case 0x3C: // UpdateScore
	{
		nativeId = 207;
		w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
		const uint8_t action = c.u8();
		w.u8(action);
		if (action != 1)
		{
			w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
			w.i32(c.i32());
		}
		break;
	}
	case 0x3D: // DisplayScoreboard
		nativeId = 208;
		w.u8(c.u8());
		w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
		break;
	case 0x3E: // Teams (1.7 allows 40-character members, no real player has more than 16)
	{
		nativeId = 209;
		w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
		const uint8_t mode = c.u8();
		w.u8(mode);
		if (mode == 0 || mode == 2)
		{
			w.str16BE(truncateUtf8Safe(c.utf8String(), 32));
			w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
			w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
			w.u8(c.u8());
		}
		if (mode == 0 || mode == 3 || mode == 4)
		{
			const int16_t n = c.i16();
			w.i16(n);
			for (int16_t i = 0; i < n && c.ok; ++i)
				w.str16BE(truncateUtf8Safe(c.utf8String(), 16));
		}
		break;
	}
	default:
		return;
	}
	if (c.ok)
		pushNative(nativeId, w.buf);
}

void PreFlatteningAdapter::writePlay17(uint8_t nativeId, const uint8_t *payload,
                                       std::size_t len, std::ostream &os)
{
	ByteCursor c(payload, len);
	switch (nativeId)
	{
	case 0:
	{
		ByteWriter w; w.i32(c.i32());
		(void)writeNettyFrame(os, -1, 0x00, w.buf.data(), w.buf.size(), true);
		break;
	}
	case 3:
	{
		ByteWriter w; w.utf8String(truncateUtf8Safe(c.str16BE(119), 100));
		(void)writeNettyFrame(os, -1, 0x01, w.buf.data(), w.buf.size(), true);
		break;
	}
	case 7:
	{
		// 1.7 Use Entity is just target i32 + mouse byte: the 1.6.4 player eid in front must
		// not be forwarded. Sending it made the server kick the player ("4 bytes extra whilst
		// reading packet 2") on the first click on any entity (found in encargo 214).
		(void)c.i32(); // player eid
		ByteWriter w; w.i32(c.i32()); w.u8(c.u8());
		(void)writeNettyFrame(os, -1, 0x02, w.buf.data(), w.buf.size());
		break;
	}
	case 10: case 11: case 12: case 13:
	{
		double x = 0, y = 0, stance = 0, z = 0;
		float yaw = 0, pitch = 0;
		bool hasPos = (nativeId == 11 || nativeId == 13);
		bool hasRot = (nativeId == 12 || nativeId == 13);
		if (hasPos) { x = c.f64(); y = c.f64(); stance = c.f64(); z = c.f64(); }
		if (hasRot) { yaw = c.f32(); pitch = c.f32(); }
		const uint8_t g = c.u8();
		if (!c.ok) break;
		ByteWriter w;
		uint32_t wid = 0x03;
		if (hasPos && hasRot) { wid = 0x06; w.f64(x); w.f64(y); w.f64(stance); w.f64(z); w.f32(yaw); w.f32(pitch); }
		else if (hasPos) { wid = 0x04; w.f64(x); w.f64(y); w.f64(stance); w.f64(z); }
		else if (hasRot) { wid = 0x05; w.f32(yaw); w.f32(pitch); }
		w.u8(g);
		(void)writeNettyFrame(os, -1, wid, w.buf.data(), w.buf.size());
		break;
	}
	case 14:
	{
		ByteWriter w;
		w.u8(c.u8()); w.i32(c.i32()); w.u8(c.u8()); w.i32(c.i32()); w.u8(c.u8());
		(void)writeNettyFrame(os, -1, 0x07, w.buf.data(), w.buf.size());
		break;
	}
	case 15:
	{
		ByteWriter w;
		w.i32(c.i32()); w.u8(c.u8()); w.i32(c.i32()); w.u8(c.u8());
		if (!writeNativeSlotToPreFlat(c, targetProto_, true, w)) break;
		// Java 1.5.2 (proto 61, Packet15Place): real cursor offsets (0..16) for slabs/stairs.
		const uint8_t cx = c.left >= 3 ? c.u8() : 8;
		const uint8_t cy = c.left >= 2 ? c.u8() : 8;
		const uint8_t cz = c.left >= 1 ? c.u8() : 8;
		w.u8(cx); w.u8(cy); w.u8(cz);
		(void)writeNettyFrame(os, -1, 0x08, w.buf.data(), w.buf.size());
		break;
	}
	case 16:
	{
		ByteWriter w; w.i16(c.i16());
		(void)writeNettyFrame(os, -1, 0x09, w.buf.data(), w.buf.size());
		break;
	}
	case 18:
	{
		ByteWriter w; w.i32(c.i32()); w.u8(c.u8());
		(void)writeNettyFrame(os, -1, 0x0A, w.buf.data(), w.buf.size());
		break;
	}
	case 19:
	{
		// 1.7 Entity Action is Java 1.6.4's: actions 1..7 (6 horse jump, 7 horse
		// inventory) and the jump power, which the client now sends (encargo 214).
		const int32_t eid = c.i32();
		const uint8_t act = c.u8();
		const int32_t aux = c.left >= 4 ? c.i32() : 0;
		if (!c.ok) break;
		ByteWriter w; w.i32(eid); w.u8(act); w.i32(aux);
		(void)writeNettyFrame(os, -1, 0x0B, w.buf.data(), w.buf.size());
		break;
	}
	case 27:
	{
		// Java 1.6.4 Packet27 while riding -> 1.7 Steer Vehicle (same four fields). The
		// translator tail (vehicle position, 1.9+ only) is not read: 1.7 moves the mount.
		const float strafe = c.f32();
		const float forward = c.f32();
		const uint8_t jump = c.u8();
		const uint8_t sneak = c.u8();
		if (!c.ok) break;
		ByteWriter w; w.f32(strafe); w.f32(forward); w.u8(jump); w.u8(sneak);
		(void)writeNettyFrame(os, -1, 0x0C, w.buf.data(), w.buf.size());
		break;
	}
	case 101:
	{
		const int8_t wid = c.i8();
		openWindows_.erase(static_cast<uint8_t>(wid));
		ByteWriter w; w.u8(static_cast<uint8_t>(wid));
		(void)writeNettyFrame(os, -1, 0x0D, w.buf.data(), w.buf.size());
		break;
	}
	case 102:
	{
		ByteWriter w;
		w.u8(static_cast<uint8_t>(c.i8()));
		w.i16(c.i16());
		w.i8(c.i8());
		w.i16(c.i16());
		w.u8(c.u8()); // Java 1.5.2 (proto 61, Packet102): click mode 0..6, as 1.7 expects
		if (writeNativeSlotToPreFlat(c, targetProto_, true, w))
			(void)writeNettyFrame(os, -1, 0x0E, w.buf.data(), w.buf.size());
		break;
	}
	case 106:
	{
		ByteWriter w; w.i8(c.i8()); w.i16(c.i16()); w.u8(c.u8());
		(void)writeNettyFrame(os, -1, 0x0F, w.buf.data(), w.buf.size());
		break;
	}
	case 107:
	{
		const int16_t slot = c.i16();
		// Slot -1 is the creative drop (GuiContainerCreative, outside the window); 1.7-1.12 servers
		// read a negative slot as "drop this stack", so it must not be filtered out (17-12).
		if (slot < -1 || slot > 44) break;
		ByteWriter w; w.i16(slot);
		if (writeNativeSlotToPreFlat(c, targetProto_, true, w))
			(void)writeNettyFrame(os, -1, 0x10, w.buf.data(), w.buf.size());
		break;
	}
	case 108:
	{
		ByteWriter w; w.u8(static_cast<uint8_t>(c.i8())); w.u8(static_cast<uint8_t>(c.i8()));
		(void)writeNettyFrame(os, -1, 0x11, w.buf.data(), w.buf.size());
		break;
	}
	case 130:
	{
		ByteWriter w; w.i32(c.i32()); w.i16(c.i16()); w.i32(c.i32());
		for (int i = 0; i < 4; ++i) w.utf8String(c.str16BE(15));
		(void)writeNettyFrame(os, -1, 0x12, w.buf.data(), w.buf.size());
		break;
	}
	case 202:
	{
		// Dialect 78: the same flags and float speeds as 1.7.
		const uint8_t fl = static_cast<uint8_t>(c.u8() & 0x0F);
		const float fly = c.f32();
		const float walk = c.f32();
		if (!c.ok) break;
		ByteWriter w; w.u8(fl); w.f32(fly); w.f32(walk);
		(void)writeNettyFrame(os, -1, 0x13, w.buf.data(), w.buf.size());
		break;
	}
	case 205:
	{
		ByteWriter w; w.u8(0);
		(void)writeNettyFrame(os, -1, 0x16, w.buf.data(), w.buf.size());
		break;
	}
	case 250:
	{
		// Trade choice, anvil name and beacon buttons: 1.7 reads the same bytes as 1.6.4. The
		// brand already went out with the join (case 0x01).
		const std::string channel = c.str16BE(20);
		const int16_t n = c.i16();
		if (!c.ok || channel == "MC|Brand" || n < 0 || !c.need(static_cast<std::size_t>(n))) break;
		ByteWriter w;
		w.utf8String(channel);
		w.i16(n);
		w.bytes(c.p, static_cast<std::size_t>(n));
		(void)writeNettyFrame(os, -1, 0x17, w.buf.data(), w.buf.size(), true);
		break;
	}
	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// 1.9 - 1.12.2 (Protocols 107 .. 340)
// ---------------------------------------------------------------------------

void PreFlatteningAdapter::handlePlay19(uint32_t id, const uint8_t *payload, std::size_t len,
                                        std::ostream &os)
{
	const Wire19Table tbl = tableForProto19(targetProto_);
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	ByteCursor c(payload, len);

	if (id == tbl.cbKeepAlive)
	{
		const int64_t ka = tbl.keepAliveIsLong ? c.i64() : static_cast<int64_t>(c.varint());
		if (!c.ok) return;
		ByteWriter r;
		if (tbl.keepAliveIsLong) r.i64(ka);
		else r.varint(static_cast<int32_t>(ka));
		(void)writeNettyFrame(os, thresh, tbl.sbKeepAlive, r.buf.data(), r.buf.size(), true);
		return;
	}
	if (id == tbl.cbJoinGame)
	{
		const int32_t eid = c.i32();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x7);
		const int32_t dim = tbl.dimIsIntInJoin ? c.i32() : static_cast<int32_t>(c.i8());
		const uint8_t diff = c.u8();
		const uint8_t maxP = c.u8();
		const std::string level = c.utf8String();
		if (!c.ok) return;
		entityId_.store(eid, std::memory_order_release);
		dimension_.store(dim, std::memory_order_release);
		openWindows_.clear();
		pendingObjects_.clear();
		entityKinds_.clear();
		clearEntities();
		appendLogin61(eid, level, mode, dim, diff, maxP, pending_);

		// Emit 1.9-1.12.2 MC|Brand ("vanilla") + ClientInformation
		{
			ByteWriter brand;
			brand.utf8String("MC|Brand");
			brand.utf8String("vanilla");
			(void)writeNettyFrame(os, thresh, tbl.sbCustomPayload, brand.buf.data(), brand.buf.size(), false);

			ByteWriter ci;
			ci.utf8String("en_US");
			ci.i8(6);
			ci.varint(0);
			ci.u8(1);
			ci.u8(0x7F);
			ci.varint(1);
			(void)writeNettyFrame(os, thresh, tbl.sbClientInfo, ci.buf.data(), ci.buf.size(), true);
		}
		return;
	}
	if (id == tbl.cbChat)
	{
		const std::string txt = chatJsonToLegacy(c.utf8String());
		(void)c.u8();
		if (!c.ok) return;
		ByteWriter w;
		w.str16BE(truncateUtf8Safe(txt, 119));
		pushNative(3, w.buf);
		return;
	}
	if (id == tbl.cbSetTime)
	{
		// Java 1.5.2 (proto 61, Packet4UpdateTime): world age + time of day.
		ByteWriter w; w.i64(c.i64()); w.i64(c.i64());
		if (c.ok) pushNative(4, w.buf);
		return;
	}
	if (id == tbl.cbSpawnPos)
	{
		int32_t x = 0, y = 0, z = 0;
		c.position18(x, y, z);
		if (!c.ok) return;
		ByteWriter w; w.i32(x); w.i32(y); w.i32(z);
		pushNative(6, w.buf);
		return;
	}
	if (id == tbl.cbSetHealth)
	{
		const float hp = c.f32();
		const int32_t food = c.varint();
		const float sat = c.f32();
		if (!c.ok) return;
		ByteWriter w;
		w.i16(static_cast<int16_t>(std::max(0.0f, std::min(20.0f, hp + 0.5f))));
		w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(20, food))));
		w.f32(sat);
		pushNative(8, w.buf);
		return;
	}
	if (id == tbl.cbRespawn)
	{
		const int32_t dim = c.i32();
		const uint8_t diff = c.u8();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x7);
		const std::string level = c.utf8String();
		if (!c.ok) return;
		dimension_.store(dim, std::memory_order_release);
		openWindows_.clear();
		pendingObjects_.clear();
		entityKinds_.clear();
		clearEntities();
		ByteWriter w;
		w.i32(dim); w.u8(diff); w.u8(mode == 1 ? 1 : 0); w.i16(256);
		w.str16BE(level.empty() ? "default" : level);
		pushNative(9, w.buf);
		return;
	}
	if (id == tbl.cbPosLook)
	{
		double x = c.f64(), y = c.f64(), z = c.f64();
		float yaw = c.f32(), pitch = c.f32();
		const uint8_t flags = c.u8();
		const int32_t tpId = c.varint();
		if (!c.ok) return;
		{
			std::lock_guard<std::mutex> guard(posMutex_);
			if (flags & 0x01) x += posX_;
			if (flags & 0x02) y += posY_;
			if (flags & 0x04) z += posZ_;
			if (flags & 0x08) yaw += yaw_;
			if (flags & 0x10) pitch += pitch_;
			posX_ = x; posY_ = y; posZ_ = z; yaw_ = yaw; pitch_ = pitch;
		}
		ByteWriter tp; tp.varint(tpId);
		(void)writeNettyFrame(os, thresh, tbl.sbAcceptTeleport, tp.buf.data(), tp.buf.size(), true);

		ByteWriter w;
		w.f64(x); w.f64(y); w.f64(y + 1.62); w.f64(z);
		w.f32(yaw); w.f32(pitch); w.u8(0);
		pushNative(13, w.buf);
		return;
	}
	if (id == tbl.cbLevelChunk)
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const bool groundUp = c.u8() != 0;
		const uint16_t mask = static_cast<uint16_t>(c.varint());
		const int32_t dataLen = c.varint();
		if (!c.ok || dataLen < 0 || !c.need(static_cast<std::size_t>(dataLen)))
			return;
		ByteCursor chunkCursor(c.p, static_cast<std::size_t>(dataLen));
		const bool skylight = (dimension_.load(std::memory_order_acquire) == 0);
		std::vector<DecodedSectionBlocks> secs;
		std::vector<std::vector<uint8_t>> bLights;
		std::vector<std::vector<uint8_t>> sLights;
		secs.reserve(16);
		for (int s = 0; s < 16; ++s)
		{
			if (!((mask >> s) & 1))
				continue;
			DecodedSectionBlocks dsb;
			if (!decodePalettedBlockSection(
			        chunkCursor, 13, false, false,
			        [](uint32_t state) -> uint16_t {
				        const MappedBlock mb = mapPreFlatteningBlock(
				            static_cast<uint16_t>((state >> 4) & 0xFFF),
				            static_cast<uint8_t>(state & 0xF));
				        return static_cast<uint16_t>(((mb.id & 0xFFF) << 4) | (mb.meta & 0xF));
			        },
			        dsb))
				return;
			if (!chunkCursor.need(2048))
				return;
			bLights.emplace_back(chunkCursor.p, chunkCursor.p + 2048);
			chunkCursor.skip(2048);
			if (skylight)
			{
				if (!chunkCursor.need(2048))
					return;
				sLights.emplace_back(chunkCursor.p, chunkCursor.p + 2048);
				chunkCursor.skip(2048);
			}
			else
			{
				sLights.emplace_back(2048, 0xFF);
			}
			secs.push_back(dsb);
		}
		uint8_t biomes[256];
		if (groundUp)
		{
			if (!chunkCursor.need(256))
				return;
			for (int i = 0; i < 256; ++i)
				biomes[i] = mapBiomeTo125(chunkCursor.p[i]);
		}
		if (secs.empty())
			return;

		std::vector<uint8_t> raw;
		raw.reserve(secs.size() * 10240u);
		for (const auto &d : secs)
			raw.insert(raw.end(), std::begin(d.lowIds), std::end(d.lowIds));
		for (const auto &d : secs)
			raw.insert(raw.end(), std::begin(d.metaNibbles), std::end(d.metaNibbles));
		for (const auto &bl : bLights)
			raw.insert(raw.end(), bl.begin(), bl.end());
		for (const auto &sl : sLights)
			raw.insert(raw.end(), sl.begin(), sl.end());

		uint16_t addMask = 0;
		int secIdx = 0;
		for (int s = 0; s < 16; ++s)
		{
			if (!((mask >> s) & 1))
				continue;
			if (secs[static_cast<std::size_t>(secIdx)].hasHighIds)
			{
				addMask |= static_cast<uint16_t>(1u << s);
				const auto &d = secs[static_cast<std::size_t>(secIdx)];
				raw.insert(raw.end(), std::begin(d.addNibbles), std::end(d.addNibbles));
			}
			++secIdx;
		}
		enqueueChunkColumn61(pending_, cx, cz, groundUp, mask, addMask, raw,
		                     groundUp ? biomes : nullptr);
		return;
	}
	if (id == tbl.cbUnloadChunk)
	{
		const int32_t ux = c.i32(), uz = c.i32();
		if (c.ok) enqueueChunkUnload61(pending_, ux, uz); // Java 1.5.2 (proto 61): no Packet50
		return;
	}
	if (id == tbl.cbMultiBlock)
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const int32_t count = c.varint();
		if (!c.ok || count <= 0 || count > 4096) return;
		ByteWriter w;
		w.i32(cx); w.i32(cz);
		w.i16(static_cast<int16_t>(count));
		w.i32(count * 4);
		for (int32_t i = 0; i < count; ++i)
		{
			const uint8_t xz = c.u8();
			const uint8_t y = c.u8();
			const uint32_t st = static_cast<uint32_t>(c.varint());
			if (!c.ok) return;
			const MappedBlock mb = mapPreFlatteningBlock(
			    static_cast<uint16_t>((st >> 4) & 0xFFF), static_cast<uint8_t>(st & 0xF));
			w.u16(static_cast<uint16_t>((xz << 8) | y));
			w.u16(static_cast<uint16_t>(((mb.id & 0xFFF) << 4) | (mb.meta & 0xF)));
		}
		pushNative(52, w.buf);
		return;
	}
	if (id == tbl.cbBlockUpdate)
	{
		int32_t x = 0, y = 0, z = 0;
		c.position18(x, y, z);
		const uint32_t st = static_cast<uint32_t>(c.varint());
		if (!c.ok) return;
		appendBlockChange61(x, static_cast<uint8_t>(y), z,
		                    mapPreFlatteningBlock(static_cast<uint16_t>((st >> 4) & 0xFFF),
		                                          static_cast<uint8_t>(st & 0xF)),
		                    pending_);
		return;
	}
	if (id == tbl.cbEntityEquip)
	{
		const int32_t eid = c.varint();
		const int32_t slot19 = c.varint();
		// 1.9..1.12 slots: 0=mainhand, 1=offhand (drop), 2..5 -> 1..4
		if (slot19 == 1 || slot19 < 0 || slot19 > 5) return;
		const int16_t natSlot = (slot19 == 0) ? 0 : static_cast<int16_t>(slot19 - 1);
		// Java 1.5.2 (proto 61, Packet5PlayerInventory): full ItemStack with count and NBT.
		ByteWriter stack;
		if (!readPreFlatSlotToNative(c, false, stack)) return;
		if (!c.ok) return;
		ByteWriter w;
		w.i32(eid); w.i16(natSlot); w.bytes(stack.buf);
		pushNative(5, w.buf);
		return;
	}
	if (id == tbl.cbAddPlayer)
	{
		const int32_t eid = c.varint();
		std::string uuid(16, '\0');
		if (!c.need(16)) return;
		std::memcpy(&uuid[0], c.p, 16);
		c.skip(16);
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t yaw = c.i8(), pitch = c.i8();
		if (!c.ok) return;
		const auto it = playerNames_.find(uuid);
		trackEntity19(eid, TrackKind::Other, static_cast<int32_t>(x * 32.0), static_cast<int32_t>(y * 32.0),
		              static_cast<int32_t>(z * 32.0), x, y, z, yaw, pitch);
		ByteWriter w;
		w.i32(eid);
		w.str16BE(it != playerNames_.end() ? truncateUtf8Safe(it->second, 16) : "Player");
		w.i32(static_cast<int32_t>(x * 32.0));
		w.i32(static_cast<int32_t>(y * 32.0));
		w.i32(static_cast<int32_t>(z * 32.0));
		w.i8(yaw); w.i8(pitch); w.i16(0);
		w.u8(0x7F); // Java 1.5.2 (proto 61, Packet20): trailing empty DataWatcher
		pushNative(20, w.buf);
		return;
	}
	if (id == tbl.cbAddEntity)
	{
		const int32_t eid = c.varint();
		if (!c.need(16)) return;
		c.skip(16); // UUID
		const uint8_t objType = c.u8();
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t pitch = c.i8(), yaw = c.i8();
		const int32_t data = c.i32();
		const int16_t vx = c.i16(), vy = c.i16(), vz = c.i16();
		if (!c.ok) return;
		const int32_t fx = static_cast<int32_t>(x * 32.0);
		const int32_t fy = static_cast<int32_t>(y * 32.0);
		const int32_t fz = static_cast<int32_t>(z * 32.0);
		if (objType == 2 || objType == 73)
		{
			pendingObjects_[eid] = {objType == 2, fx, fy, fz, true, vx, vy, vz};
			trackEntity19(eid, TrackKind::Other, fx, fy, fz, x, y, z, yaw, pitch);
			return;
		}
		const uint8_t mappedType = mapObjectType(objType);
		if (mappedType == 0) return;
		trackEntity19(eid, mappedType == 1 ? TrackKind::Boat : TrackKind::Other, fx, fy, fz, x, y, z, yaw, pitch);
		// Java 1.5.2 (proto 61, Packet23): pitch/yaw precede the thrower int. 1.8+ falling
		// blocks send a block state (id | meta << 12); 1.5.2 wants id | meta << 16.
		int32_t thrower = mappedType == 77 ? 0 : data; // lead knot: no speed (encargo 214)
		if (mappedType == 70)
		{
			const MappedBlock mb = mapPreFlatteningBlock(static_cast<uint16_t>(data & 0xFFF),
			                                             static_cast<uint8_t>((data >> 12) & 0xF));
			thrower = (static_cast<int32_t>(mb.meta & 0xF) << 16) | static_cast<int32_t>(mb.id & 0xFFF);
		}
		ByteWriter w;
		w.i32(eid); w.u8(mappedType); w.i32(fx); w.i32(fy); w.i32(fz);
		w.i8(pitch); w.i8(yaw); w.i32(thrower);
		if (thrower > 0) { w.i16(vx); w.i16(vy); w.i16(vz); }
		pushNative(23, w.buf);
		return;
	}
	if (id == tbl.cbAddMob)
	{
		const int32_t eid = c.varint();
		if (!c.need(16)) return;
		c.skip(16); // UUID
		const uint32_t mobType = static_cast<uint32_t>(c.varint());
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t yaw = c.i8(), pitch = c.i8(), headYaw = c.i8();
		const int16_t mvx = c.i16(), mvy = c.i16(), mvz = c.i16();
		if (!c.ok) return;
		// Horses: EntityHorse 100 with the 1.6.4 watcher built from the spawn's metadata
		// (type, variant, saddle, chest, armor, health...), encargo 214.
		HorseState h;
		const bool horse = horseTypeFromId(targetProto_, mobType, h.horseType);
		std::vector<uint8_t> horseMeta;
		if (horse)
		{
			h.fromId = targetProto_ >= 315;
			if (!convertHorseMeta19(c, h, horseMeta))
				return;
			horses_[eid] = h;
		}
		const int32_t fx = static_cast<int32_t>(x * 32.0);
		const int32_t fy = static_cast<int32_t>(y * 32.0);
		const int32_t fz = static_cast<int32_t>(z * 32.0);
		trackEntity19(eid, horse ? TrackKind::Horse : TrackKind::Other, fx, fy, fz, x, y, z, yaw, pitch);
		ByteWriter w;
		w.i32(eid);
		w.u8(mapMobType(targetProto_, mobType));
		w.i32(fx);
		w.i32(fy);
		w.i32(fz);
		w.i8(yaw); w.i8(pitch); w.i8(headYaw);
		w.i16(mvx); w.i16(mvy); w.i16(mvz); // Java 1.5.2 (proto 61, Packet24): velocity
		if (horse)
			w.bytes(horseMeta);
		else
			w.u8(0x7F);
		pushNative(24, w.buf);
		return;
	}
	if (id == tbl.cbEntityVel)
	{
		const int32_t eid = c.varint();
		ByteWriter w;
		w.i32(eid); w.i16(c.i16()); w.i16(c.i16()); w.i16(c.i16());
		if (c.ok) pushNative(28, w.buf);
		return;
	}
	if (id == tbl.cbDestroyEntities)
	{
		const int32_t count = c.varint();
		if (!c.ok || count < 0 || count > 4096) return;
		std::vector<int32_t> ids;
		ids.reserve(static_cast<std::size_t>(count));
		for (int32_t i = 0; i < count; ++i)
		{
			const int32_t eid = c.varint();
			if (!c.ok) break;
			pendingObjects_.erase(eid);
			forgetEntity(eid);
			ids.push_back(eid);
		}
		appendDestroy61(ids, pending_);
		return;
	}
	if (id == tbl.cbEntityMetadata)
	{
		const int32_t eid = c.varint();
		const auto horse = horses_.find(eid);
		if (horse != horses_.end())
		{
			std::vector<uint8_t> meta;
			if (!convertHorseMeta19(c, horse->second, meta))
				return;
			ByteWriter w;
			w.i32(eid);
			w.bytes(meta);
			pushNative(40, w.buf);
			return;
		}
		int16_t itemId = -1;
		uint8_t itemCount = 0;
		int16_t itemDmg = 0;
		bool gotSlot = false;
		if (!skipPreFlatMetadata19(c, itemId, itemCount, itemDmg, gotSlot))
			return;
		const auto it = pendingObjects_.find(eid);
		if (it != pendingObjects_.end() && gotSlot && itemId >= 0)
		{
			if (it->second.item)
			{
				const MappedItem m = mapPreFlatteningItemToNative(itemId, itemDmg, &nativeItemExistsSafe);
				if (m.id >= 0)
				{
					appendGroundItem61(eid, it->second.x, it->second.y, it->second.z, it->second.hasVel,
					                   it->second.vx, it->second.vy, it->second.vz, m.id, itemCount,
					                   m.damage, pending_);
				}
			}
			pendingObjects_.erase(it);
		}
		return;
	}
	if (id == tbl.cbWindowOpen)
	{
		const uint8_t wid = c.u8();
		const std::string type = c.utf8String();
		const std::string title = c.utf8String();
		const uint8_t slots = c.u8();
		if (!c.ok) return;
		if (type == "EntityHorse")
		{
			// Horse/donkey/mule inventory: Java 1.6.4 Packet100 type 11 + the horse id, same
			// slot order (saddle, armor, chest), encargo 214.
			const int32_t horseId = c.i32();
			if (!c.ok || !pushHorseWindow(wid, slots, horseId))
			{
				ByteWriter close;
				close.u8(wid);
				(void)writeNettyFrame(os, thresh, tbl.sbWindowClose, close.buf.data(), close.buf.size(), true);
			}
			return;
		}
		int nat = -1;
		WindowKind wk = WindowKind::Other;
		if (type == "minecraft:chest") nat = 0;
		else if (type == "minecraft:crafting_table") nat = 1;
		else if (type == "minecraft:furnace") { nat = 2; wk = WindowKind::Furnace; }
		else if (type == "minecraft:dispenser" || type == "minecraft:dropper") nat = 3;
		else if (type == "minecraft:enchanting_table") { nat = 4; wk = WindowKind::Enchantment; }
		else if (type == "minecraft:brewing_stand") nat = 5;
		if (nat < 0) return;
		openWindows_[wid] = wk;
		ByteWriter w;
		w.u8(wid); w.i8(static_cast<int8_t>(nat));
		w.str16BE(truncateUtf8Safe(chatJsonToLegacy(title), 32));
		w.u8(slots);
		w.u8(0); // Java 1.5.2 (proto 61, Packet100): useProvidedWindowTitle
		pushNative(100, w.buf);
		return;
	}
	if (id == tbl.cbWindowClose)
	{
		const uint8_t wid = c.u8();
		if (!c.ok) return;
		openWindows_.erase(wid);
		ByteWriter w; w.i8(static_cast<int8_t>(wid));
		pushNative(101, w.buf);
		return;
	}
	if (id == tbl.cbSetSlot)
	{
		const int8_t wid = c.i8();
		int16_t slot = c.i16();
		ByteWriter sb;
		if (!readPreFlatSlotToNative(c, false, sb)) return;
		if (wid > 0)
		{
			const auto it = openWindows_.find(static_cast<uint8_t>(wid));
			if (it != openWindows_.end() && it->second == WindowKind::Enchantment)
			{
				if (slot == 1) return;
				if (slot >= 2) slot = static_cast<int16_t>(slot - 1);
			}
		}
		ByteWriter w; w.i8(wid); w.i16(slot); w.bytes(sb.buf);
		pushNative(103, w.buf);
		return;
	}
	if (id == tbl.cbWindowItems)
	{
		const uint8_t wid = c.u8();
		const int16_t count = c.i16();
		if (!c.ok || count < 0 || count > 256) return;
		const auto it = openWindows_.find(wid);
		const bool isEnch = (it != openWindows_.end() && it->second == WindowKind::Enchantment);
		std::vector<std::vector<uint8_t>> slotsOut;
		slotsOut.reserve(static_cast<std::size_t>(count));
		for (int16_t i = 0; i < count; ++i)
		{
			ByteWriter sb;
			if (!readPreFlatSlotToNative(c, false, sb)) return;
			if (isEnch && i == 1) continue;
			slotsOut.push_back(std::move(sb.buf));
		}
		ByteWriter w; w.i8(static_cast<int8_t>(wid));
		w.i16(static_cast<int16_t>(slotsOut.size()));
		for (const auto &sb : slotsOut) w.bytes(sb);
		pushNative(104, w.buf);
		return;
	}
	if (id == tbl.cbWindowProp)
	{
		const uint8_t wid = c.u8();
		int16_t prop = c.i16();
		const int16_t val = c.i16();
		if (!c.ok) return;
		const auto it = openWindows_.find(wid);
		if (it != openWindows_.end() && it->second == WindowKind::Furnace)
		{
			if (prop == 0) prop = 1;
			else if (prop == 1) prop = 2;
			else if (prop == 2) prop = 0;
			else return;
		}
		ByteWriter w; w.i8(static_cast<int8_t>(wid)); w.i16(prop); w.i16(val);
		pushNative(105, w.buf);
		return;
	}
	if (id == tbl.cbPlayerInfo)
	{
		const int32_t action = c.varint();
		const int32_t count = c.varint();
		if (!c.ok || count < 0 || count > 1024) return;
		for (int32_t i = 0; i < count; ++i)
		{
			if (!c.need(16)) return;
			std::string uuid(reinterpret_cast<const char *>(c.p), 16);
			c.skip(16);
			if (action == 0)
			{
				const std::string name = c.utf8String();
				const int32_t props = c.varint();
				for (int32_t p = 0; p < props && c.ok; ++p)
				{
					(void)c.utf8String(); (void)c.utf8String();
					if (c.u8()) (void)c.utf8String();
				}
				(void)c.varint();
				const int32_t ping = c.varint();
				if (c.u8()) (void)c.utf8String();
				if (!c.ok) return;
				if (!name.empty()) playerNames_[uuid] = name;
				ByteWriter w;
				w.str16BE(truncateUtf8Safe(name.empty() ? "Player" : name, 16));
				w.u8(1);
				w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(32767, ping))));
				pushNative(201, w.buf);
			}
			else if (action == 1)
			{
				(void)c.varint();
			}
			else if (action == 2)
			{
				const int32_t ping = c.varint();
				const auto it = playerNames_.find(uuid);
				if (it != playerNames_.end())
				{
					ByteWriter w;
					w.str16BE(truncateUtf8Safe(it->second, 16));
					w.u8(1);
					w.i16(static_cast<int16_t>(std::max<int32_t>(0, std::min<int32_t>(32767, ping))));
					pushNative(201, w.buf);
				}
			}
			else if (action == 3)
			{
				if (c.u8()) (void)c.utf8String();
			}
			else if (action == 4)
			{
				const auto it = playerNames_.find(uuid);
				if (it != playerNames_.end())
				{
					ByteWriter w;
					w.str16BE(truncateUtf8Safe(it->second, 16));
					w.u8(0);
					w.i16(0);
					pushNative(201, w.buf);
					playerNames_.erase(it);
				}
			}
		}
		return;
	}
	if (id == tbl.cbResourcePack)
	{
		(void)c.utf8String();
		const std::string hash = c.utf8String();
		for (int32_t st : {3, 0})
		{
			ByteWriter r;
			if (targetProto_ < 210) r.utf8String(hash);
			r.varint(st);
			(void)writeNettyFrame(os, thresh, tbl.sbResourcePack, r.buf.data(), r.buf.size(), true);
		}
		return;
	}
	if (id == tbl.cbAbilities)
	{
		// Java 1.5.2 (proto 61, Packet202PlayerAbilities): flags(u8), flySpeed(i8), walkSpeed(i8).
		const uint8_t flags = c.u8();
		const float fly = c.f32();
		const float walk = c.f32();
		if (!c.ok) return;
		auto clampSpeed = [](float v) -> int8_t {
			const int scaled = static_cast<int>(v * 255.0f);
			return static_cast<int8_t>(scaled < -128 ? -128 : (scaled > 127 ? 127 : scaled));
		};
		ByteWriter w;
		w.u8(static_cast<uint8_t>(flags & 0x0F));
		w.i8(clampSpeed(fly));
		w.i8(clampSpeed(walk));
		pushNative(202, w.buf);
		return;
	}
	if (id == tbl.cbGameEvent)
	{
		// 1.9-1.12.2 ChangeGameState -> native Packet70Bed (rain / gamemode changes).
		const uint8_t reason = c.u8();
		const float value = c.f32();
		if (!c.ok) return;
		int8_t state = -1, mode = 0;
		if (reason == 0) state = 0;
		else if (reason == 1) state = 2; // end raining
		else if (reason == 2) state = 1; // begin raining
		else if (reason == 3)
		{
			state = 3;
			const int m = static_cast<int>(value);
			mode = static_cast<int8_t>((m == 1 || m == 3) ? 1 : 0);
		}
		if (state < 0) return;
		ByteWriter w;
		w.i8(state);
		w.i8(mode);
		pushNative(70, w.buf);
		return;
	}
	if (id == tbl.cbDisconnect)
	{
		pushKick(chatJsonToLegacy(c.utf8String()));
		return;
	}
	// -- entity movement, riding, leads and horses (encargo 214) -------------------------
	// This adapter used to drop every move: mobs stood where they spawned. Horses being
	// led, ridden by others or walking around need them.
	if (id == tbl.cbMovePos || id == tbl.cbMovePosRot)
	{
		const int32_t eid = c.varint();
		const int16_t dx = c.i16(), dy = c.i16(), dz = c.i16();
		const bool look = id == tbl.cbMovePosRot;
		int8_t yaw = 0, pitch = 0;
		if (look)
		{
			yaw = c.i8();
			pitch = c.i8();
		}
		if (c.ok)
			relMove19(eid, dx, dy, dz, look, yaw, pitch);
		return;
	}
	if (id == tbl.cbMoveRot)
	{
		const int32_t eid = c.varint();
		const int8_t yaw = c.i8(), pitch = c.i8();
		if (!c.ok) return;
		const auto it = tracks_.find(eid);
		if (it == tracks_.end()) return;
		it->second.yaw = yaw;
		it->second.pitch = pitch;
		if (eid == selfVehicle_ && it->second.kind != TrackKind::Other) return;
		if (pendingObjects_.count(eid) != 0) return;
		ByteWriter w; w.i32(eid); w.i8(yaw); w.i8(pitch);
		pushNative(32, w.buf);
		return;
	}
	if (id == tbl.cbTeleportEntity)
	{
		const int32_t eid = c.varint();
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const int8_t yaw = c.i8(), pitch = c.i8();
		if (!c.ok) return;
		const auto it = tracks_.find(eid);
		if (it == tracks_.end()) return;
		Track &t = it->second;
		t.x = toFixed4096(x);
		t.y = toFixed4096(y);
		t.z = toFixed4096(z);
		t.nx = toFixed32(x);
		t.ny = toFixed32(y);
		t.nz = toFixed32(z);
		t.yaw = yaw;
		t.pitch = pitch;
		if (eid == selfVehicle_ && t.kind != TrackKind::Other) return; // driven here, see relMove19
		const auto pending = pendingObjects_.find(eid);
		if (pending != pendingObjects_.end())
		{
			// Not spawned natively yet (waiting for its item): spawn where it is now.
			pending->second.x = t.nx;
			pending->second.y = t.ny;
			pending->second.z = t.nz;
			return;
		}
		ByteWriter w;
		w.i32(eid); w.i32(t.nx); w.i32(t.ny); w.i32(t.nz); w.i8(yaw); w.i8(pitch);
		pushNative(34, w.buf);
		return;
	}
	if (id == tbl.cbHeadLook)
	{
		const int32_t eid = c.varint();
		const int8_t headYaw = c.i8();
		if (!c.ok || tracks_.find(eid) == tracks_.end()) return;
		ByteWriter w; w.i32(eid); w.i8(headYaw);
		pushNative(35, w.buf);
		return;
	}
	if (id == tbl.cbEntityStatus)
	{
		// Hurt, death, taming hearts/smoke...: Java 1.5.2 Packet38 knows 0..11.
		const int32_t eid = c.i32();
		const int8_t status = c.i8();
		if (!c.ok || status < 0 || status > 11) return;
		ByteWriter w; w.i32(eid); w.i8(status);
		pushNative(38, w.buf);
		return;
	}
	if (id == tbl.cbSetPassengers)
	{
		// 1.9+ riding: the whole passenger list of a vehicle. The native engine has one
		// rider per vehicle: Java 1.6.4 Packet39 attachState 0 for the first one, and
		// (rider, -1) for whoever got off.
		const int32_t vehicle = c.varint();
		const int32_t count = c.varint();
		if (!c.ok || count < 0 || count > 16) return;
		std::vector<int32_t> now;
		for (int32_t i = 0; i < count; ++i)
			now.push_back(c.varint());
		if (!c.ok) return;
		std::vector<int32_t> &before = passengers_[vehicle];
		const int32_t self = entityId_.load(std::memory_order_acquire);
		for (int32_t p : before)
		{
			if (std::find(now.begin(), now.end(), p) != now.end())
				continue;
			ByteWriter d; d.i32(p); d.i32(-1); d.u8(0);
			pushNative(39, d.buf);
			if (p == self && selfVehicle_ == vehicle)
				selfVehicle_ = -1;
		}
		if (!now.empty())
		{
			ByteWriter a; a.i32(now[0]); a.i32(vehicle); a.u8(0);
			pushNative(39, a.buf);
		}
		for (int32_t q : now)
			if (q == self)
				selfVehicle_ = vehicle;
		before = now;
		if (before.empty())
			passengers_.erase(vehicle);
		return;
	}
	if (id == tbl.cbAttachEntity)
	{
		// 1.9+ Attach Entity is only the lead: leashed mob and holder (player or knot),
		// -1 to untie. Java 1.6.4 Packet39 attachState 1.
		const int32_t leashed = c.i32();
		const int32_t holder = c.i32();
		if (!c.ok) return;
		ByteWriter w; w.i32(leashed); w.i32(holder); w.u8(1);
		pushNative(39, w.buf);
		return;
	}
	if (id == tbl.cbVehicleMove)
	{
		// The server rejected our Vehicle Move (moved wrongly / too quickly): put the mount
		// back where it says.
		const double x = c.f64(), y = c.f64(), z = c.f64();
		const float yaw = c.f32(), pitch = c.f32();
		if (!c.ok || selfVehicle_ < 0) return;
		const auto it = tracks_.find(selfVehicle_);
		if (it == tracks_.end()) return;
		Track &t = it->second;
		t.x = toFixed4096(x);
		t.y = toFixed4096(y);
		t.z = toFixed4096(z);
		t.nx = toFixed32(x);
		t.ny = toFixed32(y);
		t.nz = toFixed32(z);
		ByteWriter w;
		w.i32(selfVehicle_); w.i32(t.nx); w.i32(t.ny); w.i32(t.nz);
		w.i8(static_cast<int8_t>(static_cast<int>(yaw * 256.0f / 360.0f)));
		w.i8(static_cast<int8_t>(static_cast<int>(pitch * 256.0f / 360.0f)));
		pushNative(34, w.buf);
		return;
	}
	if (id == tbl.cbEntityProperties)
	{
		pushAttributes(c, false);
		return;
	}
}

void PreFlatteningAdapter::writePlay19(uint8_t nativeId, const uint8_t *payload,
                                       std::size_t len, std::ostream &os)
{
	const Wire19Table tbl = tableForProto19(targetProto_);
	const int thresh = compressionThreshold_.load(std::memory_order_acquire);
	ByteCursor c(payload, len);
	switch (nativeId)
	{
	case 0:
		// handlePlay19 already replies directly to server KeepAlive challenges; forwarding
		// unsolicited native Packet0KeepAlive(0) makes 1.9-1.12.2 servers kick ("invalid keepalive").
		break;
	case 3:
	{
		ByteWriter w; w.utf8String(truncateUtf8Safe(c.str16BE(119), 256));
		(void)writeNettyFrame(os, thresh, tbl.sbChat, w.buf.data(), w.buf.size(), true);
		break;
	}
	case 7:
	{
		(void)c.i32(); // player eid
		const int32_t targetEid = c.i32();
		const int32_t act = c.u8(); // 0=interact, 1=attack
		ByteWriter w;
		w.varint(targetEid);
		w.varint(act == 1 ? 1 : 0);
		if (act == 0)
			w.varint(0); // main hand
		(void)writeNettyFrame(os, thresh, tbl.sbInteract, w.buf.data(), w.buf.size());
		break;
	}
	case 10: case 11: case 12: case 13:
	{
		double x = 0, y = 0, z = 0;
		float yaw = 0, pitch = 0;
		const bool hasPos = (nativeId == 11 || nativeId == 13);
		const bool hasRot = (nativeId == 12 || nativeId == 13);
		if (hasPos) { x = c.f64(); y = c.f64(); (void)c.f64(); z = c.f64(); }
		if (hasRot) { yaw = c.f32(); pitch = c.f32(); }
		const uint8_t g = c.u8();
		if (!c.ok) break;
		ByteWriter w;
		uint32_t sid = tbl.sbFlying;
		if (hasPos && hasRot) { sid = tbl.sbPosRot; w.f64(x); w.f64(y); w.f64(z); w.f32(yaw); w.f32(pitch); }
		else if (hasPos) { sid = tbl.sbPos; w.f64(x); w.f64(y); w.f64(z); }
		else if (hasRot) { sid = tbl.sbRot; w.f32(yaw); w.f32(pitch); }
		w.u8(g);
		(void)writeNettyFrame(os, thresh, sid, w.buf.data(), w.buf.size());
		break;
	}
	case 14:
	{
		const int32_t st = c.u8();
		const int32_t x = c.i32(), y = c.u8(), z = c.i32(), face = c.u8();
		ByteWriter w; w.varint(st); w.position18(x, y, z); w.u8(static_cast<uint8_t>(face));
		(void)writeNettyFrame(os, thresh, tbl.sbPlayerAction, w.buf.data(), w.buf.size());
		break;
	}
	case 15:
	{
		const int32_t x = c.i32(), y = c.u8(), z = c.i32();
		const int8_t dir = c.i8();
		if (x == -1 && y == 255 && z == -1 && dir == -1)
		{
			ByteWriter w; w.varint(0); // main hand UseItem
			(void)writeNettyFrame(os, thresh, tbl.sbUseItem, w.buf.data(), w.buf.size());
		}
		else
		{
			ByteWriter w;
			w.position18(x, y, z);
			w.varint(dir);
			w.varint(0); // main hand
			// Java 1.5.2 (proto 61, Packet15Place): skip the stack to reach the cursor
			// offsets (0..16) so slabs and stairs land on the clicked half.
			uint8_t cur[3] = {8, 8, 8};
			const int16_t sid = c.i16();
			if (sid >= 0)
			{
				c.u8();
				c.i16();
				const int16_t nl = c.i16();
				if (nl > 0) c.skip(static_cast<std::size_t>(nl));
			}
			if (c.ok && c.left >= 3)
			{
				cur[0] = c.u8(); cur[1] = c.u8(); cur[2] = c.u8();
			}
			if (targetProto_ >= 315)
			{
				w.f32(cur[0] / 16.0f); w.f32(cur[1] / 16.0f); w.f32(cur[2] / 16.0f);
			}
			else
			{
				w.u8(cur[0]); w.u8(cur[1]); w.u8(cur[2]);
			}
			(void)writeNettyFrame(os, thresh, tbl.sbUseItemOn, w.buf.data(), w.buf.size());
		}
		break;
	}
	case 16:
	{
		ByteWriter w; w.i16(c.i16());
		(void)writeNettyFrame(os, thresh, tbl.sbHeldItem, w.buf.data(), w.buf.size());
		break;
	}
	case 18:
	{
		ByteWriter w; w.varint(0);
		(void)writeNettyFrame(os, thresh, tbl.sbSwing, w.buf.data(), w.buf.size());
		break;
	}
	case 19:
	{
		// Java 1.6.4 actions 1..5 sneak/unsneak/bed/sprint/unsprint -> 0..4, 6 charged horse
		// jump -> START_RIDING_JUMP (5) with the power the client now sends after the
		// action, 7 horse inventory -> OPEN_INVENTORY (7). encargo 214 (5 used to become 0,
		// a sneak, instead of "stop sprinting").
		const int32_t eid = c.i32();
		const uint8_t act = c.u8();
		const int32_t aux = c.left >= 4 ? c.i32() : 0;
		if (!c.ok || act < 1 || act > 7) break;
		int32_t m = act - 1;
		int32_t boost = 0;
		if (act == 6)
		{
			m = 5;
			boost = aux < 0 ? 0 : (aux > 100 ? 100 : aux);
		}
		else if (act == 7)
			m = 7;
		ByteWriter w; w.varint(eid); w.varint(m); w.varint(boost);
		(void)writeNettyFrame(os, thresh, tbl.sbPlayerCommand, w.buf.data(), w.buf.size());
		break;
	}
	case 27:
	{
		// Java 1.6.4 Packet27 while riding -> Steer Vehicle (1 jump, 2 dismount), and with a
		// horse or boat this client drives (Packet::clientDrivesVehicle), Vehicle Move with
		// its position, in the vanilla order: the server moves the mount from the last one.
		const float strafe = c.f32();
		const float forward = c.f32();
		const bool jump = c.u8() != 0;
		const bool sneak = c.u8() != 0;
		const bool hasPos = c.left >= 1 && c.u8() != 0;
		if (!c.ok) break;
		ByteWriter w;
		w.f32(strafe); w.f32(forward);
		w.u8(static_cast<uint8_t>((jump ? 1 : 0) | (sneak ? 2 : 0)));
		(void)writeNettyFrame(os, thresh, tbl.sbSteerVehicle, w.buf.data(), w.buf.size());
		if (hasPos)
		{
			ByteWriter v;
			v.f64(c.f64()); v.f64(c.f64()); v.f64(c.f64());
			v.f32(c.f32()); v.f32(c.f32());
			(void)c.u8(); // on ground: Vehicle Move has no field for it
			if (c.ok)
				(void)writeNettyFrame(os, thresh, tbl.sbVehicleMove, v.buf.data(), v.buf.size());
		}
		break;
	}
	case 101:
	{
		const int8_t wid = c.i8();
		openWindows_.erase(static_cast<uint8_t>(wid));
		ByteWriter w; w.u8(static_cast<uint8_t>(wid));
		(void)writeNettyFrame(os, thresh, tbl.sbWindowClose, w.buf.data(), w.buf.size());
		break;
	}
	case 102:
	{
		const int8_t wid = c.i8();
		int16_t slot = c.i16();
		const int8_t btn = c.i8();
		const int16_t act = c.i16();
		const uint8_t mode = c.u8(); // Java 1.5.2 (proto 61, Packet102): click mode 0..6
		const auto it = openWindows_.find(static_cast<uint8_t>(wid));
		if (it != openWindows_.end() && it->second == WindowKind::Enchantment && slot >= 1)
			slot = static_cast<int16_t>(slot + 1);
		ByteWriter w;
		w.u8(static_cast<uint8_t>(wid)); w.i16(slot); w.i8(btn); w.i16(act);
		w.varint(mode);
		if (writeNativeSlotToPreFlat(c, targetProto_, false, w))
			(void)writeNettyFrame(os, thresh, tbl.sbWindowClick, w.buf.data(), w.buf.size());
		break;
	}
	case 106:
	{
		ByteWriter w; w.i8(c.i8()); w.i16(c.i16()); w.u8(c.u8());
		(void)writeNettyFrame(os, thresh, tbl.sbTransaction, w.buf.data(), w.buf.size());
		break;
	}
	case 107:
	{
		const int16_t slot = c.i16();
		// Slot -1 is the creative drop (GuiContainerCreative, outside the window); 1.7-1.12 servers
		// read a negative slot as "drop this stack", so it must not be filtered out (17-12).
		if (slot < -1 || slot > 44) break;
		ByteWriter w; w.i16(slot);
		if (writeNativeSlotToPreFlat(c, targetProto_, false, w))
			(void)writeNettyFrame(os, thresh, tbl.sbCreativeSlot, w.buf.data(), w.buf.size());
		break;
	}
	case 108:
	{
		ByteWriter w; w.u8(static_cast<uint8_t>(c.i8())); w.u8(static_cast<uint8_t>(c.i8()));
		(void)writeNettyFrame(os, thresh, tbl.sbEnchantItem, w.buf.data(), w.buf.size());
		break;
	}
	case 130:
	{
		const int32_t x = c.i32(), y = c.i16(), z = c.i32();
		ByteWriter w; w.position18(x, y, z);
		for (int i = 0; i < 4; ++i) w.utf8String(c.str16BE(15));
		(void)writeNettyFrame(os, thresh, tbl.sbUpdateSign, w.buf.data(), w.buf.size());
		break;
	}
	case 202:
	{
		// Java 1.5.2 (proto 61, Packet202): flags + fly/walk speed bytes (value * 255).
		const uint8_t fl = static_cast<uint8_t>(c.u8() & 0x0F);
		const int8_t fly = c.i8();
		const int8_t walk = c.i8();
		if (!c.ok) break;
		ByteWriter w;
		w.u8(fl);
		w.f32(static_cast<float>(fly) / 255.0f);
		w.f32(static_cast<float>(walk) / 255.0f);
		(void)writeNettyFrame(os, thresh, tbl.sbAbilities, w.buf.data(), w.buf.size());
		break;
	}
	case 205:
	{
		ByteWriter w; w.varint(0);
		(void)writeNettyFrame(os, thresh, tbl.sbClientCommand, w.buf.data(), w.buf.size());
		break;
	}
	default:
		break;
	}
}

// ---------------------------------------------------------------------------
// Horses, leads and entity movement (encargo 214)
// ---------------------------------------------------------------------------

void PreFlatteningAdapter::clearEntities()
{
	horses_.clear();
	tracks_.clear();
	passengers_.clear();
	selfVehicle_ = -1;
}

void PreFlatteningAdapter::forgetEntity(int32_t eid)
{
	horses_.erase(eid);
	tracks_.erase(eid);
	passengers_.erase(eid);
	if (selfVehicle_ == eid)
		selfVehicle_ = -1;
}

void PreFlatteningAdapter::trackEntity19(int32_t eid, TrackKind kind, int32_t nx, int32_t ny, int32_t nz,
                                         double x, double y, double z, int8_t yaw, int8_t pitch)
{
	// Bounded like the other per-entity maps: a server that never destroys what it spawns
	// must not grow this forever on a 64 MB console.
	if (tracks_.size() >= 2048 && tracks_.find(eid) == tracks_.end())
		tracks_.erase(tracks_.begin());
	Track &t = tracks_[eid];
	t.kind = kind;
	t.x = toFixed4096(x);
	t.y = toFixed4096(y);
	t.z = toFixed4096(z);
	// What the spawn packet gave the client, so the first relative move lands exactly.
	t.nx = nx;
	t.ny = ny;
	t.nz = nz;
	t.yaw = yaw;
	t.pitch = pitch;
}

// 1.9+ relative move in 1/4096 block -> Java 1.5.2 Packet31/33 (1/32 block, one byte per
// axis) or Packet34 when the step does not fit, as Translator340 does.
void PreFlatteningAdapter::relMove19(int32_t eid, int16_t dx, int16_t dy, int16_t dz, bool look, int8_t yaw,
                                     int8_t pitch)
{
	const auto it = tracks_.find(eid);
	if (it == tracks_.end())
		return;
	Track &t = it->second;
	t.x += dx;
	t.y += dy;
	t.z += dz;
	if (look)
	{
		t.yaw = yaw;
		t.pitch = pitch;
	}
	const int32_t nx = floorDiv128(t.x), ny = floorDiv128(t.y), nz = floorDiv128(t.z);
	const auto pending = pendingObjects_.find(eid);
	if (pending != pendingObjects_.end())
	{
		// Not spawned natively yet (its item comes with the metadata): spawn it here.
		pending->second.x = nx;
		pending->second.y = ny;
		pending->second.z = nz;
		t.nx = nx;
		t.ny = ny;
		t.nz = nz;
		return;
	}
	if (eid == selfVehicle_ && t.kind != TrackKind::Other)
	{
		// This client drives it (Packet::clientDrivesVehicle): the server only echoes what
		// we sent, late, and the client would rubber-band back to it.
		t.nx = nx;
		t.ny = ny;
		t.nz = nz;
		return;
	}
	const int32_t ddx = nx - t.nx, ddy = ny - t.ny, ddz = nz - t.nz;
	ByteWriter w;
	w.i32(eid);
	if (ddx < -128 || ddx > 127 || ddy < -128 || ddy > 127 || ddz < -128 || ddz > 127)
	{
		w.i32(nx);
		w.i32(ny);
		w.i32(nz);
		w.i8(t.yaw);
		w.i8(t.pitch);
		pushNative(34, w.buf);
	}
	else if (ddx == 0 && ddy == 0 && ddz == 0)
	{
		if (!look)
			return;
		w.i8(yaw);
		w.i8(pitch);
		pushNative(32, w.buf);
	}
	else
	{
		w.i8(static_cast<int8_t>(ddx));
		w.i8(static_cast<int8_t>(ddy));
		w.i8(static_cast<int8_t>(ddz));
		if (look)
		{
			w.i8(yaw);
			w.i8(pitch);
		}
		pushNative(look ? 33 : 31, w.buf);
	}
	t.nx = nx;
	t.ny = ny;
	t.nz = nz;
}

// 1.7 metadata -> Java 1.6.4 DataWatcher bytes, terminator included. Types and indices are the
// same in both; only the strings (UTF-8 -> UTF-16) and the item ids change.
bool PreFlatteningAdapter::convertMeta17(ByteCursor &c, HorseState *h, std::vector<uint8_t> &out)
{
	ByteWriter w;
	for (;;)
	{
		const uint8_t key = c.u8();
		if (!c.ok)
			return false;
		if (key == 0x7F)
			break;
		const uint8_t type = key >> 5;
		const uint8_t index = key & 0x1F;
		w.u8(key);
		switch (type)
		{
		case 0:
		{
			uint8_t v = c.u8();
			if (h != nullptr && index == 19)
				v = h->horseType = v <= horsewire::kSkeletonHorse ? v : 0;
			w.u8(v);
			break;
		}
		case 1: w.i16(c.i16()); break;
		case 2: w.i32(c.i32()); break;
		case 3: w.f32(c.f32()); break;
		case 4: w.str16BE(truncateUtf8Safe(c.utf8String(), 64)); break; // DataWatcher reads 64
		case 5:
		{
			ByteWriter stack;
			if (!readPreFlatSlotToNative(c, true, stack))
				return false;
			// A ground item (slot 10) of a modded server that we cannot map: show stone, an
			// EntityItem without a stack is not a state the client handles.
			if (index == 10 && stack.buf.size() == 2)
			{
				w.i16(1);
				w.u8(1);
				w.i16(0);
				w.i16(-1);
			}
			else
				w.bytes(stack.buf);
			break;
		}
		case 6: w.i32(c.i32()); w.i32(c.i32()); w.i32(c.i32()); break;
		default: return false;
		}
		if (!c.ok)
			return false;
	}
	w.u8(0x7F);
	out = std::move(w.buf);
	return true;
}

// 1.9 .. 1.12.1 horse watcher -> Java 1.6.4 EntityHorse (see protocol/HorseWire.h).
// Indices per version (wiki.vg "Entity metadata"):
//   1.9.x   : 0 flags, 1 air, 2 name, 3 name visible, 6 health, 11 baby,
//             12 status, 13 type, 14 variant, 15 owner, 16 armor.
//   1.10    : "no gravity" took 5, so every later index is one higher (health 7, baby 12,
//             status 13, type 14, variant 15, owner 16, armor 17).
//   1.11+   : one entity id per horse kind (no type entry); status 13 with the chest bit
//             gone and the rest shifted down (HorseWire flagsFromModern), owner 14, then
//             variant 15 + armor 16 (horse) or the chest boolean 15 (donkey, mule, llama).
bool PreFlatteningAdapter::convertHorseMeta19(ByteCursor &c, HorseState &h, std::vector<uint8_t> &out)
{
	using namespace horsewire;
	const int shift = targetProto_ >= 210 ? 1 : 0;
	const bool modern = targetProto_ >= 315;
	const uint8_t iHealth = static_cast<uint8_t>(6 + shift);
	const uint8_t iBaby = static_cast<uint8_t>(11 + shift);
	const uint8_t iStatus = static_cast<uint8_t>(12 + shift);
	ByteWriter w;
	auto wByte = [&w](uint8_t index, uint8_t v) { w.u8(static_cast<uint8_t>(index)); w.u8(v); };
	auto wShort = [&w](uint8_t index, int16_t v) { w.u8(static_cast<uint8_t>((1 << 5) | index)); w.i16(v); };
	auto wInt = [&w](uint8_t index, int32_t v) { w.u8(static_cast<uint8_t>((2 << 5) | index)); w.i32(v); };
	auto wFloat = [&w](uint8_t index, float v) { w.u8(static_cast<uint8_t>((3 << 5) | index)); w.f32(v); };
	auto flags164 = [&h, modern]() -> int32_t {
		return modern ? flagsFromModern(h.flags, h.chested) : static_cast<int32_t>(h.flags);
	};
	if (h.fromId)
		wByte(kSlotType, h.horseType); // 1.11+: not in the metadata
	for (;;)
	{
		const uint8_t index = c.u8();
		if (!c.ok)
			return false;
		if (index == 0xFF)
			break;
		const int32_t type = c.varint();
		if (!c.ok)
			return false;
		int32_t vInt = 0;
		float vFloat = 0.0f;
		std::string vStr;
		switch (type)
		{
		case 0: vInt = c.u8(); break;            // Byte
		case 1: vInt = c.varint(); break;        // VarInt
		case 2: vFloat = c.f32(); break;         // Float
		case 3: vStr = c.utf8String(); break;    // String
		case 4: (void)c.utf8String(); break;     // Chat
		case 5:                                  // Slot
		{
			const int16_t sid = c.i16();
			if (sid >= 0)
			{
				c.u8();
				c.i16();
				if (!skipNbt(c, false))
					return false;
			}
			break;
		}
		case 6: vInt = c.u8(); break;            // Boolean
		case 7: c.f32(); c.f32(); c.f32(); break; // Rotation
		case 8: c.i64(); break;                  // Position
		case 9: if (c.u8()) c.i64(); break;      // OptPosition
		case 10: (void)c.varint(); break;        // Direction
		case 11: if (c.u8()) c.skip(16); break;  // OptUUID
		case 12: (void)c.varint(); break;        // BlockID
		case 13: if (!skipNbt(c, false)) return false; break; // NBT (1.12)
		default: return false;
		}
		if (!c.ok)
			return false;

		if (index == 0 && type == 0)
			wByte(0, static_cast<uint8_t>(vInt & 0x3F)); // fire, sneak, sprint, eat, invisible
		else if (index == 1 && type == 1)
			wShort(1, static_cast<int16_t>(vInt < 0 ? 0 : (vInt > 300 ? 300 : vInt))); // air
		else if (index == 2 && type == 3)
		{
			w.u8(static_cast<uint8_t>((4 << 5) | 10)); // custom name
			w.str16BE(truncateUtf8Safe(vStr, 64));
		}
		else if (index == 3 && type == 6)
			wByte(11, static_cast<uint8_t>(vInt != 0 ? 1 : 0)); // name always visible
		else if (index == iHealth && type == 2)
			wFloat(kSlotHealth, vFloat);
		else if (index == iBaby && type == 6)
			wInt(kSlotAge, vInt != 0 ? -24000 : 0); // a foal: Java 1.6.4 reads age < 0
		else if (index == iStatus && type == 0)
		{
			h.flags = static_cast<uint8_t>(vInt);
			wInt(kSlotFlags, flags164());
		}
		else if (!modern && index == iStatus + 1 && type == 1)
		{
			h.horseType = static_cast<uint8_t>(vInt >= 0 && vInt <= kSkeletonHorse ? vInt : 0);
			wByte(kSlotType, h.horseType);
		}
		else if (!modern && index == iStatus + 2 && type == 1)
			wInt(kSlotVariant, vInt);
		else if (!modern && index == iStatus + 4 && type == 1)
			wInt(kSlotArmor, vInt >= 0 && vInt <= 3 ? vInt : 0);
		else if (modern && index == 15 && type == 1 && h.horseType == kHorse)
			wInt(kSlotVariant, vInt);
		else if (modern && index == 15 && type == 6)
		{
			h.chested = vInt != 0;
			wInt(kSlotFlags, flags164());
		}
		else if (modern && index == 16 && type == 1 && h.horseType == kHorse)
			wInt(kSlotArmor, vInt >= 0 && vInt <= 3 ? vInt : 0);
		// anything else (owner uuid, hand state, potion swirl, llama fields...) is dropped
	}
	w.u8(0x7F);
	out = std::move(w.buf);
	return true;
}

// Entity Properties -> Java 1.6.4 Packet44, horses only (movement speed, jump strength,
// max health under their 1.6.4 names). The player's own attributes stay as they were in
// the 61 dialect. 1.7 has an int entity id and a short modifier count, 1.9+ VarInts.
void PreFlatteningAdapter::pushAttributes(ByteCursor &c, bool is17)
{
	const int32_t eid = is17 ? c.i32() : c.varint();
	const int32_t count = c.i32();
	if (!c.ok || count < 0 || count > 64)
		return;
	if (!is17 && horses_.find(eid) == horses_.end())
		return;
	ByteWriter body;
	int32_t kept = 0;
	for (int32_t i = 0; i < count; ++i)
	{
		const std::string key = c.utf8String();
		const double base = c.f64();
		const int32_t mods = is17 ? static_cast<int32_t>(c.i16()) : c.varint();
		if (!c.ok || mods < 0 || mods > 64)
			return;
		const std::string name = horsewire::attributeName164(key);
		ByteWriter one;
		one.str16BE(name);
		one.f64(base);
		one.i16(static_cast<int16_t>(mods));
		for (int32_t m = 0; m < mods; ++m)
		{
			one.i64(c.i64());
			one.i64(c.i64());
			one.f64(c.f64());
			one.u8(c.u8());
		}
		if (!c.ok)
			return;
		if (name.empty())
			continue;
		body.bytes(one.buf);
		kept++;
	}
	if (kept == 0)
		return;
	ByteWriter w;
	w.i32(eid);
	w.i32(kept);
	w.bytes(body.buf);
	pushNative(44, w.buf);
}

// Horse inventory window: Java 1.6.4 Packet100 type 11 + the horse id, titled with the
// entity.*.name key of its type (useProvidedWindowTitle false: the client translates it).
// false: not a horse we know, the caller closes the server's window.
bool PreFlatteningAdapter::pushHorseWindow(uint8_t wid, uint8_t slots, int32_t horseId)
{
	const auto it = horses_.find(horseId);
	if (it == horses_.end())
		return false;
	openWindows_[wid] = WindowKind::Other;
	ByteWriter w;
	w.u8(wid);
	w.i8(11);
	w.str16BE(horsewire::windowTitleKey(it->second.horseType));
	w.u8(slots);
	w.u8(0);
	w.i32(horseId);
	pushNative(100, w.buf);
	return true;
}

} // namespace protocol
