#pragma once

#include "EntityMinecart.h"
#include "commands/ICommandSender.h"

#include <string>
#include <vector>

class EntityPlayer;
class NBTTagCompound;
class World;

// Java 1.7.10 net.minecraft.entity.EntityMinecartCommandBlock (entity "MinecartCommandBlock", id 40,
// minecart type 6, item command_block_minecart 422): runs its command each time it crosses a
// powered activator rail (at most every 4 ticks). Creative players edit it with right click.
// The command logic is the one of TileEntityCommandBlock (CommandBlockLogic in Java).
class EntityMinecartCommandBlock : public EntityMinecart, public ICommandSender
{
public:
	explicit EntityMinecartCommandBlock(World *world);
	EntityMinecartCommandBlock(World *world, double x, double y, double z);

	int_t getMinecartType() const override { return 6; }
	void onActivatorRailPass(int_t x, int_t y, int_t z, bool powered) override;
	bool interact(EntityPlayer *entityplayer) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;

	const std::string &getCommand() const { return command; }
	void setCommand(const std::string &cmd) { command = cmd; }

	// ICommandSender
	std::string getCommandSenderName() const override { return customName; }
	void sendChatToPlayer(const std::string &message) override { lastOutput = message; }
	bool canCommandSenderUseCommand(int permissionLevel, const std::string &commandName) const override;
	std::string translateString(const std::string &key, const std::vector<std::string> &args = {}) const override;
	ChunkCoordinates getPlayerCoordinates() const override;
	Minecraft *getMinecraft() const override;
	bool isCommandBlock() const override { return true; }

private:
	std::string command;
	std::string customName = "@";
	std::string lastOutput;
	int_t successCount = 0;
	// ticksExisted of the last run (field_145823_b).
	int_t lastActivatedTick = 0;
};
