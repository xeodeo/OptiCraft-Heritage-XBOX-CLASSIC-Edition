#include "EnchantmentDamage.h"
#include "EntityLivingBase.h"
#include "ItemAxe.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "EnumCreatureAttribute.h"

namespace
{
const char *kDamageNames[] = { "all", "undead", "arthropods" };
const int kBaseEnchantability[] = { 1, 5, 5 };
const int kLevelEnchantability[] = { 11, 8, 8 };
const int kThresholdEnchantability[] = { 20, 20, 20 };
}
EnchantmentDamage::EnchantmentDamage(int id, int weight, int typeValue) : Enchantment(id, weight, EnumEnchantmentType::weapon), damageType(typeValue) {}
int EnchantmentDamage::getMinEnchantability(int level) const { return kBaseEnchantability[damageType] + (level - 1) * kLevelEnchantability[damageType]; }
int EnchantmentDamage::getMaxEnchantability(int level) const { return getMinEnchantability(level) + kThresholdEnchantability[damageType]; }
int EnchantmentDamage::getMaxLevel() const { return 5; }
float EnchantmentDamage::calcModifierLiving(int level, EntityLivingBase *living) const
{
    // Java 1.6.4 EnchantmentDamage.calcModifierLiving: Sharpness 1.25/level, Smite and
    // Bane of Arthropods 2.5/level (1.5.2 was floor(2.75/4.5 * level) plus a random roll).
    if (damageType == 0) return static_cast<float>(level) * 1.25f;
    if (living == nullptr) return 0.0f;
    if (damageType == 1 && living->getCreatureAttribute() == EnumCreatureAttribute::UNDEAD) return static_cast<float>(level) * 2.5f;
    if (damageType == 2 && living->getCreatureAttribute() == EnumCreatureAttribute::ARTHROPOD) return static_cast<float>(level) * 2.5f;
    return 0.0f;
}
std::string EnchantmentDamage::getName() const { return std::string("enchantment.damage.") + kDamageNames[damageType]; }
bool EnchantmentDamage::canApplyTogether(const Enchantment *other) const { return dynamic_cast<const EnchantmentDamage *>(other) == nullptr; }
bool EnchantmentDamage::canApply(ItemStack *stack) const
{
    if (stack != nullptr && dynamic_cast<ItemAxe *>(stack->getItem()) != nullptr)
        return true;
    return Enchantment::canApply(stack);
}
