#include "ItemAppleGold.h"
#include "EntityPlayer.h"
#include "ItemStack.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"

ItemAppleGold::ItemAppleGold(int id, int healAmount, float saturationModifier, bool wolfFood) :
	ItemFood(id, healAmount, saturationModifier, wolfFood)
{
	setHasSubtypes(true);
}

bool ItemAppleGold::hasEffect(ItemStack *stack)
{
	return stack != nullptr && stack->getItemDamage() > 0;
}

const EnumRarity& ItemAppleGold::getRarity(ItemStack *stack)
{
	return stack != nullptr && stack->getItemDamage() > 0 ? EnumRarity::epic : EnumRarity::rare;
}

void ItemAppleGold::getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	list.push_back(new ItemStack(id, 1, 0));
	list.push_back(new ItemStack(id, 1, 1));
}

ItemStack *ItemAppleGold::onFoodEaten(ItemStack *stack, World *world, EntityPlayer *player)
{
	if (stack != nullptr && stack->getItemDamage() > 0)
	{
		if (world != nullptr && !world->multiplayerWorld && player != nullptr)
		{
			Potion::initPotions();
			player->addPotionEffect(new PotionEffect(Potion::regeneration->id, 600, 3));
			player->addPotionEffect(new PotionEffect(Potion::resistance->id, 6000, 0));
			player->addPotionEffect(new PotionEffect(Potion::fireResistance->id, 6000, 0));
		}
		// WHY no early return: our ItemFood::onFoodEaten also does Java's ItemFood.onEaten (shrink the
		// stack, food, burp). Returning here left the enchanted apple unconsumed and gave no food.
		// Its Regeneration II is weaker than the IV above, so the IV is kept.
	}
	return ItemFood::onFoodEaten(stack, world, player);
}

std::vector<int> ItemAppleGold::getSubItemDamageValues() const { return {0, 1}; }
