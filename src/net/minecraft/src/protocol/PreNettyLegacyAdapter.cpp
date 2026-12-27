#include "protocol/PreNettyLegacyAdapter.h"

#include "EncryptionAdapter_189.h"
#include "EntityList.h"
#include "MicrosoftAccount.h"
#include "NBTTagCompound.h"
#include "Packet.h"
#include "Packet205ClientCommand.h"
#include "Packet2ClientProtocol.h"
#include "protocol/JavaNettyPipeline.h"
#include "protocol/Legacy29Bridge.h" // encodePacket61ToWire29Bytes: pre-1.3 servers speak 28/29
#include "protocol/PreFlatteningMappings.h"
#include "protocol/ProtocolRegistry.h"
#include "protocol/WireCodec.h"

#include <algorithm>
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

// Java 1.5.2 (proto 61, Packet29DestroyEntity): u8 count (max 127) + i32 ids.
void appendDestroy61(const std::vector<int32_t> &ids, std::deque<std::unique_ptr<Packet>> &out)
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

// Java 1.5.2 (proto 61, Packet53BlockChange): u16 block id, so ids >= 256 need no Packet52.
void appendBlockChange61(int32_t x, uint8_t y, int32_t z, uint16_t id, uint8_t meta,
                         std::deque<std::unique_ptr<Packet>> &out)
{
	ByteWriter w;
	w.i32(x);
	w.u8(y);
	w.i32(z);
	w.u16(static_cast<uint16_t>(id & 0xFFF));
	w.u8(static_cast<uint8_t>(meta & 0xF));
	decodeWire61Packet(53, w.buf.data(), w.buf.size(), out);
}

bool readBe16(std::istream &is, uint16_t &out)
{
	uint8_t b[2];
	if (!readExact(is, b, 2))
		return false;
	out = static_cast<uint16_t>((static_cast<uint16_t>(b[0]) << 8) | b[1]);
	return true;
}

bool readBe32(std::istream &is, int32_t &out)
{
	uint8_t b[4];
	if (!readExact(is, b, 4))
		return false;
	const uint32_t u = (static_cast<uint32_t>(b[0]) << 24) |
	                   (static_cast<uint32_t>(b[1]) << 16) |
	                   (static_cast<uint32_t>(b[2]) << 8) | b[3];
	out = static_cast<int32_t>(u);
	return true;
}

bool readBe64(std::istream &is, int64_t &out)
{
	uint8_t b[8];
	if (!readExact(is, b, 8))
		return false;
	uint64_t u = 0;
	for (int i = 0; i < 8; ++i)
		u = (u << 8) | b[i];
	out = static_cast<int64_t>(u);
	return true;
}

bool readBeF32(std::istream &is, float &out)
{
	int32_t i = 0;
	if (!readBe32(is, i))
		return false;
	std::memcpy(&out, &i, 4);
	return true;
}

bool readBeF64(std::istream &is, double &out)
{
	int64_t i = 0;
	if (!readBe64(is, i))
		return false;
	std::memcpy(&out, &i, 8);
	return true;
}

bool readByte(std::istream &is, uint8_t &out)
{
	char c = 0;
	if (!is.get(c))
		return false;
	out = static_cast<uint8_t>(c);
	return true;
}

} // namespace

PreNettyLegacyAdapter::PreNettyLegacyAdapter(int targetProto, const std::string &host, int port)
    : targetProto_(targetProto)
    , host_(host)
    , port_(port)
{
}

PreNettyLegacyAdapter::~PreNettyLegacyAdapter() = default;

ProtocolCapabilities PreNettyLegacyAdapter::capabilities() const
{
	return capabilitiesForProtocol(targetProto_);
}

bool PreNettyLegacyAdapter::pollEncryptionActivated()
{
	if (!encryptionActivated_)
		return false;
	encryptionActivated_ = false;
	return true;
}

void PreNettyLegacyAdapter::pushNative(uint8_t id, const std::vector<uint8_t> &payload)
{
	// Every emitter below writes Java 1.5.2 (protocol 61) wire layouts directly, whatever
	// the source protocol (14..78) of the server.
	decodeWire61Packet(id, payload.data(), payload.size(), pending_);
}

void PreNettyLegacyAdapter::pushKick(const std::string &msg)
{
	ByteWriter w;
	w.str16BE(truncateUtf8Safe(msg.empty() ? "Disconnected" : msg, 180));
	pushNative(255, w.buf);
}

bool PreNettyLegacyAdapter::readWireString16(std::istream &is, std::string &out, std::size_t maxChars)
{
	uint16_t rawLen = 0;
	if (!readBe16(is, rawLen))
		return false;
	const int16_t count = static_cast<int16_t>(rawLen);
	if (count < 0 || static_cast<std::size_t>(count) > maxChars)
		return false;
	out.clear();
	for (int16_t i = 0; i < count; ++i)
	{
		uint16_t cp = 0;
		if (!readBe16(is, cp))
			return false;
		if (cp < 0x80u)
			out.push_back(static_cast<char>(cp));
		else if (cp < 0x800u)
		{
			out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
			out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
		}
		else
		{
			out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
			out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
			out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
		}
	}
	return true;
}

bool PreNettyLegacyAdapter::readWireUtf8U16(std::istream &is, std::string &out)
{
	uint16_t n = 0;
	if (!readBe16(is, n))
		return false;
	out.resize(n);
	return n == 0 || readExact(is, reinterpret_cast<uint8_t *>(&out[0]), n);
}

bool PreNettyLegacyAdapter::readWireSlot(std::istream &is, ByteWriter &nativeSlotOut)
{
	uint16_t rawId = 0;
	if (!readBe16(is, rawId))
		return false;
	const int16_t srcId = static_cast<int16_t>(rawId);
	if (srcId < 0)
	{
		nativeSlotOut.i16(-1);
		return true;
	}
	uint8_t count = 0;
	uint16_t rawDmg = 0;
	if (!readByte(is, count) || !readBe16(is, rawDmg))
		return false;
	const int16_t srcDmg = static_cast<int16_t>(rawDmg);

	std::vector<uint8_t> nbtBlob;
	// 1.0 (22)..1.2.3 (28): NBT only on damageable/enchantable items; 1.3.2+ (39..78): always i16 length.
	const bool wireHasNbt = (targetProto_ >= 39) ||
	                        (targetProto_ >= 22 && nativeItemWantsNbtSafe(srcId));
	if (wireHasNbt)
	{
		uint16_t rawNbt = 0;
		if (!readBe16(is, rawNbt))
			return false;
		const int16_t nbtLen = static_cast<int16_t>(rawNbt);
		if (nbtLen > 0)
		{
			nbtBlob.resize(static_cast<std::size_t>(nbtLen));
			if (!readExact(is, nbtBlob.data(), nbtBlob.size()))
				return false;
		}
	}

	const MappedItem m = (targetProto_ >= 39)
	    ? mapPreFlatteningItemToNative(srcId, srcDmg, &nativeItemExistsSafe)
	    : (nativeItemExistsSafe(srcId) ? MappedItem{srcId, srcDmg} : MappedItem{-1, 0});
	if (m.id < 0)
	{
		nativeSlotOut.i16(-1);
		return true;
	}
	nativeSlotOut.i16(m.id);
	nativeSlotOut.u8(count);
	nativeSlotOut.i16(m.damage);
	// Java 1.5.2 (proto 61, Packet.readItemStack): the NBT length follows every stack.
	if (!nbtBlob.empty())
	{
		nativeSlotOut.i16(static_cast<int16_t>(nbtBlob.size()));
		nativeSlotOut.bytes(nbtBlob);
	}
	else
	{
		nativeSlotOut.i16(-1);
	}
	return true;
}

bool PreNettyLegacyAdapter::skipWireMetadata(std::istream &is, std::vector<uint8_t> *copyNative)
{
	ByteWriter w;
	for (;;)
	{
		uint8_t key = 0;
		if (!readByte(is, key))
			return false;
		w.u8(key);
		if (key == 0x7F)
		{
			if (copyNative != nullptr)
				*copyNative = std::move(w.buf);
			return true;
		}
		const uint8_t type = key >> 5;
		switch (type)
		{
		case 0:
		{
			uint8_t v = 0;
			if (!readByte(is, v)) return false;
			w.u8(v);
			break;
		}
		case 1:
		{
			uint16_t v = 0;
			if (!readBe16(is, v)) return false;
			w.u16(v);
			break;
		}
		case 2:
		{
			int32_t v = 0;
			if (!readBe32(is, v)) return false;
			w.i32(v);
			break;
		}
		case 3:
		{
			float v = 0;
			if (!readBeF32(is, v)) return false;
			w.f32(v);
			break;
		}
		case 4:
		{
			std::string s;
			if (!readWireString16(is, s)) return false;
			w.str16BE(s);
			break;
		}
		case 5:
		{
			if (targetProto_ >= 39)
			{
				if (!readWireSlot(is, w)) return false;
				break;
			}
			// Up to 1.2.5 the watcher stack is a fixed id/count/damage triple (no -1, no
			// NBT); Java 1.5.2 (proto 61) reads a full ItemStack there.
			uint16_t sid = 0, sdmg = 0;
			uint8_t scnt = 0;
			if (!readBe16(is, sid) || !readByte(is, scnt) || !readBe16(is, sdmg)) return false;
			if (static_cast<int16_t>(sid) <= 0)
				w.i16(-1);
			else
			{
				w.u16(sid); w.u8(scnt); w.u16(sdmg); w.i16(-1);
			}
			break;
		}
		case 6:
		{
			int32_t a = 0, b = 0, c = 0;
			if (!readBe32(is, a) || !readBe32(is, b) || !readBe32(is, c)) return false;
			w.i32(a); w.i32(b); w.i32(c);
			break;
		}
		default:
			return false;
		}
	}
}

