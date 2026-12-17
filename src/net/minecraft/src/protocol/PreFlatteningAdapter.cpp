#include "protocol/PreFlatteningAdapter.h"

#include "EncryptionAdapter_189.h"
#include "MicrosoftAccount.h"
#include "Packet.h"
#include "Packet205ClientCommand.h"
#include "Packet2ClientProtocol.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/PalettedSection.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"

#include <algorithm>
#include <cstring>
#include <sstream>
#include <stdexcept>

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

bool skipPreFlatMetadata17Or19(ByteCursor &c, bool is19, int16_t &itemIdOut,
                                uint8_t &itemCountOut, int16_t &itemDmgOut, bool &gotSlotOut)
{
	gotSlotOut = false;
	if (!is19)
	{
		// 1.7 metadata: key byte = (type<<5)|index, terminated by 0x7F
		for (;;)
		{
			const uint8_t key = c.u8();
			if (!c.ok) return false;
			if (key == 0x7F) return true;
			const uint8_t type = key >> 5;
			const uint8_t index = key & 0x1F;
			switch (type)
			{
			case 0: c.u8(); break;
			case 1: c.i16(); break;
			case 2: c.i32(); break;
			case 3: c.f32(); break;
			case 4: (void)c.utf8String(); break;
			case 5:
			{
				const int16_t sid = c.i16();
				if (sid >= 0)
				{
					const uint8_t cnt = c.u8();
					const int16_t dmg = c.i16();
					const int16_t nbtLen = c.i16();
					if (!c.ok || nbtLen < -1) return false;
					if (nbtLen > 0) c.skip(static_cast<std::size_t>(nbtLen));
					if (index == 10)
					{
						gotSlotOut = true;
						itemIdOut = sid;
						itemCountOut = cnt;
						itemDmgOut = dmg;
					}
				}
				break;
			}
			case 6: c.i32(); c.i32(); c.i32(); break;
			default: return false;
			}
		}
	}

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
	case 1: case 2: case 10: case 51: case 60: case 61: case 62:
	case 63: case 64: case 65: case 66: case 70: case 71: case 72:
	case 73: case 75: case 76: case 90:
		return srcType;
	case 91: return 60; // spectral_arrow -> arrow
	case 93: return 63; // dragon_fireball -> fireball
	case 94: return 64; // llama_spit -> small fireball
	default: return 0;
	}
}

