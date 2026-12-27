#include "protocol/Legacy29Bridge.h"

#include "EntityList.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "Packet.h"
#include "Packet1Login.h"
#include "Packet2ClientProtocol.h"
#include "Packet15Place.h"
#include "Packet102WindowClick.h"
#include "Packet107CreativeSetSlot.h"
#include "Packet202PlayerAbilities.h"
#include "Packet205ClientCommand.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/WireCodec.h"

#include <sstream>
#include <stdexcept>
#include <string>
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

void decodeWire61(uint8_t id61, const uint8_t *payload61, std::size_t len61,
                  std::deque<std::unique_ptr<Packet>> &out)
{
	std::string wire;
	wire.reserve(len61 + 1);
	wire.push_back(static_cast<char>(id61));
	if (payload61 != nullptr && len61 > 0)
		wire.append(reinterpret_cast<const char *>(payload61), len61);
	std::istringstream iss(wire, std::ios::binary);
	auto pkt = Packet::readPacket(iss, false);
	if (pkt == nullptr)
		throw std::runtime_error("Legacy29Bridge rejected translated 61 packet id=" +
		                         std::to_string(id61));
	out.push_back(std::move(pkt));
}

// Converts one protocol-29 ItemStack (conditional NBT) to protocol-61 ItemStack (always NBT short).
bool convertSlot29To61(ByteCursor &c, ByteWriter &w)
{
	const int16_t itemId = c.i16();
	if (!c.ok)
		return false;
	w.i16(itemId);
	if (itemId < 0)
		return true;
	const uint8_t count = c.u8();
	const int16_t damage = c.i16();
	if (!c.ok)
		return false;
	w.u8(count);
	w.i16(damage);
	if (nativeItemWantsNbtSafe(itemId))
	{
		const int16_t nbtLen = c.i16();
		if (!c.ok)
			return false;
		w.i16(nbtLen);
		if (nbtLen > 0)
		{
			if (!c.need(static_cast<std::size_t>(nbtLen)))
				return false;
			w.bytes(c.p, static_cast<std::size_t>(nbtLen));
			c.skip(static_cast<std::size_t>(nbtLen));
		}
	}
	else
	{
		// Protocol 61 always carries an NBT length short (-1 = no NBT).
		w.i16(-1);
	}
	return true;
}

// Converts a protocol-29 DataWatcher stream (type 5 = 5 fixed bytes, no NBT) to protocol 61.
bool convertDataWatcher29To61(ByteCursor &c, ByteWriter &w)
{
	for (;;)
	{
		const uint8_t header = c.u8();
		if (!c.ok)
			return false;
		w.u8(header);
		if (header == 0x7Fu)
			return true;
		const uint8_t type = (header >> 5) & 0x7u;
		switch (type)
		{
		case 0:
			w.u8(c.u8());
			break;
		case 1:
			w.i16(c.i16());
			break;
		case 2:
			w.i32(c.i32());
			break;
		case 3:
			w.f32(c.f32());
			break;
		case 4:
		{
			const int16_t chars = c.i16();
			if (!c.ok || chars < 0 || !c.need(static_cast<std::size_t>(chars) * 2u))
				return false;
			w.i16(chars);
			w.bytes(c.p, static_cast<std::size_t>(chars) * 2u);
			c.skip(static_cast<std::size_t>(chars) * 2u);
			break;
		}
		case 5:
		{
			// Protocol 29 DataWatcher type 5: fixed (short id, byte count, short damage), no NBT.
			const int16_t itemId = c.i16();
			const uint8_t count = c.u8();
			const int16_t damage = c.i16();
			if (!c.ok)
				return false;
			if (itemId < 0)
			{
				w.i16(-1);
			}
			else
			{
				w.i16(itemId);
				w.u8(count);
				w.i16(damage);
				w.i16(-1);
			}
			break;
		}
		case 6:
			w.i32(c.i32());
			w.i32(c.i32());
			w.i32(c.i32());
			break;
		default:
			return false;
		}
		if (!c.ok)
			return false;
	}
}

