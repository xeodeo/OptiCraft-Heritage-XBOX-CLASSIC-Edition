#include "TileEntityBeacon.h"
#include "AchievementList.h"

#include "AxisAlignedBB.h"
#include "Block.h"
#include "EntityPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "Potion.h"
#include "PotionEffect.h"
#include "World.h"

// Java's static effectsList table. The Potion pointers only exist after
// Potion::initPotions(), so they are read when asked for, not at static init.
const Potion *TileEntityBeacon::getEffect(int tier, int index)
{
	const Potion *const table[4][2] = {
		{ Potion::moveSpeed, Potion::digSpeed },
		{ Potion::resistance, Potion::jump },
		{ Potion::damageBoost, nullptr },
		{ Potion::regeneration, nullptr }
	};
	return tier >= 0 && tier < 4 && index >= 0 && index < 2 ? table[tier][index] : nullptr;
}
const int TileEntityBeacon::effectsCount[4] = { 2, 2, 1, 1 };

TileEntityBeacon::TileEntityBeacon()
{
}

TileEntityBeacon::~TileEntityBeacon()
{
	delete payment;
}

void TileEntityBeacon::updateEntity()
{
	TileEntity::updateEntity();
	if (worldObj != nullptr && worldObj->getTotalWorldTime() % 80 == 0)
	{
		updateState();
		addEffectsToPlayers();
	}
}

bool TileEntityBeacon::isPrimaryEffectAllowed(int_t eff) const
{
	if (eff <= 0)
		return false;
	for (int tier = 0; tier < levels && tier < 3; ++tier)
	{
		for (int i = 0; i < effectsCount[tier]; ++i)
		{
			if (getEffect(tier, i) != nullptr && getEffect(tier, i)->id == eff)
				return true;
		}
	}
	return false;
}

void TileEntityBeacon::setPrimaryEffect(int_t eff)
{
	primaryEffect = 0;
	for (int tier = 0; tier < levels && tier < 3; ++tier)
	{
		for (int i = 0; i < effectsCount[tier]; ++i)
		{
			if (getEffect(tier, i) != nullptr && getEffect(tier, i)->id == eff)
			{
				primaryEffect = eff;
				return;
			}
		}
	}
}

void TileEntityBeacon::setSecondaryEffect(int_t eff)
{
	secondaryEffect = 0;
	if (levels >= 4)
	{
		for (int tier = 0; tier < 4; ++tier)
		{
			for (int i = 0; i < effectsCount[tier]; ++i)
			{
				if (getEffect(tier, i) != nullptr && getEffect(tier, i)->id == eff)
				{
					secondaryEffect = eff;
					return;
				}
			}
		}
	}
}

void TileEntityBeacon::addEffectsToPlayers()
{
	if (isBeaconActive && levels > 0 && worldObj != nullptr && !worldObj->multiplayerWorld && primaryEffect > 0)
	{
		const double range = static_cast<double>(levels * 10 + 10);
		byte_t amp = 0;
		if (levels >= 4 && primaryEffect == secondaryEffect)
		{
			amp = 1;
		}

		AxisAlignedBB *box = AxisAlignedBB::getBoundingBoxFromPool(
			xCoord, yCoord, zCoord, xCoord + 1, yCoord + 1, zCoord + 1)->expand(range, range, range);
		box->maxY = 256.0;

		std::vector<Entity *> entities = worldObj->getEntitiesWithinAABBExcludingEntity(nullptr, box);
		for (Entity *ent : entities)
		{
			EntityPlayer *player = dynamic_cast<EntityPlayer *>(ent);
			if (player != nullptr)
			{
				// Java 1.5.2 TileEntityBeacon.java:43,46 - mark beacon effects ambient for translucent particles.
				player->addPotionEffect(new PotionEffect(primaryEffect, 180, amp, true));
				if (levels >= 4 && primaryEffect != secondaryEffect && secondaryEffect > 0)
				{
					player->addPotionEffect(new PotionEffect(secondaryEffect, 180, 0, true));
				}
			}
		}
	}
}

