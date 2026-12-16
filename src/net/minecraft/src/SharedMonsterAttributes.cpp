#include "SharedMonsterAttributes.h"

#include <limits>

#include "Attribute.h"
#include "AttributeInstance.h"
#include "BaseAttributeMap.h"
#include "ModifiableAttributeInstance.h"
#include "NBTTagCompound.h"
#include "NBTTagList.h"

namespace
{
// Static storage avoids leaks and guarantees construction order inside SharedMonsterAttributes.
RangedAttribute makeMaxHealth()
{
	RangedAttribute attr("generic.maxHealth", 20.0, 0.0, std::numeric_limits<double>::max());
	attr.setDescription("Max Health");
	attr.setShouldWatch(true);
	return attr;
}

RangedAttribute makeFollowRange()
{
	RangedAttribute attr("generic.followRange", 32.0, 0.0, 2048.0);
	attr.setDescription("Follow Range");
	return attr;
}

RangedAttribute makeKnockbackResistance()
{
	RangedAttribute attr("generic.knockbackResistance", 0.0, 0.0, 1.0);
	attr.setDescription("Knockback Resistance");
	return attr;
}

RangedAttribute makeMovementSpeed()
{
	RangedAttribute attr("generic.movementSpeed", 0.699999988079071, 0.0, std::numeric_limits<double>::max());
	attr.setDescription("Movement Speed");
	attr.setShouldWatch(true);
	return attr;
}

RangedAttribute makeAttackDamage()
{
	return RangedAttribute("generic.attackDamage", 2.0, 0.0, std::numeric_limits<double>::max());
}

RangedAttribute s_maxHealth = makeMaxHealth();
RangedAttribute s_followRange = makeFollowRange();
RangedAttribute s_knockbackResistance = makeKnockbackResistance();
RangedAttribute s_movementSpeed = makeMovementSpeed();
RangedAttribute s_attackDamage = makeAttackDamage();
}

const RangedAttribute *SharedMonsterAttributes::maxHealth = &s_maxHealth;
const RangedAttribute *SharedMonsterAttributes::followRange = &s_followRange;
const RangedAttribute *SharedMonsterAttributes::knockbackResistance = &s_knockbackResistance;
const RangedAttribute *SharedMonsterAttributes::movementSpeed = &s_movementSpeed;
const RangedAttribute *SharedMonsterAttributes::attackDamage = &s_attackDamage;

NBTTagList *SharedMonsterAttributes::writeBaseAttributeMapToNBT(BaseAttributeMap *attributeMap)
{
	NBTTagList *list = new NBTTagList();
	if (attributeMap == nullptr)
		return list;

	for (const ModifiableAttributeInstance *instance : attributeMap->getAllAttributes())
	{
		if (instance != nullptr && instance->getAttribute() != nullptr)
			list->appendTag(writeAttributeInstanceToNBT(instance));
	}
	return list;
}

NBTTagCompound *SharedMonsterAttributes::writeAttributeInstanceToNBT(const AttributeInstance *instance)
{
	NBTTagCompound *compound = new NBTTagCompound();
	const Attribute *attr = instance->getAttribute();
	compound->setString("Name", attr->getAttributeUnlocalizedName());
	compound->setDouble("Base", instance->getBaseValue());

	const std::vector<AttributeModifier> &mods = instance->getModifiers();
	if (!mods.empty())
	{
		NBTTagList *modList = new NBTTagList();
		for (const AttributeModifier &mod : mods)
		{
			if (mod.isSaved())
				modList->appendTag(writeAttributeModifierToNBT(mod));
		}
		if (modList->tagCount() > 0)
			compound->setTag("Modifiers", modList);
		else
			delete modList;
	}
	return compound;
}

NBTTagCompound *SharedMonsterAttributes::writeAttributeModifierToNBT(const AttributeModifier &modifier)
{
	NBTTagCompound *compound = new NBTTagCompound();
	compound->setString("Name", modifier.getName());
	compound->setDouble("Amount", modifier.getAmount());
	compound->setInteger("Operation", modifier.getOperation());
	compound->setLong("UUIDMost", static_cast<long_t>(modifier.getID().most));
	compound->setLong("UUIDLeast", static_cast<long_t>(modifier.getID().least));
	return compound;
}

void SharedMonsterAttributes::readBaseAttributeMapFromNBT(BaseAttributeMap *attributeMap, NBTTagList *nbtList)
{
	if (attributeMap == nullptr || nbtList == nullptr)
		return;

	const int_t count = nbtList->tagCount();
	for (int_t i = 0; i < count; ++i)
	{
		NBTTagCompound *compound = dynamic_cast<NBTTagCompound *>(nbtList->tagAt(i));
		if (compound == nullptr)
			continue;
		const std::string name = compound->getString("Name");
		AttributeInstance *instance = attributeMap->getAttributeInstanceByName(name);
		if (instance != nullptr)
			readAttributeInstanceFromNBT(instance, compound);
	}
}

void SharedMonsterAttributes::readAttributeInstanceFromNBT(AttributeInstance *instance, NBTTagCompound *compound)
{
	instance->setAttribute(compound->getDouble("Base"));
	if (compound->hasKey("Modifiers"))
	{
		NBTTagList *modList = compound->getTagList("Modifiers");
		if (modList != nullptr)
		{
			const int_t count = modList->tagCount();
			for (int_t i = 0; i < count; ++i)
			{
				NBTTagCompound *modTag = dynamic_cast<NBTTagCompound *>(modList->tagAt(i));
				if (modTag == nullptr)
					continue;
				AttributeModifier mod = readAttributeModifierFromNBT(modTag);
				if (instance->getModifier(mod.getID()) != nullptr)
					instance->removeModifier(mod.getID());
				instance->applyModifier(mod);
			}
		}
	}
}

AttributeModifier SharedMonsterAttributes::readAttributeModifierFromNBT(NBTTagCompound *compound)
{
	AttributeUuid id(
		static_cast<int64_t>(compound->getLong("UUIDMost")),
		static_cast<int64_t>(compound->getLong("UUIDLeast")));
	std::string name = compound->getString("Name");
	if (name.empty())
		name = "Unknown synced attribute modifier";
	return AttributeModifier(id, name, compound->getDouble("Amount"), compound->getInteger("Operation"));
}
