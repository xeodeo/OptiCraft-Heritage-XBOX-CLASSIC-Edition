#pragma once

// Clean-room decoder for Minecraft Mojang Paletted Container sections (1.9 - 26.x).
// Decodes both pre-1.16 spanning u64[] packing and 1.16+ non-spanning u64[] packing,
// and writes Native 1.2.5 Packet51MapChunk plane-major sections with zero static .bss.

#include "protocol/PreFlatteningMappings.h"
#include "protocol/WireCodec.h"

#include <cstdint>
#include <vector>

namespace protocol
{

struct DecodedSectionBlocks
{
	uint8_t lowIds[4096];
	uint8_t metaNibbles[2048];
	bool hasHighIds = false;
	uint8_t addNibbles[2048];
};

struct PalettedSectionFormat
{
	int globalBpb = 14;
	bool nonSpanning = false;
	bool allowSingleValued = false;
	bool hasLongLenForSingle = false;
	bool hasLongArrayLength = true;
};

template <typename MapFn>
inline bool decodePalettedBlockSectionEx(ByteCursor &c, const PalettedSectionFormat &fmt,
                                         MapFn &&mapFn, DecodedSectionBlocks &out)
{
	const uint8_t bpb = c.u8();
	if (!c.ok)
		return false;

	out.hasHighIds = false;
	std::fill(std::begin(out.metaNibbles), std::end(out.metaNibbles), 0);
	std::fill(std::begin(out.addNibbles), std::end(out.addNibbles), 0);

	auto emitIdx = [&](int idx, uint16_t packed) {
		const uint16_t nativeId = static_cast<uint16_t>(packed >> 4);
		const uint8_t nativeMeta = static_cast<uint8_t>(packed & 0xF);
		out.lowIds[idx] = static_cast<uint8_t>(nativeId & 0xFF);
		if (idx & 1)
			out.metaNibbles[idx >> 1] |= static_cast<uint8_t>(nativeMeta << 4);
		else
			out.metaNibbles[idx >> 1] = nativeMeta;
		if (nativeId > 255)
		{
			out.hasHighIds = true;
			const uint8_t hi = static_cast<uint8_t>((nativeId >> 8) & 0xF);
			if (idx & 1)
				out.addNibbles[idx >> 1] |= static_cast<uint8_t>(hi << 4);
			else
				out.addNibbles[idx >> 1] = hi;
		}
	};

	if (bpb == 0 && fmt.allowSingleValued)
	{
		const uint32_t singleState = static_cast<uint32_t>(c.varint());
		if (fmt.hasLongLenForSingle)
		{
			const int32_t dataLen = c.varint();
			if (dataLen < 0 || dataLen > 4096)
				return false;
			for (int32_t i = 0; i < dataLen; ++i)
				(void)c.u64();
		}
		if (!c.ok)
			return false;
		const uint16_t packed = mapFn(singleState);
		for (int i = 0; i < 4096; ++i)
			emitIdx(i, packed);
		return true;
	}

	const int effBpb = (bpb == 0 || bpb >= 9) ? fmt.globalBpb : static_cast<int>(bpb);
	std::vector<uint32_t> palette;
	if (bpb > 0 && bpb <= 8)
	{
		const int32_t palLen = c.varint();
		if (!c.ok || palLen < 0 || palLen > 4096)
			return false;
		palette.resize(static_cast<std::size_t>(palLen));
		for (int32_t i = 0; i < palLen; ++i)
			palette[static_cast<std::size_t>(i)] = static_cast<uint32_t>(c.varint());
		if (!c.ok)
			return false;
	}
	else if (!fmt.nonSpanning && bpb == 0)
	{
		// 1.9..1.12.2: bpb == 0 still sends palette length varint (0) before longs
		const int32_t palLen = c.varint();
		if (!c.ok || palLen < 0 || palLen > 4096)
			return false;
		palette.resize(static_cast<std::size_t>(palLen));
		for (int32_t i = 0; i < palLen; ++i)
			palette[static_cast<std::size_t>(i)] = static_cast<uint32_t>(c.varint());
		if (!c.ok)
			return false;
	}

	const int entriesPerLong = fmt.nonSpanning ? (64 / effBpb) : 0;
	int32_t longCount = 0;
	if (fmt.hasLongArrayLength)
		longCount = c.varint();
	else
		longCount = static_cast<int32_t>((4096 + entriesPerLong - 1) / entriesPerLong);

	if (!c.ok || longCount <= 0 || longCount > 4096 || !c.need(static_cast<std::size_t>(longCount) * 8u))
		return false;

	std::vector<uint64_t> data(static_cast<std::size_t>(longCount));
	for (int32_t i = 0; i < longCount; ++i)
		data[static_cast<std::size_t>(i)] = c.u64();

	const uint64_t mask = (1ull << effBpb) - 1ull;

	for (int i = 0; i < 4096; ++i)
	{
		uint32_t val = 0;
		if (fmt.nonSpanning)
		{
			const int lidx = i / entriesPerLong;
			const int bitOff = (i % entriesPerLong) * effBpb;
			if (lidx < longCount)
				val = static_cast<uint32_t>((data[static_cast<std::size_t>(lidx)] >> bitOff) & mask);
		}
		else
		{
			const int bitIdx = i * effBpb;
			const int lidx = bitIdx >> 6;
			const int bitOff = bitIdx & 63;
			uint64_t v = (lidx < longCount) ? (data[static_cast<std::size_t>(lidx)] >> bitOff) : 0ull;
			if (bitOff + effBpb > 64 && lidx + 1 < longCount)
				v |= (data[static_cast<std::size_t>(lidx + 1)] << (64 - bitOff));
			val = static_cast<uint32_t>(v & mask);
		}

		uint32_t wireState = val;
		if (!palette.empty())
			wireState = (val < palette.size()) ? palette[val] : 0u;
		emitIdx(i, mapFn(wireState));
	}
	return true;
}

// Legacy 5-arg wrapper used by PreFlatteningAdapter and existing unit tests.
template <typename MapFn>
inline bool decodePalettedBlockSection(ByteCursor &c, int globalBpb, bool nonSpanning,
                                       bool hasLongLenForSingle, MapFn &&mapFn,
                                       DecodedSectionBlocks &out)
{
	PalettedSectionFormat fmt;
	fmt.globalBpb = globalBpb;
	fmt.nonSpanning = nonSpanning;
	fmt.allowSingleValued = hasLongLenForSingle || (globalBpb >= 15);
	fmt.hasLongLenForSingle = hasLongLenForSingle;
	fmt.hasLongArrayLength = true;
	return decodePalettedBlockSectionEx(c, fmt, mapFn, out);
}

// Skips 1.18+ 4x4x4 biome paletted container inside a ChunkSection.
inline bool skipPalettedBiomeSection(ByteCursor &c, int biomeGlobalBpb,
                                     bool hasLongLenForSingle, bool hasLongArrayLength)
{
	const uint8_t bpb = c.u8();
	if (!c.ok)
		return false;
	if (bpb == 0)
	{
		(void)c.varint(); // single biome id
		if (hasLongLenForSingle)
		{
			const int32_t len = c.varint();
			if (!c.ok || len < 0 || len > 512 || !c.need(static_cast<std::size_t>(len) * 8u))
				return false;
			c.p += static_cast<std::size_t>(len) * 8u;
			c.left -= static_cast<std::size_t>(len) * 8u;
		}
		return c.ok;
	}
	const int effBpb = (bpb <= 3) ? static_cast<int>(bpb) : biomeGlobalBpb;
	if (bpb <= 3)
	{
		const int32_t palLen = c.varint();
		if (!c.ok || palLen < 0 || palLen > 64)
			return false;
		for (int32_t i = 0; i < palLen; ++i)
			(void)c.varint();
	}
	const int entriesPerLong = 64 / (effBpb > 0 ? effBpb : 1);
	const int32_t longCount = hasLongArrayLength
	                              ? c.varint()
	                              : static_cast<int32_t>((64 + entriesPerLong - 1) / entriesPerLong);
	if (!c.ok || longCount < 0 || longCount > 512 ||
	    !c.need(static_cast<std::size_t>(longCount) * 8u))
		return false;
	c.p += static_cast<std::size_t>(longCount) * 8u;
	c.left -= static_cast<std::size_t>(longCount) * 8u;
	return c.ok;
}

} // namespace protocol
