// Java 1.6.4 leads on EntityLiving / EntityCreature (OptiCraft 1.6.4 phase 4, buzon-xbox 206).
// Kept in their own file so EntityLiving.cpp / EntityCreature.cpp only gain a few calls: those
// files are also edited by the 1.6.4 mob phase.
//
// Multiplayer: a protocol-78 (1.6.4) server ties and unties through Packet39 attachState 1
// (NetClientHandler::handleAttachEntity), and the click is predicted here as in Java. A
// 1.5.2-dialect server (native 61 or any translator) has no leads at all, so there the client
// ties nothing and just waits for the server.

#include "EntityLiving.h"
#include "EntityCreature.h"

#include <cmath>
#include <vector>

#include "AttributeInstance.h"
#include "AxisAlignedBB.h"
#include "EntityAIMoveTwardsRestriction.h"
#include "EntityHanging.h"
#include "EntityLeashKnot.h"
#include "EntityPlayer.h"
#include "EntityTameable.h"
#include "EntityVillager.h"
#include "IMob.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "NBTTagCompound.h"
#include "PathNavigate.h"
#include "SharedMonsterAttributes.h"
#include "World.h"
#include "Packet.h"
#include "java/String.h"

void EntityLiving::onUpdate()
{
	// Java 1.6.4 EntityLiving.onUpdate: the only thing it adds is the lead check, server side.
	EntityLivingBase::onUpdate();
	if (worldObj != nullptr && !worldObj->multiplayerWorld)
		updateLeashedState();
}

Entity *EntityLiving::getLeashedToEntity() const
{
	if (!isLeashed || leashedToEntityId < 0 || worldObj == nullptr)
		return nullptr;
	// Looked up every time (a few leashed mobs at most): a cached pointer could outlive the
	// holder, which the world deletes when it leaves.
	return worldObj->getEntityByID(leashedToEntityId);
}

void EntityLiving::setLeashedToEntity(Entity *holder, bool sendPacket)
{
	(void)sendPacket; // Java sends Packet39AttachEntity(1, ...) from WorldServer; see top comment.
	isLeashed = true;
	leashedToEntityId = holder != nullptr ? holder->entityId : -1;
	pendingLeash.pending = false;
}

void EntityLiving::clearLeashed(bool sendPacket, bool dropLead)
{
	(void)sendPacket;
	if (!isLeashed)
		return;
	isLeashed = false;
	leashedToEntityId = -1;
	pendingLeash.pending = false;
	if (worldObj != nullptr && !worldObj->multiplayerWorld && dropLead && Item::leash != nullptr)
		dropItem(Item::leash->shiftedIndex, 1);
}

bool EntityLiving::allowLeashing()
{
	// Java 1.6.4: !getLeashed() && !(this instanceof IMob), with overrides returning false in
	// EntityAmbientCreature (bats) and EntityVillager. Those two are checked here instead of in
	// their own files to stay off the files the mob phase edits. EntityHorse overrides this.
	if (getLeashed() || dynamic_cast<const IMob *>(this) != nullptr)
		return false;
	if (isAmbientCreature() || dynamic_cast<const EntityVillager *>(this) != nullptr)
		return false;
	return true;
}

bool EntityLiving::interactFirstLeash(EntityPlayer *player)
{
	// Java 1.6.4 runs interactFirst on the client too (prediction; the server confirms with
	// Packet39). Only on protocol 78 or a translator with leads (1.8+ servers predict it
	// the same way): with a 61 server it would leave a phantom lead.
	if (player == nullptr || worldObj == nullptr || (worldObj->multiplayerWorld && !Packet::hasHorseWire()))
		return false;
	if (getLeashed() && getLeashedToEntity() == player)
	{
		clearLeashed(true, !player->capabilities.isCreativeMode);
		return true;
	}
	ItemStack *held = player->inventory != nullptr ? player->inventory->getCurrentItem() : nullptr;
	if (held == nullptr || Item::leash == nullptr || held->itemID != Item::leash->shiftedIndex || !allowLeashing())
		return false;
	// A tamed animal only takes a lead from its owner.
	EntityTameable *tameable = dynamic_cast<EntityTameable *>(this);
	if (tameable != nullptr && tameable->isTamed() &&
		!String::equalsIgnoreCaseJava(player->username, tameable->getOwnerName()))
		return false;
	setLeashedToEntity(player, true);
	held->stackSize--; // Java decrements even in creative
	return true;
}

