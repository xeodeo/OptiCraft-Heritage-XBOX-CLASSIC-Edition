#include "PlayerController.h"
#include "EntityPiglin.h"

#include "PlayerControllerCreative.h"

#include "Block.h"
#include "Container.h"
#include "Entity.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "ItemSword.h"
#include "Minecraft.h"
#include "Session.h"
#include "World.h"
#include "WorldProvider.h"

PlayerController::PlayerController(Minecraft *minecraft)
	: mc(minecraft)
	, field_1064_b(false)
{
}

void PlayerController::onWorldChanged(World *)
{
}

void PlayerController::clickBlock(int_t i, int_t j, int_t k, int_t l)
{
	mc->theWorld->onBlockHit(mc->thePlayer, i, j, k, l);
	sendBlockRemoved(i, j, k, l);
}

bool PlayerController::sendBlockRemoved(int_t i, int_t j, int_t k, int_t)
{
	World *world = mc->theWorld;
	if (world == nullptr)
		return false;
	if (mc->thePlayer != nullptr && !mc->thePlayer->capabilities.allowEdit &&
	    !mc->thePlayer->isCurrentToolAdventureModeExempt(i, j, k))
		return false;
	// Java 1.6.4 forbids breaking blocks in creative while holding a sword: the
	// client (PlayerControllerMP.onPlayerDestroyBlock) and the server
	// (ItemInWorldManager.tryHarvestBlock) both refuse. Without it a 1.6.4
	// server answered our local break by putting the block back, so blocks
	// "came back" (user 17-12). This tree has no separate server class: this
	// base method is both the MP client break and the single-player world
	// edit, so one check covers both sides. 1.5.2/1.2.5 Java have no such rule.
	if (mc->thePlayer != nullptr && mc->thePlayer->capabilities.isCreativeMode)
	{
		ItemStack *held = mc->thePlayer->getCurrentEquippedItem();
		if (held != nullptr && dynamic_cast<ItemSword *>(held->getItem()) != nullptr)
			return false;
	}
	int_t id = world->getBlockId(i, j, k);
	if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE)
		return false;
	Block *block = Block::blocksList[id];
	if (block == nullptr)
		return false;
	// from Mojang 1.16.5 Block.playerWillDestroy: breaking a block guarded by
	// piglins angers them (NewFeatures worlds only; checked inside).
	PiglinAi::onPlayerWillDestroy(world, mc->thePlayer, id);
	World::PlayerEditMarkScope editScope(world);
	world->playAuxSFX(2001, i, j, k, block->blockID + (world->getBlockMetadata(i, j, k) << 12));
	int_t i1 = world->getBlockMetadata(i, j, k);
	// Java 1.6.4 ItemInWorldManager.removeBlock:158-170 calls onBlockHarvested
	// before the block goes. It is a server-side call (the 1.6.4 client's
	// PlayerControllerMP never makes it), so only the local world gets it; on a
	// server ours is just a prediction and the server does the real thing.
	// What it does in creative: breaking a bed's head or a door's top removes
	// the other half first, so that half's neighbour check does not drop the
	// item; a skull gets meta | 8 so onBlockRemoval does not drop it; a piston
	// head takes its base along. The port never called it before, so creative
	// dropped beds, doors, skulls and pistons.
	if (!world->multiplayerWorld && mc->thePlayer != nullptr)
		block->onBlockHarvested(world, i, j, k, i1, mc->thePlayer);
	bool flag = world->setBlockWithNotify(i, j, k, 0);
	if (flag)
		block->onBlockDestroyedByPlayer(world, i, j, k, i1);
	return flag;
}

void PlayerController::sendBlockRemoving(int_t, int_t, int_t, int_t)
{
}

void PlayerController::resetBlockRemoving()
{
}

void PlayerController::setPartialTime(float)
{
}

float PlayerController::getBlockReachDistance()
{
	return 5.0f;
}

bool PlayerController::sendUseItem(EntityPlayer *entityplayer, World *world, ItemStack *itemstack)
{
	int_t i = itemstack->stackSize;
	ItemStack *itemstack1 = itemstack->useItemRightClick(world, entityplayer);
	if (itemstack1 != itemstack || (itemstack1 != nullptr && itemstack1->stackSize != i))
	{
		ItemStack *replacedStack = itemstack1 != itemstack ? itemstack : nullptr;
		entityplayer->inventory->mainInventory[entityplayer->inventory->currentItem] = itemstack1;
		delete replacedStack;
		if (itemstack1 != nullptr && itemstack1->stackSize == 0)
		{
			delete itemstack1;
			entityplayer->inventory->mainInventory[entityplayer->inventory->currentItem] = nullptr;
		}
		return true;
	}
	return false;
}

