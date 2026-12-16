#include "BiomeGenPlains.h"
#include "BiomeDecorator.h"
#include "EntityHorse.h"
#include "SpawnListEntry.h"

BiomeGenPlains::BiomeGenPlains()
{
    // Java 1.6.4 BiomeGenPlains: herds of 2-6 horses (weight 5), at world
    // generation and later through SpawnerAnimals.
    spawnableCreatureList.push_back(SpawnListEntry(std::type_index(typeid(EntityHorse)), 5, 2, 6));
    biomeDecorator->treesPerChunk = -999;
    biomeDecorator->flowersPerChunk = 4;
    biomeDecorator->grassPerChunk = 10;
}
