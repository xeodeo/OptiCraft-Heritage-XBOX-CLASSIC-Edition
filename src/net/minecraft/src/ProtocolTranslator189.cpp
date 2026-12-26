// ProtocolTranslator189 core -- see the header for the design contract.
// Ported from the verified proxy/*.py MVP (selftest 37/37); the three bugs
// the selftest caught there (Position Y/Z layout, groundUp biome split,
// 0x35 size) are already correct here.

#include "ProtocolTranslator189.h"

#include <cstdio>
#include <cstring>

#include "AuthJson.h"
#include "platform/Log.h"
#include "protocol/HorseWire.h"
#include "protocol/PreFlatteningMappings.h"
#include "protocol/WireCodec.h"
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace translator189
{
namespace
{

void appendU16be(Writer &w, uint16_t v)
{
	w.u8(static_cast<uint8_t>(v >> 8));
	w.u8(static_cast<uint8_t>(v & 0xFF));
}

// Decode one UTF-16BE unit; advances *p. Returns the code point and sets
// *units to 1 or 2 (surrogate pair).
uint32_t decodeUtf16Unit(const uint8_t *&p, std::size_t &left, int &units)
{
	const uint16_t hi = static_cast<uint16_t>((p[0] << 8) | p[1]);
	p += 2;
	left -= 2;
	units = 1;
	if (hi >= 0xD800 && hi <= 0xDBFF && left >= 2)
	{
		const uint16_t lo = static_cast<uint16_t>((p[0] << 8) | p[1]);
		if (lo >= 0xDC00 && lo <= 0xDFFF)
		{
			p += 2;
			left -= 2;
			units = 2;
			return 0x10000u + ((static_cast<uint32_t>(hi) - 0xD800u) << 10) +
			       (static_cast<uint32_t>(lo) - 0xDC00u);
		}
	}
	return hi;
}

void encodeUtf8(Writer &w, uint32_t cp)
{
	if (cp < 0x80)
		w.u8(static_cast<uint8_t>(cp));
	else if (cp < 0x800)
	{
		w.u8(static_cast<uint8_t>(0xC0 | (cp >> 6)));
		w.u8(static_cast<uint8_t>(0x80 | (cp & 0x3F)));
	}
	else if (cp < 0x10000)
	{
		w.u8(static_cast<uint8_t>(0xE0 | (cp >> 12)));
		w.u8(static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F)));
		w.u8(static_cast<uint8_t>(0x80 | (cp & 0x3F)));
	}
	else
	{
		w.u8(static_cast<uint8_t>(0xF0 | (cp >> 18)));
		w.u8(static_cast<uint8_t>(0x80 | ((cp >> 12) & 0x3F)));
		w.u8(static_cast<uint8_t>(0x80 | ((cp >> 6) & 0x3F)));
		w.u8(static_cast<uint8_t>(0x80 | (cp & 0x3F)));
	}
}

void encodeUtf16be(Writer &w, uint32_t cp)
{
	if (cp < 0x10000)
	{
		appendU16be(w, static_cast<uint16_t>(cp));
	}
	else
	{
		cp -= 0x10000u;
		appendU16be(w, static_cast<uint16_t>(0xD800 + (cp >> 10)));
		appendU16be(w, static_cast<uint16_t>(0xDC00 + (cp & 0x3FF)));
	}
}

// Length of one UTF-8 code point starting at lead byte (0 on invalid).
std::size_t utf8PointLen(uint8_t lead)
{
	if (lead < 0x80)
		return 1;
	if ((lead & 0xE0) == 0xC0)
		return 2;
	if ((lead & 0xF0) == 0xE0)
		return 3;
	if ((lead & 0xF8) == 0xF0)
		return 4;
	return 0;
}

uint32_t decodeUtf8Point(const uint8_t *p, std::size_t len)
{
	if (len == 1)
		return p[0];
	if (len == 2)
		return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
	if (len == 3)
		return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	return ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
	       ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
}

void framePlain189(uint32_t id, const std::vector<uint8_t> &payload,
                   std::vector<uint8_t> &frame)
{
	Writer body;
	body.varint(id);
	body.raw(payload);
	Writer out;
	out.varint(static_cast<uint32_t>(body.b.size()));
	out.raw(body.b);
	frame = std::move(out.b);
}

// 1.2.5 entity-action -> 1.8 entity-action.
bool mapEntityAction(uint8_t in, uint32_t &out)
{
	switch (in)
	{
	case 1:
		out = 0;
		return true;
	case 2:
		out = 1;
		return true;
	case 3:
		out = 2;
		return true;
	case 4:
		out = 3;
		return true;
	case 5:
		out = 4;
		return true;
	default:
		return false;
	}
}

} // namespace

// -- Cursor ---------------------------------------------------------------

uint8_t Cursor::u8()
{
	if (left < 1)
	{
		ok = false;
		return 0;
	}
	const uint8_t v = *p;
	++p;
	--left;
	return v;
}

int8_t Cursor::i8()
{
	return static_cast<int8_t>(u8());
}

uint16_t Cursor::u16()
{
	if (left < 2)
	{
		ok = false;
		return 0;
	}
	const uint16_t v = static_cast<uint16_t>((p[0] << 8) | p[1]);
	p += 2;
	left -= 2;
	return v;
}

int16_t Cursor::i16()
{
	return static_cast<int16_t>(u16());
}

int32_t Cursor::i32()
{
	if (left < 4)
	{
		ok = false;
		return 0;
	}
	const int32_t v = static_cast<int32_t>((p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]);
	p += 4;
	left -= 4;
	return v;
}

int64_t Cursor::i64()
{
	if (left < 8)
	{
		ok = false;
		return 0;
	}
	int64_t v = 0;
	for (int i = 0; i < 8; i++)
		v = (v << 8) | p[i];
	p += 8;
	left -= 8;
	return v;
}

float Cursor::f32()
{
	const int32_t bits = i32();
	float v = 0.0f;
	std::memcpy(&v, &bits, 4);
	return v;
}

double Cursor::f64()
{
	const int64_t bits = i64();
	double v = 0.0;
	std::memcpy(&v, &bits, 8);
	return v;
}

uint32_t Cursor::varint()
{
	uint32_t value = 0;
	for (int i = 0; i < 5; i++)
	{
		const uint8_t b = u8();
		if (!ok)
			return 0;
		value |= static_cast<uint32_t>(b & 0x7F) << (7 * i);
		if (!(b & 0x80))
			return value;
	}
	ok = false;
	return 0;
}

int32_t Cursor::svarint()
{
	return static_cast<int32_t>(varint());
}

std::string Cursor::str125(std::size_t maxChars)
{
	const int16_t n = i16();
	if (!ok || n < 0 || static_cast<std::size_t>(n) > maxChars)
	{
		ok = false;
		return "";
	}
	if (left < static_cast<std::size_t>(n) * 2)
	{
		ok = false;
		return "";
	}
	Writer w;
	int units = 0;
	while (units < n)
	{
		if (left < 2)
		{
			ok = false;
			return "";
		}
		int got = 1;
		const uint32_t cp = decodeUtf16Unit(p, left, got);
		units += got;
		if (units > n)
		{
			ok = false;
			return "";
		}
		encodeUtf8(w, cp);
	}
	return std::string(w.b.begin(), w.b.end());
}

std::string Cursor::str189()
{
	const uint32_t n = varint();
	if (!ok || n > left)
	{
		ok = false;
		return "";
	}
	std::string s(reinterpret_cast<const char *>(p), n);
	p += n;
	left -= n;
	return s;
}

void Cursor::skip(std::size_t n)
{
	if (left < n)
	{
		ok = false;
		return;
	}
	p += n;
	left -= n;
}

// -- Writer ---------------------------------------------------------------

void Writer::u8(uint8_t v)
{
	b.push_back(v);
}

void Writer::i8(int8_t v)
{
	b.push_back(static_cast<uint8_t>(v));
}

void Writer::u16(uint16_t v)
{
	appendU16be(*this, v);
}

void Writer::i16(int16_t v)
{
	appendU16be(*this, static_cast<uint16_t>(v));
}

void Writer::i32(int32_t v)
{
	const uint32_t u = static_cast<uint32_t>(v);
	u8(static_cast<uint8_t>(u >> 24));
	u8(static_cast<uint8_t>((u >> 16) & 0xFF));
	u8(static_cast<uint8_t>((u >> 8) & 0xFF));
	u8(static_cast<uint8_t>(u & 0xFF));
}

void Writer::i64(int64_t v)
{
	const uint64_t u = static_cast<uint64_t>(v);
	for (int i = 7; i >= 0; i--)
		u8(static_cast<uint8_t>((u >> (8 * i)) & 0xFF));
}

void Writer::f32(float v)
{
	int32_t bits = 0;
	std::memcpy(&bits, &v, 4);
	i32(bits);
}

void Writer::f64(double v)
{
	int64_t bits = 0;
	std::memcpy(&bits, &v, 8);
	i64(bits);
}

void Writer::varint(uint32_t v)
{
	while (true)
	{
		const uint8_t chunk = static_cast<uint8_t>(v & 0x7F);
		v >>= 7;
		if (v)
			u8(static_cast<uint8_t>(chunk | 0x80));
		else
		{
			u8(chunk);
			return;
		}
	}
}

void Writer::raw(const uint8_t *data, std::size_t len)
{
	b.insert(b.end(), data, data + len);
}

void Writer::raw(const std::vector<uint8_t> &v)
{
	b.insert(b.end(), v.begin(), v.end());
}

void Writer::str125(const std::string &utf8, std::size_t maxChars)
{
	// First pass: count UTF-16 units so the length prefix is exact, then
	// emit at most maxChars units without splitting a surrogate pair.
	const uint8_t *p = reinterpret_cast<const uint8_t *>(utf8.data());
	std::size_t left = utf8.size();
	std::size_t units = 0;
	while (left > 0 && units < maxChars)
	{
		const std::size_t len = utf8PointLen(*p);
		if (len == 0 || len > left)
			break;
		const uint32_t cp = decodeUtf8Point(p, len);
		const std::size_t need = cp < 0x10000 ? 1 : 2;
		if (units + need > maxChars)
			break;
		units += need;
		p += len;
		left -= len;
	}
	i16(static_cast<int16_t>(units));
	p = reinterpret_cast<const uint8_t *>(utf8.data());
	left = utf8.size();
	std::size_t done = 0;
	while (left > 0 && done < units)
	{
		const std::size_t len = utf8PointLen(*p);
		if (len == 0 || len > left)
			break;
		const uint32_t cp = decodeUtf8Point(p, len);
		const std::size_t need = cp < 0x10000 ? 1 : 2;
		if (done + need > units)
			break;
		encodeUtf16be(*this, cp);
		done += need;
		p += len;
		left -= len;
	}
}

void Writer::str189(const std::string &utf8)
{
	varint(static_cast<uint32_t>(utf8.size()));
	raw(reinterpret_cast<const uint8_t *>(utf8.data()), utf8.size());
}

// -- Position / chat / misc -------------------------------------------------

int64_t encodePosition(int32_t x, int32_t y, int32_t z)
{
	const uint64_t ux = static_cast<uint32_t>(x) & 0x3FFFFFFu;
	const uint64_t uy = static_cast<uint32_t>(y) & 0xFFFu;
	const uint64_t uz = static_cast<uint32_t>(z) & 0x3FFFFFFu;
	return static_cast<int64_t>((ux << 38) | (uy << 26) | uz);
}

void decodePosition(int64_t v, int32_t &x, int32_t &y, int32_t &z)
{
	const uint64_t u = static_cast<uint64_t>(v);
	int64_t sx = static_cast<int64_t>((u >> 38) & 0x3FFFFFFu);
	int64_t sy = static_cast<int64_t>((u >> 26) & 0xFFFu);
	int64_t sz = static_cast<int64_t>(u & 0x3FFFFFFu);
	if (sx >= (1 << 25))
		sx -= (1 << 26);
	if (sy >= (1 << 11))
		sy -= (1 << 12);
	if (sz >= (1 << 25))
		sz -= (1 << 26);
	x = static_cast<int32_t>(sx);
	y = static_cast<int32_t>(sy);
	z = static_cast<int32_t>(sz);
}

std::string chatToText(const std::string &json)
{
	return protocol::chatJsonToLegacy(json);
}

std::string sanitizeMotd(const std::string &text)
{
	std::string out;
	const uint8_t *p = reinterpret_cast<const uint8_t *>(text.data());
	std::size_t left = text.size();
	while (left > 0)
	{
		const std::size_t len = utf8PointLen(*p);
		if (len == 0 || len > left)
			break;
		const uint32_t cp = decodeUtf8Point(p, len);
		if (cp != '\n' && cp != '\r')
		{
			Writer w;
			encodeUtf8(w, cp);
			out.append(w.b.begin(), w.b.end());
		}
		p += len;
		left -= len;
	}
	return out;
}

std::string truncateUtf8(const std::string &text, std::size_t maxCodePoints)
{
	const uint8_t *p = reinterpret_cast<const uint8_t *>(text.data());
	std::size_t left = text.size();
	std::size_t count = 0;
	std::size_t bytes = 0;
	while (left > 0 && count < maxCodePoints)
	{
		const std::size_t len = utf8PointLen(*p);
		if (len == 0 || len > left)
			break;
		p += len;
		left -= len;
		bytes += len;
		count++;
	}
	return text.substr(0, bytes);
}

// -- NBT skip -----------------------------------------------------------------
//
// Returns the length of one TAG_Compound blob (0x00 leading byte = empty,
// length 1). Mirrors proxy/proto189.py's structural skipper: no full NBT
// model, just enough to find the blob end for slot conversion.

namespace
{

bool nbtCompoundEnd(const uint8_t *d, std::size_t len, std::size_t &off);
bool nbtPayloadEnd(const uint8_t *d, std::size_t len, std::size_t &off, uint8_t tag);
bool nbtListItemEnd(const uint8_t *d, std::size_t len, std::size_t &off, uint8_t tag);

bool need(const uint8_t *d, std::size_t len, std::size_t off, std::size_t n)
{
	(void)d;
	return off + n <= len;
}

int32_t peekI32(const uint8_t *d, std::size_t off)
{
	return static_cast<int32_t>((d[off] << 24) | (d[off + 1] << 16) |
	                            (d[off + 2] << 8) | d[off + 3]);
}

bool nbtPayloadEnd(const uint8_t *d, std::size_t len, std::size_t &off, uint8_t tag)
{
	switch (tag)
	{
	case 0:
		return true;
	case 1:
		if (!need(d, len, off, 1))
			return false;
		off += 1;
		return true;
	case 2:
		if (!need(d, len, off, 2))
			return false;
		off += 2;
		return true;
	case 3:
	case 4:
		if (!need(d, len, off, 4))
			return false;
		off += 4;
		return true;
	case 5:
	case 6:
		if (!need(d, len, off, 8))
			return false;
		off += 8;
		return true;
	case 7:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + static_cast<std::size_t>(n)))
			return false;
		off += 4 + static_cast<std::size_t>(n);
		return true;
	}
	case 8:
	{
		if (!need(d, len, off, 2))
			return false;
		const int32_t n = (d[off] << 8) | d[off + 1];
		if (!need(d, len, off, 2 + static_cast<std::size_t>(n)))
			return false;
		off += 2 + static_cast<std::size_t>(n);
		return true;
	}
	case 9:
	{
		if (!need(d, len, off, 5))
			return false;
		const uint8_t etag = d[off];
		const int32_t n = peekI32(d, off + 1);
		off += 5;
		if (n < 0)
			return false;
		for (int32_t i = 0; i < n; i++)
			if (!nbtListItemEnd(d, len, off, etag))
				return false;
		return true;
	}
	case 10:
		return nbtCompoundEnd(d, len, off);
	case 11:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + 4 * static_cast<std::size_t>(n)))
			return false;
		off += 4 + 4 * static_cast<std::size_t>(n);
		return true;
	}
	case 12:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + 8 * static_cast<std::size_t>(n)))
			return false;
		off += 4 + 8 * static_cast<std::size_t>(n);
		return true;
	}
	default:
		return false;
	}
}

