// Commands added in Java 1.7.2 - 1.7.10 (net/minecraft/command/server/*.java), for the
// single-player / split-screen command manager. Like the rest of ServerCommandManager.cpp
// they run on the client world: there is no integrated server in this port.
#include "Commands1710.h"

#include <memory>
#include <string>
#include <vector>

#include "Achievement.h"
#include "AchievementList.h"
#include "Block.h"
#include "ChatComponent.h"
#include "CommandBase.h"
#include "CommandExceptions.h"
#include "CommandHandler.h"
#include "GuiIngame.h"
#include "Entity.h"
#include "EntityList.h"
#include "EntityLiving.h"
#include "EntityPlayer.h"
#include "JsonToNBT.h"
#include "MathHelper.h"
#include "Minecraft.h"
#include "NBTTagCompound.h"
#include "Registry1710.h"
#include "StatFileWriter.h"
#include "TileEntity.h"
#include "World.h"
#include "WorldInfo.h"
#include "java/String.h"

namespace
{
// Parses a data tag argument; Java wraps NBTException into the command's tagError key.
std::unique_ptr<NBTTagCompound> parseDataTag(const std::string &raw, const char *errorKey)
{
	std::unique_ptr<NBTBase> tag;
	try
	{
		tag.reset(JsonToNBT::parse(raw));
	}
	catch (const NBTException &e)
	{
		throw CommandException(errorKey, {e.what()});
	}
	NBTTagCompound *compound = dynamic_cast<NBTTagCompound *>(tag.get());
	if (compound == nullptr)
		throw CommandException(errorKey, {"Not a valid tag"});
	tag.release();
	return std::unique_ptr<NBTTagCompound>(compound);
}

std::string blockLocalizedName(int id)
{
	if (id == 0)
		return "Air";
	Block *b = (id > 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
	return b != nullptr ? std::string(b->translateBlockName()) : std::to_string(id);
}

// ─── /setblock ───────────────────────────────────────────────────────────────
// Java 1.7.10 CommandSetBlock.java:29-90.
class CommandSetBlock : public CommandBase
{
public:
	std::string getCommandName() const override { return "setblock"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.setblock.usage"); }

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		if (args.size() < 4)
			throw WrongUsageException("commands.setblock.usage");
		const ChunkCoordinates pos = sender->getPlayerCoordinates();
		const int x = MathHelper::floor_double(clampCoord(sender, pos.x, args[0]));
		const int y = MathHelper::floor_double(clampCoord(sender, pos.y, args[1]));
		const int z = MathHelper::floor_double(clampCoord(sender, pos.z, args[2]));
		const int blockId = getBlockByText(sender, args[3]);
		const int meta = args.size() >= 5 ? parseIntBounded(sender, args[4], 0, 15) : 0;
		World *world = getSenderWorld(sender);
		if (world == nullptr || !world->blockExists(x, y, z))
			throw CommandException("commands.setblock.outOfWorld");

		std::unique_ptr<NBTTagCompound> tag;
		if (args.size() >= 7 && blockId > 0 && Block::blocksList[blockId] != nullptr && Block::blocksList[blockId]->hasTileEntity())
			tag = parseDataTag(joinRawArgs(args, 6), "commands.setblock.tagError");

		if (args.size() >= 6)
		{
			if (args[5] == "destroy")
			{
				// World.breakBlock(x, y, z, true) (Java 1.7.10 World.java:~480): break
				// particles/sound (aux 2001), drops, then air.
				const int oldId = world->getBlockId(x, y, z);
				if (oldId != 0)
				{
					const int oldMeta = world->getBlockMetadata(x, y, z);
					world->playAuxSFX(2001, x, y, z, oldId + (oldMeta << 12));
					if (Block::blocksList[oldId] != nullptr)
						Block::blocksList[oldId]->dropBlockAsItem(world, x, y, z, oldMeta, 0);
					world->setBlock(x, y, z, 0, 0, 3);
				}
			}
			else if (args[5] == "keep" && !world->isAirBlock(x, y, z))
				throw CommandException("commands.setblock.noChange");
		}

		if (!world->setBlock(x, y, z, blockId, meta, 3))
			throw CommandException("commands.setblock.noChange");
		if (tag)
		{
			if (TileEntity *te = world->getBlockTileEntity(x, y, z))
			{
				tag->setInteger("x", x);
				tag->setInteger("y", y);
				tag->setInteger("z", z);
				te->readFromNBT(tag.get());
			}
		}
		notifyAdmins(sender, "commands.setblock.success");
	}

	std::vector<std::string> addTabCompletionOptions(ICommandSender *sender, const std::vector<std::string> &args) const override
	{
		(void)sender;
		if (args.size() == 4)
			return getListOfStringsMatchingLastWord(args, registry1710::blockNames());
		if (args.size() == 6)
			return getListOfStringsMatchingLastWord(args, {"replace", "destroy", "keep"});
		return {};
	}
};

// ─── /summon ─────────────────────────────────────────────────────────────────
// Java 1.7.10 CommandSummon.java:27-91.
class CommandSummon : public CommandBase
{
public:
	std::string getCommandName() const override { return "summon"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.summon.usage"); }

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		if (args.empty())
			throw WrongUsageException("commands.summon.usage");
		const std::string &name = args[0];
		const ChunkCoordinates pos = sender->getPlayerCoordinates();
		double x = pos.x + 0.5;
		double y = pos.y;
		double z = pos.z + 0.5;
		if (args.size() >= 4)
		{
			x = clampCoord(sender, x, args[1]);
			y = clampCoord(sender, y, args[2]);
			z = clampCoord(sender, z, args[3]);
		}
		World *world = getSenderWorld(sender);
		if (world == nullptr || !world->blockExists(static_cast<int>(x), static_cast<int>(y), static_cast<int>(z)))
		{
			notifyAdmins(sender, "commands.summon.outOfWorld");
			return;
		}

		std::unique_ptr<NBTTagCompound> tag(new NBTTagCompound());
		bool hasTag = false;
		if (args.size() >= 5)
		{
			try
			{
				tag = parseDataTag(joinRawArgs(args, 4), "commands.summon.tagError");
			}
			catch (const CommandException &e)
			{
				// Java reports summon tag errors through notifyOperators, not as an exception.
				notifyAdmins(sender, e.getMessageKey(), e.getErrorArgs());
				return;
			}
			hasTag = true;
		}
		tag->setString("id", jstring(name));
		Entity *entity = EntityList::createEntityFromNBT(tag.get(), world);
		if (entity == nullptr)
		{
			notifyAdmins(sender, "commands.summon.failed");
			return;
		}
		entity->setLocationAndAngles(x, y, z, entity->rotationYaw, entity->rotationPitch);
		if (!hasTag)
			if (EntityLiving *living = dynamic_cast<EntityLiving *>(entity))
				living->onSpawnWithEgg();
		world->spawnEntityInWorld(entity);

		// The "Riding" chain: each compound spawns the mount of the previous entity.
		Entity *rider = entity;
		NBTTagCompound *level = tag.get();
		while (rider != nullptr && level->hasKey("Riding") && level->getCompoundTag("Riding") != nullptr)
		{
			NBTTagCompound *mountTag = level->getCompoundTag("Riding");
			Entity *mount = EntityList::createEntityFromNBT(mountTag, world);
			if (mount != nullptr)
			{
				mount->setLocationAndAngles(x, y, z, mount->rotationYaw, mount->rotationPitch);
				world->spawnEntityInWorld(mount);
				rider->mountEntity(mount);
			}
			rider = mount;
			level = mountTag;
		}
		notifyAdmins(sender, "commands.summon.success");
	}

	std::vector<std::string> addTabCompletionOptions(ICommandSender *sender, const std::vector<std::string> &args) const override
	{
		(void)sender;
		if (args.size() != 1)
			return {};
		std::vector<std::string> names;
		for (const jstring &n : EntityList::getEntityNames())
			names.push_back(n);
		return getListOfStringsMatchingLastWord(args, names);
	}
};

// ─── /testforblock ───────────────────────────────────────────────────────────
// Java 1.7.10 CommandTestForBlock.java:28-110.
class CommandTestForBlock : public CommandBase
{
public:
	std::string getCommandName() const override { return "testforblock"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.testforblock.usage"); }

	// func_147181_a: every key of `want` must be present (recursively) in `have`.
	static bool tagMatches(NBTBase *want, NBTBase *have)
	{
		if (want == have || want == nullptr)
			return true;
		if (have == nullptr || want->getType() != have->getType())
			return false;
		if (NBTTagCompound *w = dynamic_cast<NBTTagCompound *>(want))
		{
			NBTTagCompound *h = static_cast<NBTTagCompound *>(have);
			for (NBTBase *child : w->getTags())
				if (!tagMatches(child, h->getTag(child->getName())))
					return false;
			return true;
		}
		return want->equals(have);
	}

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		if (args.size() < 4)
			throw WrongUsageException("commands.testforblock.usage");
		const ChunkCoordinates pos = sender->getPlayerCoordinates();
		const int x = MathHelper::floor_double(clampCoord(sender, pos.x, args[0]));
		const int y = MathHelper::floor_double(clampCoord(sender, pos.y, args[1]));
		const int z = MathHelper::floor_double(clampCoord(sender, pos.z, args[2]));
		// Block.getBlockFromName: names only, no numeric fallback here in Java.
		int blockId = registry1710::idFromName(args[3]);
		if (blockId < 0 || blockId >= 256)
			throw NumberInvalidException("commands.setblock.notFound", {args[3]});
		const int meta = args.size() >= 5 ? parseIntBounded(sender, args[4], -1, 15) : -1;
		World *world = getSenderWorld(sender);
		if (world == nullptr || !world->blockExists(x, y, z))
			throw CommandException("commands.testforblock.outOfWorld");

		std::unique_ptr<NBTTagCompound> tag;
		if (args.size() >= 6 && blockId > 0 && Block::blocksList[blockId] != nullptr && Block::blocksList[blockId]->hasTileEntity())
			tag = parseDataTag(joinRawArgs(args, 5), "commands.setblock.tagError");

		const int found = world->getBlockId(x, y, z);
		const std::string xs = std::to_string(x), ys = std::to_string(y), zs = std::to_string(z);
		if (found != blockId)
			throw CommandException("commands.testforblock.failed.tile", {xs, ys, zs, blockLocalizedName(found), blockLocalizedName(blockId)});
		if (meta > -1)
		{
			const int foundMeta = world->getBlockMetadata(x, y, z);
			if (foundMeta != meta)
				throw CommandException("commands.testforblock.failed.data", {xs, ys, zs, std::to_string(foundMeta), std::to_string(meta)});
		}
		if (tag)
		{
			TileEntity *te = world->getBlockTileEntity(x, y, z);
			if (te == nullptr)
				throw CommandException("commands.testforblock.failed.tileEntity", {xs, ys, zs});
			NBTTagCompound current;
			te->writeToNBT(&current);
			if (!tagMatches(tag.get(), &current))
				throw CommandException("commands.testforblock.failed.nbt", {xs, ys, zs});
		}
		sender->addChatComponent(chat::translation("commands.testforblock.success", {chat::arg(xs), chat::arg(ys), chat::arg(zs)}));
	}

	std::vector<std::string> addTabCompletionOptions(ICommandSender *sender, const std::vector<std::string> &args) const override
	{
		(void)sender;
		if (args.size() == 4)
			return getListOfStringsMatchingLastWord(args, registry1710::blockNames());
		return {};
	}
};

// ─── /tellraw ────────────────────────────────────────────────────────────────
// Java 1.7.10 CommandMessageRaw.java:27-42.
class CommandMessageRaw : public CommandBase
{
public:
	std::string getCommandName() const override { return "tellraw"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.tellraw.usage"); }

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		if (args.size() < 2)
			throw WrongUsageException("commands.tellraw.usage");
		EntityPlayer *target = getPlayer(sender, args[0]);
		chat::ComponentPtr component = chat::fromJson(joinRawArgs(args, 1));
		if (!component)
			throw CommandException("commands.tellraw.jsonException", {"Malformed JSON"});
		// Every player of this console shares one chat HUD (split screen included).
		(void)target;
		Minecraft *mc = sender->getMinecraft();
		if (mc != nullptr && mc->ingameGUI != nullptr)
			mc->ingameGUI->addChatComponent(component);
	}

	std::vector<std::string> addTabCompletionOptions(ICommandSender *sender, const std::vector<std::string> &args) const override
	{
		if (args.size() == 1)
			return getListOfStringsMatchingLastWord(args, getAllUsernames(sender->getMinecraft()));
		return {};
	}

	bool isUsernameIndex(const std::vector<std::string> &args, int index) const override
	{
		(void)args;
		return index == 0;
	}
};

// ─── /achievement ────────────────────────────────────────────────────────────
// Java 1.7.10 CommandAchievement.java:30-78 (only "give" exists in 1.7).
class CommandAchievement : public CommandBase
{
public:
	std::string getCommandName() const override { return "achievement"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.achievement.usage"); }

	static Achievement *find(const std::string &key)
	{
		for (Achievement *a : AchievementList::achievementList)
			if (a != nullptr && a->statKey == key)
				return a;
		return nullptr;
	}

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		if (args.size() < 2)
			throw WrongUsageException("commands.achievement.usage");
		Achievement *ach = find(args[1]);
		if (ach == nullptr && args[1] != "*")
			throw CommandException("commands.achievement.unknownAchievement", {args[1]});
		EntityPlayer *target = args.size() >= 3 ? getPlayer(sender, args[2]) : getCommandSenderAsPlayer(sender);
		if (String::toLowerCaseJava(args[0]) != "give")
			throw WrongUsageException("commands.achievement.usage");

		if (ach == nullptr)
		{
			for (Achievement *a : AchievementList::achievementList)
				target->triggerAchievement(a);
			notifyAdmins(sender, "commands.achievement.give.success.all", {target->username});
			return;
		}
		// Unlock the missing parents first, root first, so the GUI tree stays connected.
		Minecraft *mc = sender->getMinecraft();
		StatFileWriter *stats = mc != nullptr ? mc->statFileWriter : nullptr;
		std::vector<Achievement *> parents;
		for (Achievement *a = ach; a->parentAchievement != nullptr && (stats == nullptr || !stats->hasAchievementUnlocked(a->parentAchievement));
		     a = a->parentAchievement)
			parents.push_back(a->parentAchievement);
		for (auto it = parents.rbegin(); it != parents.rend(); ++it)
			target->triggerAchievement(*it);
		target->triggerAchievement(ach);
		notifyAdmins(sender, "commands.achievement.give.success.one", {target->username, "[" + ach->statName + "]"});
	}

	std::vector<std::string> addTabCompletionOptions(ICommandSender *sender, const std::vector<std::string> &args) const override
	{
		if (args.size() == 1)
			return getListOfStringsMatchingLastWord(args, {"give"});
		if (args.size() == 2)
		{
			std::vector<std::string> keys;
			for (Achievement *a : AchievementList::achievementList)
				if (a != nullptr)
					keys.push_back(a->statKey);
			return getListOfStringsMatchingLastWord(args, keys);
		}
		if (args.size() == 3)
			return getListOfStringsMatchingLastWord(args, getAllUsernames(sender->getMinecraft()));
		return {};
	}

	bool isUsernameIndex(const std::vector<std::string> &args, int index) const override
	{
		(void)args;
		return index == 2;
	}
};

// ─── /setworldspawn ──────────────────────────────────────────────────────────
// Java 1.7.10 CommandSetDefaultSpawnpoint.java:24-46.
class CommandSetDefaultSpawnpoint : public CommandBase
{
public:
	std::string getCommandName() const override { return "setworldspawn"; }
	int getRequiredPermissionLevel() const override { return 2; }
	std::string getCommandUsage(ICommandSender *sender) const override { return sender->translateString("commands.setworldspawn.usage"); }

	void processCommand(ICommandSender *sender, const std::vector<std::string> &args) override
	{
		World *world = getSenderWorld(sender);
		int x, y, z;
		if (args.size() == 3)
		{
			if (world == nullptr)
				throw WrongUsageException("commands.setworldspawn.usage");
			x = parseIntBounded(sender, args[0], -30000000, 30000000);
			y = parseIntBounded(sender, args[1], 0, 256);
			z = parseIntBounded(sender, args[2], -30000000, 30000000);
		}
		else if (args.empty())
		{
			EntityPlayer *p = getCommandSenderAsPlayer(sender);
			// EntityPlayerMP.getCommandSenderPosition: floor(x), floor(y + 0.5), floor(z).
			x = MathHelper::floor_double(p->posX);
			y = MathHelper::floor_double(p->posY + 0.5);
			z = MathHelper::floor_double(p->posZ);
		}
		else
			throw WrongUsageException("commands.setworldspawn.usage");
		if (world == nullptr || world->getWorldInfo() == nullptr)
			throw WrongUsageException("commands.setworldspawn.usage");
		world->getWorldInfo()->setSpawnPosition(x, y, z);
		notifyAdmins(sender, "commands.setworldspawn.success", {std::to_string(x), std::to_string(y), std::to_string(z)});
	}
};
} // namespace

void registerCommands1710(CommandHandler &handler)
{
	handler.registerCommand(std::make_unique<CommandSetBlock>());
	handler.registerCommand(std::make_unique<CommandSummon>());
	handler.registerCommand(std::make_unique<CommandTestForBlock>());
	handler.registerCommand(std::make_unique<CommandMessageRaw>());
	handler.registerCommand(std::make_unique<CommandAchievement>());
	handler.registerCommand(std::make_unique<CommandSetDefaultSpawnpoint>());
}
