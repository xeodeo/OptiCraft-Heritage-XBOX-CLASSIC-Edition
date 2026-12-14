#include "Teleporter.h"

#include "Block.h"
#include "BlockPortal.h"
#include "Chunk.h"
#include "ChunkCoordIntPair.h"
#include "Direction.h"
#include "Entity.h"
#include "ExtendedBlockStorage.h"
#include "Material.h"
#include "MathHelper.h"
#include "NibbleArray.h"
#include "World.h"
#include "WorldProvider.h"
#include "java/Arithmetic.h"

#include <cstring>

Teleporter::Teleporter()
	: field_4232_a()
{
}

void Teleporter::placeInPortal(World *world, Entity *entity)
{
	if (world->worldProvider->worldType != 1)
	{
		if (!placeInExistingPortal(world, entity))
		{
			createPortal(world, entity);
			placeInExistingPortal(world, entity);
		}
		return;
	}

	const int_t baseX = 100;
	const int_t baseY = 50;
	const int_t baseZ = 0;
	const int_t axisX = 1;
	const int_t axisZ = 0;

	for (int_t side = -2; side <= 2; ++side)
	{
		for (int_t forward = -2; forward <= 2; ++forward)
		{
			for (int_t dy = -1; dy < 3; ++dy)
			{
				const int_t x = baseX + forward * axisX + side * axisZ;
				const int_t y = baseY + dy;
				const int_t z = baseZ + forward * axisZ - side * axisX;
				world->setBlockWithNotify(x, y, z, dy < 0 ? Block::obsidian->blockID : 0);
			}
		}
	}

	entity->setLocationAndAngles((double)baseX + 0.5, (double)baseY + (double)entity->yOffset, (double)baseZ + 0.5, entity->rotationYaw, 0.0f);
	entity->motionX = entity->motionY = entity->motionZ = 0.0;
	entity->fallDistance = 0.0f;
}

bool Teleporter::placeInExistingPortal(World *world, Entity *entity)
{
	if (cacheSaveHandler != world->getSaveHandler())
	{
		clearDestinationCoordinateCache();
		cacheSaveHandler = world->getSaveHandler();
	}
	const long_t worldTime = currentWorldTime;
	int_t c = 128;
	double d = -1.0;
	int_t i = 0;
	int_t j = 0;
	int_t k = 0;
	int_t l = MathHelper::floor_double(entity->posX);
	int_t i1 = MathHelper::floor_double(entity->posZ);
	const std::pair<int_t, long_t> cacheKey(world->worldProvider->worldType,
	                                      ChunkCoordIntPair::chunkXZ2Int(l, i1));
	auto cachedPortal = destinationCoordinateCache.find(cacheKey);
	if (cachedPortal != destinationCoordinateCache.end())
	{
		const PortalPosition &portal = cachedPortal->second;
		d = 0.0;
		i = portal.posX;
		j = portal.posY;
		k = portal.posZ;
		cachedPortal->second.lastUpdateTime = worldTime;
	}
	else for (int_t j1 = l - c; j1 <= l + c; j1++)
	{
		double d1 = ((double)j1 + 0.5) - entity->posX;
		for (int_t j2 = i1 - c; j2 <= i1 + c; j2++)
		{
			double d3 = ((double)j2 + 0.5) - entity->posZ;
			for (int_t k2 = 127; k2 >= 0; k2--)
			{
				if (world->getBlockId(j1, k2, j2) != Block::portal->blockID)
					continue;
				for (; world->getBlockId(j1, k2 - 1, j2) == Block::portal->blockID; k2--) {}
				double d5 = ((double)k2 + 0.5) - entity->posY;
				double d7 = d1 * d1 + d5 * d5 + d3 * d3;
				if (d < 0.0 || d7 < d)
				{
					d = d7;
					i = j1;
					j = k2;
					k = j2;
				}
			}
		}
	}

	if (d < 0.0)
		return false;
	if (cachedPortal == destinationCoordinateCache.end())
		destinationCoordinateCache[cacheKey] = {i, j, k, worldTime};

	int_t k1 = i;
	int_t l1 = j;
	int_t i2 = k;
	double d2 = (double)k1 + 0.5;
	double d4 = (double)l1 + 0.5;
	double d6 = (double)i2 + 0.5;
	if (world->getBlockId(k1 - 1, l1, i2) == Block::portal->blockID)
		d2 -= 0.5;
	if (world->getBlockId(k1 + 1, l1, i2) == Block::portal->blockID)
		d2 += 0.5;
	if (world->getBlockId(k1, l1, i2 - 1) == Block::portal->blockID)
		d6 -= 0.5;
	if (world->getBlockId(k1, l1, i2 + 1) == Block::portal->blockID)
		d6 += 0.5;
	entity->setLocationAndAngles(d2, d4, d6, entity->rotationYaw, 0.0f);
	entity->motionX = entity->motionY = entity->motionZ = 0.0;
	return true;
}