void PlayerController::onStoppedUsingItem(EntityPlayer *entityplayer)
{
	if (entityplayer != nullptr)
		entityplayer->stopUsingItem();
}

void PlayerController::flipPlayer(EntityPlayer *)
{
}

void PlayerController::updateController()
{
}

bool PlayerController::shouldDrawHUD()
{
	return true;
}

bool PlayerController::func_35643_e()
{
	return false;
}

bool PlayerController::func_35642_f()
{
	return false;
}

void PlayerController::initializePlayer(EntityPlayer *entityplayer)
{
	PlayerControllerCreative::disableAbilities(entityplayer);
}

bool PlayerController::sendPlaceBlock(EntityPlayer *entityplayer, World *world, ItemStack *itemstack, int_t i, int_t j, int_t k, int_t l)
{
	World::PlayerEditMarkScope editScope(world);
	int_t i1 = world->getBlockId(i, j, k);
	// Java 1.5.2: sneaking with an item in hand places it instead of opening the block.
	const bool sneakPlace = entityplayer->isSneaking() && itemstack != nullptr;
	if (!sneakPlace && i1 > 0 && Block::blocksList[i1]->blockActivated(world, i, j, k, entityplayer))
		return true;
	if (itemstack == nullptr)
		return false;
	return itemstack->useItem(entityplayer, world, i, j, k, l);
}

EntityPlayer *PlayerController::createPlayer(World *world)
{
	return new EntityPlayerSP(mc, world, mc->session, world->worldProvider->worldType);
}

void PlayerController::interactWithEntity(EntityPlayer *entityplayer, Entity *entity)
{
	if (entityplayer == nullptr || entity == nullptr)
		return;
	entityplayer->useCurrentItemOnEntity(entity);
}

void PlayerController::attackEntity(EntityPlayer *entityplayer, Entity *entity)
{
	if (entityplayer == nullptr || entity == nullptr)
		return;
	entityplayer->attackTargetEntityWithCurrentItem(entity);
}

ItemStack *PlayerController::handleWindowClick(int_t, int_t j, int_t k, bool flag, EntityPlayer *entityplayer)
{
	return entityplayer->craftingInventory->slotClick(j, k, flag, entityplayer);
}

ItemStack *PlayerController::handleWindowClick(int_t, int_t j, int_t k, int_t mode, EntityPlayer *entityplayer)
{
	return entityplayer->craftingInventory->slotClick(j, k, mode, entityplayer);
}

void PlayerController::closeWindow(int_t, EntityPlayer *entityplayer)
{
	entityplayer->craftingInventory->onCraftGuiClosed(entityplayer);
	entityplayer->craftingInventory = entityplayer->inventorySlots;
}

ItemStack *PlayerController::windowClick(int_t windowId, int_t slotId, int_t button, bool shift, EntityPlayer *player)
{
	// Keep the descriptive C++ wrapper on the original virtual path. In
	// multiplayer PlayerControllerMP overrides handleWindowClick() to attach a
	// transaction id and send Packet102WindowClick; calling Container directly
	// here made every inventory/crafting click client-side only.
	return handleWindowClick(windowId, slotId, button, shift, player);
}

ItemStack *PlayerController::windowClick(int_t windowId, int_t slotId, int_t button, int_t mode, EntityPlayer *player)
{
	if (mode == 0 || mode == 1)
		return handleWindowClick(windowId, slotId, button, mode == 1, player);
	return handleWindowClick(windowId, slotId, button, mode, player);
}

void PlayerController::sendEnchantPacket(int_t windowId, int_t enchantment)
{
	(void)windowId;
	(void)enchantment;
}

void PlayerController::onContainerClosed(int_t, EntityPlayer *player)
{
	player->craftingInventory->onCraftGuiClosed(player);
	// Java's func_20086_a resets this too. Dropping it left craftingInventory
	// pointing at a container the closing GuiContainer is about to delete.
	player->craftingInventory = player->inventorySlots;
}


bool PlayerController::isNotCreative()
{
	return true;
}

bool PlayerController::isInCreativeMode()
{
	return false;
}

bool PlayerController::extendedReach()
{
	return false;
}

void PlayerController::sendSlotPacket(ItemStack *, int_t)
{
}

void PlayerController::sendPacketDropItem(ItemStack *)
{
}
