#pragma once

#include "WorldHeight.h"
#include "java/Type.h"

// Block ids of one chunk, by section, without owning them: a view of the bytes of a saved
// chunk (IChunkLoader::readSavedBlocks) or of a loaded one. A null `low` is an empty section.
struct SavedChunkBlocks
{
	const byte_t *low[WorldHeight::SECTION_COUNT];  // 4096 ids, low 8 bits, (y << 8) | (z << 4) | x
	const byte_t *high[WorldHeight::SECTION_COUNT]; // 2048 bytes, 4 high bits each; null when all are 0

	void clear()
	{
		for (int_t i = 0; i < WorldHeight::SECTION_COUNT; ++i)
			low[i] = high[i] = nullptr;
	}

	int_t getBlockId(int_t x, int_t y, int_t z) const
	{
		if (y < 0 || y >= WorldHeight::HEIGHT || low[y >> 4] == nullptr)
			return 0;
		const int_t index = ((y & 15) << 8) | (z << 4) | x;
		int_t id = low[y >> 4][index] & 0xff;
		if (const byte_t *add = high[y >> 4])
			id |= ((add[index >> 1] >> ((index & 1) * 4)) & 0xf) << 8;
		return id;
	}
};

enum class SavedBlocksStatus
{
	Unsupported, // cannot be read this way: load the chunk instead
	Missing,     // nothing to read there: never saved, unreadable, or out of reach
	Read
};
