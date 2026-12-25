#include "MapGenStronghold.h"

#include <cmath>
#include <cstdlib>

#include "BiomeGenBase.h"
#include "ChunkCoordIntPair.h"
#include "ChunkPosition.h"
#include "ComponentStrongholdStairs2.h"
#include "StructureBoundingBox.h"
#include "StructureStart.h"
#include "StructureStrongholdStart.h"
#include "World.h"
#include "WorldInfo.h"
#include "WorldChunkManager.h"
#include "java/Arithmetic.h"
#include "java/Math.h"
#include "java/Random.h"

namespace
{
int_t javaRoundToInt(double value)
{
	return JavaArithmetic::longToInt(JavaArithmetic::roundDouble(value));
}
} // namespace

MapGenStronghold::MapGenStronghold()
	: ranBiomeCheck(false), structureCoords(3, nullptr), strongholdDistance(32.0), strongholdSpread(3), useCustomParams(false)
{
	// 1.7.10 MapGenStronghold.java:20-27: every registered biome whose root height is above 0
	// (no oceans, rivers, swamps or beaches at 0.0), instead of 1.6.4's fixed list. The list is
	// only tested for membership, so its order does not matter.
	for (int_t id = 0; id < BiomeGenBase::BIOME_REGISTRY_SIZE; ++id)
	{
		BiomeGenBase *biome = BiomeGenBase::biomeList[id];
		if (biome != nullptr && biome->minHeight > 0.0f)
			allowedBiomeGenBases.push_back(biome);
	}
}

MapGenStronghold::MapGenStronghold(const std::map<std::string, std::string> &options)
	: MapGenStronghold()
{
	useCustomParams = true;
	for (const auto &entry : options)
	{
		if (entry.first == "distance")
		{
			char *endPtr = nullptr;
			const double v = std::strtod(entry.second.c_str(), &endPtr);
			if (endPtr != entry.second.c_str() && *endPtr == '\0')
				strongholdDistance = v < 1.0 ? 1.0 : v;
		}
		else if (entry.first == "count")
		{
			char *endPtr = nullptr;
			const long v = std::strtol(entry.second.c_str(), &endPtr, 10);
			if (endPtr != entry.second.c_str() && *endPtr == '\0')
			{
				const int_t count = v < 1 ? 1 : (v > 128 ? 128 : static_cast<int_t>(v));
				structureCoords.assign(static_cast<std::size_t>(count), nullptr);
			}
		}
		else if (entry.first == "spread")
		{
			char *endPtr = nullptr;
			const long v = std::strtol(entry.second.c_str(), &endPtr, 10);
			if (endPtr != entry.second.c_str() && *endPtr == '\0')
				strongholdSpread = v < 1 ? 1 : static_cast<int_t>(v);
		}
	}
}

MapGenStronghold::~MapGenStronghold()
{
	for (ChunkCoordIntPair *coord : structureCoords)
		delete coord;
}

