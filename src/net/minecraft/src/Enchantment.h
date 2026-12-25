#pragma once

#include <string>
#include <vector>

#include "EnumEnchantmentType.h"

class DamageSource;
class EntityLivingBase;
class ItemStack;

class Enchantment
{
public:
    Enchantment(int effectId, int weight, EnumEnchantmentType type);
    virtual ~Enchantment() = default;

    int getWeight() const;
    virtual int getMinLevel() const;
    virtual int getMaxLevel() const;
    virtual int getMinEnchantability(int level) const;
    virtual int getMaxEnchantability(int level) const;
    virtual int calcModifierDamage(int level, const DamageSource &source) const;
    // Java 1.6.4 Enchantment.calcModifierLiving returns float.
    virtual float calcModifierLiving(int level, EntityLivingBase *living) const;
    virtual bool canApplyTogether(const Enchantment *other) const;
    virtual bool canApply(ItemStack *stack) const;
    Enchantment *setName(const std::string &name);
    virtual std::string getName() const;
    std::string getTranslatedName(int level) const;

    static void initEnchantments();
    static void cleanup();

    static Enchantment *enchantmentsList[256];
    static std::vector<Enchantment *> field_92090_c;
    static Enchantment *protection;
    static Enchantment *fireProtection;
    static Enchantment *featherFalling;
    static Enchantment *blastProtection;
    static Enchantment *projectileProtection;
    static Enchantment *respiration;
    static Enchantment *aquaAffinity;
    static Enchantment *thorns;
    static Enchantment *sharpness;
    static Enchantment *smite;
    static Enchantment *baneOfArthropods;
    static Enchantment *knockback;
    static Enchantment *fireAspect;
    static Enchantment *looting;
    static Enchantment *efficiency;
    static Enchantment *silkTouch;
    static Enchantment *unbreaking;
    static Enchantment *fortune;
    static Enchantment *power;
    static Enchantment *punch;
    static Enchantment *flame;
    static Enchantment *infinity;
    // Java 1.7.10 Enchantment.field_151370_z / field_151369_A (ids 61, 62).
    static Enchantment *luckOfTheSea;
    static Enchantment *lure;

    const int effectId;
    EnumEnchantmentType type;

protected:
    int weight;
    std::string name;
};
