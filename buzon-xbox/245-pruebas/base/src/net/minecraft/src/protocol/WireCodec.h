#pragma once

// Clean-room wire encoding/decoding helpers shared across all OptiCraft
// Heritage protocol adapters (Pre-Netty, Netty 1.7-1.12.2, Modern 1.13-26.x, Bedrock).

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <istream>
#include <string>
#include <vector>

namespace protocol
{

struct ByteWriter
{
	std::vector<uint8_t> buf;

	void reserve(std::size_t n) { buf.reserve(n); }
	void clear() { buf.clear(); }

	void u8(uint8_t v) { buf.push_back(v); }
	void i8(int8_t v) { buf.push_back(static_cast<uint8_t>(v)); }

	void i16(int16_t v)
	{
		const uint16_t u = static_cast<uint16_t>(v);
		buf.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
		buf.push_back(static_cast<uint8_t>(u & 0xFF));
	}

	void u16(uint16_t v)
	{
		buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
		buf.push_back(static_cast<uint8_t>(v & 0xFF));
	}

	void le16(uint16_t v)
	{
		buf.push_back(static_cast<uint8_t>(v & 0xFF));
		buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
	}

	void i32(int32_t v)
	{
		const uint32_t u = static_cast<uint32_t>(v);
		buf.push_back(static_cast<uint8_t>((u >> 24) & 0xFF));
		buf.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
		buf.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
		buf.push_back(static_cast<uint8_t>(u & 0xFF));
	}

	void u32(uint32_t u)
	{
		buf.push_back(static_cast<uint8_t>((u >> 24) & 0xFF));
		buf.push_back(static_cast<uint8_t>((u >> 16) & 0xFF));
		buf.push_back(static_cast<uint8_t>((u >> 8) & 0xFF));
		buf.push_back(static_cast<uint8_t>(u & 0xFF));
	}

	void le32(uint32_t v)
	{
		buf.push_back(static_cast<uint8_t>(v & 0xFF));
		buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
		buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
		buf.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
	}

	void i64(int64_t v)
	{
		const uint64_t u = static_cast<uint64_t>(v);
		for (int s = 56; s >= 0; s -= 8)
			buf.push_back(static_cast<uint8_t>((u >> s) & 0xFF));
	}

	void le64(uint64_t v)
	{
		for (int s = 0; s <= 56; s += 8)
			buf.push_back(static_cast<uint8_t>((v >> s) & 0xFF));
	}

	void f32(float v)
	{
		uint32_t u = 0;
		std::memcpy(&u, &v, 4);
		i32(static_cast<int32_t>(u));
	}

	void leF32(float v)
	{
		uint32_t u = 0;
		std::memcpy(&u, &v, 4);
		le32(u);
	}

	void f64(double v)
	{
		uint64_t u = 0;
		std::memcpy(&u, &v, 8);
		i64(static_cast<int64_t>(u));
	}

	void bytes(const uint8_t *p, std::size_t n)
	{
		if (p != nullptr && n > 0)
			buf.insert(buf.end(), p, p + n);
	}

	void bytes(const std::vector<uint8_t> &v) { bytes(v.data(), v.size()); }

	void varint(int32_t value)
	{
		uint32_t u = static_cast<uint32_t>(value);
		while ((u & ~0x7Fu) != 0)
		{
			buf.push_back(static_cast<uint8_t>((u & 0x7Fu) | 0x80u));
			u >>= 7;
		}
		buf.push_back(static_cast<uint8_t>(u));
	}

	void varlong(int64_t value)
	{
		uint64_t u = static_cast<uint64_t>(value);
		while ((u & ~0x7Full) != 0)
		{
			buf.push_back(static_cast<uint8_t>((u & 0x7Full) | 0x80ull));
			u >>= 7;
		}
		buf.push_back(static_cast<uint8_t>(u));
	}

	void zigzag32(int32_t value)
	{
		const uint32_t zz =
		    (static_cast<uint32_t>(value) << 1) ^ static_cast<uint32_t>(value >> 31);
		varint(static_cast<int32_t>(zz));
	}

	void zigzag64(int64_t value)
	{
		const uint64_t zz =
		    (static_cast<uint64_t>(value) << 1) ^ static_cast<uint64_t>(value >> 63);
		varlong(static_cast<int64_t>(zz));
	}

	void utf8String(const std::string &s)
	{
		varint(static_cast<int32_t>(s.size()));
		bytes(reinterpret_cast<const uint8_t *>(s.data()), s.size());
	}