void MapGenStronghold::ensureStructureCoords()
{
	if (ranBiomeCheck || worldObj == nullptr)
		return;

	Random strongholdRandom;
	strongholdRandom.setSeed(worldObj->getRandomSeed());

	if (worldObj->isIslandWorld())
	{
		// Limited / Old world is 256x256 blocks (chunks -8 to 7, blocks -128 to 127).
		// Place exactly 1 Stronghold near the center (chunks -2 to 1, blocks -32 to 31).
		const double angle = strongholdRandom.nextDouble() * 3.14159265358979323846 * 2.0;
		const double distance = 0.5 + strongholdRandom.nextDouble() * 1.5;
		int_t chunkX = javaRoundToInt(JavaMath::cos(angle) * distance);
		int_t chunkZ = javaRoundToInt(JavaMath::sin(angle) * distance);
		if (chunkX < -2) chunkX = -2;
		if (chunkX > 1) chunkX = 1;
		if (chunkZ < -2) chunkZ = -2;
		if (chunkZ > 1) chunkZ = 1;

		delete structureCoords[0];
		structureCoords[0] = new ChunkCoordIntPair(chunkX, chunkZ);
		delete structureCoords[1];
		structureCoords[1] = nullptr;
		delete structureCoords[2];
		structureCoords[2] = nullptr;
		ranBiomeCheck = true;
		return;
	}

	double angle = strongholdRandom.nextDouble() * 3.14159265358979323846 * 2.0;
	int_t ring = 1;
	int_t spread = strongholdSpread;

	for (std::size_t index = 0; index < structureCoords.size(); ++index)
	{
		const double distance = useCustomParams
			? ((1.25 * static_cast<double>(ring) + strongholdRandom.nextDouble()) * strongholdDistance * static_cast<double>(ring))
			: ((1.25 + strongholdRandom.nextDouble()) * 32.0);
		int_t chunkX = javaRoundToInt(JavaMath::cos(angle) * distance);
		int_t chunkZ = javaRoundToInt(JavaMath::sin(angle) * distance);

		ChunkPosition *position = worldObj->getWorldChunkManager()->findBiomePosition(
			JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkX, 16), 8),
			JavaArithmetic::intAdd(JavaArithmetic::intMul(chunkZ, 16), 8), 112,
			allowedBiomeGenBases, strongholdRandom);
		if (position != nullptr)
		{
			chunkX = JavaArithmetic::intShr(position->x, 4);
			chunkZ = JavaArithmetic::intShr(position->z, 4);
			delete position;
		}

		delete structureCoords[index];
		structureCoords[index] = new ChunkCoordIntPair(chunkX, chunkZ);
		if (useCustomParams)
		{
			angle += 3.14159265358979323846 * 2.0 * static_cast<double>(ring) / static_cast<double>(spread);
			if (static_cast<int_t>(index) == spread)
			{
				ring += 2 + strongholdRandom.nextInt(5);
				spread += 1 + strongholdRandom.nextInt(2);
			}
		}
		else
		{
			angle += 3.14159265358979323846 * 2.0 / static_cast<double>(structureCoords.size());
		}
	}

	ranBiomeCheck = true;
}

bool MapGenStronghold::canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ)
{
	ensureStructureCoords();
	for (ChunkCoordIntPair *coord : structureCoords)
	{
		if (coord != nullptr && coord->chunkXPos == chunkX && coord->chunkZPos == chunkZ)
			return true;
	}
	return false;
}

std::vector<ChunkPosition *> MapGenStronghold::getStructureCoordinates()
{
	ensureStructureCoords();
	std::vector<ChunkPosition *> result;
	result.reserve(structureCoords.size());
	for (ChunkCoordIntPair *coord : structureCoords)
	{
		if (coord != nullptr)
			result.push_back(new ChunkPosition(JavaArithmetic::intAdd(JavaArithmetic::intShl(coord->chunkXPos, 4), 8), 64, JavaArithmetic::intAdd(JavaArithmetic::intShl(coord->chunkZPos, 4), 8)));
	}
	return result;
}

StructureStart *MapGenStronghold::getStructureStart(int_t chunkX, int_t chunkZ)
{
	StructureStart *fallbackStart = nullptr;
	const int_t maxAttempts = (worldObj != nullptr && worldObj->isLimitedWorld()) ? 5 : 10;
	const double limit = (worldObj != nullptr && worldObj->getWorldInfo() != nullptr)
		? (worldObj->getWorldInfo()->getLimitedWorldBoundary() - 18.0)
		: 109.5;
	for (int_t attempt = 0; attempt < maxAttempts; ++attempt)
	{
		StructureStrongholdStart *start = new StructureStrongholdStart(worldObj, rand, chunkX, chunkZ);
		const std::vector<StructureComponent *> &components = start->getComponents();
		if (!components.empty())
		{
			ComponentStrongholdStairs2 *stairs = static_cast<ComponentStrongholdStairs2 *>(components.front());
			if (stairs != nullptr && stairs->portalRoom != nullptr)
			{
				if (worldObj != nullptr && worldObj->isIslandWorld())
				{
					StructureBoundingBox *bb = start->getBoundingBox();
					if (bb != nullptr && bb->minX >= -limit && bb->maxX <= limit &&
					    bb->minZ >= -limit && bb->maxZ <= limit)
					{
						if (fallbackStart != nullptr)
							delete fallbackStart;
						return start;
					}
					if (fallbackStart == nullptr)
					{
						fallbackStart = start;
						continue;
					}
				}
				else
				{
					if (fallbackStart != nullptr)
						delete fallbackStart;
					return start;
				}
			}
		}
		delete start;
	}

	if (fallbackStart != nullptr)
		return fallbackStart;

	// Absolute fallback: a single standard stronghold start with stairs
	return new StructureStrongholdStart(worldObj, rand, chunkX, chunkZ);
}