bool Teleporter::findNearestPortalInLoadedChunks(World *world, double targetX, double targetY, double targetZ,
                                                 int_t radius, int_t &outX, int_t &outY, int_t &outZ)
{
	if (world == nullptr || world->worldProvider == nullptr || Block::portal == nullptr)
		return false;

	if (cacheSaveHandler != world->getSaveHandler())
	{
		clearDestinationCoordinateCache();
		cacheSaveHandler = world->getSaveHandler();
	}

	const long_t worldTime = currentWorldTime;
	const int_t centerX = MathHelper::floor_double(targetX);
	const int_t centerZ = MathHelper::floor_double(targetZ);
	const std::pair<int_t, long_t> cacheKey(world->worldProvider->worldType,
	                                        ChunkCoordIntPair::chunkXZ2Int(centerX, centerZ));
	auto cachedPortal = destinationCoordinateCache.find(cacheKey);
	if (cachedPortal != destinationCoordinateCache.end())
	{
		const PortalPosition &portal = cachedPortal->second;
		Chunk *cachedChunk = world->getChunkIfExists(JavaArithmetic::intShr(portal.posX, 4),
		                                             JavaArithmetic::intShr(portal.posZ, 4));
		if (cachedChunk != nullptr && !cachedChunk->isEmptyChunk() &&
		    cachedChunk->getBlockID(portal.posX & 15, portal.posY, portal.posZ & 15) == Block::portal->blockID)
		{
			cachedPortal->second.lastUpdateTime = worldTime;
			outX = portal.posX;
			outY = portal.posY;
			outZ = portal.posZ;
			return true;
		}
		destinationCoordinateCache.erase(cachedPortal);
	}

	// WHY: Scanning +/-128 blocks via World::getBlockId forces up to 17x17=289
	// chunks to load/generate synchronously, which stalls or OOMs consoles.
	// Iterating already-loaded chunks and using memchr over each non-empty
	// ExtendedBlockStorage's blockLSBArray finds the nearest portal in ~0.1 ms
	// with zero chunk loads, and covers full 0..255 Anvil height.
	const int_t portalId = Block::portal->blockID;
	const unsigned char portalByte = static_cast<unsigned char>(portalId & 0xff);
	const int_t minX = centerX - radius;
	const int_t maxX = centerX + radius;
	const int_t minZ = centerZ - radius;
	const int_t maxZ = centerZ + radius;
	const int_t minChunkX = JavaArithmetic::intShr(minX, 4);
	const int_t maxChunkX = JavaArithmetic::intShr(maxX, 4);
	const int_t minChunkZ = JavaArithmetic::intShr(minZ, 4);
	const int_t maxChunkZ = JavaArithmetic::intShr(maxZ, 4);

	double bestDistSq = -1.0;
	int_t bestX = 0;
	int_t bestY = 0;
	int_t bestZ = 0;

	for (int_t cx = minChunkX; cx <= maxChunkX; ++cx)
	{
		for (int_t cz = minChunkZ; cz <= maxChunkZ; ++cz)
		{
			Chunk *chunk = world->getChunkIfExists(cx, cz);
			if (chunk == nullptr || chunk->isEmptyChunk())
				continue;

			ExtendedBlockStorage *const *sections = chunk->getBlockStorageArray();
			if (sections == nullptr)
				continue;

			for (int_t sy = Chunk::SECTION_COUNT - 1; sy >= 0; --sy)
			{
				const ExtendedBlockStorage *section = sections[sy];
				if (section == nullptr || section->getIsEmpty())
					continue;

				const std::vector<byte_t> &lsb = section->func_48692_g();
				if (lsb.empty())
					continue;
				const NibbleArray *msb = section->getBlockMSBArray();
				const unsigned char *base = reinterpret_cast<const unsigned char *>(lsb.data());
				const unsigned char *end = base + lsb.size();
				const unsigned char *cursor = base;

				while (cursor < end)
				{
					const void *found = std::memchr(cursor, portalByte, static_cast<size_t>(end - cursor));
					if (found == nullptr)
						break;

					const unsigned char *hit = static_cast<const unsigned char *>(found);
					const size_t idx = static_cast<size_t>(hit - base);
					cursor = hit + 1;

					// ExtendedBlockStorage::getStorageIndex(x, y, z) == (y << 8) | (z << 4) | x.
					const int_t lx = static_cast<int_t>(idx & 15);
					const int_t lz = static_cast<int_t>((idx >> 4) & 15);
					const int_t ly = static_cast<int_t>((idx >> 8) & 15);
					if (msb != nullptr && msb->get(lx, ly, lz) != 0)
						continue;

					const int_t wx = (cx << 4) + lx;
					const int_t wz = (cz << 4) + lz;
					if (wx < minX || wx > maxX || wz < minZ || wz > maxZ)
						continue;

					int_t wy = (sy << 4) + ly;
					while (wy > 0 && chunk->getBlockID(lx, wy - 1, lz) == portalId)
						--wy;

					const double dx = (static_cast<double>(wx) + 0.5) - targetX;
					const double dy = (static_cast<double>(wy) + 0.5) - targetY;
					const double dz = (static_cast<double>(wz) + 0.5) - targetZ;
					const double distSq = dx * dx + dy * dy + dz * dz;
					if (bestDistSq < 0.0 || distSq < bestDistSq)
					{
						bestDistSq = distSq;
						bestX = wx;
						bestY = wy;
						bestZ = wz;
					}
				}
			}
		}
	}

	if (bestDistSq < 0.0)
		return false;

	destinationCoordinateCache[cacheKey] = {bestX, bestY, bestZ, worldTime};
	outX = bestX;
	outY = bestY;
	outZ = bestZ;
	return true;
}

