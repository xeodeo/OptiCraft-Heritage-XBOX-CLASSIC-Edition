#pragma once

#include "Item.h"

class ItemFood : public Item
{
public:
	using Item::setPotionEffect;
	ItemFood(int id, int healAmount, float saturationModifier, bool isWolfsFavoriteMeat);
	ItemFood(int id, int healAmount, bool isWolfsFavoriteMeat);

	ItemStack *onFoodEaten(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
	int getMaxItemUseDuration(ItemStack *itemstack) override;
	EnumAction getItemUseAction(ItemStack *itemstack) override;
	ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *entityplayer) override;
	int getHealAmount() const;
	float getSaturationModifier() const;
	// Java 1.7.10 ItemFood.func_150905_g / func_150906_h (heal and saturation per ItemStack):
	// fish keep their values in the metadata (ItemFishFood).
	virtual int getHealAmountFor(ItemStack *stack) const { (void)stack; return healAmount; }
	virtual float getSaturationModifierFor(ItemStack *stack) const { (void)stack; return saturationModifier; }
	bool isWolfsFavoriteMeat() const;
	bool isWolfsFavoriteMeatItem() const;
	bool getIsWolfsFavoriteMeat() const;
	ItemFood *setPotionEffect(int potionId, int duration, int amplifier, float probability);
	ItemFood *setAlwaysEdible();

protected:
	int healAmount;
	float saturationModifier;
	bool wolfsFavoriteMeat;
	bool alwaysEdible;
	int potionId;
	int potionDuration;
	int potionAmplifier;
	float potionEffectProbability;
};