void EntityLiving::updateLeashedState()
{
	if (pendingLeash.pending)
		recreateLeash();
	if (isLeashed)
	{
		Entity *holder = getLeashedToEntity();
		if (holder == nullptr || holder->isDead)
			clearLeashed(true, true);
	}
}

void EntityLiving::recreateLeash()
{
	const PendingLeash saved = pendingLeash;
	pendingLeash.pending = false;
	if (!isLeashed)
		return;
	if (saved.hasUUID)
	{
		// Java searches EntityLivingBase within 10 blocks for that UUID. Players first: cheap,
		// and the only holders a lead can have in 1.6.4.
		for (EntityPlayer *player : worldObj->playerEntities)
		{
			if (player != nullptr && !player->isDead && player->hasUniqueID(saved.most, saved.least))
			{
				leashedToEntityId = player->entityId;
				return;
			}
		}
		AxisAlignedBB *box = boundingBox->expand(10.0, 10.0, 10.0);
		const std::vector<Entity *> found = worldObj->getEntitiesWithinAABBExcludingEntity(this, box);
		for (Entity *entity : found)
		{
			if (entity->isLiving() && entity->hasUniqueID(saved.most, saved.least))
			{
				leashedToEntityId = entity->entityId;
				return;
			}
		}
		leashedToEntityId = -1; // not found: updateLeashedState drops the lead, as Java
	}
	else if (saved.hasXYZ)
	{
		EntityLeashKnot *knot = EntityLeashKnot::getKnotForBlock(worldObj, saved.x, saved.y, saved.z);
		if (knot == nullptr)
			knot = EntityLeashKnot::createKnot(worldObj, saved.x, saved.y, saved.z);
		leashedToEntityId = knot != nullptr ? knot->entityId : -1;
	}
	else
	{
		clearLeashed(false, true);
	}
}

void EntityLiving::writeLeashToNBT(NBTTagCompound *nbttagcompound)
{
	nbttagcompound->setBoolean("Leashed", isLeashed);
	if (!isLeashed)
		return;
	Entity *holder = getLeashedToEntity();
	NBTTagCompound *leash = nullptr;
	if (holder != nullptr && holder->isLiving())
	{
		leash = new NBTTagCompound();
		leash->setLong("UUIDMost", holder->getUniqueIDMost());
		leash->setLong("UUIDLeast", holder->getUniqueIDLeast());
	}
	else if (EntityHanging *hanging = dynamic_cast<EntityHanging *>(holder))
	{
		leash = new NBTTagCompound();
		leash->setInteger("X", hanging->xPosition);
		leash->setInteger("Y", hanging->yPosition);
		leash->setInteger("Z", hanging->zPosition);
	}
	else if (holder == nullptr && pendingLeash.pending)
	{
		// Saved before the first tick resolved it (chunk saved right after loading): keep the
		// old tag. Java wrote Leashed without Leash here and lost the lead on the next load.
		leash = new NBTTagCompound();
		if (pendingLeash.hasUUID)
		{
			leash->setLong("UUIDMost", pendingLeash.most);
			leash->setLong("UUIDLeast", pendingLeash.least);
		}
		else if (pendingLeash.hasXYZ)
		{
			leash->setInteger("X", pendingLeash.x);
			leash->setInteger("Y", pendingLeash.y);
			leash->setInteger("Z", pendingLeash.z);
		}
	}
	if (leash != nullptr)
		nbttagcompound->setCompoundTag("Leash", leash);
}

