// From erluza 8087fd86: the five 26.3 Nether biomes (ids 23..27), used only by
// WorldChunkManagerNether in NewFeatures worlds. Vanilla worlds keep BiomeGenHell.
#pragma once

#include "BiomeGenBase.h"

enum class NetherBiomeType
{
    Wastes,
    SoulSandValley,
    CrimsonForest,
    WarpedForest,
    BasaltDeltas
};

enum class NetherAmbientParticle
{
    None,
    Ash,
    WhiteAsh,
    CrimsonSpore,
    WarpedSpore
};

// One class with a type discriminator keeps the five biome registrations and
// their tuning in one place; the rest of the engine only sees BiomeGenBase.
class BiomeGenNether : public BiomeGenBase
{
public:
    BiomeGenNether(int_t id, NetherBiomeType type);

    NetherBiomeType getNetherType() const { return netherType; }

private:
    NetherBiomeType netherType;
};
