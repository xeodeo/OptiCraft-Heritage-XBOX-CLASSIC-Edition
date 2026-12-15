#include "PlayerCapabilities.h"

#include "NBTTagCompound.h"

PlayerCapabilities::PlayerCapabilities() :
	disableDamage(false), isFlying(false), allowFlying(false), isCreativeMode(false), allowEdit(true),
	flySpeed(0.05f), walkSpeed(0.1f)
{
}

void PlayerCapabilities::writeCapabilitiesToNBT(NBTTagCompound *compound) const
{
	NBTTagCompound *abilities = new NBTTagCompound();
	abilities->setBoolean("invulnerable", disableDamage);
	abilities->setBoolean("flying", isFlying);
	abilities->setBoolean("mayfly", allowFlying);
	abilities->setBoolean("instabuild", isCreativeMode);
	abilities->setBoolean("mayBuild", allowEdit);
	abilities->setFloat("flySpeed", flySpeed);
	abilities->setFloat("walkSpeed", walkSpeed);
	compound->setTag("abilities", abilities);
}

void PlayerCapabilities::readCapabilitiesFromNBT(NBTTagCompound *compound)
{
	if (!compound->hasKey("abilities"))
		return;

	NBTTagCompound *abilities = compound->getCompoundTag("abilities");
	if (abilities == nullptr)
		return;
	disableDamage = abilities->getBoolean("invulnerable");
	isFlying = abilities->getBoolean("flying");
	allowFlying = abilities->getBoolean("mayfly");
	isCreativeMode = abilities->getBoolean("instabuild");
	allowEdit = abilities->hasKey("mayBuild") ? abilities->getBoolean("mayBuild") : true;
	if (abilities->hasKey("flySpeed"))
	{
		flySpeed = abilities->getFloat("flySpeed");
		walkSpeed = abilities->getFloat("walkSpeed");
	}
}
