#pragma once

// Clean-room minimal NBT wire reader/skipper for Java (1.7 - 26.3) and DimensionCodec extraction.
// Recursion depth is strictly bounded for console stacks (PS2 EE 32 KB thread stack).

#include "protocol/WireCodec.h"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace protocol
{

constexpr int kMaxNbtDepth = 48;

struct DimensionBounds
{
	int32_t minY = 0;
	int32_t height = 256;
	int32_t dimIdFallback = 0;
};

inline bool skipNbtTagPayload(ByteCursor &c, uint8_t tagType, int depth)
{
	if (!c.ok || depth > kMaxNbtDepth)
	{
		c.ok = false;
		return false;
	}
	switch (tagType)
	{
	case 0: return true;
	case 1: (void)c.u8(); return c.ok;
	case 2: (void)c.i16(); return c.ok;
	case 3: (void)c.i32(); return c.ok;
	case 4: (void)c.u64(); return c.ok;
	case 5: (void)c.f32(); return c.ok;
	case 6: (void)c.f64(); return c.ok;
	case 7:
	{
		const int32_t n = c.i32();
		if (n < 0 || !c.need(static_cast<std::size_t>(n))) { c.ok = false; return false; }
		c.p += n; c.left -= static_cast<std::size_t>(n);
		return true;
	}
	case 8:
	{
		const uint16_t n = c.u16();
		if (!c.need(n)) { c.ok = false; return false; }
		c.p += n; c.left -= n;
		return true;
	}
	case 9:
	{
		const uint8_t elemType = c.u8();
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 2000000) { c.ok = false; return false; }
		for (int32_t i = 0; i < count; ++i)
		{
			if (!skipNbtTagPayload(c, elemType, depth + 1))
				return false;
		}
		return true;
	}
	case 10:
	{
		for (;;)
		{
			const uint8_t childType = c.u8();
			if (!c.ok) return false;
			if (childType == 0) return true;
			const uint16_t nlen = c.u16();
			if (!c.need(nlen)) { c.ok = false; return false; }
			c.p += nlen; c.left -= nlen;
			if (!skipNbtTagPayload(c, childType, depth + 1))
				return false;
		}
	}
	case 11:
	{
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 1000000) { c.ok = false; return false; }
		const std::size_t bytes = static_cast<std::size_t>(count) * 4u;
		if (!c.need(bytes)) { c.ok = false; return false; }
		c.p += bytes; c.left -= bytes;
		return true;
	}
	case 12:
	{
		const int32_t count = c.i32();
		if (!c.ok || count < 0 || count > 1000000) { c.ok = false; return false; }
		const std::size_t bytes = static_cast<std::size_t>(count) * 8u;
		if (!c.need(bytes)) { c.ok = false; return false; }
		c.p += bytes; c.left -= bytes;
		return true;
	}
	default:
		c.ok = false;
		return false;
	}
}

inline bool skipJavaNbtRoot(ByteCursor &c, bool namedRoot)
{
	const uint8_t tag = c.u8();
	if (!c.ok) return false;
	if (tag == 0) return true;
	if (namedRoot)
	{
		const uint16_t nlen = c.u16();
		if (!c.need(nlen)) { c.ok = false; return false; }
		c.p += nlen; c.left -= nlen;
	}
	return skipNbtTagPayload(c, tag, 0);
}

inline std::string readNbtString(ByteCursor &c)
{
	const uint16_t nlen = c.u16();
	if (!c.need(nlen)) { c.ok = false; return {}; }
	std::string s(reinterpret_cast<const char *>(c.p), nlen);
	c.p += nlen; c.left -= nlen;
	return s;
}

// Reads a dimension entry CompoundTag payload (after opening 0x0A+optional root name)
// extracting min_y and height, skipping all remaining keys cleanly.
inline bool parseDimensionCompoundPayload(ByteCursor &c, DimensionBounds &out, int depth = 0)
{
	if (depth > kMaxNbtDepth) { c.ok = false; return false; }
	for (;;)
	{
		const uint8_t childType = c.u8();
		if (!c.ok) return false;
		if (childType == 0) return true;
		const std::string key = readNbtString(c);
		if (!c.ok) return false;
		if (childType == 3 && key == "min_y")
			out.minY = c.i32();
		else if (childType == 3 && key == "height")
			out.height = c.i32();
		else if (!skipNbtTagPayload(c, childType, depth + 1))
			return false;
	}
}

