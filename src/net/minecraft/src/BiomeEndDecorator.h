#pragma once

#include <memory>

#include "BiomeDecorator.h"

class WorldGenerator;

// net.minecraft.src.BiomeEndDecorator
class BiomeEndDecorator : public BiomeDecorator
{
public:
    explicit BiomeEndDecorator(BiomeGenBase *biome);

    // Runs only the base generateOres() pass so ChunkProviderEnd's incremental
    // populate task can slice obsidian spikes and dragon spawning separately
    // without touching BiomeDecorator or leaving currentWorld set across frames.
    void runEndOres(World *world, Random &random, int_t blockX, int_t blockZ);

protected:
    void decorate() override;

private:
    std::unique_ptr<WorldGenerator> spikeGen;
};