// Item ids a pre-1.3 server has (Block.java / Item.java of each version). Its
// Packet.readItemStack does Item.itemsList[id].isDamageable() without a null check, so an id
// it lacks throws in its network thread and the player is disconnected (picking a newer item
// in creative was enough).
bool pre13ServerHasItem(int32_t id, int targetProto)
{
	int32_t lastBlock = 124, lastItem = 385, lastRecord = 2266; // 1.2.x (28, 29)
	if (targetProto < 17)      { lastBlock = 96;  lastItem = 359; lastRecord = 2257; } // b1.7.3
	else if (targetProto < 22) { lastBlock = 109; lastItem = 368; lastRecord = 2257; } // b1.8.1
	else if (targetProto < 23) { lastBlock = 122; lastItem = 382; }                    // 1.0
	else if (targetProto < 28) { lastBlock = 122; lastItem = 383; }                    // 1.1
	return (id >= 1 && id <= lastBlock) || (id >= 256 && id <= lastItem) ||
	       (id >= 2256 && id <= lastRecord);
}

void writeItemStackAs29(ItemStack *stack, ByteWriter &w, int targetProto)
{
	if (stack == nullptr || !pre13ServerHasItem(stack->itemID, targetProto))
	{
		w.i16(-1);
		return;
	}
	w.i16(static_cast<int16_t>(stack->itemID));
	w.u8(static_cast<uint8_t>(stack->stackSize));
	w.i16(static_cast<int16_t>(stack->getItemDamage()));
	// Item NBT started with 1.0 (22); on b1.7.3/b1.8.1 the extra short would shift the stream.
	if (targetProto >= 22 && nativeItemWantsNbtSafe(static_cast<int16_t>(stack->itemID)))
	{
		std::ostringstream nbtOs(std::ios::binary);
		Packet::writeNBTTagCompound(stack->getTagCompound(), nbtOs);
		const std::string nbtBytes = nbtOs.str();
		w.bytes(reinterpret_cast<const uint8_t *>(nbtBytes.data()), nbtBytes.size());
	}
}

} // namespace

void decodeWire61ToPackets(uint8_t id61, const uint8_t *payload61, std::size_t len61,
                           std::deque<std::unique_ptr<Packet>> &out)
{
	decodeWire61(id61, payload61, len61, out);
}

