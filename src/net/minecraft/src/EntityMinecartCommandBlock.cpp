#include "EntityMinecartCommandBlock.h"

#include "EntityPlayer.h"
#include "MathHelper.h"
#include "Minecraft.h"
#include "NBTTagCompound.h"
#include "StatCollector.h"
#include "World.h"
#include "commands/ServerCommandManager.h"

EntityMinecartCommandBlock::EntityMinecartCommandBlock(World *world)
	: EntityMinecart(world)
{
	minecartType = 6;
}

EntityMinecartCommandBlock::EntityMinecartCommandBlock(World *world, double x, double y, double z)
	: EntityMinecart(world, x, y, z, 6)
{
}

void EntityMinecartCommandBlock::onActivatorRailPass(int_t x, int_t y, int_t z, bool powered)
{
	(void)x;
	(void)y;
	(void)z;
	// Java 1.7.10 EntityMinecartCommandBlock.onActivatorRailPass: powered rail, 4-tick cooldown.
	if (!powered || ticksExisted - lastActivatedTick < 4)
		return;
	if (worldObj != nullptr && !worldObj->multiplayerWorld && !command.empty())
		successCount = static_cast<int_t>(ServerCommandManager::getInstance().executeCommand(this, command));
	lastActivatedTick = ticksExisted;
}

bool EntityMinecartCommandBlock::interact(EntityPlayer *entityplayer)
{
	// CommandBlockLogic.func_145753_a: only creative players get the editor.
	if (entityplayer == nullptr || !entityplayer->capabilities.isCreativeMode)
		return false;
	entityplayer->displayGUICommandBlockMinecart(this);
	return true;
}

bool EntityMinecartCommandBlock::canCommandSenderUseCommand(int permissionLevel, const std::string &commandName) const
{
	(void)commandName;
	return permissionLevel <= 2;
}

std::string EntityMinecartCommandBlock::translateString(const std::string &key, const std::vector<std::string> &args) const
{
	std::string result = StatCollector::translateToLocal(key);
	for (const std::string &arg : args)
	{
		const std::size_t pos = result.find("%s");
		if (pos == std::string::npos)
			break;
		result.replace(pos, 2, arg);
	}
	return result;
}

ChunkCoordinates EntityMinecartCommandBlock::getPlayerCoordinates() const
{
	// func_82114_b: the block the cart is in, half a block up.
	return ChunkCoordinates(MathHelper::floor_double(posX), MathHelper::floor_double(posY + 0.5),
	                        MathHelper::floor_double(posZ));
}

Minecraft *EntityMinecartCommandBlock::getMinecraft() const
{
	return Minecraft::getMinecraft();
}

void EntityMinecartCommandBlock::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
	EntityMinecart::readEntityFromNBT(nbttagcompound);
	// CommandBlockLogic.func_145759_b.
	command = nbttagcompound->getString("Command");
	successCount = nbttagcompound->getInteger("SuccessCount");
	customName = nbttagcompound->hasKey("CustomName") ? std::string(nbttagcompound->getString("CustomName")) : std::string("@");
	if (nbttagcompound->hasKey("LastOutput"))
		lastOutput = nbttagcompound->getString("LastOutput");
}

void EntityMinecartCommandBlock::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
	EntityMinecart::writeEntityToNBT(nbttagcompound);
	nbttagcompound->setString("Command", command);
	nbttagcompound->setInteger("SuccessCount", successCount);
	nbttagcompound->setString("CustomName", customName);
	nbttagcompound->setBoolean("TrackOutput", true);
	if (!lastOutput.empty())
		nbttagcompound->setString("LastOutput", lastOutput);
}
