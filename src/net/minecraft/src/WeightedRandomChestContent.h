#pragma once

#include "WeightedRandomChoice.h"
#include <cstddef>
#include <memory>
#include <vector>

class Random;
class IInventory;
class TileEntityDispenser;
class ItemStack;
class NBTTagCompound;
class StructurePieceTreasure;

// net.minecraft.src.WeightedRandomChestContent
class WeightedRandomChestContent : public WeightedRandomChoice
{
public:
	WeightedRandomChestContent(int_t itemId, int_t itemMetadata, int_t minChance, int_t maxChance, int_t weight);
	WeightedRandomChestContent(const ItemStack &itemStack, int_t minChance, int_t maxChance, int_t weight);

	int_t theItemId;
	int_t theItemDamage;
	int_t theMinimumChanceToGenerateItem;
	int_t theMaximumChanceToGenerateItem;
	// Java 1.5.2 WeightedRandomChestContent.java:6 - holds template ItemStack NBT (e.g. StoredEnchantments on Enchanted Book).
	std::shared_ptr<NBTTagCompound> theItemTag;

	// Java 1.5.2 WeightedRandomChestContent.func_92080_a - append an extra entry (e.g. enchanted book) to a loot table.
	static std::vector<WeightedRandomChestContent> appendEntry(const WeightedRandomChestContent *base, std::size_t baseCount, const WeightedRandomChestContent &extra);
	static std::vector<WeightedRandomChestContent> appendEntry(const std::vector<StructurePieceTreasure> &base, const WeightedRandomChestContent &extra);

	static void generateChestContents(Random &random, const WeightedRandomChestContent *loot, std::size_t lootCount, IInventory *inv, int_t rolls);
	static void generateChestContents(Random &random, const std::vector<WeightedRandomChestContent> &loot, IInventory *inv, int_t rolls);
	static void generateDispenserContents(Random &random, const WeightedRandomChestContent *loot, std::size_t lootCount, TileEntityDispenser *dispenser, int_t rolls);
	static void generateDispenserContents(Random &random, const std::vector<WeightedRandomChestContent> &loot, TileEntityDispenser *dispenser, int_t rolls);
};
