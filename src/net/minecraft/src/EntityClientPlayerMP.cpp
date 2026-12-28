#include "EntityClientPlayerMP.h"
#include "platform/Log.h"
#include "mods/adminmode/AdminHooks.h"

#include "AxisAlignedBB.h"
#include "client/Minecraft.h"
#include "Container.h"
#include "DamageSource.h"
#include "EntityBoat.h"
#include "EntityHorse.h"
#include "EntityItem.h"
#include "GuiIngame.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "MathHelper.h"
#include "NetClientHandler.h"
#include "Packet10Flying.h"
#include "Packet101CloseWindow.h"
#include "Packet11PlayerPosition.h"
#include "Packet12PlayerLook.h"
#include "Packet13PlayerLookMove.h"
#include "Packet14BlockDig.h"
#include "Packet18Animation.h"
#include "Packet19EntityAction.h"
#include "Packet27PlayerInput.h"
#include "MovementInput.h"
#include "Packet202PlayerAbilities.h"
#include "Packet205ClientCommand.h"
#include "Packet3Chat.h"
#include "Packet9Respawn.h"
#include "StatBase.h"
#include "World.h"
#include "WorldType.h"
#include "WorldInfo.h"
#include "java/String.h"

EntityClientPlayerMP::EntityClientPlayerMP(Minecraft *minecraft, World *world, Session *session, NetClientHandler *netclienthandler)
	: EntityPlayerSP(minecraft, world, session, 0)
	, sendQueue(netclienthandler)
	, field_9380_bx(0)
	, field_21093_bH(false)
	, oldPosX(0.0)
	, field_9378_bz(0.0)
	, oldPosY(0.0)
	, oldPosZ(0.0)
	, oldRotationYaw(0.0f)
	, oldRotationPitch(0.0f)
	, field_9382_bF(false)
	, wasSprinting(false)
	, wasSneaking(false)
	, field_12242_bI(0)
	, motionUpdatesSentSinceWorldTick(false)
{
}

bool EntityClientPlayerMP::attackEntityFrom(Entity *, float)
{
	return false;
}

bool EntityClientPlayerMP::attackEntityFrom(const DamageSource &, float)
{
	return false;
}

void EntityClientPlayerMP::heal(float)
{
}

void EntityClientPlayerMP::onUpdate()
{
	if (worldObj->blockExists(MathHelper::floor_double(posX), 0, MathHelper::floor_double(posZ)))
		EntityPlayerSP::onUpdate();

	sendMotionUpdates();
}

void EntityClientPlayerMP::sendMotionUpdates()
{
	// Java 1.7.10 onUpdate: nothing goes up while the player's own chunk has not arrived.
	// Freecam moves only the camera, so its place says nothing about the body's chunk.
	if (Packet::isJava17() && !AdminHooks::onFor(AdminHooks::Freecam, this) &&
	    !worldObj->blockExists(MathHelper::floor_double(posX), 0, MathHelper::floor_double(posZ)))
	{
		motionUpdatesSentSinceWorldTick = true;
		return;
	}
	// Admin Killaura/Scaffold (Wurst RotationFaker): the look at the target goes only in
	// this movement packet; the camera keeps the real look. postMotion then sends the hit
	// or the placement, so the server sees the look first and the action right after.
	float fakeYaw = 0.0f, fakePitch = 0.0f;
	if (AdminHooks::g_any && AdminHooks::fakeRotation(this, fakeYaw, fakePitch))
	{
		const float realYaw = rotationYaw, realPitch = rotationPitch;
		rotationYaw = fakeYaw;
		rotationPitch = fakePitch;
		sendMotionUpdatesInner();
		rotationYaw = realYaw;
		rotationPitch = realPitch;
	}
	else
		sendMotionUpdatesInner();
	if (AdminHooks::g_any)
	{
		// Admin NoFall (Wurst): a separate on-ground status once the fall gets dangerous.
		// Lying about onGround inside every airborne movement packet was easy to flag.
		if (AdminHooks::noFallStatusPacket(this))
			sendQueue->addToSendQueue(new Packet10Flying(true));
		AdminHooks::postMotion(this);
	}
}

