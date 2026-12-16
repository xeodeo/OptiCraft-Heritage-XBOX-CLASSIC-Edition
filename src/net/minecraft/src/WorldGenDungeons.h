#pragma once

#include <string>
#include <vector>
#include "WorldGenerator.h"

class WeightedRandomChestContent;

// net.minecraft.src.WorldGenDungeons
class WorldGenDungeons : public WorldGenerator
{
public:
	bool generate(World *world, Random &random, int_t i, int_t j, int_t k) override;

private:
	static const std::vector<WeightedRandomChestContent> &dungeonChestLoot();
	std::string pickMobSpawner(Random &random);
};
