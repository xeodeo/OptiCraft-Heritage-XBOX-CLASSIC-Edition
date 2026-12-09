#pragma once

#include "StructureTemplate1165.h"

class IInventory;
class Random;

// Mojang 1.16.5 chest loot tables for Ruined Portals and Bastion Remnants
// (data/minecraft/loot_tables/chests/{ruined_portal,bastion_*}.json).
// Only invoked for structures generated in NewFeatures worlds.
namespace LootTable1165
{

void fillChest(Structures1165::LootTableId1165 tableId, IInventory *inv, Random &random);

} // namespace LootTable1165