bool nbtListItemEnd(const uint8_t *d, std::size_t len, std::size_t &off, uint8_t tag)
{
	switch (tag)
	{
	case 1:
		if (!need(d, len, off, 1))
			return false;
		off += 1;
		return true;
	case 2:
		if (!need(d, len, off, 2))
			return false;
		off += 2;
		return true;
	case 3:
	case 4:
		if (!need(d, len, off, 4))
			return false;
		off += 4;
		return true;
	case 5:
	case 6:
		if (!need(d, len, off, 8))
			return false;
		off += 8;
		return true;
	case 7:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + static_cast<std::size_t>(n)))
			return false;
		off += 4 + static_cast<std::size_t>(n);
		return true;
	}
	case 8:
	{
		if (!need(d, len, off, 2))
			return false;
		const int32_t n = (d[off] << 8) | d[off + 1];
		if (!need(d, len, off, 2 + static_cast<std::size_t>(n)))
			return false;
		off += 2 + static_cast<std::size_t>(n);
		return true;
	}
	case 9:
		return false; // nested lists unsupported (same contract as proxy)
	case 10:
		return nbtCompoundEnd(d, len, off);
	case 11:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + 4 * static_cast<std::size_t>(n)))
			return false;
		off += 4 + 4 * static_cast<std::size_t>(n);
		return true;
	}
	case 12:
	{
		if (!need(d, len, off, 4))
			return false;
		const int32_t n = peekI32(d, off);
		if (n < 0 || !need(d, len, off, 4 + 8 * static_cast<std::size_t>(n)))
			return false;
		off += 4 + 8 * static_cast<std::size_t>(n);
		return true;
	}
	default:
		return false;
	}
}

bool nbtCompoundEnd(const uint8_t *d, std::size_t len, std::size_t &off)
{
	for (;;)
	{
		if (!need(d, len, off, 1))
			return false;
		const uint8_t tag = d[off++];
		if (tag == 0)
			return true;
		if (!need(d, len, off, 2))
			return false;
		const std::size_t nameLen =
			static_cast<std::size_t>((d[off] << 8) | d[off + 1]);
		off += 2;
		if (!need(d, len, off, nameLen))
			return false;
		off += nameLen;
		if (!nbtPayloadEnd(d, len, off, tag))
			return false;
	}
}

} // namespace

std::size_t skipNbt(const uint8_t *p, std::size_t len)
{
	if (len < 1)
		return 0;
	if (p[0] == 0)
		return 1;
	if (p[0] != 10)
		return 0;
	std::size_t off = 1;
	if (len < 3)
		return 0;
	const std::size_t nameLen =
		static_cast<std::size_t>((p[1] << 8) | p[2]);
	off = 3 + nameLen;
	if (off > len)
		return 0;
	if (!nbtCompoundEnd(p, len, off))
		return 0;
	return off;
}

// -- slots --------------------------------------------------------------------

// Map 1.8.9 item/block IDs to native 1.2.5 IDs. Returns the 1.2.5 ID, or -1
// when the item has no native counterpart (spec 013 RF-19: the neutral
// marker keeps Packet::readItemStack from throwing and dropping the
// connection). The two registries share ids for everything the native
// client can decode; the registry probe below is the authority.
bool (*g_nativeItemExists)(int16_t id189) = nullptr;
bool (*g_nativeItemWantsNbt)(int16_t id125) = nullptr;
bool (*g_gzipCompress)(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out) = nullptr;
bool (*g_gzipDecompress)(const uint8_t *in, std::size_t len, std::vector<uint8_t> &out) = nullptr;

bool skipSlotNbt189(Cursor &c, const uint8_t **nbtStartOut = nullptr,
                    std::size_t *nbtLenOut = nullptr)
{
	if (c.left < 1)
		return false;
	const uint8_t *nbt = c.p;
	std::size_t blobLen = 0;
	if (nbt[0] != 0)
	{
		blobLen = skipNbt(nbt, c.left);
		if (blobLen == 0)
			return false;
		c.skip(blobLen);
	}
	else
	{
		c.skip(1);
	}
	if (nbtStartOut != nullptr)
		*nbtStartOut = nbt;
	if (nbtLenOut != nullptr)
		*nbtLenOut = blobLen;
	return c.ok;
}

protocol::MappedItem mapItem189To125Pair(int16_t id189, int16_t damage189)
{
	return protocol::mapPreFlatteningItemToNative(id189, damage189, g_nativeItemExists);
}

int16_t mapItemId189To125(int16_t id189)
{
	return mapItem189To125Pair(id189, 0).id;
}

bool convertSlot189To125(Cursor &c, Writer &w)
{
	const int16_t id189 = c.i16();
	if (!c.ok)
		return false;

	// 1.8.9 empty slot: item id -1, nothing follows.
	if (id189 < 0)
	{
		w.i16(-1);
		return true;
	}

	const uint8_t count = c.u8();
	const int16_t damage = c.i16();
	if (!c.ok)
		return false;

	const uint8_t *nbt = nullptr;
	std::size_t blobLen = 0;
	if (!skipSlotNbt189(c, &nbt, &blobLen))
		return false;

	const protocol::MappedItem mapped = mapItem189To125Pair(id189, damage);
	if (mapped.id < 0)
	{
		w.i16(-1); // neutral marker: the slot must still land on the wire
		return true;
	}

	w.i16(mapped.id);
	w.u8(count);
	w.i16(mapped.damage);
	// Java 1.5.2 (proto 61, Packet.readItemStack): every non-empty slot unconditionally carries
	// an i16 gzipped-NBT length (-1 when absent).
	std::vector<uint8_t> gz;
	if (blobLen > 0 && g_gzipCompress != nullptr && g_gzipCompress(nbt, blobLen, gz) &&
	    gz.size() <= 32767)
	{
		w.i16(static_cast<int16_t>(gz.size()));
		w.raw(gz.data(), gz.size());
	}
	else
	{
		w.i16(-1);
	}
	return true;
}

bool convertSlot125To189(Cursor &c, Writer &w)
{
	const int16_t id125 = c.i16();
	if (!c.ok)
		return false;
	if (id125 < 0)
	{
		w.i16(-1);
		return true;
	}
	const uint8_t count = c.u8();
	const int16_t damage = c.i16();

	// Java 1.5.2 (proto 61): i16 gzipped-NBT length is always present on non-empty slots.
	const int16_t nbtLen = c.i16();
	if (!c.ok || nbtLen < -1)
		return false;
	const uint8_t *nbt = c.p;
	if (nbtLen > 0)
	{
		if (static_cast<std::size_t>(nbtLen) > c.left)
			return false;
		c.skip(static_cast<std::size_t>(nbtLen));
	}
	if (!c.ok)
		return false;

	const protocol::MappedItem srv =
	    protocol::mapNativeItemToPreFlattening(id125, damage, kTargetProtocol);
	w.i16(srv.id);
	w.u8(count);
	w.i16(srv.damage);
	std::vector<uint8_t> raw;
	if (nbtLen > 0 && g_gzipDecompress != nullptr && g_gzipDecompress(nbt, static_cast<std::size_t>(nbtLen), raw))
	{
		w.raw(raw.data(), raw.size());
	}
	else
	{
		w.u8(0);
	}
	return true;
}

// -- chunks ---------------------------------------------------------------------

bool convertChunkSections(uint16_t bitmask, const uint8_t *data, std::size_t len,
                          bool skylight, uint16_t &primaryOut, uint16_t &addOut,
                          std::vector<uint8_t> &rawOut)
{
	uint16_t present[16];
	int presentCount = 0;
	for (int sec = 0; sec < 16; sec++)
		if ((bitmask >> sec) & 1)
			present[presentCount++] = static_cast<uint16_t>(sec);

	// 1.8 column payload is plane-major: every present section's 8192-byte
	// block plane first (4096 little-endian states, id = v >> 4, meta =
	// v & 0xF), then one 2048-byte block light plane per section, then
	// (when the dimension/flag carries skylight) one sky light plane each.
	// This mirrors ViaVersion's ChunkType1_8 and the PrismarineJS section
	// reader; reading section-major only worked for single-section columns.
	const std::size_t kBlockPlane = 8192;
	const std::size_t kNibblePlane = 2048;
	const std::size_t expected =
	    static_cast<std::size_t>(presentCount) * (kBlockPlane + (skylight ? 4096u : 2048u));
	if (len != expected)
		return false;

	// Heap-allocated re-entrant scratch (zero .bss on consoles) storing
	// metadata nibbles across present sections. Primary low bytes stream
	// directly to `raw` on pass 1, and optional high nibbles (>255) write
	// on pass 2 from a single 2 KiB Add nibble buffer.
	std::vector<uint8_t> metaPlanes(static_cast<std::size_t>(presentCount) * kNibblePlane, 0);
	bool sectionHasHigh[16] = {};

	const std::size_t lightBase = static_cast<std::size_t>(presentCount) * kBlockPlane;
	const std::size_t skyBase = lightBase + static_cast<std::size_t>(presentCount) * kNibblePlane;

	Writer raw;
	raw.b.reserve(static_cast<std::size_t>(presentCount) * (4096u + 6144u));

	// Pass 1: primary LSB bytes + packed metadata nibbles + track >255 Add sections
	for (int k = 0; k < presentCount; k++)
	{
		const uint8_t *blocks = data + static_cast<std::size_t>(k) * kBlockPlane;
		uint8_t *metas = metaPlanes.data() + static_cast<std::size_t>(k) * kNibblePlane;
		for (int i = 0; i < 4096; i++)
		{
			const uint16_t v = static_cast<uint16_t>(
			    blocks[i * 2] | (static_cast<uint16_t>(blocks[i * 2 + 1]) << 8));
			const uint16_t srcId = static_cast<uint16_t>(v >> 4);
			const uint8_t srcMeta = static_cast<uint8_t>(v & 0xF);
			// Always route through mapPreFlatteningBlock so 1.5.2 blocks (123..158) and
			// registered NewFeatures (512..923) pass through while unregistered IDs degrade safely.
			const protocol::MappedBlock mb = protocol::mapPreFlatteningBlock(srcId, srcMeta);
			const uint16_t dstId = mb.id;
			const uint8_t dstMeta = mb.meta;
			raw.u8(static_cast<uint8_t>(dstId & 0xFF));
			if (dstId > 255)
				sectionHasHigh[k] = true;
			if (i & 1)
				metas[i >> 1] |= static_cast<uint8_t>((dstMeta & 0xF) << 4);
			else
				metas[i >> 1] = static_cast<uint8_t>(dstMeta & 0xF);
		}
	}

	raw.raw(metaPlanes.data(), metaPlanes.size());
	for (int k = 0; k < presentCount; k++)
		raw.raw(data + lightBase + static_cast<std::size_t>(k) * kNibblePlane, kNibblePlane);
	for (int k = 0; k < presentCount; k++)
	{
		if (skylight)
			raw.raw(data + skyBase + static_cast<std::size_t>(k) * kNibblePlane, kNibblePlane);
		else
			for (std::size_t i = 0; i < kNibblePlane; i++)
				raw.u8(0xFF);
	}

	std::vector<uint8_t> addNibbles(kNibblePlane, 0);
	uint16_t add = 0;
	for (int k = 0; k < presentCount; k++)
	{
		if (!sectionHasHigh[k])
			continue;
		add |= static_cast<uint16_t>(1u << present[k]);
		const uint8_t *blocks = data + static_cast<std::size_t>(k) * kBlockPlane;
		for (int i = 0; i < 4096; i++)
		{
			const uint16_t v = static_cast<uint16_t>(
			    blocks[i * 2] | (static_cast<uint16_t>(blocks[i * 2 + 1]) << 8));
			const uint16_t srcId = static_cast<uint16_t>(v >> 4);
			const uint8_t srcMeta = static_cast<uint8_t>(v & 0xF);
			const uint16_t dstId = protocol::mapPreFlatteningBlock(srcId, srcMeta).id;
			const uint8_t hi = static_cast<uint8_t>((dstId >> 8) & 0xF);
			if (i & 1)
				addNibbles[i >> 1] |= static_cast<uint8_t>(hi << 4);
			else
				addNibbles[i >> 1] = hi;
		}
		raw.raw(addNibbles.data(), kNibblePlane);
	}
	primaryOut = bitmask;
	addOut = add;
	rawOut = std::move(raw.b);
	return true;
}

// -- login open -------------------------------------------------------------------

std::vector<uint8_t> encodeHandshake189(const std::string &host, uint16_t port,
                                        uint32_t nextState)
{
	Writer payload;
	payload.varint(kTargetProtocol);
	payload.str189(host);
	payload.u16(port);
	payload.varint(nextState);
	std::vector<uint8_t> frame;
	framePlain189(0x00, payload.b, frame);
	return frame;
}

std::vector<uint8_t> encodeLoginStart189(const std::string &username)
{
	Writer payload;
	payload.str189(username);
	std::vector<uint8_t> frame;
	framePlain189(0x00, payload.b, frame);
	return frame;
}

// -- serverbound --------------------------------------------------------------------
namespace
{

void emit189(uint32_t id, const Writer &payload,
             std::vector<std::vector<uint8_t>> &framesOut)
{
	std::vector<uint8_t> frame;
	framePlain189(id, payload.b, frame);
	framesOut.push_back(std::move(frame));
}

int stageOf(Session189 &s)
{
	return s.stage.load(std::memory_order_acquire);
}

} // namespace

