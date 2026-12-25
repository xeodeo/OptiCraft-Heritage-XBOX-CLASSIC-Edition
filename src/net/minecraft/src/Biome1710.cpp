#include "Biome1710.h"

#include <cstring>

namespace Biome1710
{
namespace
{
const Info kTable[] = {
#include "Biome1710Table.inc"
};

struct Index
{
	const Info *byId[256];
	int_t jungleClass;
	bool built;
};

// Built on first use with a plain flag instead of a function-local static: no dependency on
// static init order, and no thread-safe-static guard (the console builds may turn those off).
// Two threads building it at once write the same values.
Index gIndex;

const Index &index()
{
	if (!gIndex.built)
	{
		for (const Info &info : kTable)
		{
			gIndex.byId[info.id] = &info;
			if (info.id == JUNGLE)
				gIndex.jungleClass = info.classId;
		}
		gIndex.built = true;
	}
	return gIndex;
}
}

const Info *get(int_t id)
{
	// Java's getBiome() returns ocean (with a warning) below 0 and throws above 255; the
	// layers never pass either, so out of range is simply "no biome".
	if (id < 0 || id > 255)
		return nullptr;
	return index().byId[id];
}

bool isEqualTo(int_t a, int_t b)
{
	const Info *ia = get(a);
	const Info *ib = get(b);
	if (ia == nullptr || ib == nullptr)
		return false;
	return ia == ib || ia->classId == ib->classId;
}

bool biomesEqualOrMesaPlateau(int_t a, int_t b)
{
	if (a == b)
		return true;
	if (a != MESA_PLATEAU_F && a != MESA_PLATEAU)
		return get(a) != nullptr && get(b) != nullptr ? isEqualTo(a, b) : false;
	return b == MESA_PLATEAU_F || b == MESA_PLATEAU;
}

bool isJungleClass(int_t id)
{
	const Info *info = get(id);
	return info != nullptr && info->classId == index().jungleClass;
}

bool isMesaInstance(int_t id)
{
	const Info *info = get(id);
	return info != nullptr && std::strcmp(info->instanceClass, "BiomeGenMesa") == 0;
}
}