inline bool readJavaDimensionTag(ByteCursor &c, bool namedRoot, DimensionBounds &out)
{
	const uint8_t root = c.u8();
	if (!c.ok || root == 0) return root == 0 && c.ok;
	if (root != 10) { c.ok = false; return false; }
	if (namedRoot) (void)readNbtString(c);
	return parseDimensionCompoundPayload(c, out, 0);
}

// Walks a RegistryCodec NBT root (1.16.2..1.20.4) collecting every entry inside
// "minecraft:dimension_type" -> "value"[] into `outDims[name] = {minY, height}`.
inline bool readJavaDimensionCodec(ByteCursor &c, bool namedRoot,
                                   std::unordered_map<std::string, DimensionBounds> &outDims)
{
	const uint8_t root = c.u8();
	if (!c.ok || root == 0) return root == 0 && c.ok;
	if (root != 10) { c.ok = false; return false; }
	if (namedRoot) (void)readNbtString(c);

	auto parseDimRegList = [&](int depth) -> bool {
		// Inside minecraft:dimension_type compound -> look for "value" (list of compounds)
		for (;;)
		{
			const uint8_t ct = c.u8();
			if (!c.ok) return false;
			if (ct == 0) return true;
			const std::string k = readNbtString(c);
			if (ct == 9 && k == "value")
			{
				const uint8_t elemType = c.u8();
				const int32_t cnt = c.i32();
				if (!c.ok || cnt < 0 || cnt > 4096) { c.ok = false; return false; }
				for (int32_t i = 0; i < cnt; ++i)
				{
					if (elemType != 10)
					{
						if (!skipNbtTagPayload(c, elemType, depth + 1)) return false;
						continue;
					}
					std::string entryName;
					DimensionBounds db{0, 256, 0};
					for (;;)
					{
						const uint8_t ft = c.u8();
						if (!c.ok) return false;
						if (ft == 0) break;
						const std::string fk = readNbtString(c);
						if (ft == 8 && fk == "name")
							entryName = readNbtString(c);
						else if (ft == 10 && fk == "element")
							(void)parseDimensionCompoundPayload(c, db, depth + 2);
						else if (!skipNbtTagPayload(c, ft, depth + 2))
							return false;
					}
					if (!entryName.empty())
						outDims[entryName] = db;
				}
			}
			else if (!skipNbtTagPayload(c, ct, depth + 1))
			{
				return false;
			}
		}
	};

	for (;;)
	{
		const uint8_t ct = c.u8();
		if (!c.ok) return false;
		if (ct == 0) return true;
		const std::string k = readNbtString(c);
		if (ct == 10 && (k == "minecraft:dimension_type" || k == "dimension_type"))
		{
			if (!parseDimRegList(1)) return false;
		}
		else if (!skipNbtTagPayload(c, ct, 1))
		{
			return false;
		}
	}
}

inline std::string extractNbtTextPayload(ByteCursor &c, uint8_t tagType, int depth)
{
	if (!c.ok || depth > kMaxNbtDepth) { c.ok = false; return {}; }
	if (tagType == 8) return readNbtString(c);
	if (tagType == 9)
	{
		const uint8_t et = c.u8();
		const int32_t cnt = c.i32();
		if (!c.ok || cnt < 0 || cnt > 4096) { c.ok = false; return {}; }
		std::string out;
		for (int32_t i = 0; i < cnt && c.ok; ++i)
			out += extractNbtTextPayload(c, et, depth + 1);
		return out;
	}
	if (tagType == 10)
	{
		std::string base, extra;
		for (;;)
		{
			const uint8_t ct = c.u8();
			if (!c.ok) return {};
			if (ct == 0) break;
			const std::string k = readNbtString(c);
			if (ct == 8 && k == "text")
				base += readNbtString(c);
			else if (ct == 9 && k == "extra")
				extra += extractNbtTextPayload(c, ct, depth + 1);
			else if (ct == 9 && k == "with")
			{
				const std::string w = extractNbtTextPayload(c, ct, depth + 1);
				if (!w.empty()) { if (!extra.empty()) extra += ' '; extra += w; }
			}
			else if (!skipNbtTagPayload(c, ct, depth + 1))
				return {};
		}
		if (!base.empty() && !extra.empty()) return base + extra;
		return base.empty() ? extra : base;
	}
	(void)skipNbtTagPayload(c, tagType, depth);
	return {};
}

inline std::string extractJavaNbtTextComponent(ByteCursor &c, bool namedRoot)
{
	const uint8_t tag = c.u8();
	if (!c.ok || tag == 0) return {};
	if (namedRoot) (void)readNbtString(c);
	return extractNbtTextPayload(c, tag, 0);
}

} // namespace protocol