bool translateServerbound(Session189 &s, uint8_t nativeId,
                          const uint8_t *payload, std::size_t len,
                          std::vector<std::vector<uint8_t>> &framesOut)
{
	const int stage = stageOf(s);
	Cursor c(payload, len);
	if (nativeId == kNHandshake && stage == static_cast<int>(Session189::Stage::Idle))
	{
		// The game always opens with Packet2Handshake(username): answer on
		// the 1.8 side instead and hold the login state here. Nothing is
		// forwarded as 1.2.5.
		s.username = c.str125(64);
		if (!c.ok || c.left != 0)
			return false;
		s.stage.store(static_cast<int>(Session189::Stage::Login),
		              std::memory_order_release);
		return true; // frames emitted by the IO layer (needs host/port)
	}
	if (stage != static_cast<int>(Session189::Stage::Play))
	{
		// Login swallowed (the handler sends Packet1Login after our
		// synthesized "-" handshake; the 1.8 login already happened), quit
		// dropped (the socket close follows), anything else unexpected.
		return nativeId == kNLogin || nativeId == kNKick;
	}
	switch (nativeId)
	{
	case kNKeepAlive:
	{
		Writer w;
		w.varint(static_cast<uint32_t>(c.i32()));
		if (!c.ok || c.left != 0)
			return false;
		emit189(0x00, w, framesOut);
		return true;
	}
	case kNChat:
	{
		const std::string text = c.str125(119);
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.str189(truncateUtf8(text, 100)); // 1.8 chat limit
		emit189(0x01, w, framesOut);
		return true;
	}
	case kNUseEntity:
	{
		// Native 1.2.5 Use Entity (Packet7): attacker(INT), target(INT),
		// leftClick(BYTE). 1.8.9: target(VARINT), mouse(VARINT: 0 interact,
		// 1 attack, 2 interact-at). The native client has no hit position,
		// so 0 and 1 are the only reachable values and 2 never appears.
		c.i32(); // attacker: always the local player
		const int32_t target = c.i32();
		const bool attack = c.u8() != 0;
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.varint(static_cast<uint32_t>(target));
		w.varint(attack ? 1u : 0u);
		emit189(0x02, w, framesOut);
		return true;
	}
	case kNFlying:
	{
		Writer w;
		w.u8(c.u8()); // onGround
		if (!c.ok || c.left != 0)
			return false;
		emit189(0x03, w, framesOut);
		return true;
	}
	case kNPos:
	{
		const double x = c.f64(), y = c.f64();
		c.f64(); // stance: 1.8.9 has no separate stance field
		const double z = c.f64();
		const uint8_t ground = c.u8();
		if (!c.ok || c.left != 0)
			return false;
		{
			std::lock_guard<std::mutex> guard(s.posMutex);
			s.posX = x;
			s.posY = y;
			s.posZ = z;
		}
		Writer w;
		w.f64(x);
		w.f64(y);
		w.f64(z);
		w.u8(ground);
		emit189(0x04, w, framesOut);
		return true;
	}
	case kNLook:
	{
		const float yaw = c.f32(), pitch = c.f32();
		const uint8_t ground = c.u8();
		if (!c.ok || c.left != 0)
			return false;
		{
			std::lock_guard<std::mutex> guard(s.posMutex);
			s.yaw = yaw;
			s.pitch = pitch;
		}
		Writer w;
		w.f32(yaw);
		w.f32(pitch);
		w.u8(ground);
		emit189(0x05, w, framesOut);
		return true;
	}
	case kNPosLook:
	{
		const double x = c.f64(), y = c.f64();
		c.f64(); // stance
		const double z = c.f64();
		const float yaw = c.f32(), pitch = c.f32();
		const uint8_t ground = c.u8();
		if (!c.ok || c.left != 0)
			return false;
		{
			std::lock_guard<std::mutex> guard(s.posMutex);
			s.posX = x;
			s.posY = y;
			s.posZ = z;
			s.yaw = yaw;
			s.pitch = pitch;
		}
		Writer w;
		w.f64(x);
		w.f64(y);
		w.f64(z);
		w.f32(yaw);
		w.f32(pitch);
		w.u8(ground);
		emit189(0x06, w, framesOut);
		return true;
	}
	case kNDig:
	{
		const uint8_t status = c.u8();
		const int32_t x = c.i32();
		const uint8_t y = c.u8();
		const int32_t z = c.i32();
		const int8_t face = c.i8();
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.varint(status);
		w.i64(encodePosition(x, static_cast<int32_t>(y), z));
		w.i8(face);
		emit189(0x07, w, framesOut);
		return true;
	}
	case kNPlace:
	{
		const int32_t x = c.i32();
		const uint8_t y = c.u8();
		const int32_t z = c.i32();
		const int8_t dir = c.i8();
		Writer slot;
		if (!convertSlot125To189(c, slot))
			return false;
		// Java 1.5.2 (proto 61, Packet15Place): trailing cursor hit offsets (0..16).
		uint8_t cx = 8, cy = 8, cz = 8;
		if (c.left >= 3)
		{
			cx = c.u8();
			cy = c.u8();
			cz = c.u8();
		}
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.i64(encodePosition(x, static_cast<int32_t>(y), z));
		w.i8(dir);
		w.raw(slot.b);
		w.u8(cx);
		w.u8(cy);
		w.u8(cz);
		emit189(0x08, w, framesOut);
		return true;
	}
	case kNHeld:
	{
		Writer w;
		w.i16(c.i16());
		if (!c.ok || c.left != 0)
			return false;
		emit189(0x09, w, framesOut);
		return true;
	}
	case kNAnimation:
	{
		// Native Packet18 carries (entityId, animate); the 1.8.9 arm swing
		// is an empty packet addressed to the sender.
		c.i32();
		c.u8();
		if (!c.ok || c.left != 0)
			return false;
		Writer w; // no payload
		emit189(0x0A, w, framesOut);
		return true;
	}
	case kNEntityAction:
	{
		c.i32(); // own entity id comes from the login state instead
		const uint8_t action = c.u8();
		// The 1.6.4 engine sends the horse jump power after the action: NetworkManager turns
		// on Packet::hasHorseWire for this translator (encargo 214).
		const int32_t aux = c.left >= 4 ? c.i32() : 0;
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.varint(static_cast<uint32_t>(s.entityId.load(std::memory_order_acquire)));
		if (action == 6)
		{
			// Java 1.6.4 charged horse jump -> 1.8 "jump with horse" (5) with the boost 0..100.
			w.varint(5);
			w.varint(static_cast<uint32_t>(aux < 0 ? 0 : (aux > 100 ? 100 : aux)));
		}
		else
		{
			uint32_t mapped = 0;
			if (action == 7)
				mapped = 6; // horse inventory -> 1.8 "open inventory" (the ridden horse's)
			else if (!mapEntityAction(action, mapped))
				return true; // unknown action: drop, not an error
			w.varint(mapped);
			w.varint(0);
		}
		emit189(0x0B, w, framesOut);
		return true;
	}
	case kNPlayerInput:
	{
		// Java 1.6.4 Packet27 while riding -> 1.8 Steer Vehicle (flags 1 jump, 2 dismount).
		// A 1.8 server still moves the mount itself from these inputs, like the 1.6.4 one, so
		// the translator tail (vehicle position, only for 1.9+ servers) is ignored.
		const float strafe = c.f32();
		const float forward = c.f32();
		const bool jump = c.u8() != 0;
		const bool sneak = c.u8() != 0;
		if (!c.ok)
			return false;
		Writer w;
		w.f32(strafe);
		w.f32(forward);
		w.u8(static_cast<uint8_t>((jump ? 1 : 0) | (sneak ? 2 : 0)));
		emit189(0x0C, w, framesOut);
		return true;
	}
	case kNUpdateSign:
	{
		// Native 1.2.5 Update Sign (Packet130): x(i32), y(SHORT), z(i32),
		// 4 strings (u16 char count + UTF-16BE). 1.8.9 serverbound 0x12
		// update_sign: location (packed position), 4 strings (VarInt UTF-8).
		const int32_t x = c.i32();
		const int32_t y = c.i16();
		const int32_t z = c.i32();
		std::string lines[4];
		for (int i = 0; i < 4; i++)
		{
			lines[i] = c.str125(15);
			if (!c.ok)
				return false;
		}
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.i64(encodePosition(x, y, z));
		for (int i = 0; i < 4; i++)
			w.str189(lines[i]);
		MC_LOG_DEBUG("tr189", "signEdit: x=%d y=%d z=%d", static_cast<int>(x), static_cast<int>(y),
		             static_cast<int>(z));
		emit189(0x12, w, framesOut);
		return true;
	}
	case kNCloseWindow:
	{
		const int8_t windowId = c.i8();
		if (!c.ok || c.left != 0)
			return false;
		s.openWindows.erase(static_cast<uint8_t>(windowId));
		Writer w;
		w.u8(static_cast<uint8_t>(windowId));
		emit189(0x0D, w, framesOut);
		return true;
	}
	case kNWindowClick:
	{
		const int8_t windowId = c.i8();
		int16_t slot = c.i16();
		const int8_t button = c.i8();
		const int16_t action = c.i16();
		// Java 1.5.2 (proto 61, Packet102WindowClick): byte carries full click mode (0..6).
		const uint8_t mode = c.u8();
		Writer stack;
		if (!convertSlot125To189(c, stack))
			return false;
		if (!c.ok || c.left != 0)
			return false;
		// 1.8 Enchanting Table inserted a lapis lazuli slot at index 1;
		// native slots >= 1 shift +1 on the serverbound wire.
		const auto wit = s.openWindows.find(static_cast<uint8_t>(windowId));
		if (wit != s.openWindows.end() &&
		    wit->second == Session189::WindowKind189::Enchantment && slot >= 1)
		{
			slot = static_cast<int16_t>(slot + 1);
		}
		Writer w;
		w.u8(static_cast<uint8_t>(windowId));
		w.i16(slot);
		w.i8(button);
		w.i16(action);
		w.u8(mode);
		w.raw(stack.b);
		MC_LOG_DEBUG("tr189", "windowClick: window=%d slot=%d button=%d action=%d mode=%u stackBytes=%u",
		             static_cast<int>(windowId), static_cast<int>(slot), static_cast<int>(button),
		             static_cast<int>(action), static_cast<unsigned>(mode), static_cast<unsigned>(stack.b.size()));
		emit189(0x0E, w, framesOut);
		return true;
	}
	case kNTransaction:
	{
		// Native 1.2.5 Transaction (Packet106): windowId(BYTE),
		// action(SHORT), accepted(BOOL). 1.8.9 is byte-identical (serverbound
		// 0x0f transaction: i8, i16, bool).
		const int8_t windowId = c.i8();
		const int16_t action = c.i16();
		const bool accepted = c.u8() != 0;
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.u8(static_cast<uint8_t>(windowId));
		w.i16(action);
		w.u8(accepted ? 1 : 0);
		emit189(0x0F, w, framesOut);
		return true;
	}
	case kNCreativeSetSlot:
	{
		// Native 1.2.5 Creative Set Slot (Packet107): slot(SHORT), item(Slot).
		// 1.8.9 serverbound 0x10 set_creative_slot: slot(i16), item(slot) --
		// there is no window id on either side. The port is the only writer of
		// this path (PlayerControllerMP::sendSlotPacket), and it only exists in
		// creative; without it a creative player's moves never reach the
		// server at all. Slot numbers outside the player inventory menu
		// (0..39: main 9..35, hotbar 0..8, armour 36..39) are dropped: the
		// native GUI recomputes container indices for every window type, and a
		// chest's own slots map to negatives here.
		const int16_t slot = c.i16();
		Writer stack;
		if (!convertSlot125To189(c, stack))
			return false;
		if (!c.ok || c.left != 0)
			return false;
		if (slot < 0 || slot > 44)
			return true; // not a player-inventory index: drop, stay in sync
		Writer w;
		w.i16(slot);
		w.raw(stack.b);
		MC_LOG_DEBUG("tr189", "creativeSetSlot: slot=%d stackBytes=%u", static_cast<int>(slot),
		             static_cast<unsigned>(stack.b.size()));
		emit189(0x10, w, framesOut);
		return true;
	}
	case kNEnchantItem:
	{
		const int8_t windowId = c.i8();
		const int8_t enchantment = c.i8();
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.u8(static_cast<uint8_t>(windowId));
		w.u8(static_cast<uint8_t>(enchantment));
		emit189(0x11, w, framesOut);
		return true;
	}
	case kNAbilities:
	{
		// Java 1.5.2 (proto 61, Packet202PlayerAbilities): flags bitmask + fly/walk bytes (val / 255.0f).
		const uint8_t flags = c.u8();
		const int8_t flyByte = c.i8();
		const int8_t walkByte = c.i8();
		if (!c.ok || c.left != 0)
			return false;
		Writer w;
		w.u8(static_cast<uint8_t>(flags & 0x0F));
		w.f32(static_cast<float>(flyByte) / 255.0f);
		w.f32(static_cast<float>(walkByte) / 255.0f);
		emit189(0x13, w, framesOut);
		return true;
	}
	case kNClientCommand:
	{
		// Java 1.5.2 (proto 61, Packet205ClientCommand): payload=1 requests respawn (0 is login-ready).
		const uint8_t cmd = c.u8();
		if (!c.ok)
			return false;
		if (cmd != 1)
			return true;
		Writer w;
		w.varint(0); // Client Status: perform respawn
		emit189(0x16, w, framesOut);
		return true;
	}
	case kNRespawn:
	{
		// Respawn request; the payload of the native packet is ignored.
		Writer w;
		w.varint(0); // Client Status: perform respawn
		emit189(0x16, w, framesOut);
		return true;
	}
	case kNPlugin:
	{
		// Java 1.5.2 (proto 61): forward villager trade select, anvil rename, beacon effect to 1.8.9 (0x17).
		const std::string channel = c.str125(20);
		const int16_t dlen = c.i16();
		if (!c.ok || dlen < 0 || static_cast<std::size_t>(dlen) > c.left)
			return false;
		const uint8_t *data = c.p;
		c.skip(static_cast<std::size_t>(dlen));
		if (channel != "MC|ItemName" && channel != "MC|Beacon" && channel != "MC|TrSel")
			return true;
		Writer w;
		w.str189(channel);
		if (channel == "MC|ItemName")
			w.str189(std::string(reinterpret_cast<const char *>(data), static_cast<std::size_t>(dlen)));
		else
			w.raw(data, static_cast<std::size_t>(dlen));
		emit189(0x17, w, framesOut);
		return true;
	}
	case kNLogin:
		return true; // swallowed above (the login exchange is ours)
	case kNKick:
		return true; // quit: the socket close follows, nothing to forward
	default:
		return true; // unmapped native packet: drop, not an error
	}
}