void Teleporter::placeEntityAtPortalCoords(World *world, Entity *entity, int_t portalX, int_t portalY, int_t portalZ)
{
	auto loadedBlockId = [world](int_t x, int_t y, int_t z) -> int_t {
		if (y < 0 || y >= Chunk::WORLD_HEIGHT)
			return 0;
		Chunk *chunk = world->getChunkIfExists(JavaArithmetic::intShr(x, 4), JavaArithmetic::intShr(z, 4));
		if (chunk == nullptr || chunk->isEmptyChunk())
			return 0;
		return chunk->getBlockID(x & 15, y, z & 15);
	};

	// Java 1.5.2 Teleporter.placeInExistingPortal (Teleporter.java:100-188):
	// center the entity in the 2-wide portal opening, bias toward whichever
	// face has open air, and rotate yaw + horizontal velocity from entry
	// direction to exit portal facing.
	double exitX = static_cast<double>(portalX) + 0.5;
	// Place slightly above the bottom obsidian sill using entity->yOffset so
	// tall mobs (Enderman/Chocobo) fit under the top frame and low-yOffset
	// entities (items/minecarts/boats) do not clip into the bottom frame.
	const double exitY = static_cast<double>(portalY) + static_cast<double>(entity->yOffset) + 0.1;
	double exitZ = static_cast<double>(portalZ) + 0.5;

	int_t portalDir = -1;
	if (loadedBlockId(portalX - 1, portalY, portalZ) == Block::portal->blockID)
		portalDir = 2;
	if (loadedBlockId(portalX + 1, portalY, portalZ) == Block::portal->blockID)
		portalDir = 0;
	if (loadedBlockId(portalX, portalY, portalZ - 1) == Block::portal->blockID)
		portalDir = 3;
	if (loadedBlockId(portalX, portalY, portalZ + 1) == Block::portal->blockID)
		portalDir = 1;

	const int_t entryDir = entity->getTeleportDirection() & 3;
	if (portalDir > -1)
	{
		int_t alongDir = Direction::rotateLeft[portalDir];
		int_t normalX = Direction::offsetX[portalDir];
		int_t normalZ = Direction::offsetZ[portalDir];
		int_t alongX = Direction::offsetX[alongDir];
		int_t alongZ = Direction::offsetZ[alongDir];

		bool side1Blocked = loadedBlockId(portalX + normalX + alongX, portalY, portalZ + normalZ + alongZ) != 0 ||
		                    loadedBlockId(portalX + normalX + alongX, portalY + 1, portalZ + normalZ + alongZ) != 0;
		bool side0Blocked = loadedBlockId(portalX + normalX, portalY, portalZ + normalZ) != 0 ||
		                    loadedBlockId(portalX + normalX, portalY + 1, portalZ + normalZ) != 0;
		if (side1Blocked && side0Blocked)
		{
			portalDir = Direction::rotateOpposite[portalDir];
			alongDir = Direction::rotateOpposite[alongDir];
			normalX = Direction::offsetX[portalDir];
			normalZ = Direction::offsetZ[portalDir];
			alongX = Direction::offsetX[alongDir];
			alongZ = Direction::offsetZ[alongDir];
			const int_t altX = portalX - alongX;
			const int_t altZ = portalZ - alongZ;
			exitX -= static_cast<double>(alongX);
			exitZ -= static_cast<double>(alongZ);
			side1Blocked = loadedBlockId(altX + normalX + alongX, portalY, altZ + normalZ + alongZ) != 0 ||
			               loadedBlockId(altX + normalX + alongX, portalY + 1, altZ + normalZ + alongZ) != 0;
			side0Blocked = loadedBlockId(altX + normalX, portalY, altZ + normalZ) != 0 ||
			               loadedBlockId(altX + normalX, portalY + 1, altZ + normalZ) != 0;
		}

		float alongOffset = 0.5f;
		float normalOffset = 0.5f;
		if (!side1Blocked && side0Blocked)
			alongOffset = 1.0f;
		else if (side1Blocked && !side0Blocked)
			alongOffset = 0.0f;
		else if (side1Blocked && side0Blocked)
			normalOffset = 0.0f;

		exitX += static_cast<double>(static_cast<float>(alongX) * alongOffset + normalOffset * static_cast<float>(normalX));
		exitZ += static_cast<double>(static_cast<float>(alongZ) * alongOffset + normalOffset * static_cast<float>(normalZ));

		float m00 = 0.0f;
		float m11 = 0.0f;
		float m10 = 0.0f;
		float m01 = 0.0f;
		if (portalDir == entryDir)
		{
			m00 = 1.0f;
			m11 = 1.0f;
		}
		else if (portalDir == Direction::rotateOpposite[entryDir])
		{
			m00 = -1.0f;
			m11 = -1.0f;
		}
		else if (portalDir == Direction::rotateRight[entryDir])
		{
			m10 = 1.0f;
			m01 = -1.0f;
		}
		else
		{
			m10 = -1.0f;
			m01 = 1.0f;
		}

		const double vx = entity->motionX;
		const double vz = entity->motionZ;
		entity->motionX = vx * static_cast<double>(m00) + vz * static_cast<double>(m01);
		entity->motionZ = vx * static_cast<double>(m10) + vz * static_cast<double>(m11);
		entity->rotationYaw = entity->rotationYaw - static_cast<float>(entryDir * 90) + static_cast<float>(portalDir * 90);
	}
	else
	{
		entity->motionX = entity->motionY = entity->motionZ = 0.0;
	}

	entity->setLocationAndAngles(exitX, exitY, exitZ, entity->rotationYaw, entity->rotationPitch);
	entity->prevPosX = entity->lastTickPosX = entity->posX;
	entity->prevPosY = entity->lastTickPosY = entity->posY;
	entity->prevPosZ = entity->lastTickPosZ = entity->posZ;
	entity->prevRotationYaw = entity->rotationYaw;
	entity->prevRotationPitch = entity->rotationPitch;
	entity->fallDistance = 0.0f;
}

