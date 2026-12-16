#pragma once

#include <map>
#include <vector>
#include "java/Type.h"
#include "java/HashSet.h"

class ItemStack;

// net.minecraft.src.FurnaceRecipes
class FurnaceRecipes
{
private:
    FurnaceRecipes();

public:
    static FurnaceRecipes* smelting();

    void addSmelting(int_t itemId, ItemStack *output, float experience);
    void addSmelting(int_t itemId, ItemStack *output) { addSmelting(itemId, output, 0.0f); }
    ItemStack* getSmeltingResult(int_t itemId);
    // 1.6.4 (buzon-xbox 203): recipes for one metadata of an item, checked
    // before the id-only ones. Java stained clay (159) is one id for 16
    // colours, and each colour smelts to its own NewFeatures glazed terracotta.
    void addSmelting(int_t itemId, int_t metadata, ItemStack *output, float experience);
    ItemStack* getSmeltingResult(int_t itemId, int_t metadata);
    float getExperience(int_t itemId);
    std::map<int_t, ItemStack*>& getSmeltingList();
    std::vector<ItemStack*> getSmeltingValuesInJavaOrder() const;

private:
    struct JavaIntHash
    {
        uint_t operator()(int_t value) const
        {
            return static_cast<uint_t>(value);
        }
    };

    struct JavaIntEqual
    {
        bool operator()(int_t left, int_t right) const
        {
            return left == right;
        }
    };

    static FurnaceRecipes *smeltingBase;
    std::map<int_t, ItemStack*> smeltingList;
    std::map<int_t, ItemStack*> metaSmeltingList; // key: itemId << 4 | metadata
    std::map<int_t, float> experienceList;
    JavaHashSet<int_t, JavaIntHash, JavaIntEqual> smeltingOrder;
};