// -- entity/object/spawn conversion (spec 013) --------------------------------
namespace
{

// 1.8 metadata value types (the type occupies the top 3 bits of the key).
enum : uint8_t
{
	kMeta189Byte = 0,
	kMeta189Short = 1,
	kMeta189Int = 2,
	kMeta189Float = 3,
	kMeta189String = 4,
	kMeta189Slot = 5,
	kMeta189Pos = 6,
	kMeta189Rot = 7,
};

// One converted watcher entry: source (index,type) -> native (index,type).
struct MetaMap
{
	uint8_t srcIndex;
	uint8_t srcType;
	uint8_t dstIndex;
	uint8_t dstType;
};

struct MetaTable
{
	const MetaMap *maps;
	std::size_t count;
};

struct KindMeta
{
	MetaTable tables[4];
	int count;
};

const MetaMap kLivingMaps[] = {{7, kMeta189Int, 8, kMeta189Int}}; // potion swirl
const MetaMap kAgeableMaps[] = {{12, kMeta189Byte, 12, kMeta189Int}}; // growing age
const MetaMap kTameableMaps[] = {{16, kMeta189Byte, 16, kMeta189Byte},
                                 {17, kMeta189String, 17, kMeta189String}};
const MetaMap kWolfMaps[] = {{18, kMeta189Float, 18, kMeta189Int}}; // health
const MetaMap kOcelotMaps[] = {{18, kMeta189Byte, 18, kMeta189Byte}}; // trust state
const MetaMap kSimple16Maps[] = {{16, kMeta189Byte, 16, kMeta189Byte}};
const MetaMap kVillagerMaps[] = {{16, kMeta189Int, 16, kMeta189Int}}; // profession
const MetaMap kCreeperMaps[] = {{16, kMeta189Byte, 16, kMeta189Byte}, // fuse state
                                {17, kMeta189Byte, 17, kMeta189Byte}}; // powered
const MetaMap kEndermanMaps[] = {{16, kMeta189Short, 16, kMeta189Byte}, // carried block id
                                 {18, kMeta189Byte, 17, kMeta189Byte}}; // screaming
const MetaMap kDragonMaps[] = {{6, kMeta189Float, 16, kMeta189Int}, // 1.8 Living health -> boss bar
                               {16, kMeta189Int, 16, kMeta189Int},
                               {16, kMeta189Float, 16, kMeta189Int}};
const MetaMap kBoatMaps[] = {{17, kMeta189Int, 17, kMeta189Int}, // time since hit
                             {18, kMeta189Int, 18, kMeta189Int}, // forward dir
                             {19, kMeta189Float, 19, kMeta189Int}}; // damage taken
const MetaMap kMinecartMaps[] = {{16, kMeta189Byte, 16, kMeta189Byte},
                                 {17, kMeta189Int, 17, kMeta189Int},
                                 {19, kMeta189Float, 19, kMeta189Int}};
const MetaMap kCrystalMaps[] = {{9, kMeta189Int, 8, kMeta189Int}}; // health

const MetaTable kLivingTable = {kLivingMaps, 1};
const MetaTable kAgeableTable = {kAgeableMaps, 1};
const MetaTable kTameableTable = {kTameableMaps, 2};
const MetaTable kWolfTable = {kWolfMaps, 1};
const MetaTable kOcelotTable = {kOcelotMaps, 1};
const MetaTable kSimple16Table = {kSimple16Maps, 1};
const MetaTable kVillagerTable = {kVillagerMaps, 1};
const MetaTable kCreeperTable = {kCreeperMaps, 2};
const MetaTable kEndermanTable = {kEndermanMaps, 2};
const MetaTable kDragonTable = {kDragonMaps, 2};
const MetaTable kBoatTable = {kBoatMaps, 3};
const MetaTable kMinecartTable = {kMinecartMaps, 3};
const MetaTable kCrystalTable = {kCrystalMaps, 1};

KindMeta kindMetaFor(EntityKind kind)
{
	KindMeta meta{};
	switch (kind)
	{
	case EntityKind::Living:
		meta.tables[0] = kLivingTable;
		meta.count = 1;
		break;
	case EntityKind::Ageable:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kAgeableTable;
		meta.count = 2;
		break;
	case EntityKind::Wolf:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kAgeableTable;
		meta.tables[2] = kTameableTable;
		meta.tables[3] = kWolfTable;
		meta.count = 4;
		break;
	case EntityKind::Ocelot:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kAgeableTable;
		meta.tables[2] = kTameableTable;
		meta.tables[3] = kOcelotTable;
		meta.count = 4;
		break;
	case EntityKind::Simple16:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kSimple16Table;
		meta.count = 2;
		break;
	case EntityKind::Villager:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kAgeableTable;
		meta.tables[2] = kVillagerTable;
		meta.count = 3;
		break;
	case EntityKind::Creeper:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kCreeperTable;
		meta.count = 2;
		break;
	case EntityKind::Enderman:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kEndermanTable;
		meta.count = 2;
		break;
	case EntityKind::Dragon:
		meta.tables[0] = kLivingTable;
		meta.tables[1] = kDragonTable;
		meta.count = 2;
		break;
	case EntityKind::Boat:
		meta.tables[0] = kBoatTable;
		meta.count = 1;
		break;
	case EntityKind::Minecart:
		meta.tables[0] = kMinecartTable;
		meta.count = 1;
		break;
	case EntityKind::Crystal:
		meta.tables[0] = kCrystalTable;
		meta.count = 1;
		break;
	default: // Unknown/Player/Item/Potion: generic entity fields only
		break;
	}
	return meta;
}

} // namespace

bool convertEntityMetadata189To125(Cursor &c, EntityKind kind, Writer &w,
                                   MetaHarvest &harvest)
{
	const KindMeta meta = kindMetaFor(kind);
	int written = 0;
	for (;;)
	{
		const uint8_t key = c.u8();
		if (!c.ok)
			return false;
		if (key == 0x7F)
			break; // end of the watcher list

		const uint8_t type = static_cast<uint8_t>(key >> 5);
		const uint8_t index = static_cast<uint8_t>(key & 0x1F);

		// Decode the value for every type first: the stream must stay
		// aligned even for entries the native side cannot express.
		uint8_t vByte = 0;
		int16_t vShort = 0;
		int32_t vInt = 0;
		float vFloat = 0.0f;
		std::string vString;
		int16_t slotId = -1;
		uint8_t slotCount = 0;
		int16_t slotDamage = 0;
		switch (type)
		{
		case kMeta189Byte:
			vByte = c.u8();
			break;
		case kMeta189Short:
			vShort = c.i16();
			break;
		case kMeta189Int:
			vInt = c.i32();
			break;
		case kMeta189Float:
			vFloat = c.f32();
			break;
		case kMeta189String:
			vString = c.str189();
			break;
		case kMeta189Slot:
			slotId = c.i16();
			if (slotId >= 0)
			{
				slotCount = c.u8();
				slotDamage = c.i16();
				if (!skipSlotNbt189(c))
					return false;
			}
			break;
		case kMeta189Pos:
			c.i32();
			c.i32();
			c.i32();
			break;
		case kMeta189Rot:
			c.f32();
			c.f32();
			c.f32();
			break;
		default:
			return false; // unknown type: cannot stay aligned
		}
		if (!c.ok)
			return false;

		// Item and potion entities carry their payload here; the native
		// spawn packets want it, not a watcher entry.
		if (type == kMeta189Slot &&
		    ((kind == EntityKind::Item && index == 10) ||
		     (kind == EntityKind::Potion && index == 8)))
		{
			harvest.gotSlot = true;
			harvest.id189 = slotId;
			harvest.count = slotCount;
			harvest.damage = slotDamage;
			continue;
		}

		uint8_t dstIndex = index;
		uint8_t dstType = type;
		if (kind == EntityKind::Horse)
		{
			// 1.8 EntityHorse keeps Java 1.6.4's watcher (health float 6, potion 7-9, flags
			// 16, type 19, variant 20, owner 21, armor 22); only the custom name moved
			// (2/3 -> 1.6.4's 10/11) and the age became a byte. The client reads it as is:
			// it skips the 61 remap for horses (Packet::hasHorseWire), encargo 214.
			bool keep = true;
			if (index == 2 && type == kMeta189String)
				dstIndex = 10;
			else if (index == 3 && type == kMeta189Byte)
				dstIndex = 11;
			else if (index == 12 && type == kMeta189Byte)
				dstType = kMeta189Int; // sign-extended below
			else if (index == 19 && type == kMeta189Byte)
				harvest.horseType = vByte;
			else if (!((index == 0 && type == kMeta189Byte) || (index == 1 && type == kMeta189Short) ||
			           (index == 6 && type == kMeta189Float) || (index == 7 && type == kMeta189Int) ||
			           (index == 8 && type == kMeta189Byte) || (index == 9 && type == kMeta189Byte) ||
			           (index == 16 && type == kMeta189Int) || (index == 20 && type == kMeta189Int) ||
			           (index == 21 && type == kMeta189String) || (index == 22 && type == kMeta189Int)))
				keep = false;
			if (!keep)
				continue;
		}
		const MetaMap *map = nullptr;
		for (int t = 0; t < meta.count && map == nullptr && kind != EntityKind::Horse; t++)
		{
			for (std::size_t i = 0; i < meta.tables[t].count; i++)
			{
				if (meta.tables[t].maps[i].srcIndex == index &&
				    meta.tables[t].maps[i].srcType == type)
				{
					map = &meta.tables[t].maps[i];
					break;
				}
			}
		}
		if (kind == EntityKind::Horse)
		{
			// mapped above
		}
		else if (map != nullptr)
		{
			dstIndex = map->dstIndex;
			dstType = map->dstType;
		}
		else if ((index == 0 && type == kMeta189Byte) ||
		         (index == 1 && type == kMeta189Short))
		{
			// Entity flags and air: present on every native entity.
		}
		else
		{
			continue; // not representable: parsed and dropped
		}

		if (written >= 31)
			return false; // native watcher lists cap at 31 plus terminator

		w.u8(static_cast<uint8_t>((dstType << 5) | (dstIndex & 0x1F)));
		switch (dstType)
		{
		case kMeta189Byte:
			if (type == kMeta189Short)
			{
				// Enderman carried block: (id << 4 | meta) -> plain id.
				vByte = static_cast<uint8_t>((vShort >> 4) & 0xFF);
			}
			w.u8(vByte);
			break;
		case kMeta189Short:
			w.i16(vShort);
			break;
		case kMeta189Int:
		{
			int32_t outInt = vInt;
			if (type == kMeta189Byte)
			{
				outInt = static_cast<int8_t>(vByte); // sign-extend the age
			}
			else if (type == kMeta189Float)
			{
				float scaled = vFloat;
				// 1.8 sends the dragon boss health as a 0..1 fraction;
				// the native boss bar wants 0..maxHealth.
				if (kind == EntityKind::Dragon && scaled > 0.0f && scaled <= 1.0f)
					scaled *= 200.0f;
				outInt = static_cast<int32_t>(scaled);
				if (outInt < 0)
					outInt = 0;
			}
			w.i32(outInt);
			break;
		}
		case kMeta189Float:
			w.f32(vFloat);
			break;
		case kMeta189String:
			w.str125(vString, 64); // native watcher strings cap at 64
			break;
		default:
			return false;
		}
		written++;
	}
	w.u8(0x7F); // native list terminator
	return true;
}

ObjectPlan planObject189(uint8_t type189, int32_t data)
{
	// `data` doubles as the native thrower field: 1.8.9 sends the three
	// speed shorts iff data > 0 and the native reader consumes them iff
	// the thrower is > 0, so passing data through keeps both layouts in
	// step and preserves the arrow-shooter attribution.
	ObjectPlan p;
	switch (type189)
	{
	case 1: // boat
		p.nativeType = 1;
		return p;
	case 2: // item: the stack only arrives with the metadata
		p.defer = true;
		return p;
	case 10: // minecart: proto 61 type 10 handles all variants via thrower (0..5)
		p.nativeType = 10;
		return p;
	case 50: // primed TNT
		p.nativeType = 50;
		return p;
	case 51: // ender crystal
		p.nativeType = 51;
		return p;
	case 60: // arrow (data = shooter entity id)
	case 61: // snowball
	case 62: // egg
	case 63: // ghast fireball
	case 64: // blaze fireball
	case 65: // ender pearl
	case 66: // wither skull (native 1.5.2)
	case 72: // eye of ender
	case 75: // experience bottle
	case 76: // firework rocket (native 1.5.2)
	case 90: // fishing hook (data = owner entity id)
		p.nativeType = type189;
		return p;
	case 70: // falling block: proto 61 encodes blockId|(meta<<16) in throwerEntityId
		p.nativeType = 70;
		return p;
	case 73: // potion: the item damage only arrives with the metadata
		p.defer = true;
		p.potion = true;
		return p;
	case 77: // lead knot on a fence: Java 1.6.4 Packet23 type 77 (encargo 214)
		p.nativeType = 77;
		return p;
	default: // item frame, armor stand, ...
		p.drop = true;
		return p;
	}
}

MobPlan planMob189(uint32_t type189)
{
	// Unsupported mobs degrade to the closest native counterpart
	// (endermite -> silverfish, guardian -> squid, rabbit -> chicken); mobs
	// with no plausible counterpart (armor stand) are dropped whole.
	MobPlan p;
	switch (type189)
	{
	case 50: p.nativeType = 50; p.kind = EntityKind::Creeper; return p;
	case 51: p.nativeType = 51; p.kind = EntityKind::Living; return p;   // skeleton
	case 52: p.nativeType = 52; p.kind = EntityKind::Simple16; return p; // spider
	case 53: p.nativeType = 53; p.kind = EntityKind::Living; return p;   // giant
	case 54: p.nativeType = 54; p.kind = EntityKind::Living; return p;   // zombie
	case 55: p.nativeType = 55; p.kind = EntityKind::Simple16; return p; // slime
	case 56: p.nativeType = 56; p.kind = EntityKind::Simple16; return p; // ghast
	case 57: p.nativeType = 57; p.kind = EntityKind::Living; return p;   // pig zombie
	case 58: p.nativeType = 58; p.kind = EntityKind::Enderman; return p;
	case 59: p.nativeType = 59; p.kind = EntityKind::Simple16; return p; // cave spider
	case 60: p.nativeType = 60; p.kind = EntityKind::Living; return p;   // silverfish
	case 61: p.nativeType = 61; p.kind = EntityKind::Simple16; return p; // blaze
	case 62: p.nativeType = 62; p.kind = EntityKind::Simple16; return p; // magma cube
	case 63: p.nativeType = 63; p.kind = EntityKind::Dragon; return p;   // ender dragon
	case 64: p.nativeType = 64; p.kind = EntityKind::Living; return p;   // wither (native 1.5.2)
	case 65: p.nativeType = 65; p.kind = EntityKind::Living; return p;   // bat (native 1.5.2)
	case 66: p.nativeType = 66; p.kind = EntityKind::Living; return p;   // witch (native 1.5.2)
	case 67: p.nativeType = 60; p.kind = EntityKind::Living; return p;   // endermite
	case 68: p.nativeType = 94; p.kind = EntityKind::Living; return p;   // guardian
	case 90: p.nativeType = 90; p.kind = EntityKind::Ageable; return p;  // pig
	case 91: p.nativeType = 91; p.kind = EntityKind::Simple16; return p; // sheep
	case 92: p.nativeType = 92; p.kind = EntityKind::Ageable; return p;  // cow
	case 93: p.nativeType = 93; p.kind = EntityKind::Ageable; return p;  // chicken
	case 94: p.nativeType = 94; p.kind = EntityKind::Living; return p;   // squid
	case 95: p.nativeType = 95; p.kind = EntityKind::Wolf; return p;
	case 96: p.nativeType = 96; p.kind = EntityKind::Ageable; return p;  // mooshroom
	case 97: p.nativeType = 97; p.kind = EntityKind::Living; return p;   // snow golem
	case 98: p.nativeType = 98; p.kind = EntityKind::Ocelot; return p;
	case 99: p.nativeType = 99; p.kind = EntityKind::Simple16; return p; // iron golem
	case 100:
		// The 1.6.4 engine has EntityHorse: horse, donkey, mule, zombie and skeleton horse
		// (1.8 keeps the type in metadata 19 too). It used to be a pig (encargo 214).
		p.nativeType = protocol::horsewire::kNativeHorseMobId;
		p.kind = EntityKind::Horse;
		return p;
	case 101: p.nativeType = 93; p.kind = EntityKind::Ageable; return p; // rabbit
	case 120: p.nativeType = 120; p.kind = EntityKind::Villager; return p;
	default: // 30 armor stand, 64 wither, 65 bat, ...
		p.drop = true;
		return p;
	}
}

std::string sanitizePaintingTitle189(const std::string &title)
{
	static const char *const kNativeArts[] = {
	    "Kebab",       "Aztec",     "Alban",     "Aztec2",
	    "Bomb",        "Plant",     "Wasteland", "Pool",
	    "Courbet",     "Sea",       "Sunset",    "Creebet",
	    "Wanderer",    "Graham",    "Match",     "Bust",
	    "Stage",       "Void",      "SkullAndRoses", "Wither",
	    "Fighters",    "Pointer",   "Pigscene",  "BurningSkull",
	    "Skeleton",
	};
	for (const char *art : kNativeArts)
		if (title == art)
			return title;
	// Unknown (e.g. DonkeyKong): a title the native EnumArt set cannot
	// resolve leaves EntityPainting::art null and setDirection would
	// dereference it, so substitute a known art.
	return "Kebab";
}