void EntityClientPlayerMP::sendMotionUpdatesInner()
{
	motionUpdatesSentSinceWorldTick = true;
	// Java 1.6.4 EntityClientPlayerMP.onUpdate (protocol 78): while riding, only the look
	// and the raw inputs go up. The server moves the horse/pig/boat/minecart from them and
	// dismounts on sneak; no position packets and no sprint/sneak actions are sent.
	// Translators that deliver horses (Packet::hasHorseWire) get the same packets: 1.8+
	// servers read Steer Vehicle like the 1.6.4 server reads Packet27.
	if (Packet::hasHorseWire() && ridingEntity != nullptr)
	{
		sendQueue->addToSendQueue(new Packet12PlayerLook(rotationYaw, rotationPitch, onGround));
		const bool jump = movementInput != nullptr && movementInput->jump;
		const bool sneak = movementInput != nullptr && movementInput->sneak;
		Packet27PlayerInput *input = new Packet27PlayerInput(moveStrafing, moveForward, jump, sneak);
		// 1.9+ server: it no longer moves a mount ridden by a player; the vanilla client
		// simulates horses and boats and sends Vehicle Move. This client simulates them
		// too (EntityHorse::moveEntityWithHeading, EntityBoat already does), and the
		// translator turns this position into Vehicle Move.
		if (Packet::clientDrivesVehicle() &&
		    (dynamic_cast<EntityHorse *>(ridingEntity) != nullptr || dynamic_cast<EntityBoat *>(ridingEntity) != nullptr))
		{
			input->hasVehiclePos = true;
			input->vehicleX = ridingEntity->posX;
			input->vehicleY = ridingEntity->boundingBox != nullptr ? ridingEntity->boundingBox->minY : ridingEntity->posY;
			input->vehicleZ = ridingEntity->posZ;
			// The boat keeps the 1.6.4 yaw; Vehicle Move wants the 1.9+ one (EntityBoat.h).
			input->vehicleYaw = dynamic_cast<EntityBoat *>(ridingEntity) != nullptr
				? EntityBoat::modernYawFromLegacy(ridingEntity->rotationYaw)
				: ridingEntity->rotationYaw;
			input->vehiclePitch = ridingEntity->rotationPitch;
			input->vehicleOnGround = ridingEntity->onGround;
		}
		sendQueue->addToSendQueue(input);
		// Logged on change only: a stuck sneak here would throw the player off every mount.
		static int s_lastInputBits = -1;
		const int bits = (jump ? 1 : 0) | (sneak ? 2 : 0);
		if (bits != s_lastInputBits)
		{
			s_lastInputBits = bits;
			MC_LOG_INFO("net.ride", "PlayerInput jump=%d sneak=%d vehicle=%d\n", jump ? 1 : 0, sneak ? 1 : 0,
			            static_cast<int>(ridingEntity->entityId));
		}
		return;
	}
	if (field_9380_bx++ == 20)
	{
		sendInventoryChanged();
		field_9380_bx = 0;
	}
	const bool sprinting = isSprinting();
	if (sprinting != wasSprinting)
	{
		sendQueue->addToSendQueue(new Packet19EntityAction(this, sprinting ? 4 : 5));
		wasSprinting = sprinting;
	}

	const bool sneaking = isSneaking();
	if (sneaking != wasSneaking)
	{
		sendQueue->addToSendQueue(new Packet19EntityAction(this, sneaking ? 1 : 2));
		wasSneaking = sneaking;
	}
	// Admin mode Freecam: the body stays where it was for the server (no rubber-band
	// when the camera goes through blocks); only a keep-alive flying packet.
	if (AdminHooks::onFor(AdminHooks::Freecam, this))
	{
		sendQueue->addToSendQueue(new Packet10Flying(true));
		return;
	}
	// NoFall no longer forces onGround here: see noFallStatusPacket in sendMotionUpdates.
	const bool onGround = this->onGround;
	// Admin AntiKick "Meteor packet": the server sees a small drop in this packet only.
	bool antiKickForce = false;
	const double antiKickDy = AdminHooks::g_any ? AdminHooks::antiKickPacketY(this, antiKickForce) : 0.0;
	if (antiKickForce)
		field_12242_bI = 20;
	double d = posX - oldPosX;
	double d1 = boundingBox->minY - field_9378_bz;
	double d2 = posY - oldPosY;
	double d3 = posZ - oldPosZ;
	double d4 = rotationYaw - oldRotationYaw;
	double d5 = rotationPitch - oldRotationPitch;
	// Java 1.3+ also resends the position after 20 idle ticks. Without it a server that
	// lost our echo of its Packet13 (seen after respawning on vanilla 1.6.4) keeps
	// ignoring the player - no item pickup, no ticking - until we happen to move.
	bool flag1 = d1 != 0.0 || d2 != 0.0 || d != 0.0 || d3 != 0.0 || field_12242_bI >= 20;
	bool flag2 = d4 != 0.0 || d5 != 0.0;
	// Java 1.7.10: the position goes up only once the player is 0.03 blocks away from the last
	// one sent (it adds up, nothing is lost) or every 20 ticks, whatever was sent in between.
	const bool java17 = Packet::isJava17();
	if (java17)
		flag1 = d * d + d1 * d1 + d3 * d3 > 9.0E-4 || field_12242_bI >= 20;
	const int_t ticksSinceMove = field_12242_bI;
	if (ridingEntity != nullptr)
	{
		if (flag2)
			sendQueue->addToSendQueue(new Packet11PlayerPosition(motionX, -999.0, -999.0, motionZ, onGround));
		else
			sendQueue->addToSendQueue(new Packet13PlayerLookMove(motionX, -999.0, -999.0, motionZ, rotationYaw, rotationPitch, onGround));
		flag1 = false;
	}
	else if (flag1 && flag2)
	{
		sendQueue->addToSendQueue(new Packet13PlayerLookMove(posX, boundingBox->minY + antiKickDy, posY + antiKickDy, posZ, rotationYaw, rotationPitch, onGround));
		field_12242_bI = 0;
	}
	else if (flag1)
	{
		sendQueue->addToSendQueue(new Packet11PlayerPosition(posX, boundingBox->minY + antiKickDy, posY + antiKickDy, posZ, onGround));
		field_12242_bI = 0;
	}
	else if (flag2)
	{
		sendQueue->addToSendQueue(new Packet12PlayerLook(rotationYaw, rotationPitch, onGround));
		field_12242_bI = 0;
	}
	else
	{
		sendQueue->addToSendQueue(new Packet10Flying(onGround));
		if (field_9382_bF != onGround || field_12242_bI > 200)
			field_12242_bI = 0;
		else
			field_12242_bI++;
	}
	if (java17)
		field_12242_bI = flag1 ? 0 : ticksSinceMove + 1;
	field_9382_bF = onGround;
	if (flag1)
	{
		oldPosX = posX;
		field_9378_bz = boundingBox->minY;
		oldPosY = posY;
		oldPosZ = posZ;
	}
	if (flag2)
	{
		oldRotationYaw = rotationYaw;
		oldRotationPitch = rotationPitch;
	}
}

