#include "PlayerControllerMP.h"
#include "platform/Log.h"

#include <cmath>

#include "Block.h"
#include "Container.h"
#include "Entity.h"
#include "EntityClientPlayerMP.h"
#include "EntityPlayer.h"
#include "GuiIngame.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "Minecraft.h"
#include "MovingObjectPosition.h"
#include "NetClientHandler.h"
#include "Vec3D.h"
#include "Packet102WindowClick.h"
#include "Packet11PlayerPosition.h"
#include "EntityLivingBase.h"
#include "mods/adminmode/AdminHooks.h"
#include "Packet107CreativeSetSlot.h"
#include "Packet108EnchantItem.h"
#include "Packet14BlockDig.h"
#include "Packet15Place.h"
#include "Packet16BlockItemSwitch.h"
#include "Packet7UseEntity.h"
#include "PlayerControllerCreative.h"
#include "RenderGlobal.h"
#include "Session.h"
#include "SoundManager.h"
#include "StepSound.h"
#include "World.h"

PlayerControllerMP::PlayerControllerMP(Minecraft *minecraft, NetClientHandler *netclienthandler)
	: PlayerController(minecraft)
	, currentBlockX(-1)
	, currentBlockY(-1)
	, currentblockZ(-1)
	, curBlockDamageMP(0.0f)
	, prevBlockDamageMP(0.0f)
	, field_9441_h(0.0f)
	, blockHitDelay(0)
	, isHittingBlock(false)
	, creativeMode(false)
	, netClientHandler(netclienthandler)
	, currentPlayerItem(0)
{
}

PlayerControllerMP::~PlayerControllerMP()
{
	delete netClientHandler;
	netClientHandler = nullptr;
}

void PlayerControllerMP::setCreative(bool creative)
{
	creativeMode = creative;
	if (mc == nullptr || mc->thePlayer == nullptr)
		return;
	EntityPlayer *player = mc->thePlayer;
	player->capabilities.allowFlying = creative;
	player->capabilities.isCreativeMode = creative;
	player->capabilities.disableDamage = creative;
	if (!creative)
		player->capabilities.isFlying = false;
}

bool PlayerControllerMP::shouldDrawHUD()
{
	return !creativeMode;
}

void PlayerControllerMP::flipPlayer(EntityPlayer *entityplayer)
{
	entityplayer->rotationYaw = -180.0f;
}

bool PlayerControllerMP::sendBlockRemoved(int_t i, int_t j, int_t k, int_t l)
{
	if (creativeMode)
		return PlayerController::sendBlockRemoved(i, j, k, l);

	int_t i1 = mc->theWorld->getBlockId(i, j, k);
	bool flag = PlayerController::sendBlockRemoved(i, j, k, l);
	// Java 1.7.10 onPlayerDestroyBlock: a block that comes back in the same place is a new dig,
	// with its own start for the server.
	if (Packet::isJava17())
		currentBlockY = -1;
	ItemStack *itemstack = mc->thePlayer->getCurrentEquippedItem();
	if (itemstack != nullptr)
	{
		itemstack->onDestroyBlock(i1, i, j, k, mc->thePlayer);
		if (itemstack->stackSize == 0)
		{
			itemstack->onItemDestroyedByUse(mc->thePlayer);
			mc->thePlayer->destroyCurrentEquippedItem();
		}
	}
	return flag;
}