// -- clientbound ----------------------------------------------------------------------
namespace
{

// Sanity bound for a single Map Chunk Bulk packet: vanilla batches at most
// a handful of columns, huge counts are a malformed/hostile frame.
constexpr uint32_t kMaxBulkColumns = 512;

void pushNative(ClientboundOut &out, uint8_t id, const Writer &payload)
{
	NativePacket p;
	p.id = id;
	p.payload = payload.b;
	out.packets.push_back(std::move(p));
}

void pushKick(ClientboundOut &out, const std::string &reason)
{
	Writer w;
	w.str125(reason, 256);
	pushNative(out, kNKick, w);
}

// -- named sound effects (0x29) -------------------------------------------
// 1.8.9 speaks named sounds ("random.click", "mob.ghast.fireball", ...);
// the native aux-SFX switch only knows numeric effect ids, and it hard-wires
// one volume/pitch pair per effect. Only the sounds that mean exactly the
// same event on both protocols survive, with the native side's own
// loudness; volume and pitch arrive but are dropped together with the rest.
struct NativeSoundEffect
{
	const char *sound189;
	int32_t effect;
	int32_t data;
};

const NativeSoundEffect kNamedSoundEffects[] = {
    {"random.click", 1000, 0},
    {"random.door_open", 1003, 0},
    {"random.door_close", 1003, 0},
    {"random.bow", 1002, 0},
    {"random.fizz", 1004, 0},
    {"mob.ghast.charge", 1007, 0},
    {"mob.ghast.fireball", 1008, 0},
    {"mob.zombie.wood", 1010, 0},
    {"mob.zombie.metal", 1011, 0},
    {"mob.zombie.woodbreak", 1012, 0},
};

// Effect 1005 plays a record, but which one is only identified by its
// item id in the native data field: these are the 11 discs the two
// protocols share, in native item-id order (2000..2010).
const char *const kNativeRecordNames[] = {
    "13", "cat", "blocks", "chirp", "far", "mall",
    "mellohi", "stal", "strad", "ward", "11",
};

bool mapNamedSoundEffect189(const std::string &name, int32_t &effect, int32_t &data)
{
	if (name.rfind("records.", 0) == 0)
	{
		const std::string disc = name.substr(8);
		for (std::size_t i = 0; i < sizeof(kNativeRecordNames) / sizeof(kNativeRecordNames[0]); i++)
			if (disc == kNativeRecordNames[i])
			{
				effect = 1005;
				data = static_cast<int32_t>(2000 + i);
				return true;
			}
		return false; // e.g. 1.8's extra records.wait: no native disc
	}
	for (const NativeSoundEffect &entry : kNamedSoundEffects)
		if (name == entry.sound189)
		{
			effect = entry.effect;
			data = entry.data;
			return true;
		}
	return false;
}

// -- world particles (0x2A) -----------------------------------------------
// 1.8.9 spawns particles by id, with a per-id data tail. Native has no
// particle packet at all, so only the two block particles can be
// expressed, as the block-break aux effect 2001: their single VarInt is
// the combined blockId | (meta << 12) value, which is exactly what
// RenderGlobal::playAuxSFX's 2001 case decodes, so it passes through
// untouched. iconcrack_ (36, two VarInts -- the item-splash bundle) and
// every other particle id have no native counterpart and are dropped.
bool mapWorldParticleToAuxSfx189(int32_t particleId)
{
	switch (particleId)
	{
	case 37: // blockcrack_
	case 38: // blockdust_
		return true;
	default:
		return false;
	}
}

// -- statistics (0x37) ----------------------------------------------------
// 1.8.9 names its statistics ("stat.walkOneCm", "stat.mineBlock.1", ...),
// while the native packet carries the numeric id StatList registers. Only
// the stats that exist under both names survive.
bool mapStatisticName189(const std::string &name, int32_t &statId)
{
	struct NamedStat
	{
		const char *name189;
		int32_t id;
	};
	static const NamedStat kExactStats[] = {
	    {"stat.startGame", 1000},     {"stat.createWorld", 1001},
	    {"stat.loadWorld", 1002},     {"stat.joinMultiplayer", 1003},
	    {"stat.leaveGame", 1004},     {"stat.playOneMinute", 1100},
	    {"stat.walkOneCm", 2000},     {"stat.swimOneCm", 2001},
	    {"stat.fallOneCm", 2002},     {"stat.climbOneCm", 2003},
	    {"stat.flyOneCm", 2004},      {"stat.diveOneCm", 2005},
	    {"stat.minecartOneCm", 2006}, {"stat.boatOneCm", 2007},
	    {"stat.pigOneCm", 2008},      {"stat.jump", 2010},
	    {"stat.drop", 2011},          {"stat.damageDealt", 2020},
	    {"stat.damageTaken", 2021},   {"stat.deaths", 2022},
	    {"stat.mobKills", 2023},      {"stat.playerKills", 2024},
	    {"stat.fishCaught", 2025},
	};
	for (const NamedStat &entry : kExactStats)
		if (name == entry.name189)
		{
			statId = entry.id;
			return true;
		}

	// Prefixed families: mineBlock on 0x1000000, craftItem on 0x1010000,
	// useItem on 0x1020000, breakItem on 0x1030000 -- each plus the 1.8
	// item/block id, which is the same number both protocols use.
	struct PrefixedStat
	{
		const char *prefix;
		uint32_t base;
	};
	static const PrefixedStat kPrefixedStats[] = {
	    {"stat.mineBlock.", 0x1000000u},
	    {"stat.craftItem.", 0x1010000u},
	    {"stat.useItem.", 0x1020000u},
	    {"stat.breakItem.", 0x1030000u},
	};
	for (const PrefixedStat &entry : kPrefixedStats)
	{
		if (name.rfind(entry.prefix, 0) != 0)
			continue;
		const std::string tail = name.substr(std::strlen(entry.prefix));
		if (tail.empty())
			return false;
		uint32_t itemId = 0;
		for (char ch : tail)
		{
			if (ch < '0' || ch > '9')
				return false;
			itemId = itemId * 10u + static_cast<uint32_t>(ch - '0');
			if (itemId > 4095u)
				return false; // native block/item id space
		}
		statId = static_cast<int32_t>(entry.base + itemId);
		return true;
	}
	return false;
}

// 1.8 fixed-point (x8) coordinate -> the whole block coordinate the native
// packet carries. Floor, so a negative position keeps the right block.
int32_t fixed8ToBlock(int32_t v)
{
	return v >= 0 ? v / 8 : -((-v + 7) / 8);
}

// Same for the world-particle float coordinates.
int32_t floatToBlock(float v)
{
	const int32_t i = static_cast<int32_t>(v);
	return (v < 0.0f && static_cast<float>(i) != v) ? i - 1 : i;
}

// The native statistic amount is one byte; anything beyond that cannot be
// represented in the protocol-29 field.
int8_t clampStatAmount(int32_t v)
{
	if (v > 127)
		return 127;
	if (v < -128)
		return -128;
	return static_cast<int8_t>(v);
}

} // namespace

