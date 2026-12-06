#include "BiomeGenNether.h"

#include "EntityGhast.h"
#include "EntityMagmaCube.h"
#include "EntityPigZombie.h"

#include <typeindex>

// From erluza 8087fd86 (BiomeGenNether), unchanged: same mob list as our
// BiomeGenHell so the 26.3 biomes do not change Nether spawning.
BiomeGenNether::BiomeGenNether(int_t id, NetherBiomeType type)
    : BiomeGenBase(id)
    , netherType(type)
{
    spawnableMonsterList.clear();
    spawnableCreatureList.clear();
    spawnableWaterCreatureList.clear();
    // Keep the existing Nether population untouched. The 26.3 mob pass is a
    // separate future task; these are the three mobs the Beta Nether already
    // spawns.
    spawnableMonsterList.push_back(SpawnListEntry(std::type_index(typeid(EntityGhast)), 50, 4, 4));
    spawnableMonsterList.push_back(SpawnListEntry(std::type_index(typeid(EntityPigZombie)), 100, 4, 4));
    spawnableMonsterList.push_back(SpawnListEntry(std::type_index(typeid(EntityMagmaCube)), 1, 4, 4));

    setDisableRain();
    setTemperatureRainfall(2.0f, 0.0f);

    switch (type)
    {
    case NetherBiomeType::SoulSandValley:
        setColor(0x4b3a3a);
        setBiomeName("Soul Sand Valley");
        netherFogColor = 0x1b4745;
        ambientParticle = static_cast<int_t>(NetherAmbientParticle::Ash);
        ambientParticleChance = 0.012f;
        break;
    case NetherBiomeType::CrimsonForest:
        setColor(0x9a2020);
        setBiomeName("Crimson Forest");
        netherFogColor = 0x330303;
        ambientParticle = static_cast<int_t>(NetherAmbientParticle::CrimsonSpore);
        ambientParticleChance = 0.030f;
        break;
    case NetherBiomeType::WarpedForest:
        setColor(0x1f7a72);
        setBiomeName("Warped Forest");
        netherFogColor = 0x1a051a;
        ambientParticle = static_cast<int_t>(NetherAmbientParticle::WarpedSpore);
        ambientParticleChance = 0.024f;
        break;
    case NetherBiomeType::BasaltDeltas:
        setColor(0x5a5560);
        setBiomeName("Basalt Deltas");
        netherFogColor = 0x685f70;
        ambientParticle = static_cast<int_t>(NetherAmbientParticle::WhiteAsh);
        ambientParticleChance = 0.060f;
        break;
    case NetherBiomeType::Wastes:
    default:
        setColor(0x660000);
        setBiomeName("Nether Wastes");
        netherFogColor = 0x330808;
        ambientParticle = static_cast<int_t>(NetherAmbientParticle::None);
        ambientParticleChance = 0.0f;
        break;
    }
}
