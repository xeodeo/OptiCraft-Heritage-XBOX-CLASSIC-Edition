#pragma once

class Item;

enum class EnumEnchantmentType
{
    all,
    armor,
    armor_feet,
    armor_legs,
    armor_torso,
    armor_head,
    weapon,
    digger,
    bow,
    // from Mojang 1.16.5 EnchantmentCategory.CROSSBOW (appended).
    crossbow,
    // Java 1.7.10 EnumEnchantmentType.fishing_rod (Luck of the Sea, Lure).
    fishing_rod
};

namespace EnumEnchantmentTypeHelper
{
    bool canEnchantItem(EnumEnchantmentType type, Item *item);
}