uint8_t mapMobType(uint32_t srcType)
{
	if (srcType <= 68 || (srcType >= 90 && srcType <= 100) || srcType == 120)
		return static_cast<uint8_t>(srcType);
	switch (srcType)
	{
	case 4: case 5: case 6: case 23: case 27: case 28: case 29:
	case 31: case 32: case 36:
		return 54; // zombie/skeleton variants -> Zombie
	case 69: return 66; // shulker -> witch
	case 101: return 93; // rabbit -> chicken
	case 102: return 92; // polar bear -> cow
	case 103: return 91; // llama -> sheep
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
	// Every emitter below writes Java 1.5.2 (protocol 61) wire layouts directly.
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
		// Java 1.5.2 (proto 61): no Packet50; groundUp Packet51 with mask 0 unloads.
		enqueueChunkUnload61(pending_, cx, cz);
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
	(void)os;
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
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x7);
		const int8_t dim = c.i8();
		const uint8_t diff = c.u8();
		const uint8_t maxP = c.u8();
		const std::string level = c.utf8String();
		if (!c.ok) break;
		entityId_.store(eid, std::memory_order_release);
		dimension_.store(dim, std::memory_order_release);
		openWindows_.clear();
		pendingObjects_.clear();
		entityKinds_.clear();
		appendLogin61(eid, level, mode, dim, diff, maxP, pending_);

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
		const std::string txt = chatJsonToLegacy(c.utf8String());
		if (!c.ok) break;
		ByteWriter w;
		w.str16BE(truncateUtf8Safe(txt, 119));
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
		w.i16(static_cast<int16_t>(std::max(0.0f, std::min(20.0f, hp + 0.5f))));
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
		pendingObjects_.clear();
		entityKinds_.clear();
		ByteWriter w;
		w.i32(dim);
		w.u8(diff);
		w.u8(mode == 1 ? 1 : 0);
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
		ByteWriter w;
		w.i32(eid);
		w.str16BE(name.empty() ? "Player" : truncateUtf8Safe(name, 16));
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i16(m.id > 0 ? m.id : 0);
		w.u8(0x7F); // Java 1.5.2 (proto 61, Packet20): trailing empty DataWatcher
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
		if (objType == 2 || objType == 73)
		{
			PendingObj po;
			po.item = (objType == 2);
			po.x = x;
			po.y = y;
			po.z = z;
			po.hasVel = (data > 0);
			po.vx = vx;
			po.vy = vy;
			po.vz = vz;
			pendingObjects_[eid] = po;
			entityKinds_[eid] = (objType == 2) ? 1 : 2;
			break;
		}
		const uint8_t mappedType = mapObjectType(objType);
		if (mappedType == 0) break;
		// Java 1.5.2 (proto 61, Packet23): pitch/yaw precede the thrower int. 1.7 falling
		// blocks already use 1.5.2's id | meta << 16 data, only the id needs remapping.
		int32_t thrower = data;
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
		entityKinds_[eid] = (mobType == 63) ? 3 : 0;
		ByteWriter w;
		w.i32(eid);
		w.u8(mapMobType(mobType));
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
		w.u8(0x7F); // empty native metadata terminator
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
			entityKinds_.erase(eid);
			pendingObjects_.erase(eid);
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
	case 0x1C: // EntityMetadata
	{
		const int32_t eid = c.i32();
		int16_t itemId = -1;
		uint8_t itemCount = 0;
		int16_t itemDmg = 0;
		bool gotSlot = false;
		if (!skipPreFlatMetadata17Or19(c, false, itemId, itemCount, itemDmg, gotSlot))
			break;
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
		if (type == 11) (void)c.i32();
		if (!c.ok || type > 5) break;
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
		break;
	}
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
		ByteWriter w; w.i32(c.i32()); w.i32(c.i32()); w.u8(c.u8());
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
		ByteWriter w; w.i32(c.i32()); w.u8(c.u8()); w.i32(0);
		(void)writeNettyFrame(os, -1, 0x0B, w.buf.data(), w.buf.size());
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
		// Java 1.5.2 (proto 61, Packet202): flags + fly/walk speed bytes (value * 255).
		const uint8_t fl = static_cast<uint8_t>(c.u8() & 0x0F);
		const int8_t fly = c.i8();
		const int8_t walk = c.i8();
		if (!c.ok) break;
		ByteWriter w; w.u8(fl); w.f32(static_cast<float>(fly) / 255.0f); w.f32(static_cast<float>(walk) / 255.0f);
		(void)writeNettyFrame(os, -1, 0x13, w.buf.data(), w.buf.size());
		break;
	}
	case 205:
	{
		ByteWriter w; w.u8(0);
		(void)writeNettyFrame(os, -1, 0x16, w.buf.data(), w.buf.size());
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
			return;
		}
		const uint8_t mappedType = mapObjectType(objType);
		if (mappedType == 0) return;
		// Java 1.5.2 (proto 61, Packet23): pitch/yaw precede the thrower int. 1.8+ falling
		// blocks send a block state (id | meta << 12); 1.5.2 wants id | meta << 16.
		int32_t thrower = data;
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
		ByteWriter w;
		w.i32(eid);
		w.u8(mapMobType(mobType));
		w.i32(static_cast<int32_t>(x * 32.0));
		w.i32(static_cast<int32_t>(y * 32.0));
		w.i32(static_cast<int32_t>(z * 32.0));
		w.i8(yaw); w.i8(pitch); w.i8(headYaw);
		w.i16(mvx); w.i16(mvy); w.i16(mvz); // Java 1.5.2 (proto 61, Packet24): velocity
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
			ids.push_back(eid);
		}
		appendDestroy61(ids, pending_);
		return;
	}
	if (id == tbl.cbEntityMetadata)
	{
		const int32_t eid = c.varint();
		int16_t itemId = -1;
		uint8_t itemCount = 0;
		int16_t itemDmg = 0;
		bool gotSlot = false;
		if (!skipPreFlatMetadata17Or19(c, true, itemId, itemCount, itemDmg, gotSlot))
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
		if (type == "EntityHorse") (void)c.i32();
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
		const int32_t eid = c.i32();
		const uint8_t act = c.u8();
		int32_t m = 0;
		if (act == 1) m = 0; else if (act == 2) m = 1; else if (act == 3) m = 2; else if (act == 4) m = 3;
		ByteWriter w; w.varint(eid); w.varint(m); w.varint(0);
		(void)writeNettyFrame(os, thresh, tbl.sbPlayerCommand, w.buf.data(), w.buf.size());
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

} // namespace protocol
