#pragma once

#include "AttributeModifier.h"
#include "RangedAttribute.h"

class AttributeInstance;
class BaseAttributeMap;
class NBTTagCompound;
class NBTTagList;

// net.minecraft.src.SharedMonsterAttributes (Java 1.6.4):
// standard living entity attributes and NBT serialization ("Attributes" list).
class SharedMonsterAttributes
{
public:
	static const RangedAttribute *maxHealth;
	static const RangedAttribute *followRange;
	static const RangedAttribute *knockbackResistance;
	static const RangedAttribute *movementSpeed;
	static const RangedAttribute *attackDamage;

	// Java 1.6.4 func_111257_a: serialize all attributes and their saved modifiers to NBT.
	static NBTTagList *writeBaseAttributeMapToNBT(BaseAttributeMap *attributeMap);
	// Java 1.6.4 func_111260_a: load attribute base values and modifiers from NBT.
	static void readBaseAttributeMapFromNBT(BaseAttributeMap *attributeMap, NBTTagList *nbtList);
	// Java 1.6.4 func_111259_a: deserialize a single AttributeModifier compound.
	static AttributeModifier readAttributeModifierFromNBT(NBTTagCompound *compound);

private:
	static NBTTagCompound *writeAttributeInstanceToNBT(const AttributeInstance *instance);
	static NBTTagCompound *writeAttributeModifierToNBT(const AttributeModifier &modifier);
	static void readAttributeInstanceFromNBT(AttributeInstance *instance, NBTTagCompound *compound);
};