void decodeNative29ToPackets61(uint8_t id29, const uint8_t *payload29, std::size_t len29,
                               std::deque<std::unique_ptr<Packet>> &out)
{
	ByteCursor c(payload29, len29);
	ByteWriter w;

	switch (id29)
	{
	case 1: // Packet1Login: drop username, narrow serverMode/dimension from int to byte
	{
		const int32_t eid = c.i32();
		(void)c.str16BE(64); // username (unused in 61)
		const std::string level = c.str16BE(32);
		const int32_t mode = c.i32();
		const int32_t dim = c.i32();
		const uint8_t diff = c.u8();
		const uint8_t height = c.u8();
		const uint8_t maxP = c.u8();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet1Login");
		w.i32(eid);
		w.str16BE(level.empty() ? "default" : level);
		w.u8(static_cast<uint8_t>(mode & 0x0F));
		w.i8(static_cast<int8_t>(dim));
		w.u8(diff);
		w.u8(height);
		w.u8(maxP);
		decodeWire61(1, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 2: // Packet2Handshake S->C -> Packet252SharedKey (triggers Packet205ClientCommand(0) -> legacy Packet1Login)
	{
		(void)c.str16BE(64);
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet2Handshake");
		w.i16(0); // empty sharedSecret
		w.i16(0); // empty verifyToken
		decodeWire61(252, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 4: // Packet4UpdateTime: pass world time as worldAge (non-zero monotonic reference)
	{
		const int64_t t = c.i64();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet4UpdateTime");
		w.i64(t);
		w.i64(t);
		decodeWire61(4, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 5: // Packet5PlayerInventory: (eid, slot, itemId, dmg) -> (eid, slot, ItemStack61)
	{
		const int32_t eid = c.i32();
		const int16_t slot = c.i16();
		const int16_t itemId = c.i16();
		const int16_t dmg = c.i16();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet5PlayerInventory");
		w.i32(eid);
		w.i16(slot);
		if (itemId < 0)
		{
			w.i16(-1);
		}
		else
		{
			w.i16(itemId);
			w.u8(1);
			w.i16(dmg);
			w.i16(-1);
		}
		decodeWire61(5, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 20: // Packet20NamedEntitySpawn: append empty DataWatcher terminator (0x7F)
	{
		w.bytes(payload29, len29);
		w.u8(0x7Fu);
		decodeWire61(20, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 21: // Packet21PickupSpawn -> Packet23VehicleSpawn(type=2) + Packet40EntityMetadata(slot 10 = ItemStack)
	{
		const int32_t eid = c.i32();
		const int16_t itemId = c.i16();
		const uint8_t count = c.u8();
		const int16_t dmg = c.i16();
		const int32_t x = c.i32();
		const int32_t y = c.i32();
		const int32_t z = c.i32();
		const int8_t rot = c.i8();
		const int8_t pitch = c.i8();
		const int8_t roll = c.i8();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet21PickupSpawn");
		w.i32(eid);
		w.i8(2); // Java 1.5.2 EntityItem vehicle spawn type
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(0); // pitch
		w.i8(0); // yaw
		w.i32(1); // throwerEntityId > 0 so velocity shorts follow
		w.i16(static_cast<int16_t>((static_cast<int32_t>(rot) * 8000) / 128));
		w.i16(static_cast<int16_t>((static_cast<int32_t>(pitch) * 8000) / 128));
		w.i16(static_cast<int16_t>((static_cast<int32_t>(roll) * 8000) / 128));
		decodeWire61(23, w.buf.data(), w.buf.size(), out);

		ByteWriter mw;
		mw.i32(eid);
		mw.u8(static_cast<uint8_t>((5u << 5) | 10u)); // DataWatcher type 5 (ItemStack), slot 10
		if (itemId < 0)
		{
			mw.i16(-1);
		}
		else
		{
			mw.i16(itemId);
			mw.u8(count);
			mw.i16(dmg);
			mw.i16(-1); // no NBT in protocol 29 Packet21PickupSpawn
		}
		mw.u8(0x7F); // DataWatcher end marker
		decodeWire61(40, mw.buf.data(), mw.buf.size(), out);
		return;
	}
	case 23: // Packet23VehicleSpawn: insert pitch/yaw and remap protocol-29 vehicle types that changed in 61
	{
		const int32_t eid = c.i32();
		const int8_t type29 = c.i8();
		const int32_t x = c.i32();
		const int32_t y = c.i32();
		const int32_t z = c.i32();
		const int32_t thrower29 = c.i32();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet23VehicleSpawn");
		int16_t vx = 0, vy = 0, vz = 0;
		if (thrower29 > 0)
		{
			vx = c.i16();
			vy = c.i16();
			vz = c.i16();
			if (!c.ok)
				throw std::runtime_error("Legacy29Bridge: truncated Packet23 velocity");
		}
		int8_t type61 = type29;
		int32_t data61 = thrower29;
		if (type29 == 11) // chest minecart -> type 10 subtype 1
		{
			type61 = 10;
			data61 = 1;
		}
		else if (type29 == 12) // furnace minecart -> type 10 subtype 2
		{
			type61 = 10;
			data61 = 2;
		}
		else if (type29 == 70) // falling sand -> type 70 blockId=12
		{
			type61 = 70;
			data61 = (thrower29 != 0) ? thrower29 : 12;
		}
		else if (type29 == 71) // falling gravel in 29 (type 71 is ItemFrame in 61) -> type 70 blockId=13
		{
			type61 = 70;
			data61 = 13;
		}
		else if (type29 == 74) // falling dragon egg in 29 -> type 70 blockId=122
		{
			type61 = 70;
			data61 = 122;
		}
		w.i32(eid);
		w.i8(type61);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(0); // pitch
		w.i8(0); // yaw
		w.i32(data61);
		// Packet23VehicleSpawn::readPacketData reads 3 velocity shorts whenever data61 > 0.
		if (data61 > 0)
		{
			w.i16(vx);
			w.i16(vy);
			w.i16(vz);
		}
		decodeWire61(23, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 24: // Packet24MobSpawn: insert 3 velocity shorts + convert DataWatcher type 5
	{
		const int32_t eid = c.i32();
		const uint8_t type = c.u8();
		const int32_t x = c.i32();
		const int32_t y = c.i32();
		const int32_t z = c.i32();
		const int8_t yaw = c.i8();
		const int8_t pitch = c.i8();
		const int8_t headYaw = c.i8();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet24MobSpawn");
		w.i32(eid);
		w.u8(type);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i8(headYaw);
		w.i16(0); // velocityX
		w.i16(0); // velocityY
		w.i16(0); // velocityZ
		if (!convertDataWatcher29To61(c, w))
			throw std::runtime_error("Legacy29Bridge: malformed Packet24 DataWatcher");
		decodeWire61(24, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 29: // Packet29DestroyEntity: single int -> count(1) + int
	{
		const int32_t eid = c.i32();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet29DestroyEntity");
		w.u8(1);
		w.i32(eid);
		decodeWire61(29, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 40: // Packet40EntityMetadata: convert DataWatcher type 5
	{
		const int32_t eid = c.i32();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet40EntityMetadata");
		w.i32(eid);
		if (!convertDataWatcher29To61(c, w))
			throw std::runtime_error("Legacy29Bridge: malformed Packet40 DataWatcher");
		decodeWire61(40, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 50: // Packet50PreChunk: unload -> Packet51MapChunk(groundUp=1, primary=0); load -> no-op (Packet51 creates chunk)
	{
		const int32_t cx = c.i32();
		const int32_t cz = c.i32();
		const uint8_t mode = c.u8();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet50PreChunk");
		if (mode == 0)
		{
			w.i32(cx);
			w.i32(cz);
			w.u8(1);  // includeInitialize = true
			w.u16(0); // primaryMask = 0 -> unload
			w.u16(0); // addMask = 0
			w.i32(0); // tempLength = 0
			decodeWire61(51, w.buf.data(), w.buf.size(), out);
		}
		return;
	}
	case 51: // Packet51MapChunk: drop unused int field_48178_h; preserve all-air init=1 primary=0 columns
	{
		const int32_t cx = c.i32();
		const int32_t cz = c.i32();
		const uint8_t init = c.u8();
		const uint16_t primary = c.u16();
		const uint16_t add = c.u16();
		const int32_t compLen = c.i32();
		(void)c.i32(); // field_48178_h (protocol 29 only)
		if (!c.ok || compLen < 0 || !c.need(static_cast<std::size_t>(compLen)))
			throw std::runtime_error("Legacy29Bridge: malformed Packet51MapChunk");
		if (init != 0 && primary == 0)
		{
			// In protocol 29, init=1 + primary=0 is a valid all-air column (e.g. 1.9+ void/skyblock),
			// whereas in protocol 61 it signals a chunk unload! Materialize an empty air section 0
			// (primary=0x0001) preserving the 256 biome bytes so handleMapChunk creates the empty column.
			std::vector<uint8_t> rawIn;
			if (compLen > 0)
				(void)zlibDecompressRaw(c.p, static_cast<std::size_t>(compLen), 256, rawIn);
			std::vector<uint8_t> emptySec(4096 + 2048 + 2048 + 2048 + 256, 0);
			// Fill skylight plane (bytes 8192..10239) with 0xFF and append biome table.
			std::fill(emptySec.begin() + 8192, emptySec.begin() + 10240, static_cast<uint8_t>(0xFF));
			if (rawIn.size() >= 256)
				std::copy(rawIn.end() - 256, rawIn.end(), emptySec.begin() + 10240);
			else
				std::fill(emptySec.begin() + 10240, emptySec.end(), static_cast<uint8_t>(1));
			std::vector<uint8_t> compEmpty;
			if (!zlibCompressRaw(emptySec.data(), emptySec.size(), compEmpty))
				throw std::runtime_error("Legacy29Bridge: failed to compress empty air column");
			w.i32(cx);
			w.i32(cz);
			w.u8(1);
			w.u16(0x0001);
			w.u16(0);
			w.i32(static_cast<int32_t>(compEmpty.size()));
			w.bytes(compEmpty);
			decodeWire61(51, w.buf.data(), w.buf.size(), out);
			return;
		}
		w.i32(cx);
		w.i32(cz);
		w.u8(init);
		w.u16(primary);
		w.u16(add);
		w.i32(compLen);
		w.bytes(c.p, static_cast<std::size_t>(compLen));
		decodeWire61(51, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 53: // Packet53BlockChange: u8 blockId -> u16 blockId
	{
		const int32_t x = c.i32();
		const uint8_t y = c.u8();
		const int32_t z = c.i32();
		const uint8_t type = c.u8();
		const uint8_t meta = c.u8();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet53BlockChange");
		w.i32(x);
		w.u8(y);
		w.i32(z);
		w.u16(static_cast<uint16_t>(type));
		w.u8(meta);
		decodeWire61(53, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 54: // Packet54PlayNoteBlock: append u16 blockId = 0
	{
		w.bytes(payload29, len29);
		w.u16(0);
		decodeWire61(54, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 60: // Packet60Explosion: append 3 player velocity floats = 0
	{
		w.bytes(payload29, len29);
		w.f32(0.0f);
		w.f32(0.0f);
		w.f32(0.0f);
		decodeWire61(60, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 61: // Packet61DoorChange: append bool disableRelativeVolume = false
	{
		w.bytes(payload29, len29);
		w.u8(0);
		decodeWire61(61, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 100: // Packet100OpenWindow: append bool useProvidedWindowTitle = false
	{
		w.bytes(payload29, len29);
		w.u8(0);
		decodeWire61(100, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 103: // Packet103SetSlot: convert ItemStack 29 -> 61
	{
		const int8_t wid = c.i8();
		const int16_t slot = c.i16();
		w.i8(wid);
		w.i16(slot);
		if (!c.ok || !convertSlot29To61(c, w))
			throw std::runtime_error("Legacy29Bridge: malformed Packet103SetSlot");
		decodeWire61(103, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 104: // Packet104WindowItems: convert count * ItemStack 29 -> 61
	{
		const int8_t wid = c.i8();
		const int16_t count = c.i16();
		if (!c.ok || count < 0)
			throw std::runtime_error("Legacy29Bridge: malformed Packet104WindowItems");
		w.i8(wid);
		w.i16(count);
		for (int16_t i = 0; i < count; ++i)
		{
			if (!convertSlot29To61(c, w))
				throw std::runtime_error("Legacy29Bridge: malformed Packet104 slot");
		}
		decodeWire61(104, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 107: // Packet107CreativeSetSlot: convert ItemStack 29 -> 61
	{
		const int16_t slot = c.i16();
		w.i16(slot);
		if (!c.ok || !convertSlot29To61(c, w))
			throw std::runtime_error("Legacy29Bridge: malformed Packet107CreativeSetSlot");
		decodeWire61(107, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 131: // Packet131MapData: u8 len -> u16 len
	{
		const int16_t itemId = c.i16();
		const int16_t mapId = c.i16();
		const uint8_t dlen = c.u8();
		if (!c.ok || !c.need(dlen))
			throw std::runtime_error("Legacy29Bridge: malformed Packet131MapData");
		w.i16(itemId);
		w.i16(mapId);
		w.u16(dlen);
		w.bytes(c.p, dlen);
		decodeWire61(131, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 132: // Packet132TileEntityData: 3 ints -> NBT (action 1 = MobSpawner EntityId)
	{
		const int32_t x = c.i32();
		const int16_t y = c.i16();
		const int32_t z = c.i32();
		const int8_t action = c.i8();
		const int32_t param1 = c.i32();
		(void)c.i32();
		(void)c.i32();
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet132TileEntityData");
		w.i32(x);
		w.i16(y);
		w.i32(z);
		w.i8(action);
		if (action == 1)
		{
			const jstring mobName = EntityList::getStringFromID(static_cast<int_t>(param1));
			if (!mobName.empty())
			{
				NBTTagCompound tag;
				tag.setString("EntityId", mobName);
				tag.setInteger("x", x);
				tag.setInteger("y", y);
				tag.setInteger("z", z);
				std::ostringstream nbtOs(std::ios::binary);
				Packet::writeNBTTagCompound(&tag, nbtOs);
				const std::string nbtBytes = nbtOs.str();
				w.bytes(reinterpret_cast<const uint8_t *>(nbtBytes.data()), nbtBytes.size());
				decodeWire61(132, w.buf.data(), w.buf.size(), out);
				return;
			}
		}
		w.i16(-1);
		decodeWire61(132, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 202: // Packet202PlayerAbilities: 4 bools -> bitmask + 2 speed bytes
	{
		uint8_t flags = 0;
		if (c.u8()) flags |= 1;
		if (c.u8()) flags |= 2;
		if (c.u8()) flags |= 4;
		if (c.u8()) flags |= 8;
		if (!c.ok)
			throw std::runtime_error("Legacy29Bridge: malformed Packet202PlayerAbilities");
		w.u8(flags);
		w.i8(12); // ~0.05 * 255
		w.i8(25); // ~0.10 * 255
		decodeWire61(202, w.buf.data(), w.buf.size(), out);
		return;
	}
	case 250: // Packet250CustomPayload: re-encode ItemStacks inside MC|TrList from 29 to 61
	{
		const std::string channel = c.str16BE(20);
		const int16_t plen = c.i16();
		if (!c.ok || plen < 0 || !c.need(static_cast<std::size_t>(plen)))
			throw std::runtime_error("Legacy29Bridge: malformed Packet250CustomPayload");
		if (channel == "MC|TrList" && plen >= 5)
		{
			ByteCursor tc(c.p, static_cast<std::size_t>(plen));
			ByteWriter tw;
			tw.i32(tc.i32()); // windowId
			const uint8_t count = tc.u8();
			tw.u8(count);
			bool trOk = tc.ok;
			for (uint8_t i = 0; i < count && trOk; ++i)
			{
				trOk = convertSlot29To61(tc, tw) && convertSlot29To61(tc, tw);
				const uint8_t hasSecond = tc.u8();
				tw.u8(hasSecond);
				if (hasSecond != 0 && trOk)
					trOk = convertSlot29To61(tc, tw);
				tw.u8(tc.u8()); // disabled
				trOk = trOk && tc.ok;
			}
			if (trOk && tw.buf.size() < 32767)
			{
				w.str16BE(channel);
				w.i16(static_cast<int16_t>(tw.buf.size()));
				w.bytes(tw.buf);
				decodeWire61(250, w.buf.data(), w.buf.size(), out);
				return;
			}
		}
		decodeWire61(250, payload29, len29, out);
		return;
	}
	default:
		// All remaining 39 packet IDs have identical wire layout between 29 and 61.
		decodeWire61(id29, payload29, len29, out);
		return;
	}
}

bool encodePacket61ToWire29(Packet *packet, uint8_t &outId29, std::vector<uint8_t> &outPayload29,
                            int targetProto)
{
	outPayload29.clear();
	if (packet == nullptr)
		return false;

	const int_t pid = packet->getPacketId();
	ByteWriter w;

	switch (pid)
	{
	case 2: // Packet2ClientProtocol -> Packet2Handshake("username")
	{
		auto *cp = static_cast<Packet2ClientProtocol *>(packet);
		w.str16BE(cp->username);
		outId29 = 2;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 1: // Packet1Login (C->S in Commit b) -> protocol-29 Packet1Login
	{
		auto *lg = static_cast<Packet1Login *>(packet);
		w.i32(29);
		w.str16BE(lg->username);
		w.str16BE("default");
		w.i32(lg->serverMode);
		w.i32(lg->dimension);
		w.u8(static_cast<uint8_t>(lg->difficultySetting));
		w.u8(static_cast<uint8_t>(lg->worldHeight));
		w.u8(static_cast<uint8_t>(lg->maxPlayers));
		outId29 = 1;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 15: // Packet15Place: strip 3 cursor offset bytes + ItemStack 61 -> 29
	{
		auto *pl = static_cast<Packet15Place *>(packet);
		w.i32(pl->xPosition);
		w.u8(static_cast<uint8_t>(pl->yPosition));
		w.i32(pl->zPosition);
		w.u8(static_cast<uint8_t>(pl->direction));
		writeItemStackAs29(pl->itemStack, w, targetProto);
		outId29 = 15;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 102: // Packet102WindowClick: byte mode -> bool shift + ItemStack 61 -> 29
	{
		auto *wc = static_cast<Packet102WindowClick *>(packet);
		w.i8(static_cast<int8_t>(wc->window_Id));
		w.i16(static_cast<int16_t>(wc->inventorySlot));
		w.i8(static_cast<int8_t>(wc->mouseClick));
		w.i16(static_cast<int16_t>(wc->action));
		w.u8(wc->holdingShift == 1 ? 1 : 0);
		writeItemStackAs29(wc->itemStack, w, targetProto);
		outId29 = 102;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 107: // Packet107CreativeSetSlot: ItemStack 61 -> 29
	{
		auto *cs = static_cast<Packet107CreativeSetSlot *>(packet);
		w.i16(static_cast<int16_t>(cs->slot));
		writeItemStackAs29(cs->itemStack, w, targetProto);
		outId29 = 107;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 202: // Packet202PlayerAbilities: bitmask + speeds -> 4 bools
	{
		auto *ab = static_cast<Packet202PlayerAbilities *>(packet);
		w.u8(ab->disableDamage ? 1 : 0);
		w.u8(ab->isFlying ? 1 : 0);
		w.u8(ab->allowFlying ? 1 : 0);
		w.u8(ab->isCreativeMode ? 1 : 0);
		outId29 = 202;
		outPayload29 = std::move(w.buf);
		return true;
	}
	case 205: // Packet205ClientCommand: 0 -> Packet1Login(29), 1 -> Packet9Respawn(29)
	{
		auto *cc = static_cast<Packet205ClientCommand *>(packet);
		if (cc->forceRespawn == 0)
		{
			w.i32(29);
			w.str16BE("");
			w.str16BE("default");
			w.i32(0);
			w.i32(0);
			w.u8(0);
			w.u8(0);
			w.u8(0);
			outId29 = 1;
			outPayload29 = std::move(w.buf);
			return true;
		}
		if (cc->forceRespawn == 1)
		{
			w.i32(0);
			w.u8(1);
			w.u8(0);
			w.i16(256);
			w.str16BE("default");
			outId29 = 9;
			outPayload29 = std::move(w.buf);
			return true;
		}
		return false;
	}
	case 203: // Packet203AutoComplete (61-only)
	case 204: // Packet204ClientInfo (61-only)
	case 252: // Packet252SharedKey (61-only)
		return false;
	default:
	{
		std::ostringstream oss(std::ios::binary);
		packet->writePacketData(oss);
		const std::string raw = oss.str();
		outId29 = static_cast<uint8_t>(pid);
		outPayload29.assign(reinterpret_cast<const uint8_t *>(raw.data()),
		                    reinterpret_cast<const uint8_t *>(raw.data()) + raw.size());
		return true;
	}
	}
}

bool encodePacket61ToWire29Bytes(Packet *packet, std::vector<uint8_t> &outWire29, int targetProto)
{
	uint8_t id29 = 0;
	std::vector<uint8_t> payload;
	if (!encodePacket61ToWire29(packet, id29, payload, targetProto))
	{
		outWire29.clear();
		return false;
	}
	outWire29.clear();
	outWire29.reserve(payload.size() + 1);
	outWire29.push_back(id29);
	outWire29.insert(outWire29.end(), payload.begin(), payload.end());
	return true;
}

} // namespace protocol
