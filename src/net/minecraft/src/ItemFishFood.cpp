#include "ItemFishFood.h"

#include "EntityPlayer.h"
#include "ItemStack.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"

namespace
{
// FishType table, Java 1.7.10 ItemFishFood$FishType.java:9-12: raw heal/saturation, cooked.
struct FishInfo
{
	const char *name;
	int rawHeal;
	float rawSaturation;
	int cookedHeal;
	float cookedSaturation;
};
const FishInfo kFish[ItemFishFood::FISH_TYPE_COUNT] = {
	{"cod", 2, 0.1f, 5, 0.6f},
	{"salmon", 2, 0.1f, 6, 0.8f},
	{"clownfish", 1, 0.1f, 0, 0.0f},
	{"pufferfish", 1, 0.1f, 0, 0.0f},
};
}

ItemFishFood::ItemFishFood(int id, bool isCooked) : ItemFood(id, 0, 0.0f, false), cooked(isCooked)
{
	setHasSubtypes(true);
	setMaxDamage(0);
}

ItemFishFood::FishType ItemFishFood::typeForDamage(int damage)
{
	return (damage >= 0 && damage < FISH_TYPE_COUNT) ? static_cast<FishType>(damage) : COD;
}

int ItemFishFood::getHealAmountFor(ItemStack *stack) const
{
	const FishType t = typeForDamage(stack != nullptr ? stack->getItemDamage() : 0);
	return cooked && cookable(t) ? kFish[t].cookedHeal : kFish[t].rawHeal;
}

float ItemFishFood::getSaturationModifierFor(ItemStack *stack) const
{
	const FishType t = typeForDamage(stack != nullptr ? stack->getItemDamage() : 0);
	return cooked && cookable(t) ? kFish[t].cookedSaturation : kFish[t].rawSaturation;
}

ItemStack *ItemFishFood::onFoodEaten(ItemStack *stack, World *world, EntityPlayer *player)
{
	// ItemFishFood.onFoodEaten: eating a pufferfish gives poison IV 60 s, hunger III 15 s
	// and nausea II 15 s.
	if (stack != nullptr && player != nullptr && world != nullptr && !world->multiplayerWorld &&
	    typeForDamage(stack->getItemDamage()) == PUFFERFISH)
	{
		player->addPotionEffect(new PotionEffect(Potion::poison->getId(), 1200, 3));
		player->addPotionEffect(new PotionEffect(Potion::hunger->getId(), 300, 2));
		player->addPotionEffect(new PotionEffect(Potion::confusion->getId(), 300, 1));
	}
	return ItemFood::onFoodEaten(stack, world, player);
}

int ItemFishFood::getIconFromDamage(int damage)
{
	switch (typeForDamage(damage))
	{
		case SALMON: return cooked ? SALMON_COOKED_ICON : SALMON_RAW_ICON;
		case CLOWNFISH: return CLOWNFISH_ICON;
		case PUFFERFISH: return PUFFERFISH_ICON;
		default: return cooked ? 10 + 5 * 16 : 9 + 5 * 16;
	}
}

std::string ItemFishFood::getItemNameIS(ItemStack *stack)
{
	const FishType t = typeForDamage(stack != nullptr ? stack->getItemDamage() : 0);
	return getItemName() + "." + kFish[t].name + "." + (cooked && cookable(t) ? "cooked" : "raw");
}

void ItemFishFood::getSubItems(int id, CreativeTabs *tab, std::vector<ItemStack *> &list)
{
	(void)tab;
	for (int t = 0; t < FISH_TYPE_COUNT; ++t)
		if (!cooked || cookable(static_cast<FishType>(t)))
			list.push_back(new ItemStack(id, 1, t));
}

std::string ItemFishFood::getPotionEffectFor(ItemStack *stack) const
{
	// PotionHelper.field_151423_m (Java 1.7.10 PotionHelper.java:21).
	if (!cooked && stack != nullptr && typeForDamage(stack->getItemDamage()) == PUFFERFISH)
		return "+0-1+2+3+13&4-4";
	return std::string();
}