bool Teleporter::placeQueuedEntityInPortal(World *world, Entity *entity, bool allowCreatePortal)
{
	if (world == nullptr || entity == nullptr || world->worldProvider == nullptr)
		return false;

	if (world->worldProvider->worldType == 1)
	{
		if (!world->chunkExists(6, 0))
			return false;
		placeInPortal(world, entity);
		return true;
	}

	int_t portalX = 0;
	int_t portalY = 0;
	int_t portalZ = 0;
	if (findNearestPortalInLoadedChunks(world, entity->posX, entity->posY, entity->posZ, 128,
	                                    portalX, portalY, portalZ))
	{
		placeEntityAtPortalCoords(world, entity, portalX, portalY, portalZ);
		return true;
	}

	if (!allowCreatePortal)
		return false;

	// Only create a brand-new portal when its +/-20 block footprint is already
	// loaded so a queued mob never triggers synchronous chunk generation.
	const int_t bx = MathHelper::floor_double(entity->posX);
	const int_t bz = MathHelper::floor_double(entity->posZ);
	if (!world->checkChunksExist(bx - 20, 0, bz - 20, bx + 20, 127, bz + 20))
		return false;

	createPortal(world, entity);
	if (findNearestPortalInLoadedChunks(world, entity->posX, entity->posY, entity->posZ, 32,
	                                    portalX, portalY, portalZ))
	{
		placeEntityAtPortalCoords(world, entity, portalX, portalY, portalZ);
		return true;
	}
	return false;
}

