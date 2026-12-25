#pragma once

#include "ItemFood.h"

// Java 1.7.10 net/minecraft/item/ItemFishFood.java (+ $FishType): raw fish 349 and cooked
// fish 350 gain metadata. 0 cod, 1 salmon, 2 clownfish, 3 pufferfish (only cod and salmon
// can be cooked). Damage values outside 0..3 read as cod, as in FishType.getFishTypeForItemDamage.
class ItemFishFood : public ItemFood
{
public:
	enum FishType { COD = 0, SALMON = 1, CLOWNFISH = 2, PUFFERFISH = 3, FISH_TYPE_COUNT = 4 };

	ItemFishFood(int id, bool cooked);

	static FishType typeForDamage(int damage);
	static bool cookable(FishType type) { return type == COD || type == SALMON; }

	int getHealAmountFor(ItemStack *stack) const override;
	float getSaturationModifierFor(ItemStack *stack) const override;
	ItemStack *onFoodEaten(ItemStack *stack, World *world, EntityPlayer *player) override;
	int getIconFromDamage(int damage) override;
	std::string getItemNameIS(ItemStack *stack) override;
	void getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list) override;
	// Only the pufferfish brews (water breathing).
	std::string getPotionEffectFor(ItemStack *stack) const override;

	// gui/items.png cells: cod keeps the 1.5 cells (9,5)/(10,5); the rest use cells the
	// 1.6.4 atlas left empty (scripts/port1710/add_game_assets_1710.py pastes the icons).
	static constexpr int SALMON_RAW_ICON = 197;
	static constexpr int SALMON_COOKED_ICON = 198;
	static constexpr int CLOWNFISH_ICON = 199;
	static constexpr int PUFFERFISH_ICON = 200;

private:
	bool cooked;
};