bool PreNettyLegacyAdapter::convertPreAnvilChunk(int32_t x, int16_t y, int32_t z,
                                                 uint8_t sx, uint8_t sy, uint8_t sz,
                                                 const uint8_t *raw, std::size_t len)
{
	const std::size_t wX = static_cast<std::size_t>(sx) + 1u;
	const std::size_t hY = static_cast<std::size_t>(sy) + 1u;
	const std::size_t lZ = static_cast<std::size_t>(sz) + 1u;
	const std::size_t total = wX * hY * lZ;
	if (len < total + (total * 3u) / 2u)
		return false;

	const uint8_t *srcIds = raw;
	const uint8_t *srcMeta = raw + total;
	const uint8_t *srcBl = srcMeta + total / 2u;
	const uint8_t *srcSl = srcBl + total / 2u;

	auto readNibble = [](const uint8_t *arr, std::size_t idx) -> uint8_t {
		const uint8_t b = arr[idx >> 1];
		return (idx & 1) ? static_cast<uint8_t>((b >> 4) & 0xF) : static_cast<uint8_t>(b & 0xF);
	};

	if ((x & 15) == 0 && (z & 15) == 0 && y == 0 && wX == 16 && lZ == 16 && hY == 128)
	{
		// Full 16x128x16 Pre-Anvil column (Beta 1.7.3..1.1) -> 8 Anvil sections (bitmask 0x00FF)
		constexpr int kSecs = 8;
		std::vector<uint8_t> out(kSecs * (4096u + 6144u), 0);
		uint8_t *dstIds = out.data();
		uint8_t *dstMeta = dstIds + kSecs * 4096u;
		uint8_t *dstBl = dstMeta + kSecs * 2048u;
		uint8_t *dstSl = dstBl + kSecs * 2048u;

		auto setNibble = [](uint8_t *arr, std::size_t idx, uint8_t v) {
			if (idx & 1)
				arr[idx >> 1] |= static_cast<uint8_t>((v & 0xF) << 4);
			else
				arr[idx >> 1] = static_cast<uint8_t>(v & 0xF);
		};

		for (int sec = 0; sec < kSecs; ++sec)
		{
			for (int ly = 0; ly < 16; ++ly)
			{
				const int gy = (sec << 4) | ly;
				for (int lz = 0; lz < 16; ++lz)
				{
					for (int lx = 0; lx < 16; ++lx)
					{
						// Pre-Anvil Beta order: ((x * lZ + z) * hY + y)
						const std::size_t srcIdx =
						    (static_cast<std::size_t>(lx) * 16u + static_cast<std::size_t>(lz)) * 128u +
						    static_cast<std::size_t>(gy);
						// Anvil order: sec * 4096 + (ly * 256 + lz * 16 + lx)
						const std::size_t dstIdx =
						    static_cast<std::size_t>(sec) * 4096u +
						    (static_cast<std::size_t>(ly) << 8) +
						    (static_cast<std::size_t>(lz) << 4) +
						    static_cast<std::size_t>(lx);

						const MappedBlock mb =
						    mapPreFlatteningBlock(srcIds[srcIdx], readNibble(srcMeta, srcIdx));
						dstIds[dstIdx] = static_cast<uint8_t>(mb.id & 0xFF);
						setNibble(dstMeta, dstIdx, mb.meta);
						setNibble(dstBl, dstIdx, readNibble(srcBl, srcIdx));
						setNibble(dstSl, dstIdx, readNibble(srcSl, srcIdx));
					}
				}
			}
		}
		enqueueChunkColumn61(pending_, x >> 4, z >> 4, true, 0x00FF, 0, out, nullptr);
		return true;
	}

	// Sub-region update -> emit Packet53BlockChange per block (bounded safely)
	if (total > 4096)
		return true;
	for (std::size_t lx = 0; lx < wX; ++lx)
	{
		for (std::size_t lz = 0; lz < lZ; ++lz)
		{
			for (std::size_t ly = 0; ly < hY; ++ly)
			{
				const std::size_t srcIdx = (lx * lZ + lz) * hY + ly;
				const MappedBlock mb =
				    mapPreFlatteningBlock(srcIds[srcIdx], readNibble(srcMeta, srcIdx));
				appendBlockChange61(x + static_cast<int32_t>(lx),
				                    static_cast<uint8_t>(y + static_cast<int32_t>(ly)),
				                    z + static_cast<int32_t>(lz), mb.id, mb.meta, pending_);
			}
		}
	}
	return true;
}

bool PreNettyLegacyAdapter::convertAnvilChunk(int32_t cx, int32_t cz, bool groundUp,
                                              uint16_t primary, uint16_t addMask,
                                              const uint8_t *raw, std::size_t len, bool skylight)
{
	if (groundUp && primary == 0)
	{
		enqueueChunkUnload61(pending_, cx, cz); // Java 1.5.2 (proto 61): no Packet50
		return true;
	}
	int secC = 0, addC = 0;
	for (int s = 0; s < 16; ++s)
	{
		if ((primary >> s) & 1) ++secC;
		if ((addMask >> s) & 1) ++addC;
	}
	const std::size_t blockSize = static_cast<std::size_t>(secC) * 4096u;
	const std::size_t nibSize = static_cast<std::size_t>(secC) * 2048u;
	const std::size_t skySize = skylight ? nibSize : 0u;
	const std::size_t addSize = static_cast<std::size_t>(addC) * 2048u;
	const std::size_t biomeSize = groundUp ? 256u : 0u;
	if (len < blockSize + nibSize + nibSize + skySize + addSize + biomeSize)
		return false;

	std::vector<uint8_t> outBlocks(blockSize);
	std::vector<uint8_t> outMeta(nibSize, 0);
	const uint8_t *srcBlocks = raw;
	const uint8_t *srcMeta = raw + blockSize;
	const uint8_t *srcLight = srcMeta + nibSize;
	const uint8_t *srcSky = srcLight + nibSize;
	const uint8_t *srcAdd = srcSky + skySize;

	std::vector<uint8_t> addPlanes;
	uint16_t outAddMask = 0;
	std::vector<uint8_t> addSecBuf(2048, 0);

	int secIdx = 0;
	int addIdx = 0;
	for (int s = 0; s < 16; ++s)
	{
		if (!((primary >> s) & 1)) continue;
		const bool hasAdd = ((addMask >> s) & 1) != 0;
		const uint8_t *secAddPtr = hasAdd ? (srcAdd + addIdx * 2048u) : nullptr;
		if (hasAdd) ++addIdx;
		bool needHigh = false;
		std::fill(addSecBuf.begin(), addSecBuf.end(), 0);
		for (int i = 0; i < 4096; ++i)
		{
			const std::size_t g = static_cast<std::size_t>(secIdx) * 4096u + i;
			uint16_t srcId = srcBlocks[g];
			if (secAddPtr != nullptr)
			{
				const uint8_t hi = (i & 1) ? ((secAddPtr[i >> 1] >> 4) & 0xF) : (secAddPtr[i >> 1] & 0xF);
				srcId |= static_cast<uint16_t>(hi << 8);
			}
			const std::size_t mg = static_cast<std::size_t>(secIdx) * 2048u + (i >> 1);
			const uint8_t srcM = (i & 1) ? ((srcMeta[mg] >> 4) & 0xF) : (srcMeta[mg] & 0xF);
			const MappedBlock mb = (targetProto_ >= 39)
			    ? mapPreFlatteningBlock(srcId, srcM)
			    : MappedBlock{srcId, srcM};
			outBlocks[g] = static_cast<uint8_t>(mb.id & 0xFF);
			if (i & 1) outMeta[mg] |= static_cast<uint8_t>((mb.meta & 0xF) << 4);
			else outMeta[mg] = static_cast<uint8_t>(mb.meta & 0xF);
			if (mb.id > 255)
			{
				needHigh = true;
				const uint8_t hi = static_cast<uint8_t>((mb.id >> 8) & 0xF);
				if (i & 1) addSecBuf[i >> 1] |= static_cast<uint8_t>(hi << 4);
				else addSecBuf[i >> 1] = hi;
			}
		}
		if (needHigh)
		{
			outAddMask |= static_cast<uint16_t>(1u << s);
			addPlanes.insert(addPlanes.end(), addSecBuf.begin(), addSecBuf.end());
		}
		++secIdx;
	}

	std::vector<uint8_t> col;
	col.reserve(blockSize + nibSize * 3u + addPlanes.size());
	col.insert(col.end(), outBlocks.begin(), outBlocks.end());
	col.insert(col.end(), outMeta.begin(), outMeta.end());
	col.insert(col.end(), srcLight, srcLight + nibSize);
	if (skylight) col.insert(col.end(), srcSky, srcSky + nibSize);
	else col.insert(col.end(), nibSize, 0xFF);
	col.insert(col.end(), addPlanes.begin(), addPlanes.end());

	uint8_t biomes[256];
	if (groundUp)
	{
		const uint8_t *srcBiomes = srcAdd + addSize;
		for (int i = 0; i < 256; ++i)
			biomes[i] = mapBiomeTo125(srcBiomes[i]);
	}
	enqueueChunkColumn61(pending_, cx, cz, groundUp, primary, outAddMask, col,
	                     groundUp ? biomes : nullptr);
	return true;
}