void translateClientbound(Session189 &s, uint32_t id189,
                          const uint8_t *payload, std::size_t len,
                          ClientboundOut &out)
{
	const int stage = stageOf(s);
	Cursor c(payload, len);
	if (stage == static_cast<int>(Session189::Stage::Login))
	{
		switch (id189)
		{
		case kLoginDisconnect:
		{
			pushKick(out, chatToText(c.str189()));
			return;
		}
		case kEncryptionRequest:
		// Handled in Translator189Connection::readOneTranslated (IO layer):
		// shared secret generation, RSA encryption, Encryption Response,
		// session hash. Here we simply acknowledge receipt so the frame is
		// consumed and dropped.
		return;
		case kSetCompression:
		{
			s.compressionThreshold.store(c.svarint(), std::memory_order_release);
			return;
		}
		case kLoginSuccess:
		{
			c.str189(); // uuid: the engine has no uuid field to fill
			c.str189(); // profile name
			// Java 1.5.2 (proto 61): empty Packet252SharedKey advances NetClientHandler login state.
			Writer w;
			w.i16(0);
			w.i16(0);
			pushNative(out, kNSharedKey, w);
			s.stage.store(static_cast<int>(Session189::Stage::Play),
			              std::memory_order_release);
			return;
		}
		default:
			return; // ignore anything else during login
		}
	}
	if (stage != static_cast<int>(Session189::Stage::Play))
		return;
	switch (id189)
	{
	case kKeepAlive:
	{
		Writer w;
		w.i32(static_cast<int32_t>(c.varint()));
		pushNative(out, kNKeepAlive, w);
		return;
	}
	case kJoinGame:
	{
		// Protocol 47: Entity ID is a plain Int, NOT a VarInt (the wiki's
		// field table spells out Int / Byte / Byte / Unsigned Byte /
		// Unsigned Byte / String / Boolean). Reading a varint here eats
		// only the first byte of the id, shifts the whole frame and the
		// parse then runs off the end -- the login packet never reaches
		// the client and the connection hangs after login.
		const int32_t eid = c.i32();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x07); // +hardcore bit
		const int8_t dim = c.i8();
		const uint8_t difficulty = c.u8();
		const uint8_t maxPlayers = c.u8();
		const std::string level = c.str189();
		// (reduced debug info trails unconverted: extra frame bytes are
		// discarded with the frame, so an absent field stays harmless)
		if (!c.ok)
			return;
		s.entityId.store(eid, std::memory_order_release);
		s.dimension.store(dim, std::memory_order_release);
		s.entityKinds.clear();
		s.horseTypes.clear();
		s.pendingObjects.clear();
		s.openWindows.clear();
		// Java 1.5.2 (proto 61, Packet1Login): eid, levelType, modeByte, dim(i8), diff, height, maxPlayers.
		Writer w;
		w.i32(eid);
		w.str125(level.empty() ? "default" : level, 16);
		w.u8(mode == 1 ? 1 : 0);
		w.i8(dim);
		w.u8(difficulty);
		w.u8(128); // world height
		w.u8(maxPlayers);
		pushNative(out, kNLogin, w);
		{
			Writer brand;
			brand.str189("MC|Brand");
			brand.str189("vanilla");
			emit189(0x17, brand, out.replyFrames);

			Writer settings;
			settings.str189("en_US");
			settings.i8(6);
			settings.u8(0);
			settings.u8(1);
			settings.u8(0x7F);
			emit189(0x15, settings, out.replyFrames);
		}
		return;
	}
	case kChat:
	{
		const std::string text = chatToText(c.str189());
		c.u8(); // position: chat/system/actionbar all read as chat
		if (!c.ok)
			return;
		// 1.8 chat can be arbitrarily long; the native reader throws on
		// strings past 119 UTF-16 units.
		Writer w;
		w.str125(truncateUtf8(text, 119), 119);
		pushNative(out, kNChat, w);
		return;
	}
	case kTimeUpdate:
	{
		// Java 1.5.2 (proto 61, Packet4UpdateTime): worldAge(i64) + timeOfDay(i64).
		const int64_t worldAge = c.i64();
		const int64_t timeOfDay = c.i64();
		if (!c.ok)
			return;
		Writer w;
		w.i64(worldAge);
		w.i64(timeOfDay);
		pushNative(out, kNTime, w);
		return;
	}
	case kSpawnPosition:
	{
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		if (!c.ok)
			return;
		Writer w;
		w.i32(x);
		w.i32(y);
		w.i32(z);
		pushNative(out, kNSpawnPos, w);
		return;
	}
	case kUpdateHealth:
	{
		const float health = c.f32();
		int32_t food = c.svarint();
		const float saturation = c.f32();
		if (!c.ok)
			return;
		int32_t hp = static_cast<int32_t>(health + 0.5f);
		if (hp < 0)
			hp = 0;
		if (hp > 20)
			hp = 20; // native setHealth clamps at maxHealth = 20
		if (food < 0)
			food = 0;
		if (food > 20)
			food = 20;
		Writer w;
		w.i16(static_cast<int16_t>(hp));
		w.i16(static_cast<int16_t>(food));
		w.f32(saturation);
		pushNative(out, kNHealth, w);
		return;
	}
	case kRespawn:
	{
		const int32_t dim = c.i32();
		const uint8_t difficulty = c.u8();
		const uint8_t mode = static_cast<uint8_t>(c.u8() & 0x07);
		const std::string level = c.str189();
		if (!c.ok)
			return;
		s.dimension.store(dim, std::memory_order_release);
		// A respawn re-tracks every entity server-side and the native
		// client rebuilds its world; drop our bookkeeping with it.
		s.entityKinds.clear();
		s.horseTypes.clear();
		s.pendingObjects.clear();
		s.openWindows.clear();
		Writer w;
		w.i32(dim);
		w.u8(difficulty);
		w.u8(mode == 1 ? 1 : 0);
		w.i16(256); // Heritage world height is 256
		w.str125(level.empty() ? "default" : level, 16);
		pushNative(out, kNRespawn, w);
		return;
	}
	case kPlayerPosLook:
	{
		// 1.8 marks the fields it wants treated as relative; resolve them
		// against the client's own last reported motion and hand the
		// native client an absolute teleport.
		double x = c.f64(), y = c.f64(), z = c.f64();
		float yaw = c.f32(), pitch = c.f32();
		const uint8_t flags = c.u8();
		if (!c.ok)
			return;
		{
			std::lock_guard<std::mutex> guard(s.posMutex);
			if (flags & 0x01)
				x += s.posX;
			if (flags & 0x02)
				y += s.posY;
			if (flags & 0x04)
				z += s.posZ;
			if (flags & 0x08)
				yaw += s.yaw;
			if (flags & 0x10)
				pitch += s.pitch;
			s.posX = x;
			s.posY = y;
			s.posZ = z;
			s.yaw = yaw;
			s.pitch = pitch;
		}
		Writer w;
		w.f64(x);
		w.f64(y);
		w.f64(y + 1.62); // stance: eye height above the feet
		w.f64(z);
		w.f32(yaw);
		w.f32(pitch);
		w.u8(0);
		pushNative(out, kNPosLook, w);
		return;
	}
	case kHeldItemChange:
	{
		// Java 1.5.2 (proto 61): Packet16BlockItemSwitch is bidirectional (S->C updates selected hotbar slot).
		const uint8_t slot = c.u8();
		if (!c.ok)
			return;
		Writer w;
		w.i16(static_cast<int16_t>(slot));
		pushNative(out, kNHeld, w);
		return;
	}
	case kPlayerAbilities:
	{
		// Java 1.5.2 (proto 61, Packet202PlayerAbilities): flags(u8), flySpeed(i8), walkSpeed(i8).
		const uint8_t flags = c.u8();
		const float flySpeed = c.f32();
		const float walkSpeed = c.f32();
		if (!c.ok)
			return;
		auto clampSpeed = [](float v) -> int8_t {
			const int scaled = static_cast<int>(v * 255.0f);
			return static_cast<int8_t>(scaled < -128 ? -128 : (scaled > 127 ? 127 : scaled));
		};
		Writer w;
		w.u8(static_cast<uint8_t>(flags & 0x0F));
		w.i8(clampSpeed(flySpeed));
		w.i8(clampSpeed(walkSpeed));
		pushNative(out, kNAbilities, w);
		return;
	}
	case kServerDifficulty:
	{
		// No protocol-61 packet carries standalone difficulty; consume+drop.
		c.u8();
		if (!c.ok)
			return;
		return;
	}
	case kEntityEquipment:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int32_t slot = static_cast<int32_t>(c.varint());
		Writer stack;
		if (!convertSlot189To125(c, stack))
			return;
		if (!c.ok)
			return;
		if (slot < 0 || slot > 4)
			return; // horse armor and other extension slots
		Writer w;
		w.i32(eid);
		w.i16(static_cast<int16_t>(slot));
		w.raw(stack.b);
		pushNative(out, kNPlayerInventory, w);
		return;
	}
	case kSpawnPlayer:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		std::string uuid(16, '\0');
		for (int b = 0; b < 16; b++)
			uuid[static_cast<std::size_t>(b)] = static_cast<char>(c.u8());
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t yaw = c.i8(), pitch = c.i8();
		const int16_t currentItem = c.i16();
		if (!c.ok)
			return;
		s.entityKinds[eid] = EntityKind::Player;
		int16_t held = currentItem;
		if (held > 0)
			held = mapItemId189To125(held);
		if (held < 0)
			held = 0;
		std::string name = "Player";
		const auto entry = s.playerNames.find(uuid);
		if (entry != s.playerNames.end() && !entry->second.empty())
			name = entry->second;
		Writer w;
		w.i32(eid);
		w.str125(name, 16);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i16(held);
		// Java 1.5.2 (proto 61, Packet20NamedEntitySpawn): trailing DataWatcher terminated by 0x7F.
		w.u8(0x7F);
		pushNative(out, kNNamedEntitySpawn, w);
		MetaHarvest harvest;
		Writer meta;
		meta.i32(eid);
		if (convertEntityMetadata189To125(c, EntityKind::Player, meta, harvest))
			pushNative(out, kNEntityMetadata, meta);
		return;
	}
	case kCollectItem:
	{
		const int32_t collected = static_cast<int32_t>(c.varint());
		const int32_t collector = static_cast<int32_t>(c.varint());
		if (!c.ok)
			return;
		Writer w;
		w.i32(collected);
		w.i32(collector);
		pushNative(out, kNCollect, w);
		return;
	}
	case kSpawnObject:
	{
		// 1.8.9 Spawn Object: entityId(VARINT), type(BYTE), x/y/z(INT),
		// pitch(BYTE), yaw(BYTE), objectData(INT), speed 3x(SHORT) iff
		// objectData > 0.
		const int32_t eid = static_cast<int32_t>(c.varint());
		const uint8_t type189 = c.u8();
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t pitch = c.i8();
		const int8_t yaw = c.i8();
		const int32_t data = c.i32();
		if (!c.ok)
			return;
		const ObjectPlan plan = planObject189(type189, data);
		if (plan.drop)
			return;
		int16_t vx = 0, vy = 0, vz = 0;
		if (data > 0)
		{
			vx = c.i16();
			vy = c.i16();
			vz = c.i16();
			if (!c.ok)
				return;
		}
		if (plan.defer)
		{
			if (s.pendingObjects.size() >= 512)
				s.pendingObjects.erase(s.pendingObjects.begin());
			PendingObject pending;
			pending.item = !plan.potion;
			pending.x = x;
			pending.y = y;
			pending.z = z;
			if (data > 0)
			{
				pending.hasVel = true;
				pending.vx = vx;
				pending.vy = vy;
				pending.vz = vz;
			}
			s.pendingObjects[eid] = pending;
			s.entityKinds[eid] =
			    plan.potion ? EntityKind::Potion : EntityKind::Item;
			return;
		}
		s.entityKinds[eid] =
		    plan.nativeType == 1 ? EntityKind::Boat
		    : (plan.nativeType >= 10 && plan.nativeType <= 12)
		          ? EntityKind::Minecart
		    : plan.nativeType == 51 ? EntityKind::Crystal
		                            : EntityKind::Unknown;
		int32_t thrower = data;
		if (plan.nativeType == 10)
			thrower = (data >= 0 && data <= 5) ? data : 0;
		else if (plan.nativeType == 77)
			thrower = 0; // the knot has no velocity; the client floors x/y/z/32 to the fence
		else if (plan.nativeType == 70)
		{
			const protocol::MappedBlock mb =
			    protocol::mapPreFlatteningBlock(static_cast<uint16_t>(data & 0xFFF),
			                                    static_cast<uint8_t>((data >> 12) & 0xF));
			thrower = (static_cast<int32_t>(mb.meta & 0xF) << 16) | static_cast<int32_t>(mb.id & 0xFFFF);
		}
		Writer w;
		w.i32(eid);
		w.u8(plan.nativeType);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		// Java 1.5.2 (proto 61, Packet23VehicleSpawn): pitch/yaw bytes precede throwerEntityId.
		w.i8(pitch);
		w.i8(yaw);
		w.i32(thrower);
		if (thrower > 0)
		{
			w.i16(vx);
			w.i16(vy);
			w.i16(vz);
		}
		pushNative(out, kNVehicleSpawn, w);
		return;
	}
	case kSpawnMob:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const uint8_t type189 = c.u8();
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t yaw = c.i8(), pitch = c.i8(), headPitch = c.i8();
		const int16_t vx = c.i16(), vy = c.i16(), vz = c.i16();
		if (!c.ok)
			return;
		const MobPlan plan = planMob189(type189);
		if (plan.drop)
			return;
		s.entityKinds[eid] = plan.kind;
		Writer w;
		w.i32(eid);
		w.u8(plan.nativeType);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		w.i8(headPitch);
		// Java 1.5.2 (proto 61, Packet24MobSpawn): 3 velocity shorts precede DataWatcher.
		w.i16(vx);
		w.i16(vy);
		w.i16(vz);
		MetaHarvest harvest;
		if (!convertEntityMetadata189To125(c, plan.kind, w, harvest))
			return;
		if (plan.kind == EntityKind::Horse)
			s.horseTypes[eid] = harvest.horseType >= 0 ? static_cast<uint8_t>(harvest.horseType) : 0;
		pushNative(out, kNMobSpawn, w);
		return;
	}
	case kSpawnPainting:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const std::string title = c.str189();
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		const uint8_t direction = c.u8();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.str125(sanitizePaintingTitle189(title), 13);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i32(static_cast<int32_t>(direction));
		pushNative(out, kNEntityPainting, w);
		return;
	}
	case kSpawnExperienceOrb:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int16_t count = c.i16();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i16(count);
		pushNative(out, kNEntityExpOrb, w);
		return;
	}
	case kEntityVelocity:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int16_t vx = c.i16(), vy = c.i16(), vz = c.i16();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i16(vx);
		w.i16(vy);
		w.i16(vz);
		pushNative(out, kNEntityVelocity, w);
		return;
	}
	case kDestroyEntities:
	{
		const uint32_t count = c.varint();
		if (!c.ok || count > 4096)
			return;
		std::vector<int32_t> ids;
		ids.reserve(count);
		for (uint32_t i = 0; i < count; i++)
		{
			const int32_t eid = static_cast<int32_t>(c.varint());
			if (!c.ok)
				return;
			s.entityKinds.erase(eid);
			s.pendingObjects.erase(eid);
			s.horseTypes.erase(eid);
			ids.push_back(eid);
		}
		// Java 1.5.2 (proto 61, Packet29DestroyEntity): u8 count (max 127) + i32[] entity IDs.
		for (std::size_t off = 0; off < ids.size(); off += 127)
		{
			const std::size_t batch = (ids.size() - off) < 127 ? (ids.size() - off) : 127;
			Writer w;
			w.u8(static_cast<uint8_t>(batch));
			for (std::size_t j = 0; j < batch; j++)
				w.i32(ids[off + j]);
			pushNative(out, kNDestroyEntity, w);
		}
		return;
	}
	case kEntityRelMove:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t dx = c.i8(), dy = c.i8(), dz = c.i8();
		c.u8(); // onGround: no native field
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(dx);
		w.i8(dy);
		w.i8(dz);
		pushNative(out, kNEntityRelMove, w);
		return;
	}
	case kEntityLook:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t yaw = c.i8(), pitch = c.i8();
		c.u8(); // onGround
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(yaw);
		w.i8(pitch);
		pushNative(out, kNEntityLook, w);
		return;
	}
	case kEntityRelMoveLook:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t dx = c.i8(), dy = c.i8(), dz = c.i8();
		const int8_t yaw = c.i8(), pitch = c.i8();
		c.u8(); // onGround
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(dx);
		w.i8(dy);
		w.i8(dz);
		w.i8(yaw);
		w.i8(pitch);
		pushNative(out, kNEntityRelMoveLook, w);
		return;
	}
	case kEntityTeleport:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int32_t x = c.i32(), y = c.i32(), z = c.i32();
		const int8_t yaw = c.i8(), pitch = c.i8();
		c.u8(); // onGround
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i32(x);
		w.i32(y);
		w.i32(z);
		w.i8(yaw);
		w.i8(pitch);
		pushNative(out, kNEntityTeleport, w);
		return;
	}
	case kEntityHeadLook:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t headYaw = c.i8();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(headYaw);
		pushNative(out, kNEntityHeadRotation, w);
		return;
	}
	case kEntityStatus:
	{
		const int32_t eid = c.i32(); // fixed-width in 1.8.9, not a varint
		const int8_t status = c.i8();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(status);
		pushNative(out, kNEntityStatus, w);
		return;
	}
	case kAttachEntity:
	{
		const int32_t eid = c.i32(); // fixed-width in 1.8.9
		const int32_t vehicle = c.i32();
		const bool leash = c.u8() != 0;
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i32(vehicle);
		// Java 1.6.4 Packet39 attachState (0 ride, 1 lead), the same field as 1.8's leash:
		// NetworkManager turns on Packet::hasHorseWire for this translator (encargo 214).
		w.u8(leash ? 1 : 0);
		pushNative(out, kNAttachEntity, w);
		return;
	}
	case kEntityMetadata:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		EntityKind kind = EntityKind::Unknown;
		const auto known = s.entityKinds.find(eid);
		if (known != s.entityKinds.end())
			kind = known->second;
		MetaHarvest harvest;
		Writer w;
		w.i32(eid);
		if (!convertEntityMetadata189To125(c, kind, w, harvest))
			return;
		if (kind == EntityKind::Horse && harvest.horseType >= 0)
			s.horseTypes[eid] = static_cast<uint8_t>(harvest.horseType);
		// Resolve a deferred spawn now that the payload arrived.
		const auto pending = s.pendingObjects.find(eid);
		if (pending != s.pendingObjects.end())
		{
			if (harvest.gotSlot && harvest.id189 >= 0)
			{
				if (pending->second.item)
				{
					const protocol::MappedItem mapped =
					    mapItem189To125Pair(harvest.id189, harvest.damage);
					if (mapped.id >= 0)
					{
						// Java 1.5.2 (proto 61): ground item spawns via Packet23(type=2) + Packet40(slot 10).
						Writer spawn;
						spawn.i32(eid);
						spawn.u8(2);
						spawn.i32(pending->second.x);
						spawn.i32(pending->second.y);
						spawn.i32(pending->second.z);
						spawn.i8(0);
						spawn.i8(0);
						spawn.i32(1);
						spawn.i16(pending->second.hasVel ? pending->second.vx : 0);
						spawn.i16(pending->second.hasVel ? pending->second.vy : 0);
						spawn.i16(pending->second.hasVel ? pending->second.vz : 0);
						pushNative(out, kNVehicleSpawn, spawn);

						Writer itemMeta;
						itemMeta.i32(eid);
						itemMeta.u8(static_cast<uint8_t>((5 << 5) | 10));
						itemMeta.i16(mapped.id);
						itemMeta.u8(harvest.count == 0 ? 1 : harvest.count);
						itemMeta.i16(mapped.damage);
						itemMeta.i16(-1);
						itemMeta.u8(0x7F);
						pushNative(out, kNEntityMetadata, itemMeta);
					}
				}
				else
				{
					const int32_t damage = harvest.damage;
					Writer spawn;
					spawn.i32(eid);
					spawn.u8(73);
					spawn.i32(pending->second.x);
					spawn.i32(pending->second.y);
					spawn.i32(pending->second.z);
					spawn.i8(0);
					spawn.i8(0);
					spawn.i32(damage);
					if (damage > 0)
					{
						spawn.i16(pending->second.vx);
						spawn.i16(pending->second.vy);
						spawn.i16(pending->second.vz);
					}
					pushNative(out, kNVehicleSpawn, spawn);
				}
				if (pending->second.hasVel)
				{
					Writer vel;
					vel.i32(eid);
					vel.i16(pending->second.vx);
					vel.i16(pending->second.vy);
					vel.i16(pending->second.vz);
					pushNative(out, kNEntityVelocity, vel);
				}
			}
			s.pendingObjects.erase(pending);
		}
		pushNative(out, kNEntityMetadata, w);
		return;
	}
	case kEntityProperties:
	{
		// Horses only: speed, jump strength and max health (Java 1.6.4 Packet44, encargo
		// 214). The player's own attributes stay as they were in the 61 dialect.
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 64)
			return;
		const auto known = s.entityKinds.find(eid);
		if (known == s.entityKinds.end() || known->second != EntityKind::Horse)
			return;
		Writer body;
		int32_t kept = 0;
		for (int32_t i = 0; i < count; i++)
		{
			const std::string key = c.str189();
			const double base = c.f64();
			const uint32_t mods = c.varint();
			if (!c.ok || mods > 64)
				return;
			const std::string name = protocol::horsewire::attributeName164(key);
			Writer one;
			one.str125(name, 64);
			one.f64(base);
			one.i16(static_cast<int16_t>(mods));
			for (uint32_t m = 0; m < mods; m++)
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
			body.raw(one.b);
			kept++;
		}
		if (kept == 0)
			return;
		Writer w;
		w.i32(eid);
		w.i32(kept);
		w.raw(body.b);
		pushNative(out, kNAttributes, w);
		return;
	}
	case kEntityEffect:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t effectId = c.i8();
		const int8_t amplifier = c.i8();
		const int32_t duration = c.svarint();
		c.u8(); // hide particles
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(effectId);
		w.i8(amplifier);
		w.i16(static_cast<int16_t>(duration > 32767 ? 32767
		                                            : (duration < 0 ? 0 : duration)));
		pushNative(out, kNEntityEffect, w);
		return;
	}
	case kRemoveEntityEffect:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const int8_t effectId = c.i8();
		if (!c.ok)
			return;
		Writer w;
		w.i32(eid);
		w.i8(effectId);
		pushNative(out, kNRemoveEntityEffect, w);
		return;
	}
	case kSetExperience:
	{
		const float bar = c.f32();
		const int32_t level = c.svarint();
		const int32_t total = c.svarint();
		if (!c.ok)
			return;
		Writer w;
		w.f32(bar);
		w.i16(static_cast<int16_t>(level < 0 ? 0 : (level > 32767 ? 32767 : level)));
		w.i16(static_cast<int16_t>(total < 0 ? 0 : (total > 32767 ? 32767 : total)));
		pushNative(out, kNExperience, w);
		return;
	}
	case kAnimation:
	{
		const int32_t eid = static_cast<int32_t>(c.varint());
		const uint8_t animation = c.u8();
		if (!c.ok)
			return;
		// 1.8.9: 0 swing, 1 hurt, 2 leave bed, 3 eat, 4 crit, 5 magic crit.
		// Native: 1 swing, 2 hurt, 3 wake up, 4 eat, 6 crit, 7 magic crit.
		uint8_t native = 0;
		switch (animation)
		{
		case 0: native = 1; break;
		case 1: native = 2; break;
		case 2: native = 3; break;
		case 3: native = 4; break;
		case 4: native = 6; break;
		case 5: native = 7; break;
		default: return;
		}
		Writer w;
		w.i32(eid);
		w.i8(static_cast<int8_t>(native));
		pushNative(out, kNAnimation, w);
		return;
	}
	case kWindowOpen:
	{
		const uint8_t windowId = c.u8();
		const std::string type = c.str189();
		const std::string titleJson = c.str189();
		const uint8_t slots = c.u8();
		if (!c.ok)
			return;
		if (type == "EntityHorse" || type == "minecraft:horse")
		{
			// Horse/donkey/mule inventory: Java 1.6.4 Packet100 type 11 + the horse id, same
			// slot order (saddle, armor, then the chest). Titled with the entity.*.name key
			// of its type, which the client translates (encargo 214).
			const int32_t horseId = c.i32();
			if (!c.ok)
				return;
			const auto known = s.horseTypes.find(horseId);
			if (known == s.horseTypes.end())
			{
				Writer close;
				close.u8(windowId);
				emit189(0x0D, close, out.replyFrames);
				return;
			}
			s.openWindows[windowId] = Session189::WindowKind189::Other;
			Writer w;
			w.u8(windowId);
			w.i8(11);
			w.str125(protocol::horsewire::windowTitleKey(known->second), 32);
			w.u8(slots);
			w.u8(0); // not provided: the client translates the key
			w.i32(horseId);
			pushNative(out, kNOpenWindow, w);
			return;
		}
		int nativeType = -1;
		Session189::WindowKind189 kind = Session189::WindowKind189::Other;
		if (type == "minecraft:chest" || type == "minecraft:container")
		{
			nativeType = 0;
			kind = Session189::WindowKind189::Chest;
		}
		else if (type == "minecraft:crafting_table")
		{
			nativeType = 1;
			kind = Session189::WindowKind189::Workbench;
		}
		else if (type == "minecraft:furnace")
		{
			nativeType = 2;
			kind = Session189::WindowKind189::Furnace;
		}
		else if (type == "minecraft:dispenser" || type == "minecraft:dropper")
		{
			nativeType = 3;
			kind = Session189::WindowKind189::Dispenser;
		}
		else if (type == "minecraft:enchanting_table")
		{
			nativeType = 4;
			kind = Session189::WindowKind189::Enchantment;
		}
		else if (type == "minecraft:brewing_stand")
		{
			nativeType = 5;
			kind = Session189::WindowKind189::Brewing;
		}
		else if (type == "minecraft:villager")
		{
			// Java 1.5.2 (proto 61): villager (6), beacon (7), anvil (8), hopper (9) are native containers.
			nativeType = 6;
		}
		else if (type == "minecraft:beacon")
		{
			nativeType = 7;
		}
		else if (type == "minecraft:anvil")
		{
			nativeType = 8;
		}
		else if (type == "minecraft:hopper")
		{
			nativeType = 9;
		}
		if (nativeType < 0)
		{
			Writer close;
			close.u8(windowId);
			emit189(0x0D, close, out.replyFrames);
			Writer m;
			m.str125("container.notSupported", 119);
			pushNative(out, kNChat, m);
			return;
		}
		s.openWindows[windowId] = kind;
		Writer w;
		w.u8(windowId);
		w.i8(static_cast<int8_t>(nativeType));
		w.str125(chatToText(titleJson), 32);
		w.u8(slots);
		// Java 1.5.2 (proto 61, Packet100OpenWindow): trailing useProvidedWindowTitle boolean.
		w.u8(0);
		pushNative(out, kNOpenWindow, w);
		return;
	}
	case kWindowClose:
	{
		const uint8_t windowId = c.u8();
		if (!c.ok)
			return;
		s.openWindows.erase(windowId);
		Writer w;
		w.i8(static_cast<int8_t>(windowId));
		pushNative(out, kNCloseWindow, w);
		return;
	}
	case kSetSlot:
	{
		const int8_t windowId = c.i8(); // -1 = the held cursor item
		int16_t slot = c.i16();
		Writer stack;
		if (!convertSlot189To125(c, stack))
			return;
		if (windowId > 0)
		{
			const auto wit = s.openWindows.find(static_cast<uint8_t>(windowId));
			if (wit != s.openWindows.end() &&
			    wit->second == Session189::WindowKind189::Enchantment)
			{
				if (slot == 1)
					return; // 1.8 lapis slot has no 1.2.5 counterpart
				if (slot >= 2)
					slot = static_cast<int16_t>(slot - 1);
			}
		}
		Writer w;
		w.i8(windowId);
		w.i16(slot);
		w.raw(stack.b);
		pushNative(out, kNSetSlot, w);
		return;
	}
	case kWindowItems:
	{
		const uint8_t windowId = c.u8();
		const int16_t count = c.i16();
		if (!c.ok || count < 0)
			return;
		const auto wit = s.openWindows.find(windowId);
		const bool isEnchant =
		    wit != s.openWindows.end() &&
		    wit->second == Session189::WindowKind189::Enchantment;
		std::vector<std::vector<uint8_t>> convertedSlots;
		convertedSlots.reserve(static_cast<std::size_t>(count));
		for (int16_t i = 0; i < count; i++)
		{
			Writer stack;
			if (!convertSlot189To125(c, stack))
				return;
			if (isEnchant && i == 1)
				continue; // skip 1.8 lapis slot
			convertedSlots.push_back(std::move(stack.b));
		}
		Writer w;
		w.i8(static_cast<int8_t>(windowId));
		w.i16(static_cast<int16_t>(convertedSlots.size()));
		for (const auto &sb : convertedSlots)
			w.raw(sb);
		pushNative(out, kNWindowItems, w);
		return;
	}
	case kUpdateSign:
	{
		// 1.8.9: location (packed position), 4 strings (VarInt bytes,
		// UTF-8). Native Packet130 carries the same four lines but with the
		// position as three separate ints (Y a SHORT) and the strings as
		// u16-count UTF-16 -- the same pair of differences the serverbound
		// half handles. Native sign lines are 15 characters, so anything
		// longer is truncated (the GUI caps what can be typed back).
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		std::string lines[4];
		for (int i = 0; i < 4; i++)
		{
			lines[i] = truncateUtf8(c.str189(), 15);
			if (!c.ok)
				return;
		}
		if (y < INT16_MIN || y > INT16_MAX)
			return; // native SHORT field
		Writer w;
		w.i32(x);
		w.i16(static_cast<int16_t>(y));
		w.i32(z);
		for (int i = 0; i < 4; i++)
			w.str125(lines[i], 15);
		pushNative(out, kNUpdateSign, w);
		return;
	}
	case kTileEntityData:
	{
		// 1.8.9: location, action(u8), NBT(optional). Native Packet132
		// carries location, an action byte and three ints -- it has no NBT
		// body, so a spawner's delay/type or a skull owner cannot round
		// trip. Dropped: signs arrive through kUpdateSign, so the visible
		// text is unaffected, and the framing needs no read-back.
		return;
	}
	case kOpenSignEntity:
	{
		// 1.8 asks the client to open the sign editor; protocol 29 has no
		// such packet -- the native editor opens on right click, so a 1.8
		// server's push is dropped and the player opens signs the native
		// way.
		return;
	}
	case kUpdateProgressBar:
	{
		const uint8_t windowId = c.u8();
		int16_t property = c.i16();
		const int16_t value = c.i16();
		if (!c.ok)
			return;
		const auto wit = s.openWindows.find(windowId);
		if (wit != s.openWindows.end())
		{
			if (wit->second == Session189::WindowKind189::Furnace)
			{
				// 1.8 furnace: 0=burnTime, 1=maxBurn, 2=cookTime, 3=totalCook
				// Native 1.2.5 furnace: 0=cookTime, 1=burnTime, 2=currentItemBurnTime
				if (property == 0) property = 1;
				else if (property == 1) property = 2;
				else if (property == 2) property = 0;
				else return;
			}
			else if (wit->second == Session189::WindowKind189::Enchantment &&
			         property > 2)
			{
				return; // drop 1.8 enchant seed / hint properties
			}
		}
		Writer w;
		w.i8(static_cast<int8_t>(windowId));
		w.i16(property);
		w.i16(value);
		pushNative(out, kNUpdateProgressBar, w);
		return;
	}
	case kTransaction:
	{
		const int8_t windowId = c.i8();
		const int16_t action = c.i16();
		const bool accepted = c.u8() != 0;
		if (!c.ok)
			return;
		Writer w;
		w.i8(windowId);
		w.i16(action);
		w.u8(accepted ? 1 : 0);
		pushNative(out, kNTransaction, w);
		return;
	}
	case kChunkData:
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const bool groundUp = c.u8() != 0;
		const uint16_t bitmask = c.u16();
		const uint32_t size = c.varint();
		if (!c.ok || size > c.left)
			return;
		const uint8_t *data = c.p;
		const bool skylight = s.dimension.load(std::memory_order_acquire) == 0;
		if (bitmask == 0)
		{
			// Unload: Java 1.5.2 (proto 61) unloads via Packet51MapChunk(groundUp=1, primary=0, add=0, len=0).
			Writer w;
			w.i32(cx);
			w.i32(cz);
			w.u8(1);
			w.u16(0);
			w.u16(0);
			w.i32(0);
			pushNative(out, kNMapChunk, w);
			return;
		}
		// 1.8 appends the 256 biome bytes after the section data when
		// groundUp is set (the selftest-caught split).
		const uint8_t *sections = data;
		std::size_t sectionsLen = size;
		const uint8_t *biome = nullptr;
		if (groundUp)
		{
			if (size < 256)
				return;
			sectionsLen = size - 256;
			biome = data + sectionsLen;
		}
		uint16_t primary = 0, add = 0;
		std::vector<uint8_t> raw;
		if (!convertChunkSections(bitmask, sections, sectionsLen, skylight,
		                          primary, add, raw))
			return;
		out.chunks.push_back(ConvertedChunk());
		ConvertedChunk &converted = out.chunks.back();
		converted.x = cx;
		converted.z = cz;
		converted.groundUp = groundUp;
		converted.primary = primary;
		converted.add = add;
		converted.raw = std::move(raw);
		if (biome != nullptr)
		{
			converted.biome.resize(256);
			for (int i = 0; i < 256; i++)
				converted.biome[static_cast<std::size_t>(i)] = protocol::mapBiomeTo125(biome[i]);
		}
		// The prechunk + mapchunk pair is emitted once, by the IO layer's
		// appendDecoded; pushing a prechunk here as well would make the
		// native client load the chunk twice.
		return;
	}
	case kMapChunkBulk:
	{
		// Vanilla batches the initial terrain into 0x26 packets (Paper sends
		// up to ten columns per packet). Protocol 47 layout: boolean
		// skylight, VarInt column count, count * (i32 x, i32 z, u16 bitmask),
		// then each column's plane-major section payload followed by the
		// 256-byte biome array.
		const bool skylight = c.u8() != 0;
		const uint32_t count = c.varint();
		if (!c.ok || count == 0 || count > kMaxBulkColumns)
			return;
		struct BulkMeta
		{
			int32_t x = 0;
			int32_t z = 0;
			uint16_t mask = 0;
		};
		std::vector<BulkMeta> metas(count);
		for (uint32_t i = 0; i < count; i++)
		{
			metas[i].x = c.i32();
			metas[i].z = c.i32();
			metas[i].mask = c.u16();
		}
		if (!c.ok)
			return;
		out.chunks.reserve(out.chunks.size() + count);
		for (uint32_t i = 0; i < count; i++)
		{
			const BulkMeta &m = metas[i];
			uint32_t sections = 0;
			for (int sec = 0; sec < 16; sec++)
				if ((m.mask >> sec) & 1)
					sections++;
			const std::size_t payload =
			    static_cast<std::size_t>(sections) * (8192u + (skylight ? 4096u : 2048u));
			const std::size_t need = payload + 256u; // one biome array per column
			if (need > c.left)
				return; // malformed tail: drop, framing already consumed it
			if (m.mask == 0)
			{
				// Column unload entry; consume biome block so later entries stay aligned.
				Writer w;
				w.i32(m.x);
				w.i32(m.z);
				w.u8(1);
				w.u16(0);
				w.u16(0);
				w.i32(0);
				pushNative(out, kNMapChunk, w);
				c.p += need;
				c.left -= need;
				continue;
			}
			ConvertedChunk converted;
			converted.x = m.x;
			converted.z = m.z;
			converted.groundUp = true; // bulk is always full-column
			if (!convertChunkSections(m.mask, c.p, payload, skylight, converted.primary,
			                          converted.add, converted.raw))
				return;
			converted.biome.resize(256);
			for (int bi = 0; bi < 256; bi++)
				converted.biome[static_cast<std::size_t>(bi)] =
				    protocol::mapBiomeTo125(c.p[payload + static_cast<std::size_t>(bi)]);
			out.chunks.push_back(std::move(converted));
			c.p += need;
			c.left -= need;
		}
		return;
	}
	case kMultiBlockChange:
	{
		const int32_t cx = c.i32(), cz = c.i32();
		const uint32_t count = c.varint();
		if (!c.ok || count > 4096)
			return;
		std::vector<uint16_t> records;
		records.reserve(static_cast<std::size_t>(count) * 2);
		for (uint32_t i = 0; i < count; i++)
		{
			const uint16_t coord = c.u16();
			const uint32_t blockId = c.varint();
			if (!c.ok)
				return;
			const uint16_t srcId = static_cast<uint16_t>((blockId >> 4) & 0xFFF);
			const uint8_t srcMeta = static_cast<uint8_t>(blockId & 0xF);
			const protocol::MappedBlock mb = protocol::mapPreFlatteningBlock(srcId, srcMeta);
			records.push_back(coord);
			records.push_back(static_cast<uint16_t>(((mb.id & 0xFFF) << 4) | (mb.meta & 0xF)));
		}
		if (records.empty())
			return;
		Writer w;
		w.i32(cx);
		w.i32(cz);
		w.i16(static_cast<int16_t>(count));
		w.i32(static_cast<int32_t>(count) * 4);
		for (const uint16_t v : records)
			w.u16(v);
		pushNative(out, kNMultiBlock, w);
		return;
	}
	case kBlockChange:
	{
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		const uint32_t blockId = c.varint();
		if (!c.ok)
			return;
		const uint16_t srcId = static_cast<uint16_t>((blockId >> 4) & 0xFFF);
		const uint8_t srcMeta = static_cast<uint8_t>(blockId & 0xF);
		const protocol::MappedBlock mb = protocol::mapPreFlatteningBlock(srcId, srcMeta);
		// Java 1.5.2 (proto 61, Packet53BlockChange): 16-bit block ID handles >=256 natively.
		Writer w;
		w.i32(x);
		w.u8(static_cast<uint8_t>(y));
		w.i32(z);
		w.u16(mb.id);
		w.u8(static_cast<uint8_t>(mb.meta & 0xF));
		pushNative(out, kNBlockChange, w);
		return;
	}
	case kBlockAction:
	{
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		const uint8_t byte1 = c.u8(); // note block: pitch
		const uint8_t byte2 = c.u8(); // note block: instrument
		const uint32_t blockId = c.varint();
		if (!c.ok)
			return;
		if (blockId != 25) // Block 25 = note block on both protocols
			return;
		Writer w;
		w.i32(x);
		w.i16(static_cast<int16_t>(y));
		w.i32(z);
		w.u8(byte2 > 4 ? 0 : byte2);
		w.u8(byte1 > 24 ? 24 : byte1);
		// Java 1.5.2 (proto 61, Packet54PlayNoteBlock): trailing blockId short.
		w.u16(static_cast<uint16_t>(blockId));
		pushNative(out, kNPlayNoteBlock, w);
		return;
	}
	case kWorldEvent:
	{
		const int32_t effectId = c.i32();
		int32_t x = 0, y = 0, z = 0;
		decodePosition(c.i64(), x, y, z);
		const int32_t data = c.i32();
		const uint8_t global = c.u8();
		if (!c.ok)
			return;
		if (y < -128 || y > 127)
			return; // native byte field
		Writer w;
		w.i32(effectId);
		w.i32(x);
		w.i8(static_cast<int8_t>(y));
		w.i32(z);
		w.i32(data);
		// Java 1.5.2 (proto 61, Packet61DoorChange): trailing disableRelativeVolume boolean.
		w.u8(global ? 1 : 0);
		pushNative(out, kNDoorChange, w);
		return;
	}
	case kNamedSoundEffect:
	{
		const std::string name = c.str189();
		const int32_t fx = c.i32();
		const int32_t fy = c.i32();
		const int32_t fz = c.i32();
		c.f32(); // volume: dropped, the native switch hard-wires it
		c.u8();  // pitch: dropped likewise
		if (!c.ok || c.left != 0)
			return;
		int32_t effect = 0, data = 0;
		if (!mapNamedSoundEffect189(name, effect, data))
			return;
		const int32_t x = fixed8ToBlock(fx);
		const int32_t y = fixed8ToBlock(fy);
		const int32_t z = fixed8ToBlock(fz);
		if (y < -128 || y > 127)
			return; // native byte field
		Writer w;
		w.i32(effect);
		w.i32(x);
		w.i8(static_cast<int8_t>(y));
		w.i32(z);
		w.i32(data);
		w.u8(0);
		pushNative(out, kNDoorChange, w);
		return;
	}
	case kWorldParticles:
	{
		// 1.8.9: particleId(i32), longDistance(bool), x/y/z(f32),
		// offsetX/Y/Z(f32), particleData(f32), particles(i32) and then a
		// per-id data tail: two VarInts for iconcrack_ (36), one VarInt
		// for blockcrack_ (37) and blockdust_ (38), nothing else. Only
		// the two block particles have a native form (aux effect 2001);
		// everything else is read to stay aligned and dropped.
		const int32_t particleId = c.i32();
		c.u8(); // longDistance
		const float px = c.f32(), py = c.f32(), pz = c.f32();
		c.f32(); // offsetX
		c.f32(); // offsetY
		c.f32(); // offsetZ
		c.f32(); // particleData
		const int32_t particles = c.i32();
		if (!c.ok || particles < 0 || particles > 4096)
			return; // sanity bound for a malformed/hostile frame
		uint32_t particleData = 0;
		switch (particleId)
		{
		case 36: // iconcrack_: item id + item meta
			c.varint();
			c.varint();
			break;
		case 37: // blockcrack_ / blockdust_: blockId | (meta << 12)
		case 38:
			particleData = c.varint();
			break;
		default:
			break;
		}
		if (!c.ok || c.left != 0)
			return;
		int32_t effect = 0, data = 0;
		if (!mapWorldParticleToAuxSfx189(particleId))
			return;
		effect = 2001; // block-break effect
		data = static_cast<int32_t>(particleData);
		const int32_t x = floatToBlock(px);
		const int32_t y = floatToBlock(py);
		const int32_t z = floatToBlock(pz);
		if (y < -128 || y > 127)
			return; // native byte field
		Writer w;
		w.i32(effect);
		w.i32(x);
		w.i8(static_cast<int8_t>(y));
		w.i32(z);
		w.i32(data);
		w.u8(0);
		pushNative(out, kNDoorChange, w);
		return;
	}
	case kStatistics:
	{
		// 1.8.9: VarInt count + {name(String), value(VarInt)} per entry.
		// The native packet is one statistic per frame (statId i32, amount
		// i8), and the client never requests them, so each entry becomes
		// its own native Packet200 and unmappable names are dropped.
		const uint32_t count = c.varint();
		if (!c.ok || count > 512)
			return; // sanity bound for a malformed/hostile frame
		for (uint32_t i = 0; i < count; i++)
		{
			const std::string name = c.str189();
			const int32_t value = c.svarint();
			if (!c.ok)
				return;
			int32_t statId = 0;
			if (!mapStatisticName189(name, statId))
				continue;
			Writer w;
			w.i32(statId);
			w.i8(clampStatAmount(value));
			pushNative(out, kNStatistic, w);
		}
		return;
	}
	case kExplosion:
	{
		// 1.8.9: x/y/z (f32), radius (f32), count(i32) + count * (x, y, z)
		// as i8 offsets, then the player motion (f32 x3) that 1.8 clients
		// add to their velocity. Native Packet60 has the same shape minus
		// the motion: the port's Explosion applies the knockback itself,
		// exactly as it would on a protocol-29 server, so those three
		// floats are read and discarded.
		const float ex = c.f32();
		const float ey = c.f32();
		const float ez = c.f32();
		const float radius = c.f32();
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 4096)
			return;
		if (c.left < static_cast<std::size_t>(count) * 3 + 12)
			return;
		Writer w;
		w.f64(static_cast<double>(ex));
		w.f64(static_cast<double>(ey));
		w.f64(static_cast<double>(ez));
		w.f32(radius);
		w.i32(count);
		for (int32_t i = 0; i < count; i++)
		{
			w.i8(c.i8());
			w.i8(c.i8());
			w.i8(c.i8());
			if (!c.ok)
				return;
		}
		// Java 1.5.2 (proto 61, Packet60Explosion): 3 trailing player velocity floats.
		w.f32(c.f32());
		w.f32(c.f32());
		w.f32(c.f32());
		if (!c.ok)
			return;
		pushNative(out, kNExplosion, w);
		return;
	}
	case kPlayerList:
	{
		const uint32_t action = c.varint();
		const uint32_t count = c.varint();
		if (!c.ok || count > 1024)
			return;
		for (uint32_t i = 0; i < count; i++)
		{
			std::string uuid(16, '\0');
			for (int b = 0; b < 16; b++)
				uuid[static_cast<std::size_t>(b)] = static_cast<char>(c.u8());
			switch (action)
			{
			case 0: // add player
			{
				const std::string name = c.str189();
				const uint32_t properties = c.varint();
				for (uint32_t p = 0; p < properties && c.ok; p++)
				{
					c.str189(); // property name
					c.str189(); // value
					if (c.u8() != 0)
						c.str189(); // signature
				}
				c.varint(); // gamemode
				const int32_t ping = c.svarint();
				if (c.u8() != 0)
					c.str189(); // display name
				if (!c.ok)
					return;
				if (!name.empty())
					s.playerNames[uuid] = name;
				Writer w;
				w.str125(name.empty() ? "Player" : name, 16);
				w.u8(1); // online
				w.i16(static_cast<int16_t>(ping < 0
				                               ? 0
				                               : (ping > 32767 ? 32767 : ping)));
				pushNative(out, kNPlayerList, w);
				break;
			}
			case 1: // update gamemode: no native field
				c.varint();
				break;
			case 2: // update latency: NetClientHandler updates playerInfoMap[name] in-place
			{
				const int32_t ping = c.svarint();
				const auto entry = s.playerNames.find(uuid);
				if (entry != s.playerNames.end() && !entry->second.empty())
				{
					Writer w;
					w.str125(entry->second, 16);
					w.u8(1);
					w.i16(static_cast<int16_t>(ping < 0
					                               ? 0
					                               : (ping > 32767 ? 32767 : ping)));
					pushNative(out, kNPlayerList, w);
				}
				break;
			}
			case 3: // update display name: not representable
				if (c.u8() != 0)
					c.str189();
				break;
			case 4: // remove player
			{
				std::string name = "Player";
				const auto entry = s.playerNames.find(uuid);
				if (entry != s.playerNames.end())
				{
					if (!entry->second.empty())
						name = entry->second;
					s.playerNames.erase(entry);
				}
				Writer w;
				w.str125(name, 16);
				w.u8(0); // offline
				w.i16(0);
				pushNative(out, kNPlayerList, w);
				break;
			}
			default:
				return; // unknown action: cannot stay aligned
			}
			if (!c.ok)
				return;
		}
		return;
	}
	case kPluginMessage:
	{
		const std::string channel = c.str189();
		if (!c.ok || c.left > 32766)
			return;
		if (channel == "MC|TrList")
		{
			// Java 1.5.2 (MerchantRecipeList.readRecipiesFromStream) wants proto-61 ItemStacks
			// and no uses/maxUses ints; 1.8 trades carry raw-NBT slots plus those two ints.
			// Forwarding the 1.8 bytes as-is misaligned the villager GUI.
			Writer tr;
			tr.i32(c.i32()); // window id
			const uint8_t count = c.u8();
			tr.u8(count);
			for (uint8_t i = 0; i < count && c.ok; i++)
			{
				if (!convertSlot189To125(c, tr) || !convertSlot189To125(c, tr))
					return;
				const uint8_t hasSecond = c.u8();
				tr.u8(hasSecond != 0 ? 1 : 0);
				if (hasSecond != 0 && !convertSlot189To125(c, tr))
					return;
				tr.u8(c.u8() != 0 ? 1 : 0); // disabled
				c.i32();                    // uses (1.8 only)
				c.i32();                    // max uses (1.8 only)
			}
			if (!c.ok || tr.b.size() > 32766)
				return;
			Writer w;
			w.str125(channel, 20);
			w.i16(static_cast<int16_t>(tr.b.size()));
			w.raw(tr.b);
			pushNative(out, kNPlugin, w);
			return;
		}
		Writer w;
		w.str125(channel, 16);
		w.i16(static_cast<int16_t>(c.left));
		w.raw(c.p, c.left);
		pushNative(out, kNPlugin, w);
		return;
	}
	case kDisconnect:
	{
		pushKick(out, chatToText(c.str189()));
		return;
	}
	case kPlaySetCompression:
	{
		s.compressionThreshold.store(c.svarint(), std::memory_order_release);
		return;
	}
	case kResourcePackSend:
	{
		(void)c.str189(); // url
		const std::string hash = c.str189();
		if (!c.ok)
			return;
		// Acknowledge ACCEPTED (3) and LOADED (0) so vanilla/Bungee/Proxy
		// servers requiring resource-pack handshake do not kick the client.
		for (int32_t status : {3, 0})
		{
			Writer w;
			w.str189(hash);
			w.varint(status);
			emit189(0x19, w, out.replyFrames);
		}
		return;
	}
	default:
		return; // cosmetic/unsupported: each 1.8 frame is independent
	}
}