void PlayerControllerMP::clickBlock(int_t i, int_t j, int_t k, int_t l)
{
	// Adventure mode (allowEdit is only false there): Java 1.7.10 does not even start the dig.
	if (Packet::isJava17() && !mc->thePlayer->isCurrentToolAdventureModeExempt(i, j, k))
		return;
	if (creativeMode)
	{
		netClientHandler->addToSendQueue(new Packet14BlockDig(0, i, j, k, l));
		PlayerControllerCreative::clickBlockCreative(mc, this, i, j, k, l);
		blockHitDelay = 5;
	}
	else if (!isHittingBlock || !sameToolAndBlock(i, j, k))
	{
		// Java 1.7.10: the block left half dug is given up first. The server keeps counting its
		// damage otherwise, and other players keep seeing its cracks.
		if (isHittingBlock && Packet::isJava17())
			netClientHandler->addToSendQueue(new Packet14BlockDig(1, currentBlockX, currentBlockY, currentblockZ, l));
		netClientHandler->addToSendQueue(new Packet14BlockDig(0, i, j, k, l));
		int_t i1 = mc->theWorld->getBlockId(i, j, k);
		if (i1 > 0 && i1 < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[i1] != nullptr)
		{
			if (curBlockDamageMP == 0.0f)
				Block::blocksList[i1]->onBlockClicked(mc->theWorld, i, j, k, mc->thePlayer);
			if (Block::blocksList[i1]->blockStrength(mc->thePlayer) >= 1.0f)
				sendBlockRemoved(i, j, k, l);
			else
			{
				isHittingBlock = true;
				currentBlockX = i;
				currentBlockY = j;
				currentblockZ = k;
				rememberDigTool();
				curBlockDamageMP = 0.0f;
				prevBlockDamageMP = 0.0f;
				field_9441_h = 0.0f;
			}
		}
	}
}

// Java 1.7.10 also starts over when the tool in hand changes. Elsewhere only the block counts,
// as this client always did.
bool PlayerControllerMP::sameToolAndBlock(int_t i, int_t j, int_t k)
{
	if (i != currentBlockX || j != currentBlockY || k != currentblockZ)
		return false;
	if (!Packet::isJava17())
		return true;
	ItemStack *held = mc->thePlayer->getCurrentEquippedItem();
	if (held == nullptr || digTool == nullptr)
		return held == nullptr && digTool == nullptr;
	return held->itemID == digTool->itemID && ItemStack::areItemStackTagsEqual(held, digTool.get()) &&
	       (held->isItemStackDamageable() || held->getItemDamage() == digTool->getItemDamage());
}

void PlayerControllerMP::rememberDigTool()
{
	// A copy: the server can replace the stack in the slot while the player digs.
	if (Packet::isJava17())
		digTool.reset(ItemStack::copyItemStack(mc->thePlayer->getCurrentEquippedItem()));
}

void PlayerControllerMP::resetBlockRemoving()
{
	if (isHittingBlock && Packet::isJava17())
		netClientHandler->addToSendQueue(new Packet14BlockDig(1, currentBlockX, currentBlockY, currentblockZ, -1));
	curBlockDamageMP = 0.0f;
	isHittingBlock = false;
}

void PlayerControllerMP::sendBlockRemoving(int_t i, int_t j, int_t k, int_t l)
{
	syncCurrentPlayItem();
	if (blockHitDelay > 0)
	{
		blockHitDelay--;
		return;
	}
	if (creativeMode)
	{
		blockHitDelay = 5;
		netClientHandler->addToSendQueue(new Packet14BlockDig(0, i, j, k, l));
		PlayerControllerCreative::clickBlockCreative(mc, this, i, j, k, l);
	}
	else if (sameToolAndBlock(i, j, k))
	{
		int_t i1 = mc->theWorld->getBlockId(i, j, k);
		if (i1 <= 0 || i1 >= Block::BLOCK_REGISTRY_SIZE)
		{
			isHittingBlock = false;
			return;
		}
		Block *block = Block::blocksList[i1];
		if (block == nullptr)
		{
			isHittingBlock = false;
			return;
		}
		curBlockDamageMP += block->blockStrength(mc->thePlayer);
		if (std::fmod(field_9441_h, 4.0f) == 0.0f)
			mc->sndManager->playSound(block->stepSound->getHitSound(), (float)i + 0.5f, (float)j + 0.5f, (float)k + 0.5f, (block->stepSound->getVolume() + 1.0f) / 8.0f, block->stepSound->getPitch() * 0.5f);
		field_9441_h++;
		if (curBlockDamageMP >= 1.0f)
		{
			isHittingBlock = false;
			netClientHandler->addToSendQueue(new Packet14BlockDig(2, i, j, k, l));
			sendBlockRemoved(i, j, k, l);
			curBlockDamageMP = 0.0f;
			prevBlockDamageMP = 0.0f;
			field_9441_h = 0.0f;
			blockHitDelay = 5;
		}
	}
	else
	{
		clickBlock(i, j, k, l);
	}
}

