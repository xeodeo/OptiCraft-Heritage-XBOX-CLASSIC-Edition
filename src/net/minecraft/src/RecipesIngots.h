#pragma once

#include "java/Type.h"

class CraftingManager;

// net.minecraft.src.RecipesIngots
class RecipesIngots
{
public:
	RecipesIngots();

	void addRecipes(CraftingManager *craftingmanager);

private:
	// 6 in 1.5.2; Java 1.6.4 adds the block of coal and the hay bale.
	static constexpr int_t kRecipeCount = 8;
	void *recipeItems[kRecipeCount][2];
};
