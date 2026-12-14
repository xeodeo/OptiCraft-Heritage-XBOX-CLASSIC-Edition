#pragma once

// Clean-room bounded Snappy block decompressor for Bedrock Edition batches
// (RFC-style Google Snappy block format: VarInt32 uncompressedLen + literals/copies).

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace protocol
{

inline bool snappyDecompressRaw(const uint8_t *src, std::size_t srcLen,
                                std::vector<uint8_t> &out,
                                std::size_t maxOutBytes = 8u * 1024u * 1024u)
{
	out.clear();
	if (src == nullptr || srcLen == 0)
		return false;

	std::size_t pos = 0;
	uint32_t uncompLen = 0;
	int shift = 0;
	while (pos < srcLen && shift < 35)
	{
		const uint8_t b = src[pos++];
		uncompLen |= static_cast<uint32_t>(b & 0x7Fu) << shift;
		if ((b & 0x80u) == 0)
			break;
		shift += 7;
	}
	if (shift >= 35 || uncompLen > maxOutBytes)
		return false;

	out.reserve(uncompLen);

	while (pos < srcLen)
	{
		const uint8_t tag = src[pos++];
		const uint8_t type = tag & 0x03u;

		if (type == 0) // Literal run
		{
			uint32_t len = (tag >> 2) + 1u;
			if (len > 60u)
			{
				const uint32_t extraBytes = len - 60u;
				if (extraBytes > 4u || pos + extraBytes > srcLen)
					return false;
				len = 0;
				for (uint32_t i = 0; i < extraBytes; ++i)
					len |= static_cast<uint32_t>(src[pos++]) << (i * 8u);
				++len;
			}
			if (pos + len > srcLen || out.size() + len > uncompLen)
				return false;
			out.insert(out.end(), src + pos, src + pos + len);
			pos += len;
		}
		else
		{
			uint32_t length = 0;
			uint32_t offset = 0;
			if (type == 1) // 1-byte offset copy (length 4..11, offset 0..2047)
			{
				if (pos >= srcLen)
					return false;
				length = ((tag >> 2) & 0x07u) + 4u;
				offset = (static_cast<uint32_t>(tag & 0xE0u) << 3) | src[pos++];
			}
			else if (type == 2) // 2-byte offset copy (length 1..64, offset u16 LE)
			{
				if (pos + 2u > srcLen)
					return false;
				length = (tag >> 2) + 1u;
				offset = static_cast<uint32_t>(src[pos]) |
				         (static_cast<uint32_t>(src[pos + 1]) << 8);
				pos += 2u;
			}
			else // type == 3: 4-byte offset copy
			{
				if (pos + 4u > srcLen)
					return false;
				length = (tag >> 2) + 1u;
				offset = static_cast<uint32_t>(src[pos]) |
				         (static_cast<uint32_t>(src[pos + 1]) << 8) |
				         (static_cast<uint32_t>(src[pos + 2]) << 16) |
				         (static_cast<uint32_t>(src[pos + 3]) << 24);
				pos += 4u;
			}

			if (offset == 0 || offset > out.size() || out.size() + length > uncompLen)
				return false;
			const std::size_t copyPos = out.size() - offset;
			for (uint32_t i = 0; i < length; ++i)
				out.push_back(out[copyPos + i]); // Byte-by-byte supports overlapping RLE copies!
		}
	}

	return out.size() == uncompLen;
}

} // namespace protocol