void EntityClientPlayerMP::flushMotionUpdatesForWorldTick()
{
	if (!motionUpdatesSentSinceWorldTick)
		sendMotionUpdates();

	motionUpdatesSentSinceWorldTick = false;
}

// Java 1.6.4 EntityClientPlayerMP.func_110318_g: release of the charged horse jump. The
// server applies it (EntityHorse.setJumpPower); protocol 61 has no field for it.
void EntityClientPlayerMP::func_110318_g()
{
	if (!Packet::hasHorseWire())
		return;
	const int_t power = static_cast<int_t>(getHorseJumpPower() * 100.0f);
	sendQueue->addToSendQueue(new Packet19EntityAction(this, 6, power));
	// A 1.9+ server leaves the jump to the client that drives the horse (Java 1.9+
	// EntityPlayerSP also calls setJumpPower locally); the packet only tells the server.
	if (Packet::clientDrivesVehicle())
		if (EntityHorse *horse = dynamic_cast<EntityHorse *>(ridingEntity))
			horse->setJumpPower(power);
}

// Java 1.6.4 EntityClientPlayerMP.func_110322_i: ask the server for the horse inventory; it
// answers with Packet100 type 11.
void EntityClientPlayerMP::func_110322_i()
{
	if (Packet::hasHorseWire())
		sendQueue->addToSendQueue(new Packet19EntityAction(this, 7));
}