	void str16BE(const std::string &s)
	{
		// Emit ASCII / UTF-8 code units widened to BMP UTF-16BE (matches Packet::writeString).
		std::vector<uint16_t> chars;
		chars.reserve(s.size());
		for (std::size_t i = 0; i < s.size();)
		{
			const uint8_t b = static_cast<uint8_t>(s[i]);
			uint32_t cp = b;
			if ((b & 0xE0) == 0xC0 && i + 1 < s.size())
			{
				cp = ((b & 0x1Fu) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3Fu);
				i += 2;
			}
			else if ((b & 0xF0) == 0xE0 && i + 2 < s.size())
			{
				cp = ((b & 0x0Fu) << 12) |
				     ((static_cast<uint8_t>(s[i + 1]) & 0x3Fu) << 6) |
				     (static_cast<uint8_t>(s[i + 2]) & 0x3Fu);
				i += 3;
			}
			else
			{
				++i;
			}
			chars.push_back(static_cast<uint16_t>(cp <= 0xFFFFu ? cp : '?'));
		}
		i16(static_cast<int16_t>(chars.size()));
		for (uint16_t c : chars)
			u16(c);
	}

	void position18(int32_t x, int32_t y, int32_t z)
	{
		const uint64_t v =
		    ((static_cast<uint64_t>(x) & 0x3FFFFFFull) << 38) |
		    ((static_cast<uint64_t>(y) & 0xFFFull) << 26) |
		    (static_cast<uint64_t>(z) & 0x3FFFFFFull);
		i64(static_cast<int64_t>(v));
	}

	void position114(int32_t x, int32_t y, int32_t z)
	{
		const uint64_t v =
		    ((static_cast<uint64_t>(x) & 0x3FFFFFFull) << 38) |
		    ((static_cast<uint64_t>(z) & 0x3FFFFFFull) << 12) |
		    (static_cast<uint64_t>(y) & 0xFFFull);
		i64(static_cast<int64_t>(v));
	}
};

struct ByteCursor
{
	const uint8_t *p = nullptr;
	std::size_t left = 0;
	bool ok = true;

	ByteCursor() = default;
	ByteCursor(const uint8_t *ptr, std::size_t len) : p(ptr), left(len), ok(ptr != nullptr || len == 0) {}

	bool need(std::size_t n)
	{
		if (left < n)
		{
			ok = false;
			return false;
		}
		return true;
	}

	bool bytes(void *dst, std::size_t n)
	{
		if (!need(n))
			return false;
		if (n > 0 && dst != nullptr)
			std::memcpy(dst, p, n);
		p += n;
		left -= n;
		return true;
	}

	uint8_t u8()
	{
		if (!need(1))
			return 0;
		const uint8_t v = *p++;
		--left;
		return v;
	}

	int8_t i8() { return static_cast<int8_t>(u8()); }

	uint16_t u16()
	{
		if (!need(2))
			return 0;
		const uint16_t v = static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
		p += 2;
		left -= 2;
		return v;
	}

	int16_t i16() { return static_cast<int16_t>(u16()); }

