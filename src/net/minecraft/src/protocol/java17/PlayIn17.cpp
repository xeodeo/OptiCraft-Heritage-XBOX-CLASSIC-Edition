#include "protocol/java17/Play17.h"

#include "Block.h"
#include "ItemStack.h"
#include "Packet0KeepAlive.h"
#include "Packet1Login.h"
#include "Packet3Chat.h"
#include "Packet4UpdateTime.h"
#include "Packet5PlayerInventory.h"
#include "Packet6SpawnPosition.h"
#include "Packet8UpdateHealth.h"
#include "Packet9Respawn.h"
#include "Packet13PlayerLookMove.h"
#include "Packet16BlockItemSwitch.h"
#include "Packet17Sleep.h"
#include "Packet18Animation.h"
#include "Packet22Collect.h"
#include "Packet23VehicleSpawn.h"
#include "Packet24MobSpawn.h"
#include "Packet25EntityPainting.h"
#include "Packet26EntityExpOrb.h"
#include "Packet28EntityVelocity.h"
#include "Packet29DestroyEntity.h"
#include "Packet30Entity.h"
#include "Packet31RelEntityMove.h"
#include "Packet32EntityLook.h"
#include "Packet33RelEntityMoveLook.h"
#include "Packet34EntityTeleport.h"
#include "Packet35EntityHeadRotation.h"
#include "Packet38EntityStatus.h"
#include "Packet39AttachEntity.h"
#include "Packet40EntityMetadata.h"
#include "Packet41EntityEffect.h"
#include "Packet42RemoveEntityEffect.h"
#include "Packet43Experience.h"
#include "Packet44UpdateAttributes.h"
#include "Packet51MapChunk.h"
#include "Packet52MultiBlockChange.h"
#include "Packet53BlockChange.h"
#include "Packet54PlayNoteBlock.h"
#include "Packet55BlockDestroy.h"
#include "Packet56MapChunks.h"
#include "Packet60Explosion.h"
#include "Packet61DoorChange.h"
#include "Packet62LevelSound.h"
#include "Packet63WorldParticles.h"
#include "Packet70Bed.h"
#include "Packet71Weather.h"
#include "Packet100OpenWindow.h"
#include "Packet101CloseWindow.h"
#include "Packet103SetSlot.h"
#include "Packet104WindowItems.h"
#include "Packet105UpdateProgressbar.h"
#include "Packet106Transaction.h"
#include "Packet130UpdateSign.h"
#include "Packet131MapData.h"
#include "Packet132TileEntityData.h"
#include "Packet133TileEditorOpen.h"
#include "Packet201PlayerInfo.h"
#include "Packet202PlayerAbilities.h"
#include "Packet206SetObjective.h"
#include "Packet207SetScore.h"
#include "Packet208SetDisplayObjective.h"
#include "Packet209SetPlayerTeam.h"
#include "Packet250CustomPayload.h"
#include "WorldType.h"
#include "protocol/java17/Data17.h"
#include "protocol/java17/Packets17.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace java17
{
namespace
{

bool readBool(ByteCursor &c)
{
	return c.u8() != 0;
}

WorldType *readWorldType(ByteCursor &c)
{
	WorldType::initialize();
	WorldType *type = WorldType::parseWorldType(readString(c, 16));
	return type != nullptr ? type : WorldType::DEFAULT;
}

// 1.7.10 renamed the sound events that several mobs share (game.*). Our sound pool plays by
// file name, and the files kept the 1.6.4 names.
std::string soundFile(const std::string &event)
{
	if (event == "creeper.primed" || event == "game.tnt.primed")
		return "random.fuse";
	if (event == "gui.button.press")
		return "random.click";
	if (event == "game.potion.smash")
		return "random.glass";
	if (event.compare(0, 5, "game.") != 0)
		return event;
	const auto endsWith = [&event](const char *tail) {
		const std::size_t n = std::strlen(tail);
		return event.size() >= n && event.compare(event.size() - n, n, tail) == 0;
	};
	if (endsWith(".fall.big"))
		return "damage.fallbig";
	if (endsWith(".fall.small"))
		return "damage.fallsmall";
	if (endsWith(".swim.splash"))
		return "liquid.splash";
	if (endsWith(".swim"))
		return "liquid.swim";
	return "damage.hit"; // game.{player,neutral,hostile}.{hurt,die}
}

// blockcrack_<id>_<meta>, blockdust_<id>_<meta> and iconcrack_<id>[_<damage>]: RenderGlobal
// takes the id alone, and calls the block ones tilecrack_. Empty: a block or item we lack.
std::string particleName(const std::string &name)
{
	const bool block = name.compare(0, 11, "blockcrack_") == 0 || name.compare(0, 10, "blockdust_") == 0;
	const bool item = name.compare(0, 10, "iconcrack_") == 0;
	if (!block && !item)
		return name;
	const long id = std::strtol(name.c_str() + name.find('_') + 1, nullptr, 10);
	if (block)
		return id > 0 && id < 4096 && Block::blocksList[id] != nullptr ? "tilecrack_" + std::to_string(id)
		                                                               : std::string();
	return id > 0 && hasItem1710(static_cast<int>(id)) ? "iconcrack_" + std::to_string(id) : std::string();
}

template <class T> std::unique_ptr<Packet> readEntityMove(ByteCursor &c, bool move, bool look)
{
	auto p = std::make_unique<T>();
	p->entityId = c.i32();
	if (move)
	{
		p->xPosition = c.i8();
		p->yPosition = c.i8();
		p->zPosition = c.i8();
	}
	if (look)
	{
		p->yaw = c.i8();
		p->pitch = c.i8();
	}
	return p;
}

std::unique_ptr<Packet> readSpawnPlayer(ByteCursor &c)
{
	ByteWriter w; // the 1.6.4 layout: the metadata list is private to the class
	w.i32(c.varint());
	auto p = std::make_unique<PacketSpawnPlayer17>();
	p->uuid = readString(c, 36);
	w.str16BE(readString(c, 16));
	const int32_t properties = c.varint(); // signed skin and cape of the session server
	for (int32_t i = 0; i < properties; ++i)
	{
		const std::string name = readString(c, 32767);
		std::string value = readString(c, 32767);
		(void)readString(c, 32767); // signature
		if (name == "textures")
			p->textures = std::move(value);
	}
	for (int i = 0; i < 3; ++i)
		w.i32(c.i32());
	w.i8(c.i8()); // yaw
	w.i8(c.i8()); // pitch
	const int16_t held = c.i16();
	w.i16(hasItem1710(held) ? held : 0); // the handler builds an ItemStack from it
	appendMetadata78(c, w);
	readInto(*p, w.buf.data(), w.buf.size());
	return p;
}

std::unique_ptr<Packet> readSpawnMob(ByteCursor &c)
{
	ByteWriter w;
	w.i32(c.varint());
	w.u8(c.u8());
	require(c, "mob");
	const std::size_t fixed = 3 * 4 + 3 + 3 * 2; // position, three angles, velocity
	if (c.need(fixed))
		w.bytes(c.p, fixed);
	c.skip(fixed);
	require(c, "mob");
	appendMetadata78(c, w);
	auto p = std::make_unique<Packet24MobSpawn>();
	readInto(*p, w.buf.data(), w.buf.size());
	return p;
}

std::unique_ptr<Packet> readProperties(ByteCursor &c)
{
	auto p = std::make_unique<Packet44UpdateAttributes>();
	p->entityId = c.i32();
	const int32_t count = c.i32();
	// No reserve from the counts: a broken one must not make a 64 MB console allocate.
	for (int32_t i = 0; i < count; ++i)
	{
		Packet44UpdateAttributes::Snapshot snapshot;
		snapshot.name = readString(c, 64);
		snapshot.baseValue = c.f64();
		const int16_t modifiers = c.i16();
		for (int16_t m = 0; m < modifiers; ++m)
		{
			const int64_t most = c.i64();
			const int64_t least = c.i64();
			const double amount = c.f64();
			const int operation = c.i8();
			require(c, "attribute modifier");
			// Java names them all "Unknown synced attribute modifier"; nobody shows it.
			snapshot.modifiers.emplace_back(AttributeUuid(most, least), std::string(), amount, operation);
		}
		require(c, "attribute");
		p->snapshots.push_back(std::move(snapshot));
	}
	return p;
}

std::unique_ptr<Packet> readTeam(ByteCursor &c)
{
	auto p = std::make_unique<Packet209SetPlayerTeam>();
	p->teamName = readString(c, 16);
	p->mode = c.i8();
	if (p->mode == 0 || p->mode == 2)
	{
		p->teamDisplayName = readString(c, 32);
		p->teamPrefix = readString(c, 16);
		p->teamSuffix = readString(c, 16);
		p->friendlyFire = c.i8();
	}
	if (p->mode == 0 || p->mode == 3 || p->mode == 4)
	{
		const int16_t count = c.i16();
		for (int16_t i = 0; i < count; ++i)
			p->playerNames.push_back(readString(c, 40)); // 1.7.10 allows fake players' longer names
	}
	return p;
}

// Entities, 0x04 and 0x09 to 0x20.
std::unique_ptr<Packet> readEntity(uint32_t id, ByteCursor &c)
{
	switch (id)
	{
	case 0x04: // S04PacketEntityEquipment
	{
		auto p = std::make_unique<Packet5PlayerInventory>();
		p->entityID = c.i32();
		p->slot = c.i16();
		p->itemSlot = readStack(c);
		p->itemID = p->itemSlot != nullptr ? p->itemSlot->itemID : -1;
		p->itemDamage = p->itemSlot != nullptr ? p->itemSlot->getItemDamage() : 0;
		return p;
	}
	case 0x0A: // S0APacketUseBed
	{
		auto p = std::make_unique<Packet17Sleep>();
		p->entityId = c.i32();
		p->bedX = c.i32();
		p->bedY = c.u8();
		p->bedZ = c.i32();
		return p;
	}
	case 0x0B: // S0BPacketAnimation
	{
		// Swing, hurt, wake up, (eat, gone), critical, magic critical. The handler goes by the
		// numbers of 1.6.4, which also shared this packet with crouching and running.
		static const uint8_t kAnimation[6] = {1, 2, 3, 0, 6, 7};
		const int32_t entity = c.varint();
		const uint8_t type = c.u8();
		if (type >= 6 || kAnimation[type] == 0)
			return nullptr;
		auto p = std::make_unique<Packet18Animation>();
		p->entityId = entity;
		p->animate = kAnimation[type];
		return p;
	}
	case 0x0C: return readSpawnPlayer(c);
	case 0x0D: // S0DPacketCollectItem
	{
		auto p = std::make_unique<Packet22Collect>();
		p->collectedEntityId = c.i32();
		p->collectorEntityId = c.i32();
		return p;
	}
	case 0x0E: // S0EPacketSpawnObject
	{
		auto p = std::make_unique<Packet23VehicleSpawn>();
		p->entityId = c.varint();
		p->type = c.i8();
		p->xPosition = c.i32();
		p->yPosition = c.i32();
		p->zPosition = c.i32();
		p->pitch = c.i8();
		p->yaw = c.i8();
		p->throwerEntityId = c.i32();
		if (p->throwerEntityId > 0)
		{
			p->speedX = c.i16();
			p->speedY = c.i16();
			p->speedZ = c.i16();
		}
		return p;
	}
	case 0x0F: return readSpawnMob(c);
	case 0x10: // S10PacketSpawnPainting
	{
		auto p = std::make_unique<Packet25EntityPainting>();
		p->entityId = c.varint();
		p->title = readString(c, 13); // EnumArt.maxArtTitleLength
		p->xPosition = c.i32();
		p->yPosition = c.i32();
		p->zPosition = c.i32();
		p->direction = c.i32();
		return p;
	}
	case 0x11: // S11PacketSpawnExperienceOrb
	{
		auto p = std::make_unique<Packet26EntityExpOrb>();
		p->entityId = c.varint();
		p->posX = c.i32();
		p->posY = c.i32();
		p->posZ = c.i32();
		p->xpValue = c.i16();
		return p;
	}
	case 0x12: // S12PacketEntityVelocity
	{
		auto p = std::make_unique<Packet28EntityVelocity>();
		p->entityId = c.i32();
		p->motionX = c.i16();
		p->motionY = c.i16();
		p->motionZ = c.i16();
		return p;
	}
	case 0x13: // S13PacketDestroyEntities
	{
		auto p = std::make_unique<Packet29DestroyEntity>();
		// Java reads a signed byte, but writes the count of up to 255 ids it splits them in.
		p->entityIds.resize(c.u8());
		for (int_t &entity : p->entityIds)
			entity = c.i32();
		p->entityId = p->entityIds.empty() ? 0 : p->entityIds[0];
		return p;
	}
	case 0x14: return readEntityMove<Packet30Entity>(c, false, false);
	case 0x15: return readEntityMove<Packet31RelEntityMove>(c, true, false);
	case 0x16: return readEntityMove<Packet32EntityLook>(c, false, true);
	case 0x17: return readEntityMove<Packet33RelEntityMoveLook>(c, true, true);
	case 0x18: // S18PacketEntityTeleport
	{
		auto p = std::make_unique<Packet34EntityTeleport>();
		p->entityId = c.i32();
		p->xPosition = c.i32();
		p->yPosition = c.i32();
		p->zPosition = c.i32();
		p->yaw = c.i8();
		p->pitch = c.i8();
		return p;
	}
	case 0x19: // S19PacketEntityHeadLook
	{
		auto p = std::make_unique<Packet35EntityHeadRotation>();
		p->entityId = c.i32();
		p->headRotationYaw = c.i8();
		return p;
	}
	case 0x1A: // S19PacketEntityStatus
	{
		auto p = std::make_unique<Packet38EntityStatus>();
		p->entityId = c.i32();
		p->entityStatus = c.i8();
		return p;
	}
	case 0x1B: // S1BPacketEntityAttach: riding (0) or on a lead (1)
	{
		auto p = std::make_unique<Packet39AttachEntity>();
		p->entityId = c.i32();
		p->vehicleEntityId = c.i32();
		p->attachState = c.u8();
		return p;
	}
	case 0x1C: // S1CPacketEntityMetadata
	{
		ByteWriter w;
		w.i32(c.i32());
		appendMetadata78(c, w);
		auto p = std::make_unique<Packet40EntityMetadata>();
		readInto(*p, w.buf.data(), w.buf.size());
		return p;
	}
	case 0x1D: // S1DPacketEntityEffect
	{
		auto p = std::make_unique<Packet41EntityEffect>();
		p->entityId = c.i32();
		p->effectId = c.i8();
		p->effectAmp = c.i8();
		p->duration = c.i16();
		return p;
	}
	case 0x1E: // S1EPacketRemoveEntityEffect
	{
		auto p = std::make_unique<Packet42RemoveEntityEffect>();
		p->entityId = c.i32();
		p->effectId = static_cast<byte_t>(c.u8());
		return p;
	}
	case 0x1F: // S1FPacketSetExperience
	{
		auto p = std::make_unique<Packet43Experience>();
		p->experience = c.f32();
		p->experienceLevel = c.i16();
		p->experienceTotal = c.i16();
		return p;
	}
	case 0x20: return readProperties(c);
	default: return nullptr;
	}
}

// Blocks, chunks and effects in the world, 0x21 to 0x2C.
std::unique_ptr<Packet> readWorld(uint32_t id, ByteCursor &c)
{
	// The packets that kept the 1.6.4 bytes are read by their class.
	const auto whole = [&c](std::unique_ptr<Packet> p) {
		readInto(*p, c.p, c.left);
		c.skip(c.left);
		return p;
	};
	switch (id)
	{
	case 0x21: return whole(std::make_unique<Packet51MapChunk>());
	case 0x22: return whole(std::make_unique<Packet52MultiBlockChange>());
	case 0x23: // S23PacketBlockChange
	{
		auto p = std::make_unique<Packet53BlockChange>();
		p->xPosition = c.i32();
		p->yPosition = c.u8();
		p->zPosition = c.i32();
		const int32_t block = c.varint();
		// Block.getBlockById: an id nobody registered is air.
		p->type = block > 0 && block < 4096 && Block::blocksList[block] != nullptr ? block : 0;
		p->metadata = c.u8();
		return p;
	}
	case 0x24: // S24PacketBlockAction
	{
		auto p = std::make_unique<Packet54PlayNoteBlock>();
		p->xLocation = c.i32();
		p->yLocation = c.i16();
		p->zLocation = c.i32();
		p->instrumentType = c.u8();
		p->pitch = c.u8();
		p->blockId = c.varint() & 4095;
		return p;
	}
	case 0x25: // S25PacketBlockBreakAnim
	{
		auto p = std::make_unique<Packet55BlockDestroy>();
		p->entityId = c.varint();
		p->posX = c.i32();
		p->posY = c.i32();
		p->posZ = c.i32();
		p->destroyedStage = c.u8();
		return p;
	}
	case 0x26: return whole(std::make_unique<Packet56MapChunks>());
	case 0x27: // S27PacketExplosion: the centre in floats, the rest as in 1.6.4
	{
		ByteWriter w;
		for (int i = 0; i < 3; ++i)
			w.f64(static_cast<double>(c.f32()));
		require(c, "explosion");
		w.bytes(c.p, c.left);
		c.skip(c.left);
		auto p = std::make_unique<Packet60Explosion>();
		readInto(*p, w.buf.data(), w.buf.size());
		return p;
	}
	case 0x28: return whole(std::make_unique<Packet61DoorChange>());
	case 0x29: // S29PacketSoundEffect
	{
		auto p = std::make_unique<Packet62LevelSound>();
		p->soundName = soundFile(readString(c, 256));
		p->effectX = c.i32();
		p->effectY = c.i32();
		p->effectZ = c.i32();
		p->volume = c.f32();
		p->pitch = c.u8();
		return p;
	}
	case 0x2A: // S2APacketParticles
	{
		auto p = std::make_unique<Packet63WorldParticles>();
		p->particleName = particleName(readString(c, 64));
		p->posX = c.f32();
		p->posY = c.f32();
		p->posZ = c.f32();
		p->offsetX = c.f32();
		p->offsetY = c.f32();
		p->offsetZ = c.f32();
		p->speed = c.f32();
		p->quantity = c.i32();
		if (p->particleName.empty())
			return nullptr;
		return p;
	}
	case 0x2B: // S2BPacketChangeGameState
	{
		const uint8_t reason = c.u8();
		const float value = c.f32();
		if (reason == 7 || reason == 8)
		{
			auto weather = std::make_unique<PacketWeatherStrength17>();
			weather->thunder = reason == 8;
			weather->strength = value;
			return weather;
		}
		// 5 is the demo: its messages name keyboard keys, and there is no demo here.
		if (reason == 5 || reason > 8)
			return nullptr;
		auto p = std::make_unique<Packet70Bed>();
		p->bedState = reason;
		// The bounds only keep the conversion defined: the game mode is the one value used.
		p->gameMode = value > -128.0f && value < 128.0f ? static_cast<int_t>(std::floor(value + 0.5f)) : 0;
		return p;
	}
	case 0x2C: // S2CPacketSpawnGlobalEntity: lightning
	{
		auto p = std::make_unique<Packet71Weather>();
		p->entityId = c.varint();
		p->weatherType = c.i8();
		p->posX = c.i32();
		p->posY = c.i32();
		p->posZ = c.i32();
		return p;
	}
	default: return nullptr;
	}
}

// Windows, tile entities and lists, 0x2D to 0x3F.
std::unique_ptr<Packet> readInterface(uint32_t id, ByteCursor &c)
{
	switch (id)
	{
	case 0x2D: // S2DPacketOpenWindow
	{
		auto p = std::make_unique<Packet100OpenWindow>();
		p->windowId = c.u8();
		p->inventoryType = c.u8();
		p->windowTitle = readString(c, 32);
		p->slotsCount = c.u8();
		p->useProvidedWindowTitle = readBool(c);
		if (p->inventoryType == 11) // horse
			p->entityId = c.i32();
		return p;
	}
	case 0x2E: // S2EPacketCloseWindow
	{
		auto p = std::make_unique<Packet101CloseWindow>();
		p->windowId = c.u8();
		return p;
	}
	case 0x2F: // S2FPacketSetSlot: window -1 is the stack on the cursor
	{
		auto p = std::make_unique<Packet103SetSlot>();
		p->windowId = c.i8();
		p->itemSlot = c.i16();
		p->myItemStack = readStack(c);
		return p;
	}
	case 0x30: // S30PacketWindowItems
	{
		auto p = std::make_unique<Packet104WindowItems>();
		p->windowId = c.u8();
		const int16_t count = c.i16();
		require(c, "window items");
		if (count < 0 || static_cast<std::size_t>(count) * 2 > c.left)
			throw std::runtime_error("Bad window item count " + std::to_string(count));
		p->itemStack.reserve(static_cast<std::size_t>(count));
		for (int16_t i = 0; i < count; ++i)
			p->itemStack.push_back(readStack(c));
		return p;
	}
	case 0x31: // S31PacketWindowProperty
	{
		auto p = std::make_unique<Packet105UpdateProgressbar>();
		p->windowId = c.u8();
		p->progressBar = c.i16();
		p->progressBarValue = c.i16();
		return p;
	}
	case 0x32: // S32PacketConfirmTransaction
	{
		auto p = std::make_unique<Packet106Transaction>();
		p->windowId = c.u8();
		p->action = c.i16();
		p->accepted = readBool(c);
		return p;
	}
	case 0x33: // S33PacketUpdateSign
	{
		auto p = std::make_unique<Packet130UpdateSign>();
		p->xPosition = c.i32();
		p->yPosition = c.i16();
		p->zPosition = c.i32();
		for (jstring &line : p->signLines)
			line = readString(c, 15);
		return p;
	}
	case 0x34: // S34PacketMaps
	{
		auto p = std::make_unique<Packet131MapData>();
		p->itemId = 358; // 1.7.10 dropped it: always the filled map
		p->mapId = c.varint();
		const uint16_t length = c.u16();
		if (c.need(length))
			p->data.assign(c.p, c.p + length);
		c.skip(length);
		return p;
	}
	case 0x35: // S35PacketUpdateTileEntity: same bytes as 1.6.4
	{
		auto p = std::make_unique<Packet132TileEntityData>();
		readInto(*p, c.p, c.left);
		c.skip(c.left);
		return p;
	}
	case 0x36: // S36PacketSignEditorOpen
	{
		auto p = std::make_unique<Packet133TileEditorOpen>();
		p->xPosition = c.i32();
		p->yPosition = c.i32();
		p->zPosition = c.i32();
		return p;
	}
	case 0x37: // S37PacketStatistics
	{
		auto p = std::make_unique<PacketStatistics17>();
		const int32_t count = c.varint();
		for (int32_t i = 0; i < count; ++i)
		{
			std::string name = readString(c, 32767);
			p->values.emplace_back(std::move(name), c.varint());
		}
		return p;
	}
	case 0x38: // S38PacketPlayerListItem
	{
		auto p = std::make_unique<Packet201PlayerInfo>();
		p->playerName = readString(c, 16);
		p->isConnected = readBool(c);
		p->ping = c.i16();
		return p;
	}
	case 0x39: // S39PacketPlayerAbilities
	{
		auto p = std::make_unique<Packet202PlayerAbilities>();
		const uint8_t flags = c.u8();
		p->disableDamage = (flags & 1) != 0;
		p->isFlying = (flags & 2) != 0;
		p->allowFlying = (flags & 4) != 0;
		p->isCreativeMode = (flags & 8) != 0;
		p->flySpeed = c.f32();
		p->walkSpeed = c.f32();
		return p;
	}
	case 0x3A: // S3APacketTabComplete
	{
		auto p = std::make_unique<PacketTabComplete17>();
		const int32_t count = c.varint();
		for (int32_t i = 0; i < count; ++i)
			p->matches.push_back(readString(c, 32767));
		return p;
	}
	case 0x3B: // S3BPacketScoreboardObjective
	{
		auto p = std::make_unique<Packet206SetObjective>();
		p->objectiveName = readString(c, 16);
		p->objectiveDisplayName = readString(c, 32);
		p->change = c.i8();
		return p;
	}
	case 0x3C: // S3CPacketUpdateScore
	{
		auto p = std::make_unique<Packet207SetScore>();
		p->itemName = readString(c, 16);
		p->updateOrRemove = c.i8();
		if (p->updateOrRemove != 1)
		{
			p->scoreName = readString(c, 16);
			p->value = c.i32();
		}
		return p;
	}
	case 0x3D: // S3DPacketDisplayScoreboard
	{
		auto p = std::make_unique<Packet208SetDisplayObjective>();
		p->scoreboardPosition = c.i8();
		p->scoreName = readString(c, 16);
		return p;
	}
	case 0x3E: return readTeam(c);
	case 0x3F: // S3FPacketCustomPayload
	{
		auto p = std::make_unique<Packet250CustomPayload>();
		p->channel = readString(c, 20);
		const uint16_t length = c.u16();
		if (c.need(length))
			p->data.assign(c.p, c.p + length);
		c.skip(length);
		p->length = length;
		return p;
	}
	default: return nullptr;
	}
}

// Connection and own player, 0x00 to 0x09 without the equipment.
std::unique_ptr<Packet> readPlayer(uint32_t id, ByteCursor &c)
{
	switch (id)
	{
	case 0x00: return std::make_unique<Packet0KeepAlive>(c.i32());
	case 0x01: // S01PacketJoinGame
	{
		auto p = std::make_unique<Packet1Login>();
		p->protocolVersion = c.i32(); // the player's entity id: the class kept its old name
		const uint8_t mode = c.u8();
		p->hardcoreMode = (mode & 8) != 0;
		p->serverMode = mode & ~8;
		p->dimension = c.i8();
		p->difficultySetting = static_cast<byte_t>(c.u8());
		p->maxPlayers = static_cast<byte_t>(c.u8());
		p->terrainType = readWorldType(c);
		p->worldHeight = static_cast<byte_t>(128); // what 1.6.4 servers sent; nobody reads it
		return p;
	}
	case 0x02: // S02PacketChat
	{
		auto p = std::make_unique<Packet3Chat>();
		// The component goes whole (links, hover texts, colours) behind a mark that no chat
		// text can hold: that is how handleChat tells it from a plain line.
		p->message = "\x01" + readString(c, 32767);
		return p;
	}
	case 0x03: // S03PacketTimeUpdate
	{
		auto p = std::make_unique<Packet4UpdateTime>();
		p->worldAge = c.i64();
		p->time = c.i64(); // negative: the daylight cycle is stopped
		return p;
	}
	case 0x05: // S05PacketSpawnPosition
	{
		auto p = std::make_unique<Packet6SpawnPosition>();
		p->xPosition = c.i32();
		p->yPosition = c.i32();
		p->zPosition = c.i32();
		return p;
	}
	case 0x06: // S06PacketUpdateHealth
	{
		auto p = std::make_unique<Packet8UpdateHealth>();
		p->healthMP = c.f32();
		p->food = c.i16();
		p->foodSaturation = c.f32();
		return p;
	}
	case 0x07: // S07PacketRespawn
	{
		auto p = std::make_unique<Packet9Respawn>();
		p->respawnDimension = c.i32();
		p->difficulty = c.u8();
		p->creativeMode = c.u8();
		p->worldHeight = 256;
		p->terrainType = readWorldType(c);
		return p;
	}
	case 0x08: // S08PacketPlayerPosLook: one height, the eyes'
	{
		auto p = std::make_unique<Packet13PlayerLookMove>();
		p->xPosition = c.f64();
		p->yPosition = c.f64();
		p->stance = p->yPosition - 1.62;
		p->zPosition = c.f64();
		p->yaw = c.f32();
		p->pitch = c.f32();
		p->onGround = readBool(c);
		return p;
	}
	case 0x09: // S09PacketHeldItemChange
	{
		auto p = std::make_unique<Packet16BlockItemSwitch>();
		p->id = c.i8();
		return p;
	}
	default: return nullptr;
	}
}

} // namespace

std::unique_ptr<Packet> readPlay(uint32_t id, const uint8_t *data, std::size_t len)
{
	ByteCursor c(data, len);
	std::unique_ptr<Packet> packet;
	if (id == 0x04 || (id >= 0x0A && id <= 0x20))
		packet = readEntity(id, c);
	else if (id < 0x0A)
		packet = readPlayer(id, c);
	else if (id <= 0x2C)
		packet = readWorld(id, c);
	else if (id <= 0x3F)
		packet = readInterface(id, c);
	else // 0x40, the disconnect, belongs to the connection
		throw std::runtime_error("Bad packet id " + std::to_string(id));
	// NettyMessageDecoder, both checks for every packet.
	if (!c.ok)
		throw std::runtime_error("Packet " + std::to_string(id) + " ended early");
	if (c.left > 0)
		throw std::runtime_error("Packet was larger than expected, found " + std::to_string(c.left) +
		                         " bytes extra whilst reading packet " + std::to_string(id));
	return packet;
}

} // namespace java17
} // namespace protocol