void TileEntityBeacon::updateState()
{
	if (worldObj == nullptr)
	{
		return;
	}
	const int_t previousLevels = levels;
	if (!worldObj->canBlockSeeTheSky(xCoord, yCoord + 1, zCoord))
	{
		isBeaconActive = false;
		levels = 0;
	}
	else
	{
		isBeaconActive = true;
		levels = 0;

		for (int_t tier = 1; tier <= 4; ++tier)
		{
			const int_t layerY = yCoord - tier;
			if (layerY < 0)
			{
				break;
			}

			bool valid = true;
			for (int_t x = xCoord - tier; x <= xCoord + tier && valid; ++x)
			{
				for (int_t z = zCoord - tier; z <= zCoord + tier; ++z)
				{
					const int_t id = worldObj->getBlockId(x, layerY, z);
					if ((Block::blockEmerald == nullptr || id != Block::blockEmerald->blockID) &&
					    (Block::blockGold == nullptr || id != Block::blockGold->blockID) &&
					    (Block::blockDiamond == nullptr || id != Block::blockDiamond->blockID) &&
					    (Block::blockSteel == nullptr || id != Block::blockSteel->blockID))
					{
						valid = false;
						break;
					}
				}
			}

			if (!valid)
			{
				break;
			}
			levels = tier;
		}

		if (levels == 0)
		{
			isBeaconActive = false;
		}
	}
	// Java 1.7.10 TileEntityBeacon.java:101-114: completing a 4-level pyramid gives
	// fullBeacon to the players around it (box x/z +-10, y from -9 to +5).
	if (levels == 4 && previousLevels < levels)
		AchievementList::triggerForPlayersIn(worldObj, xCoord - 10.0, yCoord - 4 - 5.0, zCoord - 10.0,
		                                     xCoord + 10.0, yCoord + 5.0, zCoord + 10.0, AchievementList::fullBeacon);
}

float TileEntityBeacon::func_82125_v_()
{
	if (!isBeaconActive)
	{
		return 0.0f;
	}
	if (worldObj != nullptr)
	{
		const int_t dt = static_cast<int_t>(worldObj->getTotalWorldTime() - field_82137_b);
		field_82137_b = worldObj->getTotalWorldTime();
		if (dt > 1)
		{
			field_82138_c -= static_cast<float>(dt) / 40.0f;
			if (field_82138_c < 0.0f) field_82138_c = 0.0f;
		}
		field_82138_c += 0.025f;
		if (field_82138_c > 1.0f) field_82138_c = 1.0f;
		return field_82138_c;
	}
	return 1.0f;
}

void TileEntityBeacon::readFromNBT(NBTTagCompound *nbttagcompound)
{
	TileEntity::readFromNBT(nbttagcompound);
	primaryEffect = nbttagcompound->getInteger("Primary");
	secondaryEffect = nbttagcompound->getInteger("Secondary");
	levels = nbttagcompound->getInteger("Levels");
	if (nbttagcompound->hasKey("CustomName"))
	{
		customName = nbttagcompound->getString("CustomName");
	}
	else
	{
		customName.clear();
	}
}

void TileEntityBeacon::writeToNBT(NBTTagCompound *nbttagcompound)
{
	TileEntity::writeToNBT(nbttagcompound);
	nbttagcompound->setInteger("Primary", primaryEffect);
	nbttagcompound->setInteger("Secondary", secondaryEffect);
	nbttagcompound->setInteger("Levels", levels);
	if (isInvNameLocalized())
	{
		nbttagcompound->setString("CustomName", customName);
	}
}

ItemStack *TileEntityBeacon::getStackInSlot(int_t i)
{
	return (i == 0) ? payment : nullptr;
}

ItemStack *TileEntityBeacon::decrStackSize(int_t i, int_t j)
{
	if (i == 0 && payment != nullptr)
	{
		if (payment->stackSize <= j)
		{
			ItemStack *ret = payment;
			payment = nullptr;
			return ret;
		}
		return payment->splitStack(j);
	}
	return nullptr;
}

ItemStack *TileEntityBeacon::getStackInSlotOnClosing(int_t i)
{
	if (i == 0 && payment != nullptr)
	{
		ItemStack *ret = payment;
		payment = nullptr;
		return ret;
	}
	return nullptr;
}

void TileEntityBeacon::setInventorySlotContents(int_t i, ItemStack *itemstack)
{
	if (i == 0)
	{
		if (payment != itemstack)
			delete payment;
		payment = itemstack;
	}
}

bool TileEntityBeacon::canInteractWith(EntityPlayer *entityplayer)
{
	if (worldObj == nullptr || worldObj->getBlockTileEntity(xCoord, yCoord, zCoord) != this)
	{
		return false;
	}
	return entityplayer->getDistanceSq((double)xCoord + 0.5, (double)yCoord + 0.5, (double)zCoord + 0.5) <= 64.0;
}

bool TileEntityBeacon::isStackValidForSlot(int_t slot, ItemStack *stack)
{
	if (slot != 0 || stack == nullptr)
		return false;

	return (Item::emerald != nullptr && stack->itemID == Item::emerald->itemID) ||
	       (Item::diamond != nullptr && stack->itemID == Item::diamond->itemID) ||
	       (Item::ingotGold != nullptr && stack->itemID == Item::ingotGold->itemID) ||
	       (Item::ingotIron != nullptr && stack->itemID == Item::ingotIron->itemID);
}