void EntityLiving::readLeashFromNBT(NBTTagCompound *nbttagcompound)
{
	isLeashed = nbttagcompound->getBoolean("Leashed");
	leashedToEntityId = -1;
	pendingLeash = PendingLeash();
	if (isLeashed && nbttagcompound->hasKey("Leash"))
	{
		NBTTagCompound *leash = nbttagcompound->getCompoundTag("Leash");
		pendingLeash.pending = true;
		if (leash->hasKey("UUIDMost") && leash->hasKey("UUIDLeast"))
		{
			pendingLeash.hasUUID = true;
			pendingLeash.most = leash->getLong("UUIDMost");
			pendingLeash.least = leash->getLong("UUIDLeast");
		}
		else if (leash->hasKey("X") && leash->hasKey("Y") && leash->hasKey("Z"))
		{
			pendingLeash.hasXYZ = true;
			pendingLeash.x = leash->getInteger("X");
			pendingLeash.y = leash->getInteger("Y");
			pendingLeash.z = leash->getInteger("Z");
		}
	}
}

float EntityCreature::taskSpeedForJavaMultiplier(float multiplier)
{
	// Java multiplier * movementSpeed; the 1.5.2-style tasks pass the absolute speed, and
	// the attribute's base value is that speed (cow 0.2, wolf 0.3...).
	AttributeInstance *speed = getEntityAttribute(SharedMonsterAttributes::movementSpeed);
	const float base = speed != nullptr ? static_cast<float>(speed->getBaseValue()) : moveSpeed;
	return multiplier * base;
}

void EntityCreature::updateLeashedState()
{
	EntityLiving::updateLeashedState();
	Entity *holder = getLeashedToEntity();
	if (getLeashed() && holder != nullptr && holder->worldObj == worldObj)
	{
		setHomeArea(static_cast<int_t>(holder->posX), static_cast<int_t>(holder->posY), static_cast<int_t>(holder->posZ), 5);
		const float distance = getDistanceToEntity(holder);
		EntityTameable *tameable = dynamic_cast<EntityTameable *>(this);
		if (tameable != nullptr && tameable->isSitting())
		{
			if (distance > 10.0f)
				clearLeashed(true, true);
			return;
		}

		if (!leashTaskAdded)
		{
			if (!leashRestrictionTask)
				leashRestrictionTask.reset(new EntityAIMoveTwardsRestriction(this, taskSpeedForJavaMultiplier(1.0f)));
			tasks.addTask(2, leashRestrictionTask.get(), false);
			if (getNavigator() != nullptr)
				getNavigator()->setAvoidsWater(false);
			leashTaskAdded = true;
		}

		func_142017_o(distance);
		if (distance > 4.0f && getNavigator() != nullptr)
		{
			if (EntityLivingBase *living = EntityLivingBase::asLivingBase(holder))
				getNavigator()->tryMoveToEntityLiving(living, taskSpeedForJavaMultiplier(1.0f));
			else
				getNavigator()->tryMoveToXYZ(holder->posX, holder->boundingBox->minY, holder->posZ, taskSpeedForJavaMultiplier(1.0f));
		}

		if (distance > 6.0f)
		{
			// Java: the lead pulls the mob, harder the more it is stretched.
			const double dx = (holder->posX - posX) / static_cast<double>(distance);
			const double dy = (holder->posY - posY) / static_cast<double>(distance);
			const double dz = (holder->posZ - posZ) / static_cast<double>(distance);
			motionX += dx * std::fabs(dx) * 0.4;
			motionY += dy * std::fabs(dy) * 0.4;
			motionZ += dz * std::fabs(dz) * 0.4;
		}

		if (distance > 10.0f)
			clearLeashed(true, true); // the lead snaps and drops
	}
	else if (!getLeashed() && leashTaskAdded)
	{
		leashTaskAdded = false;
		tasks.removeTask(leashRestrictionTask.get());
		if (getNavigator() != nullptr)
			getNavigator()->setAvoidsWater(true);
		detachHome();
	}
}
