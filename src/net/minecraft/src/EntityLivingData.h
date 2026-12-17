#pragma once

// Java 1.6.4 EntityLivingData: what onSpawnWithEgg hands from one mob of a spawn pack to the next.
// In Java it is an empty interface with EntityZombieGroupData, SpiderEffectsGroupData and
// EntityHorseGroupData behind it, allocated per pack and left to the GC. Here it is one small value the
// caller keeps on its stack, so a pack costs no heap and nothing can leak; `kind` plays the instanceof.
// Horses keep their own pack data (SpawnerAnimals::currentPack, see EntityHorse.cpp).
struct EntityLivingData
{
	enum Kind : unsigned char
	{
		NONE = 0,  // Java null: the first mob of the pack fills it in
		ZOMBIE,    // EntityZombieGroupData
		SPIDER     // SpiderEffectsGroupData
	};

	unsigned char kind = NONE;
	bool zombieChild = false;    // EntityZombieGroupData.field_142048_a
	bool zombieVillager = false; // EntityZombieGroupData.field_142046_b
	int spiderEffect = 0;        // SpiderEffectsGroupData.field_111105_a (potion id, 0 = none)
};
