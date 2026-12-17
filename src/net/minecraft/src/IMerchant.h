#pragma once

class EntityPlayer;
class MerchantRecipe;
class MerchantRecipeList;
class ItemStack;

// net.minecraft.src.IMerchant
class IMerchant
{
public:
	virtual ~IMerchant() = default;
	virtual void setCustomer(EntityPlayer *player) = 0;
	virtual EntityPlayer *getCustomer() const = 0;
	virtual MerchantRecipeList *getRecipes(EntityPlayer *player) = 0;
	virtual void setRecipes(MerchantRecipeList *recipes) = 0;
	virtual void useRecipe(MerchantRecipe *recipe) = 0;
	// Java 1.6.4 IMerchant.func_110297_a_: the trade result slot changed (the villager says yes or no).
	virtual void func_110297_a_(ItemStack *result) { (void)result; }
};