	uint16_t le16()
	{
		if (!need(2))
			return 0;
		const uint16_t v = static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8));
		p += 2;
		left -= 2;
		return v;
	}

	uint32_t u32()
	{
		if (!need(4))
			return 0;
		const uint32_t v = (static_cast<uint32_t>(p[0]) << 24) |
		                   (static_cast<uint32_t>(p[1]) << 16) |
		                   (static_cast<uint32_t>(p[2]) << 8) |
		                   static_cast<uint32_t>(p[3]);
		p += 4;
		left -= 4;
		return v;
	}

	int32_t i32() { return static_cast<int32_t>(u32()); }

	uint32_t le32()
	{
		if (!need(4))
			return 0;
		const uint32_t v = static_cast<uint32_t>(p[0]) |
		                   (static_cast<uint32_t>(p[1]) << 8) |
		                   (static_cast<uint32_t>(p[2]) << 16) |
		                   (static_cast<uint32_t>(p[3]) << 24);
		p += 4;
		left -= 4;
		return v;
	}

	uint64_t u64()
	{
		if (!need(8))
			return 0;
		uint64_t v = 0;
		for (int i = 0; i < 8; ++i)
			v = (v << 8) | p[i];
		p += 8;
		left -= 8;
		return v;
	}

	int64_t i64() { return static_cast<int64_t>(u64()); }

	uint64_t le64()
	{
		if (!need(8))
			return 0;
		uint64_t v = 0;
		for (int i = 7; i >= 0; --i)
			v = (v << 8) | p[i];
		p += 8;
		left -= 8;
		return v;
	}

	float f32()
	{
		const uint32_t u = u32();
		float f = 0.0f;
		std::memcpy(&f, &u, 4);
		return f;
	}

	float leF32()
	{
		const uint32_t u = le32();
		float f = 0.0f;
		std::memcpy(&f, &u, 4);
		return f;
	}

	double f64()
	{
		const uint64_t u = u64();
		double d = 0.0;
		std::memcpy(&d, &u, 8);
		return d;
	}

	int32_t varint()
	{
		uint32_t result = 0;
		int shift = 0;
		for (int i = 0; i < 5; ++i)
		{
			if (!need(1))
				return 0;
			const uint8_t b = u8();
			result |= static_cast<uint32_t>(b & 0x7Fu) << shift;
			if ((b & 0x80u) == 0)
				return static_cast<int32_t>(result);
			shift += 7;
		}
		ok = false;
		return 0;
	}

	int64_t varlong()
	{
		uint64_t result = 0;
		int shift = 0;
		for (int i = 0; i < 10; ++i)
		{
			if (!need(1))
				return 0;
			const uint8_t b = u8();
			result |= static_cast<uint64_t>(b & 0x7Fu) << shift;
			if ((b & 0x80u) == 0)
				return static_cast<int64_t>(result);
			shift += 7;
		}
		ok = false;
		return 0;
	}

	int32_t zigzag32()
	{
		const uint32_t u = static_cast<uint32_t>(varint());
		return static_cast<int32_t>((u >> 1) ^ (~(u & 1u) + 1u));
	}

	int64_t zigzag64()
	{
		const uint64_t u = static_cast<uint64_t>(varlong());
		return static_cast<int64_t>((u >> 1) ^ (~(u & 1ull) + 1ull));
	}

	std::string utf8String(std::size_t maxLen = 262144)
	{
		const int32_t n = varint();
		if (n < 0 || static_cast<std::size_t>(n) > maxLen || !need(static_cast<std::size_t>(n)))
		{
			ok = false;
			return {};
		}
		std::string s(reinterpret_cast<const char *>(p), static_cast<std::size_t>(n));
		p += n;
		left -= static_cast<std::size_t>(n);
		return s;
	}

	std::string str16BE(std::size_t maxChars = 65535)
	{
		const int16_t chars = i16();
		if (chars < 0 || static_cast<std::size_t>(chars) > maxChars ||
		    !need(static_cast<std::size_t>(chars) * 2))
		{
			ok = false;
			return {};
		}
		std::string s;
		s.reserve(static_cast<std::size_t>(chars));
		for (int16_t i = 0; i < chars; ++i)
		{
			const uint16_t cp = u16();
			if (cp < 0x80u)
				s.push_back(static_cast<char>(cp));
			else if (cp < 0x800u)
			{
				s.push_back(static_cast<char>(0xC0u | (cp >> 6)));
				s.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
			}
			else
			{
				s.push_back(static_cast<char>(0xE0u | (cp >> 12)));
				s.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
				s.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
			}
		}
		return s;
	}

	void skip(std::size_t n)
	{
		if (!need(n))
			return;
		p += n;
		left -= n;
	}

	static int32_t signExtend(uint64_t val, int bits)
	{
		const uint64_t sign = 1ull << (bits - 1);
		if ((val & sign) != 0)
			val |= ~((1ull << bits) - 1ull);
		return static_cast<int32_t>(val);
	}

	void position18(int32_t &x, int32_t &y, int32_t &z)
	{
		const uint64_t v = u64();
		x = signExtend((v >> 38) & 0x3FFFFFFull, 26);
		y = signExtend((v >> 26) & 0xFFFull, 12);
		z = signExtend(v & 0x3FFFFFFull, 26);
	}

	void position114(int32_t &x, int32_t &y, int32_t &z)
	{
		const uint64_t v = u64();
		x = signExtend((v >> 38) & 0x3FFFFFFull, 26);
		z = signExtend((v >> 12) & 0x3FFFFFFull, 26);
		y = signExtend(v & 0xFFFull, 12);
	}
};