std::unique_ptr<Packet> PreNettyLegacyAdapter::readTranslated(std::istream &is, std::ostream &os)
{
	while (pending_.empty())
	{
		uint8_t id = 0;
		if (!readByte(is, id))
			return nullptr;

		switch (id)
		{
		case 0x00: // KeepAlive
		{
			int32_t v = 0;
			if (targetProto_ >= 17) { if (!readBe32(is, v)) return nullptr; }
			ByteWriter w; w.i32(v);
			pushNative(0, w.buf);
			break;
		}
		case 0x01: // Login S->C
		{
			int32_t eid = 0;
			if (!readBe32(is, eid)) return nullptr;
			std::string user, level = "default";
			int64_t seed = 0;
			int32_t mode = 0, dim = 0;
			uint8_t diff = 1, maxP = 20;

			if (targetProto_ == 14) // b1.7.3
			{
				uint8_t db = 0;
				if (!readWireString16(is, user) || !readBe64(is, seed) || !readByte(is, db)) return nullptr;
				dim = static_cast<int8_t>(db);
			}
			else if (targetProto_ <= 29) // b1.8..1.2.5
			{
				if (!readWireString16(is, user)) return nullptr;
				if (targetProto_ <= 23 && !readBe64(is, seed)) return nullptr;
				if (targetProto_ >= 23 && !readWireString16(is, level)) return nullptr;
				uint8_t db = 0, dfb = 0, hb = 0, mp = 0;
				if (!readBe32(is, mode)) return nullptr;
				if (targetProto_ == 28 || targetProto_ == 29)
				{
					if (!readBe32(is, dim)) return nullptr;
				}
				else
				{
					if (!readByte(is, db)) return nullptr;
					dim = static_cast<int8_t>(db);
				}
				if (!readByte(is, dfb) || !readByte(is, hb) || !readByte(is, mp)) return nullptr;
				diff = dfb; maxP = mp;
			}
			else // 1.3.2..1.6.4 (39..78)
			{
				// 1.3+ Packet1Login has no username (Java 1.5.2 Packet1Login.readPacketData):
				// reading one here misaligned every 1.3.2-1.6.4 login.
				uint8_t mb = 0, db = 0, dfb = 0, hb = 0, mp = 0;
				if (!readWireString16(is, level) ||
				    !readByte(is, mb) || !readByte(is, db) || !readByte(is, dfb) ||
				    !readByte(is, hb) || !readByte(is, mp))
					return nullptr;
				mode = mb & 0x7;
				dim = static_cast<int8_t>(db);
				diff = dfb;
				maxP = mp;
			}

			dimension_.store(dim, std::memory_order_release);
			stage_.store(static_cast<int>(Stage::Play), std::memory_order_release);
			// Java 1.5.2 (proto 61, Packet1Login): no username, byte mode and dimension.
			ByteWriter w;
			w.i32(eid);
			w.str16BE(level.empty() ? "default" : level);
			w.u8(mode == 1 ? 1 : 0);
			w.i8(static_cast<int8_t>(dim));
			w.u8(diff);
			w.u8(128);
			w.u8(maxP);
			pushNative(1, w.buf);
			break;
		}
		case 0x02: // Handshake S->C (<= 28)
		{
			std::string hash;
			if (!readWireString16(is, hash)) return nullptr;
			// Java 1.5.2 (proto 61): an empty Packet252SharedKey makes NetClientHandler send
			// Packet205(0), which writeTranslated turns into this server's own Packet1Login.
			ByteWriter w; w.i16(0); w.i16(0);
			pushNative(252, w.buf);
			break;
		}
		case 0xFD: // Encryption KeyRequest S->C (1.3.2..1.6.4)
		{
			std::string serverId;
			uint16_t pkLen = 0, tokLen = 0;
			if (!readWireString16(is, serverId) || !readBe16(is, pkLen)) return nullptr;
			std::vector<uint8_t> pk(pkLen);
			if (pkLen > 0 && !readExact(is, pk.data(), pk.size())) return nullptr;
			if (!readBe16(is, tokLen)) return nullptr;
			std::vector<uint8_t> tok(tokLen);
			if (tokLen > 0 && !readExact(is, tok.data(), tok.size())) return nullptr;

			encryption_ = std::make_unique<EncryptionAdapter_189>();
			if (!encryption_->setupEncryptionRaw(
			        reinterpret_cast<const uint8_t *>(serverId.data()), serverId.size(),
			        pk.data(), pk.size(), tok.data(), tok.size(), true))
				throw std::runtime_error("Failed Pre-Netty key setup");

			if (serverId != "-")
			{
				if (!MicrosoftAccounts::hasAccount())
					throw std::runtime_error("Online-mode server requires a signed-in Microsoft account");
				std::string err;
				if (!MicrosoftAccounts::ensureFreshToken(err) ||
				    !MicrosoftAccounts::joinServer(encryption_->sessionHash(), err))
					throw std::runtime_error("Online-mode session join failed: " + err);
			}

			ByteWriter resp;
			resp.u8(0xFC);
			resp.bytes(encryption_->encryptionResponse());
			os.write(reinterpret_cast<const char *>(resp.buf.data()),
			         static_cast<std::streamsize>(resp.buf.size()));
			os.flush();
			stage_.store(static_cast<int>(Stage::KeyExchange), std::memory_order_release);
			break;
		}
		case 0xFC: // SharedKey confirm S->C (1.3.2..1.6.4)
		{
			uint16_t l1 = 0, l2 = 0;
			if (!readBe16(is, l1)) return nullptr;
			std::vector<uint8_t> skip1(l1);
			if (l1 > 0 && !readExact(is, skip1.data(), skip1.size())) return nullptr;
			if (!readBe16(is, l2)) return nullptr;
			std::vector<uint8_t> skip2(l2);
			if (l2 > 0 && !readExact(is, skip2.data(), skip2.size())) return nullptr;
			// Request NetworkManager::enableEncryption(); also enqueue synthetic Handshake("-")
			// so NetClientHandler proceeds cleanly once AES-128-CFB8 is enabled.
			encryptionActivated_ = true;
			ByteWriter w; w.i16(0); w.i16(0); // Java 1.5.2 (proto 61): empty Packet252
			pushNative(252, w.buf);
			// Send ClientStatuses (0xCD, payload 0 = initial login) in the writeTranslated
			// path when native Packet1Login arrives (now running encrypted).
			return nullptr;
		}
		case 0x03: // Chat
		{
			std::string s;
			if (!readWireString16(is, s)) return nullptr;
			if (targetProto_ >= 61 && !s.empty() && s[0] == '{')
				s = chatJsonToLegacy(s);
			ByteWriter w;
			w.str16BE(s.size() > 119 ? s.substr(0, 119) : s);
			pushNative(3, w.buf);
			break;
		}
		case 0x04: // Time
		{
			int64_t worldAge = 0, dayTime = 0;
			if (!readBe64(is, worldAge)) return nullptr;
			if (targetProto_ >= 47) { if (!readBe64(is, dayTime)) return nullptr; }
			else dayTime = worldAge;
			ByteWriter w; w.i64(worldAge); w.i64(dayTime); // Java 1.5.2 (proto 61, Packet4)
			pushNative(4, w.buf);
			break;
		}
		case 0x05: // EntityEquipment
		{
			int32_t eid = 0;
			uint16_t slot = 0;
			if (!readBe32(is, eid) || !readBe16(is, slot)) return nullptr;
			ByteWriter w; w.i32(eid); w.u16(slot);
			if (targetProto_ >= 39)
			{
				if (!readWireSlot(is, w)) return nullptr;
			}
			else
			{
				uint16_t item = 0, dmg = 0;
				if (!readBe16(is, item) || !readBe16(is, dmg)) return nullptr;
				// Java 1.5.2 (proto 61, Packet5): a full ItemStack instead of id + damage.
				if (static_cast<int16_t>(item) < 0)
					w.i16(-1);
				else
				{
					w.u16(item); w.u8(1); w.u16(dmg); w.i16(-1);
				}
			}
			pushNative(5, w.buf);
			break;
		}
		case 0x06: // SpawnPos
		{
			int32_t x = 0, y = 0, z = 0;
			if (!readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z)) return nullptr;
			ByteWriter w; w.i32(x); w.i32(y); w.i32(z);
			pushNative(6, w.buf);
			break;
		}
		case 0x08: // UpdateHealth
		{
			int16_t hp = 20, food = 20;
			float sat = 5.0f;
			if (targetProto_ == 14)
			{
				uint16_t r = 0;
				if (!readBe16(is, r)) return nullptr;
				hp = static_cast<int16_t>(r);
			}
			else if (targetProto_ >= 78) // 1.6.x floats
			{
				float fh = 20.0f;
				uint16_t rf = 0;
				if (!readBeF32(is, fh) || !readBe16(is, rf) || !readBeF32(is, sat)) return nullptr;
				hp = static_cast<int16_t>(std::max(0.0f, std::min(20.0f, fh + 0.5f)));
				food = static_cast<int16_t>(rf);
			}
			else
			{
				uint16_t rh = 0, rf = 0;
				if (!readBe16(is, rh) || !readBe16(is, rf) || !readBeF32(is, sat)) return nullptr;
				hp = static_cast<int16_t>(rh);
				food = static_cast<int16_t>(rf);
			}
			ByteWriter w; w.i16(hp); w.i16(food); w.f32(sat);
			pushNative(8, w.buf);
			break;
		}
		case 0x09: // Respawn
		{
			int32_t dim = 0;
			uint8_t diff = 1, mode = 0;
			uint16_t h = 256;
			std::string level = "default";
			if (targetProto_ == 14)
			{
				uint8_t db = 0;
				if (!readByte(is, db)) return nullptr;
				dim = static_cast<int8_t>(db);
			}
			else if (targetProto_ <= 23)
			{
				uint8_t db = 0;
				int64_t seed = 0;
				if (!readByte(is, db) || !readByte(is, diff) || !readByte(is, mode) ||
				    !readBe16(is, h) || !readBe64(is, seed))
					return nullptr;
				dim = static_cast<int8_t>(db);
				if (targetProto_ == 23 && !readWireString16(is, level)) return nullptr;
			}
			else
			{
				uint16_t rh = 0;
				if (!readBe32(is, dim) || !readByte(is, diff) || !readByte(is, mode) ||
				    !readBe16(is, rh) || !readWireString16(is, level))
					return nullptr;
			}
			dimension_.store(dim, std::memory_order_release);
			ByteWriter w; w.i32(dim); w.u8(diff); w.u8(mode); w.i16(256); w.str16BE(level);
			pushNative(9, w.buf);
			break;
		}
		case 0x0A: case 0x0B: case 0x0C: case 0x0D:
		{
			ByteWriter w;
			if (id == 0x0B || id == 0x0D)
			{
				double x = 0, y = 0, st = 0, z = 0;
				if (!readBeF64(is, x) || !readBeF64(is, y) || !readBeF64(is, st) || !readBeF64(is, z))
					return nullptr;
				w.f64(x); w.f64(y); w.f64(st); w.f64(z);
			}
			if (id == 0x0C || id == 0x0D)
			{
				float yaw = 0, pitch = 0;
				if (!readBeF32(is, yaw) || !readBeF32(is, pitch)) return nullptr;
				w.f32(yaw); w.f32(pitch);
			}
			uint8_t g = 0;
			if (!readByte(is, g)) return nullptr;
			w.u8(g);
			pushNative(id, w.buf);
			break;
		}
		case 0x14: // NamedEntitySpawn
		{
			int32_t eid = 0, x = 0, y = 0, z = 0;
			std::string name;
			uint8_t yaw = 0, pitch = 0;
			uint16_t item = 0;
			if (!readBe32(is, eid) || !readWireString16(is, name) ||
			    !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) ||
			    !readByte(is, yaw) || !readByte(is, pitch) || !readBe16(is, item))
				return nullptr;
			std::vector<uint8_t> meta;
			if (targetProto_ >= 39)
			{
				if (!skipWireMetadata(is, &meta)) return nullptr;
			}
			ByteWriter w;
			w.i32(eid); w.str16BE(truncateUtf8Safe(name, 16)); w.i32(x); w.i32(y); w.i32(z);
			w.u8(yaw); w.u8(pitch); w.u16(item);
			// Java 1.5.2 (proto 61, Packet20): trailing DataWatcher list.
			if (meta.empty()) w.u8(0x7F); else w.bytes(meta);
			pushNative(20, w.buf);
			break;
		}
		case 0x15: // PickupSpawn (< 1.4.6)
		{
			int32_t eid = 0, x = 0, y = 0, z = 0;
			uint16_t id16 = 0, dmg = 0;
			uint8_t cnt = 1, rot = 0, pit = 0, rol = 0;
			if (!readBe32(is, eid) || !readBe16(is, id16) || !readByte(is, cnt) || !readBe16(is, dmg) ||
			    !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) ||
			    !readByte(is, rot) || !readByte(is, pit) || !readByte(is, rol))
				return nullptr;
			// Java 1.5.2 (proto 61) has no Packet21: Packet23(type 2) + watcher slot 10.
			ByteWriter w;
			w.i32(eid); w.u8(2); w.i32(x); w.i32(y); w.i32(z);
			w.i8(0); w.i8(0); w.i32(1);
			w.i16(static_cast<int16_t>((static_cast<int32_t>(static_cast<int8_t>(rot)) * 8000) / 128));
			w.i16(static_cast<int16_t>((static_cast<int32_t>(static_cast<int8_t>(pit)) * 8000) / 128));
			w.i16(static_cast<int16_t>((static_cast<int32_t>(static_cast<int8_t>(rol)) * 8000) / 128));
			pushNative(23, w.buf);
			ByteWriter mw;
			mw.i32(eid);
			mw.u8(static_cast<uint8_t>((5u << 5) | 10u));
			if (static_cast<int16_t>(id16) < 0)
				mw.i16(-1);
			else
			{
				mw.u16(id16); mw.u8(cnt); mw.u16(dmg); mw.i16(-1);
			}
			mw.u8(0x7F);
			pushNative(40, mw.buf);
			break;
		}
		case 0x16: // Collect
		{
			int32_t a = 0, b = 0;
			if (!readBe32(is, a) || !readBe32(is, b)) return nullptr;
			ByteWriter w; w.i32(a); w.i32(b);
			pushNative(22, w.buf);
			break;
		}
		case 0x17: // VehicleSpawn
		{
			int32_t eid = 0, x = 0, y = 0, z = 0, data = 0;
			uint8_t type = 0;
			if (!readBe32(is, eid) || !readByte(is, type) ||
			    !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z))
				return nullptr;
			uint8_t pit = 0, yaw = 0;
			if (targetProto_ >= 61) { if (!readByte(is, pit) || !readByte(is, yaw)) return nullptr; }
			if (!readBe32(is, data)) return nullptr;
			uint16_t vx = 0, vy = 0, vz = 0;
			if (data > 0)
			{
				if (!readBe16(is, vx) || !readBe16(is, vy) || !readBe16(is, vz)) return nullptr;
			}
			// Java 1.5.2 (proto 61, Packet23): pitch/yaw before the thrower; one minecart type
			// with the variant in the data (1.5), falling blocks as type 70 with id | meta << 16.
			// Older servers number those differently (what Legacy29Bridge used to remap).
			uint8_t type61 = type;
			int32_t data61 = data;
			if (targetProto_ < 60 && type == 11) { type61 = 10; data61 = 1; }
			else if (targetProto_ < 60 && type == 12) { type61 = 10; data61 = 2; }
			else if (targetProto_ < 47 && type == 70) data61 = data != 0 ? data : 12;
			else if (targetProto_ < 47 && type == 71) { type61 = 70; data61 = 13; }
			else if (targetProto_ < 47 && type == 74) { type61 = 70; data61 = 122; }
			ByteWriter w; w.i32(eid); w.u8(type61); w.i32(x); w.i32(y); w.i32(z);
			w.u8(pit); w.u8(yaw); w.i32(data61);
			if (data61 > 0) { w.u16(vx); w.u16(vy); w.u16(vz); }
			pushNative(23, w.buf);
			break;
		}
		case 0x18: // MobSpawn
		{
			int32_t eid = 0, x = 0, y = 0, z = 0;
			uint8_t type = 0, yaw = 0, pitch = 0, headYaw = 0;
			if (!readBe32(is, eid) || !readByte(is, type) ||
			    !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) ||
			    !readByte(is, yaw) || !readByte(is, pitch))
				return nullptr;
			if (targetProto_ >= 28) { if (!readByte(is, headYaw)) return nullptr; }
			else headYaw = yaw;
			uint16_t vx = 0, vy = 0, vz = 0;
			if (targetProto_ >= 39)
			{
				if (!readBe16(is, vx) || !readBe16(is, vy) || !readBe16(is, vz)) return nullptr;
			}
			std::vector<uint8_t> meta;
			if (!skipWireMetadata(is, &meta)) return nullptr;
			ByteWriter w;
			w.i32(eid); w.u8(type); w.i32(x); w.i32(y); w.i32(z);
			w.u8(yaw); w.u8(pitch); w.u8(headYaw);
			w.u16(vx); w.u16(vy); w.u16(vz); // Java 1.5.2 (proto 61, Packet24): velocity
			w.bytes(meta);
			pushNative(24, w.buf);
			break;
		}
		case 0x1C: // Velocity
		{
			int32_t eid = 0; uint16_t vx = 0, vy = 0, vz = 0;
			if (!readBe32(is, eid) || !readBe16(is, vx) || !readBe16(is, vy) || !readBe16(is, vz)) return nullptr;
			ByteWriter w; w.i32(eid); w.u16(vx); w.u16(vy); w.u16(vz);
			pushNative(28, w.buf);
			break;
		}
		case 0x1D: // DestroyEntity
		{
			std::vector<int32_t> ids;
			if (targetProto_ >= 39)
			{
				uint8_t cnt = 0;
				if (!readByte(is, cnt)) return nullptr;
				for (uint8_t i = 0; i < cnt; ++i)
				{
					int32_t eid = 0;
					if (!readBe32(is, eid)) return nullptr;
					ids.push_back(eid);
				}
			}
			else
			{
				int32_t eid = 0;
				if (!readBe32(is, eid)) return nullptr;
				ids.push_back(eid);
			}
			appendDestroy61(ids, pending_);
			break;
		}
		case 0x1E: case 0x1F: case 0x20: case 0x21:
		{
			int32_t eid = 0;
			if (!readBe32(is, eid)) return nullptr;
			ByteWriter w; w.i32(eid);
			if (id == 0x1F || id == 0x21)
			{
				uint8_t dx = 0, dy = 0, dz = 0;
				if (!readByte(is, dx) || !readByte(is, dy) || !readByte(is, dz)) return nullptr;
				w.u8(dx); w.u8(dy); w.u8(dz);
			}
			if (id == 0x20 || id == 0x21)
			{
				uint8_t y = 0, p = 0;
				if (!readByte(is, y) || !readByte(is, p)) return nullptr;
				w.u8(y); w.u8(p);
			}
			pushNative(id, w.buf);
			break;
		}
		case 0x22: // EntityTeleport
		{
			int32_t eid = 0, x = 0, y = 0, z = 0; uint8_t yaw = 0, pitch = 0;
			if (!readBe32(is, eid) || !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) ||
			    !readByte(is, yaw) || !readByte(is, pitch)) return nullptr;
			ByteWriter w; w.i32(eid); w.i32(x); w.i32(y); w.i32(z); w.u8(yaw); w.u8(pitch);
			pushNative(34, w.buf);
			break;
		}
		case 0x23:
		{
			int32_t eid = 0; uint8_t hy = 0;
			if (!readBe32(is, eid) || !readByte(is, hy)) return nullptr;
			ByteWriter w; w.i32(eid); w.u8(hy);
			pushNative(35, w.buf);
			break;
		}
		case 0x28: // EntityMetadata
		{
			int32_t eid = 0;
			if (!readBe32(is, eid)) return nullptr;
			std::vector<uint8_t> meta;
			if (!skipWireMetadata(is, &meta)) return nullptr;
			ByteWriter w; w.i32(eid); w.bytes(meta);
			pushNative(40, w.buf);
			break;
		}
		case 0x32: // PreChunk
		{
			int32_t cx = 0, cz = 0; uint8_t mode = 0;
			if (!readBe32(is, cx) || !readBe32(is, cz) || !readByte(is, mode)) return nullptr;
			// Java 1.5.2 (proto 61) has no Packet50: Packet51 creates the column on load, and a
			// groundUp Packet51 with an empty mask unloads it.
			if (mode == 0)
				enqueueChunkUnload61(pending_, cx, cz);
			break;
		}
		case 0x33: // MapChunk
		{
			if (targetProto_ <= 23)
			{
				int32_t x = 0, z = 0, compLen = 0;
				uint16_t ry = 0;
				uint8_t sx = 0, sy = 0, sz = 0;
				if (!readBe32(is, x) || !readBe16(is, ry) || !readBe32(is, z) ||
				    !readByte(is, sx) || !readByte(is, sy) || !readByte(is, sz) ||
				    !readBe32(is, compLen) || compLen <= 0)
					return nullptr;
				std::vector<uint8_t> comp(static_cast<std::size_t>(compLen));
				if (!readExact(is, comp.data(), comp.size())) return nullptr;
				std::vector<uint8_t> raw;
				if (zlibDecompressRaw(comp.data(), comp.size(), 0, raw))
					(void)convertPreAnvilChunk(x, static_cast<int16_t>(ry), z, sx, sy, sz, raw.data(), raw.size());
			}
			else
			{
				int32_t cx = 0, cz = 0, compLen = 0, unused = 0;
				uint8_t gu = 0; uint16_t pri = 0, add = 0;
				if (!readBe32(is, cx) || !readBe32(is, cz) || !readByte(is, gu) ||
				    !readBe16(is, pri) || !readBe16(is, add) || !readBe32(is, compLen))
					return nullptr;
				if (targetProto_ < 39 && !readBe32(is, unused)) return nullptr;
				if (compLen < 0) return nullptr;
				std::vector<uint8_t> comp(static_cast<std::size_t>(compLen));
				if (compLen > 0 && !readExact(is, comp.data(), comp.size())) return nullptr;
				std::vector<uint8_t> raw;
				if (compLen == 0 || zlibDecompressRaw(comp.data(), comp.size(), 0, raw))
				{
					// Protocol <= 29 (1.2.3/1.2.5) always sends all 3 nibble planes even in Nether/End;
					// protocol >= 39 (1.3.2+) omits skylight when dimension != 0.
					const bool sky = (targetProto_ <= 29) ? true : (dimension_.load(std::memory_order_acquire) == 0);
					(void)convertAnvilChunk(cx, cz, gu != 0, pri, add, raw.data(), raw.size(), sky);
				}
			}
			break;
		}
		case 0x34: // MultiBlockChange
		{
			int32_t cx = 0, cz = 0;
			if (!readBe32(is, cx) || !readBe32(is, cz)) return nullptr;
			if (targetProto_ <= 23)
			{
				uint16_t count = 0;
				if (!readBe16(is, count) || count > 4096) return nullptr;
				std::vector<uint16_t> coords(count);
				std::vector<uint8_t> types(count), metas(count);
				for (uint16_t i = 0; i < count; ++i)
					if (!readBe16(is, coords[i])) return nullptr;
				if (count > 0 && (!readExact(is, types.data(), count) || !readExact(is, metas.data(), count)))
					return nullptr;
				ByteWriter w; w.i32(cx); w.i32(cz); w.i16(static_cast<int16_t>(count)); w.i32(static_cast<int32_t>(count) * 4);
				for (uint16_t i = 0; i < count; ++i)
				{
					const uint16_t c = coords[i];
					const int lx = (c >> 12) & 0xF, lz = (c >> 8) & 0xF, ly = c & 0xFF;
					w.u16(static_cast<uint16_t>((lx << 12) | (lz << 8) | ly));
					w.u16(static_cast<uint16_t>((types[i] << 4) | (metas[i] & 0xF)));
				}
				pushNative(52, w.buf);
			}
			else
			{
				uint16_t count = 0; int32_t dataSz = 0;
				if (!readBe16(is, count) || !readBe32(is, dataSz) || dataSz < 0) return nullptr;
				std::vector<uint8_t> rec(static_cast<std::size_t>(dataSz));
				if (dataSz > 0 && !readExact(is, rec.data(), rec.size())) return nullptr;
				ByteWriter w; w.i32(cx); w.i32(cz); w.i16(static_cast<int16_t>(count)); w.i32(dataSz);
				if (targetProto_ >= 39)
				{
					ByteCursor rc(rec.data(), rec.size());
					for (uint16_t i = 0; i < count && rc.left >= 4; ++i)
					{
						w.u16(rc.u16());
						const uint16_t val = rc.u16();
						const MappedBlock mb = mapPreFlatteningBlock((val >> 4) & 0xFFF, val & 0xF);
						w.u16(static_cast<uint16_t>(((mb.id & 0xFFF) << 4) | (mb.meta & 0xF)));
					}
				}
				else
					w.bytes(rec);
				pushNative(52, w.buf);
			}
			break;
		}
		case 0x35: // BlockChange
		{
			int32_t x = 0, z = 0;
			uint8_t y = 0, meta = 0;
			uint16_t bid = 0;
			if (!readBe32(is, x) || !readByte(is, y) || !readBe32(is, z)) return nullptr;
			if (targetProto_ >= 39) { if (!readBe16(is, bid)) return nullptr; }
			else { uint8_t b8 = 0; if (!readByte(is, b8)) return nullptr; bid = b8; }
			if (!readByte(is, meta)) return nullptr;
			const MappedBlock mb = (targetProto_ >= 39)
			    ? mapPreFlatteningBlock(bid, meta)
			    : MappedBlock{bid, meta};
			appendBlockChange61(x, y, z, mb.id, mb.meta, pending_);
			break;
		}
		case 0x38: // MapChunkBulk (1.3.2..1.6.4)
		{
			int16_t count = 0; int32_t compLen = 0; uint8_t sky = 1;
			uint16_t rc = 0;
			if (!readBe16(is, rc) || !readBe32(is, compLen)) return nullptr;
			count = static_cast<int16_t>(rc);
			if (targetProto_ >= 51 && !readByte(is, sky)) return nullptr;
			if (count <= 0 || compLen <= 0) return nullptr;
			std::vector<uint8_t> comp(static_cast<std::size_t>(compLen));
			if (!readExact(is, comp.data(), comp.size())) return nullptr;
			struct BM { int32_t x, z; uint16_t pri, add; };
			std::vector<BM> ms(static_cast<std::size_t>(count));
			for (int16_t i = 0; i < count; ++i)
			{
				if (!readBe32(is, ms[i].x) || !readBe32(is, ms[i].z) ||
				    !readBe16(is, ms[i].pri) || !readBe16(is, ms[i].add))
					return nullptr;
			}
			std::vector<uint8_t> rawAll;
			if (!zlibDecompressRaw(comp.data(), comp.size(), 0, rawAll)) return nullptr;
			std::size_t off = 0;
			for (const auto &m : ms)
			{
				int secC = 0, addC = 0;
				for (int s = 0; s < 16; ++s) { if ((m.pri >> s) & 1) ++secC; if ((m.add >> s) & 1) ++addC; }
				const std::size_t colSz = static_cast<std::size_t>(secC) * (sky ? 10240u : 8192u) +
				                          static_cast<std::size_t>(addC) * 2048u + 256u;
				if (off + colSz > rawAll.size()) break;
				(void)convertAnvilChunk(m.x, m.z, true, m.pri, m.add, rawAll.data() + off, colSz, sky != 0);
				off += colSz;
			}
			break;
		}
		case 0x64: // OpenWindow
		{
			uint8_t wid = 0, type = 0, slots = 0, useTitle = 1;
			std::string title;
			if (!readByte(is, wid) || !readByte(is, type)) return nullptr;
			if (targetProto_ == 14) { if (!readWireUtf8U16(is, title)) return nullptr; }
			else if (!readWireString16(is, title)) return nullptr;
			if (!readByte(is, slots)) return nullptr;
			if (targetProto_ >= 61 && !readByte(is, useTitle)) return nullptr;
			if (type == 11) { int32_t eid = 0; if (!readBe32(is, eid)) return nullptr; }
			if (type > 5) break;
			ByteWriter w; w.u8(wid); w.u8(type); w.str16BE(title.size() > 32 ? title.substr(0, 32) : title); w.u8(slots);
			// Java 1.5.2 (proto 61, Packet100): useProvidedWindowTitle (older servers: false,
			// as the 29 bridge sent it).
			w.u8(targetProto_ >= 61 && useTitle != 0 ? 1 : 0);
			pushNative(100, w.buf);
			break;
		}
		case 0x65:
		{
			uint8_t wid = 0; if (!readByte(is, wid)) return nullptr;
			ByteWriter w; w.u8(wid); pushNative(101, w.buf);
			break;
		}
		case 0x67:
		{
			uint8_t wid = 0; uint16_t slot = 0;
			if (!readByte(is, wid) || !readBe16(is, slot)) return nullptr;
			ByteWriter w; w.u8(wid); w.u16(slot);
			if (!readWireSlot(is, w)) return nullptr;
			pushNative(103, w.buf);
			break;
		}
		case 0x68:
		{
			uint8_t wid = 0; uint16_t count = 0;
			if (!readByte(is, wid) || !readBe16(is, count)) return nullptr;
			ByteWriter w; w.u8(wid); w.u16(count);
			for (uint16_t i = 0; i < count; ++i)
				if (!readWireSlot(is, w)) return nullptr;
			pushNative(104, w.buf);
			break;
		}
		case 0x69:
		{
			uint8_t wid = 0; uint16_t p = 0, v = 0;
			if (!readByte(is, wid) || !readBe16(is, p) || !readBe16(is, v)) return nullptr;
			ByteWriter w; w.u8(wid); w.u16(p); w.u16(v);
			pushNative(105, w.buf);
			break;
		}
		case 0x6A:
		{
			uint8_t wid = 0, acc = 0; uint16_t act = 0;
			if (!readByte(is, wid) || !readBe16(is, act) || !readByte(is, acc)) return nullptr;
			ByteWriter w; w.u8(wid); w.u16(act); w.u8(acc);
			pushNative(106, w.buf);
			break;
		}
		case 0x82:
		{
			int32_t x = 0, z = 0; uint16_t y = 0; std::string l[4];
			if (!readBe32(is, x) || !readBe16(is, y) || !readBe32(is, z)) return nullptr;
			for (int i = 0; i < 4; ++i) if (!readWireString16(is, l[i])) return nullptr;
			ByteWriter w; w.i32(x); w.u16(y); w.i32(z);
			for (int i = 0; i < 4; ++i) w.str16BE(l[i].size() > 15 ? l[i].substr(0, 15) : l[i]);
			pushNative(130, w.buf);
			break;
		}
		case 0xC9: // PlayerInfo
		{
			std::string name; uint8_t on = 0; uint16_t ping = 0;
			if (!readWireString16(is, name) || !readByte(is, on) || !readBe16(is, ping)) return nullptr;
			ByteWriter w; w.str16BE(name); w.u8(on); w.u16(ping);
			pushNative(201, w.buf);
			break;
		}
		case 0xCA: // Abilities
		{
			// Java 1.5.2 (proto 61, Packet202): flags + fly/walk speed bytes (value * 255).
			// 1.3.2-1.5.2 (39..61) send exactly that; floats only came with 1.6 (73+),
			// and 1.2.x sends four booleans.
			auto speedByte = [](float v) -> int8_t {
				const int s = static_cast<int>(v * 255.0f);
				return static_cast<int8_t>(s < -128 ? -128 : (s > 127 ? 127 : s));
			};
			ByteWriter w;
			if (targetProto_ >= 73)
			{
				uint8_t fl = 0; float fs = 0, ws = 0;
				if (!readByte(is, fl) || !readBeF32(is, fs) || !readBeF32(is, ws)) return nullptr;
				w.u8(fl & 0x0F); w.i8(speedByte(fs)); w.i8(speedByte(ws));
			}
			else if (targetProto_ >= 39)
			{
				uint8_t fl = 0, fs = 0, ws = 0;
				if (!readByte(is, fl) || !readByte(is, fs) || !readByte(is, ws)) return nullptr;
				w.u8(fl & 0x0F); w.u8(fs); w.u8(ws);
			}
			else
			{
				uint8_t a = 0, b = 0, c = 0, d = 0;
				if (!readByte(is, a) || !readByte(is, b) || !readByte(is, c) || !readByte(is, d)) return nullptr;
				w.u8(static_cast<uint8_t>((a ? 1 : 0) | (b ? 2 : 0) | (c ? 4 : 0) | (d ? 8 : 0)));
				w.i8(12); // 0.05 * 255
				w.i8(25); // 0.1 * 255
			}
			pushNative(202, w.buf);
			break;
		}
		case 0xFA: // PluginMessage
		{
			std::string ch; uint16_t ln = 0;
			if (!readWireString16(is, ch) || !readBe16(is, ln)) return nullptr;
			std::vector<uint8_t> d(ln);
			if (ln > 0 && !readExact(is, d.data(), d.size())) return nullptr;
			break;
		}
		case 0xFF:
		{
			std::string msg;
			if (readWireString16(is, msg))
				pushKick(msg);
			break;
		}
		default:
		{
			// Never call Packet::readPacket() directly on pre-61 streams: Packet wire formats
			// are now protocol 61, so reading 1.2.3/1.2.5 (28/29) bytes with Packet::readPacket
			// desyncs on Packet54/60/61/107/131/132. Parse every remaining S->C packet in its
			// source protocol wire format and re-encode them as protocol 61.
			// Re-encoded as protocol 61 below; the 28/29-only gating is the set of packets
			// the 29 bridge used to accept, kept as-is to not widen what older servers send.
			const bool forward29 = (targetProto_ == 28 || targetProto_ == 29);
			switch (id)
			{
			case 0x10:
			{
				uint16_t sl = 0;
				if (!readBe16(is, sl)) return nullptr;
				if (forward29) { ByteWriter w; w.u16(sl); pushNative(16, w.buf); }
				break;
			}
			case 0x11:
			{
				int32_t e = 0, x = 0, z = 0; uint8_t m = 0, y = 0;
				if (!readBe32(is, e) || !readByte(is, m) || !readBe32(is, x) || !readByte(is, y) || !readBe32(is, z))
					return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(m); w.i32(x); w.u8(y); w.i32(z); pushNative(17, w.buf); }
				break;
			}
			case 0x12:
			{
				int32_t e = 0; uint8_t a = 0;
				if (!readBe32(is, e) || !readByte(is, a)) return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(a); pushNative(18, w.buf); }
				break;
			}
			case 0x19:
			{
				int32_t e = 0, x = 0, y = 0, z = 0, d = 0; std::string t;
				if (!readBe32(is, e) || !readWireString16(is, t) || !readBe32(is, x) ||
				    !readBe32(is, y) || !readBe32(is, z) || !readBe32(is, d))
					return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.str16BE(t); w.i32(x); w.i32(y); w.i32(z); w.i32(d); pushNative(25, w.buf); }
				break;
			}
			case 0x1A:
			{
				int32_t e = 0, x = 0, y = 0, z = 0; uint16_t cnt = 0;
				if (!readBe32(is, e) || !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) || !readBe16(is, cnt))
					return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.i32(x); w.i32(y); w.i32(z); w.u16(cnt); pushNative(26, w.buf); }
				break;
			}
			case 0x26:
			{
				int32_t e = 0; uint8_t s = 0;
				if (!readBe32(is, e) || !readByte(is, s)) return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(s); pushNative(38, w.buf); }
				break;
			}
			case 0x27:
			{
				int32_t a = 0, b = 0; uint8_t l = 0;
				if (!readBe32(is, a) || !readBe32(is, b)) return nullptr;
				if (targetProto_ >= 78 && !readByte(is, l)) return nullptr;
				if (forward29) { ByteWriter w; w.i32(a); w.i32(b); pushNative(39, w.buf); }
				break;
			}
			case 0x29:
			{
				int32_t e = 0; uint8_t f = 0, a = 0; uint16_t d = 0;
				if (!readBe32(is, e) || !readByte(is, f) || !readByte(is, a) || !readBe16(is, d)) return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(f); w.u8(a); w.u16(d); pushNative(41, w.buf); }
				break;
			}
			case 0x2A:
			{
				int32_t e = 0; uint8_t f = 0;
				if (!readBe32(is, e) || !readByte(is, f)) return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(f); pushNative(42, w.buf); }
				break;
			}
			case 0x2B:
			{
				float e = 0; uint16_t l = 0, t = 0;
				if (!readBeF32(is, e) || !readBe16(is, l) || !readBe16(is, t)) return nullptr;
				if (forward29) { ByteWriter w; w.f32(e); w.u16(l); w.u16(t); pushNative(43, w.buf); }
				break;
			}
			case 0x2C:
			{
				int32_t e = 0, cnt = 0;
				if (!readBe32(is, e) || !readBe32(is, cnt) || cnt < 0 || cnt > 512) return nullptr;
				for (int32_t i = 0; i < cnt; ++i)
				{
					std::string k; double v = 0;
					if (!readWireString16(is, k) || !readBeF64(is, v)) return nullptr;
					if (targetProto_ >= 78)
					{
						uint16_t mc = 0;
						if (!readBe16(is, mc)) return nullptr;
						const int16_t mcnt = static_cast<int16_t>(mc);
						if (mcnt < 0 || mcnt > 512) return nullptr;
						for (int16_t j = 0; j < mcnt; ++j)
						{
							int64_t a = 0, b = 0; double amt = 0; uint8_t op = 0;
							if (!readBe64(is, a) || !readBe64(is, b) || !readBeF64(is, amt) || !readByte(is, op))
								return nullptr;
						}
					}
				}
				break;
			}
			case 0x36: // PlayNoteBlock (28/29 has no trailing blockId short)
			{
				int32_t x = 0, z = 0; uint16_t y = 0, b = 0; uint8_t a = 0, c = 0;
				if (!readBe32(is, x) || !readBe16(is, y) || !readBe32(is, z) || !readByte(is, a) || !readByte(is, c))
					return nullptr;
				if (targetProto_ >= 39 && !readBe16(is, b)) return nullptr;
				// Java 1.5.2 (proto 61, Packet54): trailing block id short.
				if (forward29) { ByteWriter w; w.i32(x); w.u16(y); w.i32(z); w.u8(a); w.u8(c); w.u16(b); pushNative(54, w.buf); }
				break;
			}
			case 0x37:
			{
				int32_t e = 0, x = 0, y = 0, z = 0; uint8_t d = 0;
				if (!readBe32(is, e) || !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z) || !readByte(is, d))
					return nullptr;
				break;
			}
			case 0x3C: // Explosion (28/29 has no trailing 3 player velocity floats)
			{
				double ex = 0, ey = 0, ez = 0; float rad = 0; int32_t cnt = 0;
				if (!readBeF64(is, ex) || !readBeF64(is, ey) || !readBeF64(is, ez) ||
				    !readBeF32(is, rad) || !readBe32(is, cnt) || cnt < 0 || cnt > 65536)
					return nullptr;
				std::vector<uint8_t> recs(static_cast<std::size_t>(cnt) * 3u);
				if (!recs.empty() && !readExact(is, recs.data(), recs.size())) return nullptr;
				float vx = 0, vy = 0, vz = 0;
				if (targetProto_ >= 39)
				{
					if (!readBeF32(is, vx) || !readBeF32(is, vy) || !readBeF32(is, vz)) return nullptr;
				}
				ByteWriter w;
				w.f64(ex); w.f64(ey); w.f64(ez); w.f32(rad); w.i32(cnt);
				if (!recs.empty()) w.bytes(recs);
				w.f32(vx); w.f32(vy); w.f32(vz); // Java 1.5.2 (proto 61, Packet60): knockback
				pushNative(60, w.buf);
				break;
			}
			case 0x3D: // DoorChange / AuxSFX (28/29 has no trailing disableRelativeVolume bool)
			{
				int32_t e = 0, x = 0, z = 0, d = 0; uint8_t y = 0, s = 0;
				if (!readBe32(is, e) || !readBe32(is, x) || !readByte(is, y) || !readBe32(is, z) || !readBe32(is, d))
					return nullptr;
				if (targetProto_ >= 61 && !readByte(is, s)) return nullptr;
				ByteWriter w;
				w.i32(e); w.i32(x); w.u8(y); w.i32(z); w.i32(d);
				w.u8(s); // Java 1.5.2 (proto 61, Packet61): disableRelativeVolume
				pushNative(61, w.buf);
				break;
			}
			case 0x3E:
			{
				std::string s; int32_t x = 0, y = 0, z = 0; float v = 0; uint8_t p = 0;
				if (!readWireString16(is, s) || !readBe32(is, x) || !readBe32(is, y) ||
				    !readBe32(is, z) || !readBeF32(is, v) || !readByte(is, p))
					return nullptr;
				break;
			}
			case 0x3F:
			{
				std::string s; float x = 0, y = 0, z = 0, ox = 0, oy = 0, oz = 0, sp = 0; int32_t cnt = 0;
				if (!readWireString16(is, s) || !readBeF32(is, x) || !readBeF32(is, y) || !readBeF32(is, z) ||
				    !readBeF32(is, ox) || !readBeF32(is, oy) || !readBeF32(is, oz) ||
				    !readBeF32(is, sp) || !readBe32(is, cnt))
					return nullptr;
				break;
			}
			case 0x46:
			{
				uint8_t r = 0, m = 0;
				if (!readByte(is, r)) return nullptr;
				if (targetProto_ >= 17 && !readByte(is, m)) return nullptr;
				if (forward29) { ByteWriter w; w.u8(r); w.u8(m); pushNative(70, w.buf); }
				break;
			}
			case 0x47:
			{
				int32_t e = 0, x = 0, y = 0, z = 0; uint8_t t = 0;
				if (!readBe32(is, e) || !readByte(is, t) || !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z))
					return nullptr;
				if (forward29) { ByteWriter w; w.i32(e); w.u8(t); w.i32(x); w.i32(y); w.i32(z); pushNative(71, w.buf); }
				break;
			}
			case 0x6B: // CreativeSetSlot (slot + ItemStack in source protocol wire format)
			{
				uint16_t slot = 0;
				if (!readBe16(is, slot)) return nullptr;
				ByteWriter w; w.u16(slot);
				if (!readWireSlot(is, w)) return nullptr;
				pushNative(107, w.buf);
				break;
			}
			case 0x83: // MapData (28/29 uses u8 data length; >=61 uses u16)
			{
				uint16_t t = 0, m = 0, dlen = 0;
				if (!readBe16(is, t) || !readBe16(is, m)) return nullptr;
				if (targetProto_ >= 61)
				{
					if (!readBe16(is, dlen)) return nullptr;
				}
				else
				{
					uint8_t b = 0;
					if (!readByte(is, b)) return nullptr;
					dlen = b;
				}
				std::vector<uint8_t> d(dlen);
				if (dlen > 0 && !readExact(is, d.data(), d.size())) return nullptr;
				if (forward29 && dlen <= 255)
				{
					// Java 1.5.2 (proto 61, Packet131): u16 data length.
					ByteWriter w;
					w.u16(t); w.u16(m); w.u16(dlen);
					if (dlen > 0) w.bytes(d);
					pushNative(131, w.buf);
				}
				break;
			}
			case 0x84: // TileEntityData (28/29 uses 3 ints; >=39 uses NBT)
			{
				int32_t x = 0, z = 0; uint16_t y = 0, nl = 0; uint8_t act = 0;
				if (!readBe32(is, x) || !readBe16(is, y) || !readBe32(is, z) || !readByte(is, act)) return nullptr;
				if (targetProto_ >= 39)
				{
					if (!readBe16(is, nl)) return nullptr;
					std::vector<uint8_t> d(static_cast<int16_t>(nl) > 0 ? nl : 0);
					if (!d.empty() && !readExact(is, d.data(), d.size())) return nullptr;
				}
				else
				{
					int32_t c1 = 0, c2 = 0, c3 = 0;
					if (!readBe32(is, c1) || !readBe32(is, c2) || !readBe32(is, c3)) return nullptr;
					if (forward29)
					{
						// Java 1.5.2 (proto 61, Packet132): an NBT compound instead of three ints;
						// for a mob spawner (action 1) c1 is the numeric entity id.
						ByteWriter w;
						w.i32(x); w.u16(y); w.i32(z); w.u8(act);
						const jstring mobName =
						    act == 1 ? EntityList::getStringFromID(static_cast<int_t>(c1)) : jstring();
						if (!mobName.empty())
						{
							NBTTagCompound tag;
							tag.setString("EntityId", mobName);
							tag.setInteger("x", x);
							tag.setInteger("y", static_cast<int16_t>(y));
							tag.setInteger("z", z);
							std::ostringstream nbtOs(std::ios::binary);
							Packet::writeNBTTagCompound(&tag, nbtOs);
							const std::string nbt = nbtOs.str();
							w.bytes(reinterpret_cast<const uint8_t *>(nbt.data()), nbt.size());
						}
						else
						{
							w.i16(-1);
						}
						pushNative(132, w.buf);
					}
				}
				break;
			}
			case 0x85:
			{
				uint8_t u = 0; int32_t x = 0, y = 0, z = 0;
				if (!readByte(is, u) || !readBe32(is, x) || !readBe32(is, y) || !readBe32(is, z)) return nullptr;
				break;
			}
			case 0xC8:
			{
				int32_t s = 0;
				if (!readBe32(is, s)) return nullptr;
				if (targetProto_ >= 78)
				{
					int32_t a = 0;
					if (!readBe32(is, a)) return nullptr;
				}
				else
				{
					uint8_t a = 0;
					if (!readByte(is, a)) return nullptr;
					if (forward29) { ByteWriter w; w.i32(s); w.u8(a); pushNative(200, w.buf); }
				}
				break;
			}
			case 0xCB: { std::string s; if (!readWireString16(is, s)) return nullptr; break; }
			case 0xCE: { std::string a, b; uint8_t m = 0; if (!readWireString16(is, a) || !readWireString16(is, b) || !readByte(is, m)) return nullptr; break; }
			case 0xCF: { std::string a, b; uint8_t act = 0; int32_t v = 0; if (!readWireString16(is, a) || !readByte(is, act)) return nullptr; if (act != 1) { if (!readWireString16(is, b) || !readBe32(is, v)) return nullptr; } break; }
			case 0xD0: { uint8_t p = 0; std::string n; if (!readByte(is, p) || !readWireString16(is, n)) return nullptr; break; }
			case 0xD1: { std::string n; uint8_t m = 0; if (!readWireString16(is, n) || !readByte(is, m)) return nullptr; if (m == 0 || m == 2) { std::string d, p, s; uint8_t ff = 0; if (!readWireString16(is, d) || !readWireString16(is, p) || !readWireString16(is, s) || !readByte(is, ff)) return nullptr; } if (m == 0 || m == 3 || m == 4) { uint16_t cnt = 0; if (!readBe16(is, cnt)) return nullptr; for (uint16_t i = 0; i < cnt; ++i) { std::string pl; if (!readWireString16(is, pl)) return nullptr; } } break; }
			default:
				return nullptr;
			}
			break;
		}
		}
	}

	if (pending_.empty())
		return nullptr;
	auto front = std::move(pending_.front());
	pending_.pop_front();
	return front;
}

