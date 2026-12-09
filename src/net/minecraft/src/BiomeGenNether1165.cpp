#include "BiomeGenNether1165.h"

#include "EntityEnderman.h"
#include "EntityGhast.h"
#include "EntityHoglin.h"
#include "EntityMagmaCube.h"
#include "EntityPigZombie.h"
#include "EntityPiglin.h"
#include "EntitySkeleton.h"
#include "EntityStrider.h"
#include "Nether1165Generator.h"

#include <typeindex>

namespace
{
SpawnListEntry spawn(const std::type_info &type, int_t weight, int_t minCount, int_t maxCount)
{
	return SpawnListEntry(std::type_index(type), weight, minCount, maxCount);
}
}

// From Mojang 1.16.5 VanillaBiomes.*Biome(): names, fog colours and the MONSTER
// / CREATURE spawns with their 1.16.5 weights and group sizes. The hoglin,
// piglin (buzon 166 step 3) and strider (buzon 178) are the 1.16.5 ports;
// everything else keeps Mojang's numbers. Map colours are ours (1.16 has none).
BiomeGenNether1165::BiomeGenNether1165(int_t index)
	: BiomeGenBase(Nether1165::BIOME_ID_BASE + index)
	, netherIndex(index)
	, fogColor(0)
{
	spawnableMonsterList.clear();
	spawnableCreatureList.clear();
	spawnableWaterCreatureList.clear();
	setDisableRain();
	setTemperatureRainfall(2.0f, 0.0f);

	switch (index)
	{
	case Nether1165::SOUL_SAND_VALLEY:
		setBiomeName("Soul Sand Valley");
		setColor(0x5e4a3a);
		fogColor = 1787717; // 0x1B4745
		spawnableMonsterList.push_back(spawn(typeid(EntitySkeleton), 20, 5, 5));
		spawnableMonsterList.push_back(spawn(typeid(EntityGhast), 50, 4, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityEnderman), 1, 4, 4));
		break;
	case Nether1165::CRIMSON_FOREST:
		setBiomeName("Crimson Forest");
		setColor(0x9a2020);
		fogColor = 3343107; // 0x330303
		spawnableMonsterList.push_back(spawn(typeid(EntityPigZombie), 1, 2, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityHoglin), 9, 3, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityPiglin), 5, 3, 4));
		break;
	case Nether1165::WARPED_FOREST:
		setBiomeName("Warped Forest");
		setColor(0x167e86);
		fogColor = 1705242; // 0x1A051A
		spawnableMonsterList.push_back(spawn(typeid(EntityEnderman), 1, 4, 4));
		break;
	case Nether1165::BASALT_DELTAS:
		setBiomeName("Basalt Deltas");
		setColor(0x5a5560);
		fogColor = 6840176; // 0x685F70
		spawnableMonsterList.push_back(spawn(typeid(EntityGhast), 40, 1, 1));
		spawnableMonsterList.push_back(spawn(typeid(EntityMagmaCube), 100, 2, 5));
		break;
	case Nether1165::NETHER_WASTES:
	default:
		setBiomeName("Nether Wastes");
		setColor(0xbf3b3b);
		fogColor = 3344392; // 0x330808
		spawnableMonsterList.push_back(spawn(typeid(EntityGhast), 50, 4, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityPigZombie), 100, 4, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityMagmaCube), 2, 4, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityEnderman), 1, 4, 4));
		spawnableMonsterList.push_back(spawn(typeid(EntityPiglin), 15, 4, 4));
		break;
	}

	// Mojang 1.16.5 VanillaBiomes: all 5 Nether biomes spawn Striders as CREATURE (weight 60, 1..2).
	spawnableCreatureList.push_back(spawn(typeid(EntityStrider), 60, 1, 2));
}