// Stream-level helpers used for blocking reads from std::istream.
inline bool readExact(std::istream &is, uint8_t *dst, std::size_t n)
{
	if (n == 0)
		return true;
	is.read(reinterpret_cast<char *>(dst), static_cast<std::streamsize>(n));
	return is.gcount() == static_cast<std::streamsize>(n);
}

inline bool readStreamVarInt(std::istream &is, int32_t &out, std::vector<uint8_t> *rawBytes = nullptr)
{
	uint32_t val = 0;
	int shift = 0;
	for (int i = 0; i < 5; ++i)
	{
		char ch = 0;
		if (!is.get(ch))
			return false;
		const uint8_t b = static_cast<uint8_t>(ch);
		if (rawBytes != nullptr)
			rawBytes->push_back(b);
		val |= static_cast<uint32_t>(b & 0x7Fu) << shift;
		if ((b & 0x80u) == 0)
		{
			out = static_cast<int32_t>(val);
			return true;
		}
		shift += 7;
	}
	return false;
}

inline bool skipNbtPayload(ByteCursor &c, uint8_t tagType, int depth = 0)
{
	if (!c.ok || depth > 32)
		return false;
	switch (tagType)
	{
	case 0: return true;
	case 1: c.skip(1); return c.ok;
	case 2: c.skip(2); return c.ok;
	case 3: c.skip(4); return c.ok;
	case 4: c.skip(8); return c.ok;
	case 5: c.skip(4); return c.ok;
	case 6: c.skip(8); return c.ok;
	case 7:
	{
		const int32_t n = c.i32();
		if (n < 0)
		{
			c.ok = false;
			return false;
		}
		c.skip(static_cast<std::size_t>(n));
		return c.ok;
	}
	case 8:
	{
		const uint16_t n = c.u16();
		c.skip(n);
		return c.ok;
	}
	case 9:
	{
		const uint8_t elemType = c.u8();
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 1048576)
		{
			c.ok = false;
			return false;
		}
		for (int32_t i = 0; i < count; ++i)
		{
			if (!skipNbtPayload(c, elemType, depth + 1))
				return false;
		}
		return true;
	}
	case 10:
	{
		while (c.ok && c.left > 0)
		{
			const uint8_t childType = c.u8();
			if (childType == 0)
				return c.ok;
			const uint16_t nameLen = c.u16();
			c.skip(nameLen);
			if (!skipNbtPayload(c, childType, depth + 1))
				return false;
		}
		c.ok = false;
		return false;
	}
	case 11:
	{
		const int32_t n = c.i32();
		if (n < 0 || n > 1048576)
		{
			c.ok = false;
			return false;
		}
		c.skip(static_cast<std::size_t>(n) * 4u);
		return c.ok;
	}
	case 12:
	{
		const int32_t n = c.i32();
		if (n < 0 || n > 1048576)
		{
			c.ok = false;
			return false;
		}
		c.skip(static_cast<std::size_t>(n) * 8u);
		return c.ok;
	}
	default:
		c.ok = false;
		return false;
	}
}

inline bool skipNbt(ByteCursor &c, bool namelessRoot = false)
{
	const uint8_t rootType = c.u8();
	if (!c.ok)
		return false;
	if (rootType == 0)
		return true;
	if (!namelessRoot)
	{
		const uint16_t nameLen = c.u16();
		c.skip(nameLen);
		if (!c.ok)
			return false;
	}
	return skipNbtPayload(c, rootType, 0);
}

// Convert a Minecraft modern JSON Text Component (with text, extra, translate/with,
// colors, styles, or array roots) or SNBT string into legacy §-formatted plain text
// suitable for Heritage's font renderer and chat box.
std::string chatJsonToLegacy(const std::string &json, std::string (*translate)(const std::string &key) = nullptr);

inline std::string truncateUtf8Safe(const std::string &s, std::size_t maxChars)
{
	std::string out;
	std::size_t count = 0;
	for (std::size_t i = 0; i < s.size() && count < maxChars;)
	{
		const uint8_t b = static_cast<uint8_t>(s[i]);
		std::size_t step = 1;
		if ((b & 0xE0) == 0xC0) step = 2;
		else if ((b & 0xF0) == 0xE0) step = 3;
		else if ((b & 0xF8) == 0xF0) step = 4;
		if (i + step > s.size())
			break;
		out.append(s, i, step);
		i += step;
		++count;
	}
	return out;
}

// Minimal 1.8..1.20.4 JSON / SNBT extractor implemented cleanly out-of-line in
// ProtocolRegistry.cpp (single canonical implementation, no duplication).

} // namespace protocol
