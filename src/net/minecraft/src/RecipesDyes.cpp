#include "RecipesDyes.h"

#include "Block.h"
#include "BlockCloth.h"
#include "BlockFlower.h"
#include "CraftingManager.h"
#include "Item.h"
#include "ItemStack.h"

RecipesDyes::RecipesDyes()
{
}

void RecipesDyes::addRecipes(CraftingManager *craftingmanager)
{
	for (int_t i = 0; i < 16; i++)
	{
		craftingmanager->addShapelessRecipe(
			new ItemStack(Block::cloth, 1, BlockCloth::getColorFromItemStack(i)),
			{
				new ItemStack(Item::dyePowder, 1, i),
				new ItemStack(Item::itemsList[Block::cloth->blockID], 1, 0)
			});
		// Java 1.6.4 RecipesDyes: 8 hardened clay around a dye -> 8 stained clay.
		craftingmanager->addRecipe(
			new ItemStack(Block::stainedClay, 8, BlockCloth::getDyeFromBlock(i)),
			{ "###", "#X#", "###", '#', new ItemStack(Block::hardenedClay), 'X', new ItemStack(Item::dyePowder, 1, i) });
		// Java 1.7.10 RecipesDyes: 8 glass around a dye -> 8 stained glass; 6 stained glass -> 16 panes.
		craftingmanager->addRecipe(
			new ItemStack(Block::stainedGlass, 8, BlockCloth::getDyeFromBlock(i)),
			{ "###", "#X#", "###", '#', new ItemStack(Block::glass), 'X', new ItemStack(Item::dyePowder, 1, i) });
		craftingmanager->addRecipe(
			new ItemStack(Block::stainedGlassPane, 16, i),
			{ "###", "###", '#', new ItemStack(Block::stainedGlass, 1, i) });
	}

	// Java 1.7.10: one dye per small flower (1.6.4 and before gave two), and the
	// flower metadata matters now that red_flower has nine kinds.
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 1, 11), { new ItemStack(Block::plantYellow, 1, 0) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 1,  1), { new ItemStack(Block::plantRed, 1, 0) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 3, 15), { Item::bone });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  9),
	                                    { new ItemStack(Item::dyePowder, 1, 1),  new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 14),
	                                    { new ItemStack(Item::dyePowder, 1, 1),  new ItemStack(Item::dyePowder, 1, 11) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 10),
	                                    { new ItemStack(Item::dyePowder, 1, 2),  new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  8),
	                                    { new ItemStack(Item::dyePowder, 1, 0),  new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  7),
	                                    { new ItemStack(Item::dyePowder, 1, 8),  new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 3,  7),
	                                    { new ItemStack(Item::dyePowder, 1, 0),  new ItemStack(Item::dyePowder, 1, 15), new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 12),
	                                    { new ItemStack(Item::dyePowder, 1, 4),  new ItemStack(Item::dyePowder, 1, 15) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  6),
	                                    { new ItemStack(Item::dyePowder, 1, 4),  new ItemStack(Item::dyePowder, 1, 2) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  5),
	                                    { new ItemStack(Item::dyePowder, 1, 4),  new ItemStack(Item::dyePowder, 1, 1) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 13),
	                                    { new ItemStack(Item::dyePowder, 1, 5),  new ItemStack(Item::dyePowder, 1, 9) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 3, 13),
	                                    { new ItemStack(Item::dyePowder, 1, 4),  new ItemStack(Item::dyePowder, 1, 1),
	                                      new ItemStack(Item::dyePowder, 1, 9) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 4, 13),
	                                    { new ItemStack(Item::dyePowder, 1, 4),  new ItemStack(Item::dyePowder, 1, 1),
	                                      new ItemStack(Item::dyePowder, 1, 1),  new ItemStack(Item::dyePowder, 1, 15) });

	// Java 1.7.10 RecipesDyes: the new flowers and the double plants.
	static const int_t kRedFlowerDye[9] = { 1, 12, 13, 7, 1, 14, 7, 9, 7 };
	for (int_t meta = 1; meta < 9; ++meta)
		craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 1, kRedFlowerDye[meta]),
		                                    { new ItemStack(Block::plantRed, 1, meta) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 11), { new ItemStack(Block::doublePlant, 1, 0) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2, 13), { new ItemStack(Block::doublePlant, 1, 1) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  1), { new ItemStack(Block::doublePlant, 1, 4) });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::dyePowder, 2,  9), { new ItemStack(Block::doublePlant, 1, 5) });

	// Java 1.6.4 RecipesDyes: two wool of a colour side by side -> 3 carpets of that colour.
	for (int_t i = 0; i < 16; i++)
		craftingmanager->addRecipe(new ItemStack(Block::carpet, 3, i), { "##", '#', new ItemStack(Block::cloth, 1, i) });
}
