#pragma once

#include <functional>
#include <typeindex>
#include <vector>
#include "java/Type.h"
#include "java/HashSet.h"
#include "ChunkCoordIntPair.h"

class World;
class EntityLiving;
class EnumCreatureType;
class Random;

struct SpawnerChunkHash
{
    std::uint32_t operator()(const ChunkCoordIntPair &pair) const
    {
        return static_cast<std::uint32_t>(pair.hashCode());
    }
};

struct SpawnerChunkEqual
{
    bool operator()(const ChunkCoordIntPair &a, const ChunkCoordIntPair &b) const
    {
        return a == b;
    }
};

// Register a factory so SpawnerAnimals can instantiate that entity type by type_index.
// Must be called before performSpawning / performSleepSpawning.
void SpawnerAnimals_registerFactory(std::type_index idx, std::function<EntityLiving *(World *)> factory);

// net.minecraft.src.SpawnerAnimals
class SpawnerAnimals
{
public:
    SpawnerAnimals() = default;

    static int_t performSpawning(World *world, bool spawnHostiles, bool spawnPeaceful);
    static void performWorldGenSpawning(World *world, class BiomeGenBase *biome,
                                        int_t x, int_t z, int_t width, int_t depth, Random &random);
    static bool performSleepSpawning(World *world, std::vector<class EntityPlayer*> &list);
    static bool canCreatureTypeSpawnAtLocation(const EnumCreatureType &type, World *world,
                                                int_t i, int_t j, int_t k);
    // Members of the current natural-spawn pack already finalized (1.16.5
    // AgableMobGroupData.groupSize, read by the NewFeatures 1.16.5 mobs in
    // initCreature); -1 outside natural spawning (spawn egg, commands).
    static int_t spawnGroupIndex;
    // Number of the natural/world-gen spawn pack being finalized, 0 outside one.
    // Java 1.6.4 hands an EntityLivingData from one pack member's onSpawnWithEgg
    // to the next (EntityHorseGroupData: a herd shares type and coat); here the
    // mob keeps its own data and compares pack numbers (EntityHorse::initCreature).
    static int_t currentPack;

protected:
    static class ChunkPosition getRandomSpawningPointInChunk(World *world, int_t chunkX, int_t chunkZ);

private:
    static void creatureSpecificInit(EntityLiving *entity, World *world, float x, float y, float z, struct EntityLivingData &data);

    static JavaHashSet<ChunkCoordIntPair, SpawnerChunkHash, SpawnerChunkEqual> eligibleChunksForSpawning;
    static JavaHashSet<ChunkCoordIntPair, SpawnerChunkHash, SpawnerChunkEqual> interiorChunksForSpawning;
    static const int_t nightSpawnEntityCount = 3;
};
