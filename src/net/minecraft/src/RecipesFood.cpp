#include "RecipesFood.h"

#include "Block.h"
#include "BlockMushroom.h"
#include "CraftingManager.h"
#include "Item.h"
#include "ItemStack.h"

RecipesFood::RecipesFood()
{
}

void RecipesFood::addRecipes(CraftingManager *craftingmanager)
{
	craftingmanager->addShapelessRecipe(new ItemStack(Item::bowlSoup),
	                                    { Block::mushroomBrown, Block::mushroomRed, Item::bowlEmpty });
	craftingmanager->addRecipe(new ItemStack(Item::cookie, 8),
	                           { "#X#", 'X', new ItemStack(Item::dyePowder, 1, 3), '#', Item::wheat });
	craftingmanager->addRecipe(new ItemStack(Block::melon),
	                           { "MMM", "MMM", "MMM", 'M', Item::melon });
	craftingmanager->addRecipe(new ItemStack(Item::melonSeeds),
	                           { "M", 'M', Item::melon });
	craftingmanager->addRecipe(new ItemStack(Item::pumpkinSeeds, 4),
	                           { "M", 'M', Block::pumpkin });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::pumpkinPie),
	                                    { Block::pumpkin, Item::sugar, Item::egg });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::fermentedSpiderEye),
	                                    { Item::spiderEye, Block::mushroomBrown, Item::sugar });
	// Java 1.6.4 RecipesFood: the glistering melon became shaped, a melon slice ringed by 8 gold
	// nuggets (1.5.2 was one nugget + slice, shapeless).
	craftingmanager->addRecipe(new ItemStack(Item::speckledMelon),
	                           { "###", "#X#", "###", '#', Item::goldNugget, 'X', Item::melon });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::blazePowder, 2),
	                                    { Item::blazeRod });
	craftingmanager->addShapelessRecipe(new ItemStack(Item::magmaCream),
	                                    { Item::blazePowder, Item::slimeBall });
	craftingmanager->addRecipe(new ItemStack(Item::goldenCarrot, 1),
	                           { "###", "#X#", "###", '#', Item::goldNugget, 'X', Item::carrot });
}