// -- status -----------------------------------------------------------------------

namespace
{

void dumpNode(const AuthJson::Value &node, std::string &out)
{
	switch (node.type)
	{
	case AuthJson::Value::Type::Null:
		out += "null";
		return;
	case AuthJson::Value::Type::Bool:
		out += node.boolean ? "true" : "false";
		return;
	case AuthJson::Value::Type::Number:
	{
		char buf[32];
		std::snprintf(buf, sizeof(buf), "%.17g", node.number);
		out += buf;
		return;
	}
	case AuthJson::Value::Type::String:
		out += '"';
		out += AuthJson::escape(node.text);
		out += '"';
		return;
	case AuthJson::Value::Type::Array:
		out += '[';
		for (std::size_t i = 0; i < node.array.size(); i++)
		{
			if (i)
				out += ',';
			dumpNode(node.array[i], out);
		}
		out += ']';
		return;
	case AuthJson::Value::Type::Object:
		out += '{';
		for (std::size_t i = 0; i < node.object.size(); i++)
		{
			if (i)
				out += ',';
			out += '"';
			out += AuthJson::escape(node.object[i].first);
			out += "\":";
			dumpNode(node.object[i].second, out);
		}
		out += '}';
		return;
	}
}

} // namespace

bool statusTo125(const std::string &statusJson, std::string &motdOut,
                 int &onlineOut, int &maxOut,
                 std::vector<std::string> *playerNamesOut,
                 std::string *faviconOut)
{
	if (playerNamesOut != nullptr)
		playerNamesOut->clear();
	if (faviconOut != nullptr)
		faviconOut->clear();
	AuthJson::Value root;
	if (!AuthJson::parse(statusJson, root))
		return false;
	// Java 1.7.10 ServerListEntryNormal.func_148297_b: the icon is a base64 PNG behind this prefix
	// (64x64). 48 KB of text is far more than any 64x64 PNG needs; bigger ones are ignored.
	if (faviconOut != nullptr)
	{
		static const char kPrefix[] = "data:image/png;base64,";
		if (const AuthJson::Value *icon = root.member("favicon"))
			if (icon->type == AuthJson::Value::Type::String && icon->text.size() < 48 * 1024 &&
			    icon->text.compare(0, sizeof(kPrefix) - 1, kPrefix) == 0)
				*faviconOut = icon->text.substr(sizeof(kPrefix) - 1);
	}
	motdOut.clear();
	if (const AuthJson::Value *desc = root.member("description"))
	{
		if (desc->type == AuthJson::Value::Type::String)
			motdOut = desc->text;
		else if (desc->type == AuthJson::Value::Type::Object)
		{
			std::string rebuilt;
			dumpNode(*desc, rebuilt);
			motdOut = chatToText(rebuilt);
		}
	}
	motdOut = sanitizeMotd(motdOut);
	motdOut = truncateUtf8(motdOut, 60);
	onlineOut = 0;
	maxOut = 0;
	if (const AuthJson::Value *players = root.member("players"))
	{
		if (const AuthJson::Value *online = players->member("online"))
		{
			long long v = 0;
			if (online->numberAsInteger(v))
				onlineOut = static_cast<int>(v);
		}
		if (const AuthJson::Value *max = players->member("max"))
		{
			long long v = 0;
			if (max->numberAsInteger(v))
				maxOut = static_cast<int>(v);
		}
		// players.sample is optional and is only what the server decided to
		// publish, but it is the one place a status ping exposes names. The
		// cap keeps a hostile/large response from becoming a huge row list.
		if (playerNamesOut != nullptr)
		{
			constexpr std::size_t kMaxPlayerSample = 1024;
			constexpr std::size_t kMaxPlayerNameLength = 32;
			if (const AuthJson::Value *sample = players->member("sample"))
			{
				if (sample->type == AuthJson::Value::Type::Array)
				{
					for (const AuthJson::Value &entry : sample->array)
					{
						if (playerNamesOut->size() >= kMaxPlayerSample)
							break;
						if (entry.type != AuthJson::Value::Type::Object)
							continue;
						const AuthJson::Value *name = entry.member("name");
						if (name == nullptr || name->type != AuthJson::Value::Type::String)
							continue;
						std::string cleaned =
							truncateUtf8(sanitizeMotd(name->text), kMaxPlayerNameLength);
						if (!cleaned.empty())
							playerNamesOut->push_back(cleaned);
					}
				}
			}
		}
	}
	return true;
}

} // namespace translator189
