#include "InventoryMerchant.h"

#include "EntityPlayer.h"
#include "IMerchant.h"
#include "ItemStack.h"
#include "MerchantRecipe.h"
#include "MerchantRecipeList.h"

InventoryMerchant::InventoryMerchant(EntityPlayer *player, IMerchant *merchant) : thePlayer(player), theMerchant(merchant) {}
InventoryMerchant::~InventoryMerchant() { for (ItemStack *stack : inventory) delete stack; }
int_t InventoryMerchant::getSizeInventory() { return 3; }
ItemStack *InventoryMerchant::getStackInSlot(int_t slot) { return slot >= 0 && slot < 3 ? inventory[slot] : nullptr; }
ItemStack *InventoryMerchant::getStackInSlotOnClosing(int_t slot)
{
	if (slot < 0 || slot >= 3) return nullptr;
	ItemStack *stack = inventory[slot]; inventory[slot] = nullptr;
	if (slot < 2) resetRecipeAndSlots();
	return stack;
}
ItemStack *InventoryMerchant::decrStackSize(int_t slot, int_t count)
{
	if (slot < 0 || slot >= 3 || inventory[slot] == nullptr) return nullptr;
	if (slot == 2 || inventory[slot]->stackSize <= count)
	{
		ItemStack *result = inventory[slot]; inventory[slot] = nullptr;
		if (slot < 2) resetRecipeAndSlots();
		return result;
	}
	ItemStack *result = inventory[slot]->splitStack(count);
	if (inventory[slot]->stackSize <= 0) { delete inventory[slot]; inventory[slot] = nullptr; }
	if (slot < 2) resetRecipeAndSlots();
	return result;
}
void InventoryMerchant::setInventorySlotContents(int_t slot, ItemStack *stack)
{
	if (slot < 0 || slot >= 3) { delete stack; return; }
	if (inventory[slot] != stack) delete inventory[slot];
	inventory[slot] = stack;
	if (stack && stack->stackSize > 64) stack->stackSize = 64;
	if (slot < 2) resetRecipeAndSlots();
}
std::string InventoryMerchant::getInvName() { return "mob.villager"; }
int_t InventoryMerchant::getInventoryStackLimit() { return 64; }
void InventoryMerchant::onInventoryChanged() { resetRecipeAndSlots(); }
bool InventoryMerchant::canInteractWith(EntityPlayer *player) { return theMerchant && theMerchant->getCustomer() == player; }
bool InventoryMerchant::isStackValidForSlot(int_t, ItemStack *) { return true; }
MerchantRecipe *InventoryMerchant::getCurrentRecipe() const { return currentRecipe; }
void InventoryMerchant::setCurrentRecipeIndex(int_t index) { currentRecipeIndex = index; resetRecipeAndSlots(); }
void InventoryMerchant::resetRecipeAndSlots()
{
	currentRecipe = nullptr;
	ItemStack *first = inventory[0], *second = inventory[1];
	if (!first) { first = second; second = nullptr; }
	ItemStack *replacement = nullptr;
	if (first && theMerchant && thePlayer)
	{
		MerchantRecipeList *recipes = theMerchant->getRecipes(thePlayer);
		if (recipes != nullptr)
		{
			MerchantRecipe *recipe = recipes->canRecipeBeUsed(first, second, currentRecipeIndex);
			if (recipe != nullptr && !recipe->isRecipeDisabled())
			{
				currentRecipe = recipe;
				replacement = recipe->getItemToSell()->copy();
			}
			else if (second != nullptr)
			{
				// Java tries the swapped order when the first match is missing or used up.
				recipe = recipes->canRecipeBeUsed(second, first, currentRecipeIndex);
				if (recipe != nullptr && !recipe->isRecipeDisabled())
				{
					currentRecipe = recipe;
					replacement = recipe->getItemToSell()->copy();
				}
			}
		}
	}
	delete inventory[2]; inventory[2] = replacement;
	// Java 1.6.4 InventoryMerchant.resetRecipeAndSlots ends with theMerchant.func_110297_a_(slot 2).
	if (theMerchant != nullptr)
		theMerchant->func_110297_a_(inventory[2]);
}
