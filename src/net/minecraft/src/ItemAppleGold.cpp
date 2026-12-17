#include "ItemAppleGold.h"
#include "EntityPlayer.h"
#include "FoodStats.h"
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
	if (stack == nullptr || world == nullptr || player == nullptr)
		return stack;

	// WHY: our ItemFood::onFoodEaten merges Java's ItemFood.onEaten (shrink stack, food, burp) with the protected
	// onFoodEaten hook. The old enchanted branch returned early and skipped that part, so the enchanted apple was
	// never consumed and gave no food. Do the onEaten part for both apples, then the Java 1.6.4 onFoodEaten.
	--stack->stackSize;
	player->getFoodStats()->addStats(this);
	world->playSoundAtEntity(player, "random.burp", 0.5f, world->rand.nextFloat() * 0.1f + 0.9f);

	Potion::initPotions();
	// Java 1.6.4 ItemAppleGold.onFoodEaten: every golden apple gives Absorption I for 2 minutes (yellow hearts).
	if (!world->multiplayerWorld)
		player->addPotionEffect(new PotionEffect(Potion::absorption->id, 2400, 0));

	if (stack->getItemDamage() > 0)
	{
		if (!world->multiplayerWorld)
		{
			// Java 1.6.4 raised the enchanted apple's Regeneration from IV (amp 3) to V (amp 4).
			player->addPotionEffect(new PotionEffect(Potion::regeneration->id, 600, 4));
			player->addPotionEffect(new PotionEffect(Potion::resistance->id, 6000, 0));
			player->addPotionEffect(new PotionEffect(Potion::fireResistance->id, 6000, 0));
		}
	}
	else if (!world->multiplayerWorld && potionId > 0 && world->rand.nextFloat() < potionEffectProbability)
	{
		// Java ItemFood.onFoodEaten (super call): the normal apple's own Regeneration II for 5 s.
		player->addPotionEffect(new PotionEffect(potionId, potionDuration * 20, potionAmplifier));
	}
	return stack;
}

std::vector<int> ItemAppleGold::getSubItemDamageValues() const { return {0, 1}; }