void PlayerControllerMP::setPartialTime(float f)
{
	if (curBlockDamageMP <= 0.0f)
	{
		mc->ingameGUI->damageGuiPartialTime = 0.0f;
		mc->renderGlobal->damagePartialTime = 0.0f; // drives the block-cracking overlay in drawBlockBreaking
	}
	else
	{
		float f1 = prevBlockDamageMP + (curBlockDamageMP - prevBlockDamageMP) * f;
		mc->ingameGUI->damageGuiPartialTime = f1;
		mc->renderGlobal->damagePartialTime = f1;
	}
}

float PlayerControllerMP::getBlockReachDistance()
{
	// Admin Reach: also lifts the 3-block entity cap in EntityRenderer::getMouseOver.
	const float adminReach = AdminHooks::reachDistance();
	if (adminReach > 0.0f)
		return adminReach;
	return creativeMode ? 5.0f : 4.5f;
}

void PlayerControllerMP::onWorldChanged(World *world)
{
	PlayerController::onWorldChanged(world);
}

void PlayerControllerMP::updateController()
{
	syncCurrentPlayItem();
	prevBlockDamageMP = curBlockDamageMP;
	mc->sndManager->playRandomMusicIfReady();
}

void PlayerControllerMP::syncCurrentPlayItem()
{
	int_t i = mc->thePlayer->inventory->currentItem;
	if (i != currentPlayerItem)
	{
		currentPlayerItem = i;
		netClientHandler->addToSendQueue(new Packet16BlockItemSwitch(currentPlayerItem));
	}
}

bool PlayerControllerMP::sendPlaceBlock(EntityPlayer *entityplayer, World *world, ItemStack *itemstack, int_t i, int_t j, int_t k, int_t l)
{
	syncCurrentPlayItem();
	float fx = 0.5f, fy = 0.5f, fz = 0.5f;
	if (AdminHooks::g_placeHitSet)
	{
		// Admin Scaffold places against a block the crosshair is not on.
		AdminHooks::g_placeHitSet = false;
		fx = AdminHooks::g_placeHit[0];
		fy = AdminHooks::g_placeHit[1];
		fz = AdminHooks::g_placeHit[2];
	}
	else if (mc != nullptr && mc->objectMouseOver != nullptr && mc->objectMouseOver->hitVec != nullptr)
	{
		fx = static_cast<float>(mc->objectMouseOver->hitVec->xCoord - static_cast<double>(i));
		fy = static_cast<float>(mc->objectMouseOver->hitVec->yCoord - static_cast<double>(j));
		fz = static_cast<float>(mc->objectMouseOver->hitVec->zCoord - static_cast<double>(k));
	}
	netClientHandler->addToSendQueue(new Packet15Place(i, j, k, l, entityplayer->inventory->getCurrentItem(), fx, fy, fz));
	if (!creativeMode || itemstack == nullptr)
		return PlayerController::sendPlaceBlock(entityplayer, world, itemstack, i, j, k, l);

	int_t damage = itemstack->getItemDamage();
	int_t count = itemstack->stackSize;
	bool result = PlayerController::sendPlaceBlock(entityplayer, world, itemstack, i, j, k, l);
	itemstack->setItemDamage(damage);
	itemstack->stackSize = count;
	return result;
}

bool PlayerControllerMP::sendUseItem(EntityPlayer *entityplayer, World *world, ItemStack *itemstack)
{
	syncCurrentPlayItem();
	netClientHandler->addToSendQueue(new Packet15Place(-1, -1, -1, 255, entityplayer->inventory->getCurrentItem()));
	return PlayerController::sendUseItem(entityplayer, world, itemstack);
}

void PlayerControllerMP::onStoppedUsingItem(EntityPlayer *entityplayer)
{
	syncCurrentPlayItem();
	netClientHandler->addToSendQueue(new Packet14BlockDig(5, 0, 0, 0, 255));
	PlayerController::onStoppedUsingItem(entityplayer);
}