void EntityClientPlayerMP::dropCurrentItem()
{
	(void)dropOneItem();
}

EntityItem *EntityClientPlayerMP::dropOneItem()
{
	// Java 1.6.4 only sent the packet and waited for the server's SetSlot.
	// Since 1.17 the server assumes the client already took the item out
	// (ServerPlayer.drop calls containerMenu.setRemoteSlot) and sends nothing
	// back, so on a 1.20.1 server the dropped item stayed in our hotbar
	// (user 17-12). Taking it out here, as the modern LocalPlayer.drop does,
	// is harmless on older servers: they still answer with the real slot.
	// The native 1.7.10 connection does as Java: the server's SetSlot takes it out.
	if (inventory != nullptr && !Packet::isJava17())
		delete inventory->decrStackSize(inventory->currentItem, 1);
	if (sendQueue != nullptr)
		sendQueue->addToSendQueue(new Packet14BlockDig(4, 0, 0, 0, 0));
	return nullptr;
}

void EntityClientPlayerMP::joinEntityItemWithWorld(EntityItem *entityitem)
{
	// The multiplayer client never inserts authoritative item drops locally.
	// Java lets the temporary object fall out of scope; C++ must release it.
	delete entityitem;
}

void EntityClientPlayerMP::sendInventoryChanged()
{
}

void EntityClientPlayerMP::sendChatMessage(const std::string &s)
{
	if (mc != nullptr && mc->ingameGUI != nullptr)
	{
		std::vector<std::string> &history = mc->ingameGUI->getSentMessages();
		if (history.empty() || history.back() != s)
			history.push_back(s);
	}
	sendQueue->addToSendQueue(new Packet3Chat(s));
}

void EntityClientPlayerMP::swingItem()
{
	EntityPlayerSP::swingItem();
	sendQueue->addToSendQueue(new Packet18Animation(this, 1));
}

void EntityClientPlayerMP::respawnPlayer()
{
	// Java 1.5.2 (proto 61, EntityClientPlayerMP.java:181): respawn request is Packet205ClientCommand(1).
	sendQueue->addToSendQueue(new Packet205ClientCommand(1));
}

void EntityClientPlayerMP::damageEntity(float i)
{
	damageEntity(DamageSource::generic, i);
}

void EntityClientPlayerMP::damageEntity(const DamageSource &, float damage)
{
	EntityLivingBase::setHealth(getHealth() - damage);
}

void EntityClientPlayerMP::closeScreen()
{
	sendQueue->addToSendQueue(new Packet101CloseWindow(craftingInventory->windowId));
	ItemStack *cursorStack = inventory->getItemStack();
	inventory->setItemStack(nullptr);
	delete cursorStack;
	EntityPlayerSP::closeScreen();
}

void EntityClientPlayerMP::setPlayerSPHealth(float hp)
{
	if (field_21093_bH)
		EntityPlayerSP::setPlayerSPHealth(hp);
	else
	{
		EntityLivingBase::setHealth(hp);
		field_21093_bH = true;
	}
}

void EntityClientPlayerMP::addStat(StatBase *statbase, int_t i)
{
	// Release 1.2.5 keeps independent stats client-authoritative. Server-owned
	// stats arrive through Packet200 and use incrementStat().
	if (statbase != nullptr && statbase->independent)
		EntityPlayerSP::addStat(statbase, i);
}

void EntityClientPlayerMP::incrementStat(StatBase *statbase, int_t i)
{
	if (statbase != nullptr && !statbase->independent)
		EntityPlayerSP::addStat(statbase, i);
}

void EntityClientPlayerMP::addServerStatistic(StatBase *statbase, int_t i)
{
	incrementStat(statbase, i);
}

void EntityClientPlayerMP::func_50009_aI()
{
	if (sendQueue != nullptr)
		sendQueue->addToSendQueue(new Packet202PlayerAbilities(&capabilities));
}