void Teleporter::removeStalePortalLocations(long_t worldTime)
{
	if (worldTime % 100LL != 0)
		return;
	const long_t staleBefore = worldTime - 6000LL;
	for (auto it = destinationCoordinateCache.begin(); it != destinationCoordinateCache.end();)
	{
		if (it->second.lastUpdateTime < staleBefore)
			it = destinationCoordinateCache.erase(it);
		else
			++it;
	}
}

void Teleporter::clearDestinationCoordinateCache()
{
	destinationCoordinateCache.clear();
	cacheSaveHandler = nullptr;
}

void Teleporter::tick(long_t totalWorldTime)
{
	currentWorldTime = totalWorldTime;
	removeStalePortalLocations(totalWorldTime);
}

bool Teleporter::createPortal(World *world, Entity *entity)
{
	int_t byte0 = 16;
	double d = -1.0;
	int_t i = MathHelper::floor_double(entity->posX);
	int_t j = MathHelper::floor_double(entity->posY);
	int_t k = MathHelper::floor_double(entity->posZ);
	int_t l = i;
	int_t i1 = j;
	int_t j1 = k;
	int_t k1 = 0;
	int_t l1 = field_4232_a.nextInt(4);
	for (int_t i2 = i - byte0; i2 <= i + byte0; i2++)
	{
		double d1 = ((double)i2 + 0.5) - entity->posX;
		for (int_t j3 = k - byte0; j3 <= k + byte0; j3++)
		{
			double d3 = ((double)j3 + 0.5) - entity->posZ;
			for (int_t k4 = 127; k4 >= 0; k4--)
			{
				if (!world->isAirBlock(i2, k4, j3))
					continue;
				for (; k4 > 0 && world->isAirBlock(i2, k4 - 1, j3); k4--) {}
				bool broke0 = false;
				for (int_t k5 = l1; k5 < l1 + 4 && !broke0; k5++)
				{
					int_t l6 = k5 % 2;
					int_t i8 = 1 - l6;
					if (k5 % 4 >= 2)
					{
						l6 = -l6;
						i8 = -i8;
					}
					for (int_t j9 = 0; j9 < 3 && !broke0; j9++)
					{
						for (int_t k10 = 0; k10 < 4 && !broke0; k10++)
						{
							for (int_t l11 = -1; l11 < 4; l11++)
							{
								int_t j12 = i2 + (k10 - 1) * l6 + j9 * i8;
								int_t l12 = k4 + l11;
								int_t j13 = (j3 + (k10 - 1) * i8) - j9 * l6;
								if ((l11 < 0 && !world->getBlockMaterial(j12, l12, j13)->isSolid()) || (l11 >= 0 && !world->isAirBlock(j12, l12, j13)))
								{
									broke0 = true;
									break;
								}
							}
						}
					}
					if (broke0)
						continue;
					double d5 = ((double)k4 + 0.5) - entity->posY;
					double d7 = d1 * d1 + d5 * d5 + d3 * d3;
					if (d < 0.0 || d7 < d)
					{
						d = d7;
						l = i2;
						i1 = k4;
						j1 = j3;
						k1 = k5 % 4;
					}
				}
			}
		}
	}

	if (d < 0.0)
	{
		for (int_t j2 = i - byte0; j2 <= i + byte0; j2++)
		{
			double d2 = ((double)j2 + 0.5) - entity->posX;
			for (int_t k3 = k - byte0; k3 <= k + byte0; k3++)
			{
				double d4 = ((double)k3 + 0.5) - entity->posZ;
				for (int_t l4 = 127; l4 >= 0; l4--)
				{
					if (!world->isAirBlock(j2, l4, k3))
						continue;
					for (; world->isAirBlock(j2, l4 - 1, k3); l4--) {}
					bool broke1 = false;
					for (int_t l5 = l1; l5 < l1 + 2 && !broke1; l5++)
					{
						int_t i7 = l5 % 2;
						int_t j8 = 1 - i7;
						for (int_t k9 = 0; k9 < 4 && !broke1; k9++)
						{
							for (int_t l10 = -1; l10 < 4; l10++)
							{
								int_t i12 = j2 + (k9 - 1) * i7;
								int_t k12 = l4 + l10;
								int_t i13 = k3 + (k9 - 1) * j8;
								if ((l10 < 0 && !world->getBlockMaterial(i12, k12, i13)->isSolid()) || (l10 >= 0 && !world->isAirBlock(i12, k12, i13)))
								{
									broke1 = true;
									break;
								}
							}
						}
						if (broke1)
							continue;
						double d6 = ((double)l4 + 0.5) - entity->posY;
						double d8 = d2 * d2 + d6 * d6 + d4 * d4;
						if (d < 0.0 || d8 < d)
						{
							d = d8;
							l = j2;
							i1 = l4;
							j1 = k3;
							k1 = l5 % 2;
						}
					}
				}
			}
		}
	}

	int_t k2 = k1;
	int_t l2 = l;
	int_t i3 = i1;
	int_t l3 = j1;
	int_t i4 = k2 % 2;
	int_t j4 = 1 - i4;
	if (k2 % 4 >= 2)
	{
		i4 = -i4;
		j4 = -j4;
	}
	if (d < 0.0)
	{
		if (i1 < 70) i1 = 70;
		if (i1 > 118) i1 = 118;
		i3 = i1;
		for (int_t i5 = -1; i5 <= 1; i5++)
			for (int_t i6 = 1; i6 < 3; i6++)
				for (int_t j7 = -1; j7 < 3; j7++)
				{
					int_t k8 = l2 + (i6 - 1) * i4 + i5 * j4;
					int_t l9 = i3 + j7;
					int_t i11 = (l3 + (i6 - 1) * j4) - i5 * i4;
					bool flag = j7 < 0;
					world->setBlockWithNotify(k8, l9, i11, flag ? Block::obsidian->blockID : 0);
				}
	}
	for (int_t j5 = 0; j5 < 4; j5++)
	{
		world->editingBlocks = true;
		for (int_t j6 = 0; j6 < 4; j6++)
			for (int_t k7 = -1; k7 < 4; k7++)
			{
				int_t l8 = l2 + (j6 - 1) * i4;
				int_t i10 = i3 + k7;
				int_t j11 = l3 + (j6 - 1) * j4;
				bool flag1 = j6 == 0 || j6 == 3 || k7 == -1 || k7 == 3;
				world->setBlockWithNotify(l8, i10, j11, flag1 ? Block::obsidian->blockID : Block::portal->blockID);
			}

		world->editingBlocks = false;
		for (int_t k6 = 0; k6 < 4; k6++)
			for (int_t l7 = -1; l7 < 4; l7++)
			{
				int_t i9 = l2 + (k6 - 1) * i4;
				int_t j10 = i3 + l7;
				int_t k11 = l3 + (k6 - 1) * j4;
				world->notifyBlocksOfNeighborChange(i9, j10, k11, world->getBlockId(i9, j10, k11));
			}
	}
	return true;
}