void PreNettyLegacyAdapter::writeTranslated(Packet *packet, std::ostream &os)
{
	if (packet == nullptr)
		return;
	const int pid = packet->getPacketId();
	if (stage_.load(std::memory_order_acquire) == static_cast<int>(Stage::Idle) && pid == 2)
	{
		// Java 1.5.2 (proto 61): the username comes straight from Packet2ClientProtocol.
		std::string nameHost = static_cast<Packet2ClientProtocol *>(packet)->username;
		const std::size_t semi = nameHost.find(';');
		username_ = (semi != std::string::npos) ? nameHost.substr(0, semi) : nameHost;
		if (username_.empty())
			username_ = "Player";

		ByteWriter w;
		if (targetProto_ >= 39) // 1.3.2..1.6.4 ClientProtocol
		{
			w.u8(0x02);
			w.u8(static_cast<uint8_t>(targetProto_));
			w.str16BE(username_);
			w.str16BE(host_);
			w.i32(port_);
			stage_.store(static_cast<int>(Stage::KeyExchange), std::memory_order_release);
		}
		else
		{
			// <= 1.2.3 Handshake sends "user;host:port" (b1.8..1.2.3) or "user" (b1.7.3)
			w.u8(0x02);
			w.str16BE(targetProto_ >= 17
			              ? (username_ + ";" + host_ + ":" + std::to_string(port_))
			              : username_);
			stage_.store(static_cast<int>(Stage::Handshake), std::memory_order_release);
		}
		os.write(reinterpret_cast<const char *>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
		os.flush();
		return;
	}

	// Proto-61 only: tab-complete, client info, shared key (our login exchange is our own).
	if (pid == 203 || pid == 204 || pid == 252)
		return;
	const int clientCommand =
	    pid == 205 ? static_cast<Packet205ClientCommand *>(packet)->forceRespawn : -1;

	// Packet205(0) is the 1.5.2 client's "login ready" after our synthetic Packet252: send
	// this server's own login (1.3+ ClientStatuses(0) or the old Packet1Login).
	if (clientCommand == 0)
	{
		if (stage_.load(std::memory_order_acquire) == static_cast<int>(Stage::Play))
			return;
		ByteWriter w;
		if (targetProto_ >= 39)
		{
			// 1.3.2..1.6.4 uses 0xCD ClientStatuses(0) after AES activation!
			w.u8(0xCD);
			w.u8(0);
		}
		else if (targetProto_ == 14)
		{
			w.u8(0x01);
			w.i32(targetProto_);
			w.str16BE(username_);
			w.i64(0);
			w.i8(0);
		}
		else if (targetProto_ <= 23)
		{
			w.u8(0x01);
			w.i32(targetProto_);
			w.str16BE(username_);
			w.i64(0);
			if (targetProto_ == 23) w.str16BE("default");
			w.i32(0); w.i8(0); w.u8(0); w.u8(0); w.u8(0);
		}
		else // 28
		{
			w.u8(0x01);
			w.i32(targetProto_);
			w.str16BE(username_);
			w.str16BE("default");
			w.i32(0); w.i32(0); w.u8(0); w.u8(0); w.u8(0);
		}
		os.write(reinterpret_cast<const char *>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
		os.flush();
		return;
	}

	// Packet205(1) respawns: 1.3+ servers take it as is; older ones only know Packet9.
	if (clientCommand == 1 && targetProto_ >= 39)
	{
		ByteWriter w; w.u8(0xCD); w.u8(1);
		os.write(reinterpret_cast<const char *>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
		return;
	}
	if (clientCommand >= 0 && clientCommand != 1)
		return;

	// 1.3.2+ (39..78) servers share 1.5.2's Packet15 cursor bytes and always-present item
	// NBT, so they get the 61 bytes; pre-1.3 servers really speak 28/29, so their packets
	// still go through the 29 encoder (Packet205(1) becomes Packet9 there).
	std::vector<uint8_t> wire;
	const bool encoded = targetProto_ >= 39 ? encodePacket61ToWire61Bytes(packet, wire)
	                                        : encodePacket61ToWire29Bytes(packet, wire, targetProto_);
	if (!encoded || wire.empty())
		return;
	const uint8_t id = wire[0];
	const uint8_t *payload = wire.data() + 1;
	const std::size_t len = wire.size() - 1;
	ByteCursor c(payload, len);

	if (id == 202 && targetProto_ >= 73)
	{
		// 1.6 took the speeds as floats; 1.3-1.5.2 use the same bytes as protocol 61.
		const uint8_t fl = static_cast<uint8_t>(c.u8() & 0x0F);
		const int8_t fly = c.i8();
		const int8_t walk = c.i8();
		ByteWriter w; w.u8(0xCA); w.u8(fl);
		w.f32(static_cast<float>(fly) / 255.0f); w.f32(static_cast<float>(walk) / 255.0f);
		os.write(reinterpret_cast<const char *>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
		return;
	}

	if (id == 102 && targetProto_ >= 39 && targetProto_ < 60 && wire.size() > 7)
	{
		// Before 1.5 (60) the byte after the action was a shift flag, not a click mode.
		wire[7] = wire[7] == 1 ? 1 : 0;
	}

	if (id == 102 && targetProto_ < 22)
	{
		// Pre-1.0 window clicks carry no item NBT
		ByteWriter w;
		w.u8(102); w.i8(c.i8()); w.i16(c.i16()); w.i8(c.i8()); w.i16(c.i16());
		if (targetProto_ >= 17) w.u8(c.u8()); else (void)c.u8();
		const int16_t sid = c.i16();
		w.i16(sid);
		if (sid >= 0) { w.u8(c.u8()); w.i16(c.i16()); }
		os.write(reinterpret_cast<const char *>(w.buf.data()), static_cast<std::streamsize>(w.buf.size()));
		return;
	}

	// The remaining Play C->S packets (KeepAlive 0, Chat 3, Interact 7, Respawn 9, Flying
	// 10..13, Dig 14, Place 15, HeldItem 16, Swing 18, EntityAction 19, CloseWindow 101,
	// Transaction 106, CreativeSlot 107, Enchant 108, Sign 130) are already in the server's
	// layout (29 bytes for pre-1.3, 61 bytes for 1.3+).
	os.write(reinterpret_cast<const char *>(wire.data()), static_cast<std::streamsize>(wire.size()));
}

} // namespace protocol