EntityPlayer *PlayerControllerMP::createPlayer(World *world)
{
	return new EntityClientPlayerMP(mc, world, mc->session, netClientHandler);
}

void PlayerControllerMP::attackEntity(EntityPlayer *entityplayer, Entity *entity)
{
	if (entityplayer == nullptr || entity == nullptr)
		return;
	syncCurrentPlayItem();
	// Admin Criticals (SalHack): the server counts a hit as critical when the player is falling,
	// so right before the attack report a tiny hop (up 0.1, back down, both "not on ground").
	if (AdminHooks::onFor(AdminHooks::Criticals, entityplayer) && entityplayer->onGround &&
		!entityplayer->isInWater() && dynamic_cast<EntityLivingBase *>(entity) != nullptr)
	{
		if (AdminHooks::criticalsMode() == 1)
			entityplayer->motionY = 0.42;
		else
		{
			// Wurst CriticalsHack "Packet": 0.0625, 0, 1.1e-5, 0 - small enough that the
			// anti-cheats that flag the old 0.1 hop as a step/jump let it through.
			const double x = entityplayer->posX, y = entityplayer->boundingBox->minY, z = entityplayer->posZ;
			const double eye = entityplayer->posY - y;
			static const double kHop[4] = {0.0625, 0.0, 1.1e-5, 0.0};
			for (double h : kHop)
				netClientHandler->addToSendQueue(new Packet11PlayerPosition(x, y + h, y + h + eye, z, false));
		}
	}
	netClientHandler->addToSendQueue(new Packet7UseEntity(entityplayer->entityId, entity->entityId, 1));
	entityplayer->attackTargetEntityWithCurrentItem(entity);
}

void PlayerControllerMP::interactWithEntity(EntityPlayer *entityplayer, Entity *entity)
{
	if (entityplayer == nullptr || entity == nullptr)
		return;
	syncCurrentPlayItem();
	MC_LOG_INFO("net.use", "UseEntity target=%d\n", static_cast<int>(entity->entityId));
	netClientHandler->addToSendQueue(new Packet7UseEntity(entityplayer->entityId, entity->entityId, 0));
	entityplayer->useCurrentItemOnEntity(entity);
}

ItemStack *PlayerControllerMP::handleWindowClick(int_t i, int_t j, int_t k, bool flag, EntityPlayer *entityplayer)
{
	short_t word0 = entityplayer->craftingInventory->getNextTransactionID(entityplayer->inventory);
	ItemStack *itemstack = PlayerController::handleWindowClick(i, j, k, flag, entityplayer);
	netClientHandler->addToSendQueue(new Packet102WindowClick(i, j, k, flag ? 1 : 0, itemstack, word0));
	MC_LOG_WARN("dupe", "TX WindowClick win=%d slot=%d button=%d shift=%d action=%d\n", i, j, k, (int)flag, (int)word0);
	return itemstack;
}

void PlayerControllerMP::closeWindow(int_t i, EntityPlayer *)
{
	if (i == -9999)
		return;
}

void PlayerControllerMP::sendEnchantPacket(int_t windowId, int_t enchantment)
{
	if (netClientHandler != nullptr)
		netClientHandler->addToSendQueue(new Packet108EnchantItem(windowId, enchantment));
}

void PlayerControllerMP::sendSlotPacket(ItemStack *itemstack, int_t slot)
{
	if (creativeMode && netClientHandler != nullptr)
		netClientHandler->addToSendQueue(new Packet107CreativeSetSlot(slot, itemstack));
}

void PlayerControllerMP::sendPacketDropItem(ItemStack *itemstack)
{
	if (creativeMode && itemstack != nullptr && netClientHandler != nullptr)
		netClientHandler->addToSendQueue(new Packet107CreativeSetSlot(-1, itemstack));
}


bool PlayerControllerMP::func_35642_f()
{
	return true;
}

bool PlayerControllerMP::isNotCreative()
{
	return !creativeMode;
}

bool PlayerControllerMP::isInCreativeMode()
{
	return creativeMode;
}

bool PlayerControllerMP::extendedReach()
{
	return creativeMode;
}
