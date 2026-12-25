#include "EntityBoat.h"
#include "DamageSource.h"
#include "DataWatcher.h"
#include "java/Math.h"
#include "java/Arithmetic.h"

#include <cmath>
#include <vector>

#include "AxisAlignedBB.h"
#include "Block.h"
#include "BlockFluid.h"
#include "BlockLilyPad.h"
#include "EntityAnimal.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "EntityWaterMob.h"
#include "Item.h"
#include "MathHelper.h"
#include "NBTTagCompound.h"
#include "Packet.h"
#include "World.h"
#include "Material.h"

namespace
{
// Java 1.16.5 Mth.ceil.
int_t ceilInt(double d)
{
	const int_t i = (int_t)d;
	return d > (double)i ? i + 1 : i;
}

// Java 1.16.5 Mth.clampedLerp.
double clampedLerp(double from, double to, double t)
{
	if (t < 0.0)
		return from;
	if (t > 1.0)
		return to;
	return from + (to - from) * t;
}

// Java 1.16.5 FluidState.getHeight for water, read from this 1.6.4 world:
// 1.0 with more water above, else amount / 9 (a 1.6.4 source has meta 0 and
// BlockFluid::getFluidHeightPercent(0) = 1/9, so 1 - that = 8/9, the same as
// the 1.16.5 source amount 8). Returns -1 when the block is not water.
float waterHeight(World *world, int_t x, int_t y, int_t z, bool *isSource)
{
	if (world->getBlockMaterial(x, y, z) != Material::water)
		return -1.0f;
	const int_t meta = world->getBlockMetadata(x, y, z);
	if (isSource != nullptr)
		*isSource = meta == 0;
	if (world->getBlockMaterial(x, y + 1, z) == Material::water)
		return 1.0f;
	return 1.0f - BlockFluid::getFluidHeightPercent(meta);
}

// Java 1.16.5 Boat: the boat is 1.375 wide; a mob must be narrower to get in
// (Boat.tick: getBbWidth() < this.getBbWidth()). The port keeps the 1.6.4
// 1.5 x 0.6 box (1.6.4 servers collide with it), so the width rule uses Java's.
constexpr float kJavaBoatWidth = 1.375f;
constexpr float kPi = 3.1415927f;
}

EntityBoat::EntityBoat(World *world)
	: Entity(world)
{
	ensureEntityInit();
	boatTicks = 0;
	boatX = 0.0;
	boatY = 0.0;
	boatZ = 0.0;
	boatYaw = 0.0;
	boatPitch = 0.0;
	velocityX = 0.0;
	velocityY = 0.0;
	velocityZ = 0.0;
	preventEntitySpawning = true;
	setSize(1.5f, 0.6f);
	yOffset = height / 2.0f;
}

EntityBoat::EntityBoat(World *world, double d, double d1, double d2)
	: Entity(world)
{
	ensureEntityInit();
	boatTicks = 0;
	boatX = 0.0;
	boatY = 0.0;
	boatZ = 0.0;
	boatYaw = 0.0;
	boatPitch = 0.0;
	velocityX = 0.0;
	velocityY = 0.0;
	velocityZ = 0.0;
	preventEntitySpawning = true;
	setSize(1.5f, 0.6f);
	yOffset = height / 2.0f;
	setPosition(d, d1 + (double)yOffset, d2);
	motionX = 0.0;
	motionY = 0.0;
	motionZ = 0.0;
	prevPosX = d;
	prevPosY = d1;
	prevPosZ = d2;
}

void EntityBoat::entityInit()
{
	dataWatcher->addObject(17, int_t(0));
	dataWatcher->addObject(18, int_t(1));
	dataWatcher->addObject(19, int_t(0));
}

int_t EntityBoat::getForwardDirection() const
{
	return dataWatcher->getWatchableObjectInt(18);
}

void EntityBoat::setForwardDirection(int_t value)
{
	dataWatcher->updateObject(18, value);
}

int_t EntityBoat::getTimeSinceHit() const
{
	return dataWatcher->getWatchableObjectInt(17);
}

void EntityBoat::setTimeSinceHit(int_t value)
{
	dataWatcher->updateObject(17, value);
}

int_t EntityBoat::getDamageTaken() const
{
	return dataWatcher->getWatchableObjectInt(19);
}

void EntityBoat::setDamageTaken(int_t value)
{
	dataWatcher->updateObject(19, value);
}

AxisAlignedBB *EntityBoat::getCollisionBox(Entity *entity)
{
	return entity->boundingBox;
}

bool EntityBoat::canBeCollidedWith()
{
	return !isDead;
}

bool EntityBoat::usesModernPhysics() const
{
	return !worldObj->multiplayerWorld || Packet::clientDrivesVehicle();
}

bool EntityBoat::isControlledByLocalInstance() const
{
	// Java 1.16.5 Entity.isControlledByLocalInstance: the local player's boat on
	// a client, any other on the server. This world is both in single player.
	if (!worldObj->multiplayerWorld)
		return true;
	return !interpolateFromServer;
}

void EntityBoat::ejectPassengers()
{
	if (secondPassenger != nullptr)
		secondPassenger->mountEntity(nullptr);
	if (riddenByEntity != nullptr)
		riddenByEntity->mountEntity(nullptr);
}

// Java 1.16.5 Boat.hurt: breaking it by hand drops the boat item (as 1.6.4 did
// too; the port dropped planks and sticks, a Beta leftover), a creative player
// breaks it at once without a drop.
bool EntityBoat::attackEntityFrom(Entity *entity, float i)
{
	if (!worldObj->multiplayerWorld && !isDead)
	{
		setForwardDirection(-getForwardDirection());
		setTimeSinceHit(10);
		setDamageTaken(JavaArithmetic::intAdd(getDamageTaken(), JavaArithmetic::intMul(i, 10)));
		setBeenAttacked();
		EntityPlayer *player = (entity != nullptr && entity->isPlayer()) ? static_cast<EntityPlayer *>(entity) : nullptr;
		const bool creative = player != nullptr && player->capabilities.isCreativeMode;
		if (creative || getDamageTaken() > 40)
		{
			ejectPassengers();
			if (!creative)
			{
				dropItemWithOffset(Item::boat->shiftedIndex, 1, 0.0f);
			}
			setEntityDead();
		}
		return true;
	}
	return true;
}

bool EntityBoat::attackEntityFrom(const DamageSource &source, float damage)
{
	return attackEntityFrom(source.getEntity(), damage);
}

void EntityBoat::performHurtAnimation()
{
	setForwardDirection(-getForwardDirection());
	setTimeSinceHit(10);
	setDamageTaken(JavaArithmetic::intMul(getDamageTaken(), 11));
}

void EntityBoat::setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i)
{
	// A 1.9+ server (through the translator) sends the modern boat yaw.
	if (worldObj->multiplayerWorld && Packet::clientDrivesVehicle())
	{
		f = legacyYawFromModern(f);
	}
	// Java 1.6.4 EntityBoat.java:108-128.
	if (interpolateFromServer)
	{
		boatTicks = i + 5;
	}
	else
	{
		// This client drives the boat: small server corrections are ignored
		// so its own prediction does not stutter; a real jump (> 1 block,
		// e.g. the server stopped it) snaps over 3 ticks.
		const double dx = d - posX;
		const double dy = d1 - posY;
		const double dz = d2 - posZ;
		if (!(dx * dx + dy * dy + dz * dz > 1.0))
		{
			return;
		}
		boatTicks = 3;
	}
	boatX = d;
	boatY = d1;
	boatZ = d2;
	boatYaw = (double)f;
	boatPitch = (double)f1;
	motionX = velocityX;
	motionY = velocityY;
	motionZ = velocityZ;
}

void EntityBoat::setVelocity(double d, double d1, double d2)
{
	velocityX = motionX = d;
	velocityY = motionY = d1;
	velocityZ = motionZ = d2;
}

void EntityBoat::onUpdate()
{
	if (worldObj->multiplayerWorld)
	{
		// Java 1.6.4 NetClientHandler.handleAttachEntity:620-631: the local
		// player (or split screen player 2, also an EntityPlayerSP) boarding
		// switches to prediction, any other rider back to interpolation. That is
		// also what makes the boat move on 1.9+ servers through the translator,
		// which no longer move a boat ridden by a player and wait for this
		// client's position (EntityClientPlayerMP sends it as Vehicle Move).
		// An empty boat goes back to the server's position too: otherwise, after
		// getting out, it would keep ignoring small corrections and drift.
		interpolateFromServer = riddenByEntity == nullptr ||
			dynamic_cast<EntityPlayerSP *>(riddenByEntity) == nullptr;
	}
	// Java 1.16.5 passenger list: the back passenger moves to the front when the
	// driver leaves (detachRider does it; this catches a driver that died).
	if (riddenByEntity == nullptr && secondPassenger != nullptr)
	{
		riddenByEntity = secondPassenger;
		secondPassenger = nullptr;
	}
	if (usesModernPhysics())
	{
		onUpdateModern();
	}
	else
	{
		onUpdateLegacy();
	}
}

// ---------------------------------------------------------------------------
// Java 1.16.5 Boat (mcp-diff/src1165c/net/minecraft/world/entity/vehicle/Boat.java)
// ---------------------------------------------------------------------------

void EntityBoat::setBottomY(double y)
{
	// Java's getY() is the bottom of the box; this engine's posY sits yOffset above it.
	setPosition(posX, y + (double)yOffset - (double)ySize, posZ);
}

void EntityBoat::onUpdateModern()
{
	// Boat.tick
	oldStatus = status;
	status = getStatus();
	if (status != Status::UnderWater && status != Status::UnderFlowingWater)
	{
		outOfControlTicks = 0.0f;
	}
	else
	{
		outOfControlTicks++;
	}
	if (!worldObj->multiplayerWorld && outOfControlTicks >= 60.0f)
	{
		ejectPassengers();
	}
	if (getTimeSinceHit() > 0)
	{
		setTimeSinceHit(getTimeSinceHit() - 1);
	}
	if (getDamageTaken() > 0)
	{
		setDamageTaken(getDamageTaken() - 1);
	}
	Entity::onUpdate();
	prevPosX = posX;
	prevPosY = posY;
	prevPosZ = posZ;
	if (isControlledByLocalInstance())
	{
		if (riddenByEntity == nullptr || !riddenByEntity->isPlayer())
		{
			paddleLeft = false;
			paddleRight = false;
		}
		floatBoat();
		controlBoat();
		moveEntity(motionX, motionY, motionZ);
	}
	else
	{
		// Boat.tickLerp on a client that does not drive it.
		interpolateFromServerTick();
		paddleLeft = false;
		paddleRight = false;
	}
	tickPaddles();
	// Boat.tick pushes and boards entities on the server only (the pick-up
	// needs !isClientSide); a server's client just takes the passenger list.
	if (!worldObj->multiplayerWorld)
	{
		pushOrPickUpEntities();
		if (riddenByEntity != nullptr && riddenByEntity->isDead)
		{
			detachRider(riddenByEntity);
		}
	}
}

void EntityBoat::interpolateFromServerTick()
{
	// Java 1.6.4 EntityBoat.java:203-235, the same interpolation the legacy path uses.
	if (boatTicks > 0)
	{
		double d1 = posX + (boatX - posX) / (double)boatTicks;
		double d2 = posY + (boatY - posY) / (double)boatTicks;
		double d3 = posZ + (boatZ - posZ) / (double)boatTicks;
		double d4;
		for (d4 = boatYaw - (double)rotationYaw; d4 < -180.0; d4 += 360.0) {}
		for (; d4 >= 180.0; d4 -= 360.0) {}
		rotationYaw = (float)((double)rotationYaw + d4 / (double)boatTicks);
		rotationPitch = (float)((double)rotationPitch + (boatPitch - (double)rotationPitch) / (double)boatTicks);
		boatTicks--;
		setPosition(d1, d2, d3);
		setRotation(rotationYaw, rotationPitch);
	}
	else
	{
		double d1 = posX + motionX;
		double d2 = posY + motionY;
		double d3 = posZ + motionZ;
		setPosition(d1, d2, d3);
		if (onGround)
		{
			motionX *= 0.5;
			motionY *= 0.5;
			motionZ *= 0.5;
		}
		motionX *= 0.99000000953674316;
		motionY *= 0.94999998807907104;
		motionZ *= 0.99000000953674316;
	}
}

void EntityBoat::tickPaddles()
{
	// Boat.tick paddle loop (the paddle sounds are not in the 1.6.4 data).
	for (int_t side = 0; side <= 1; side++)
	{
		const bool rowing = (side == 0 ? paddleLeft : paddleRight) && riddenByEntity != nullptr;
		if (rowing)
		{
			paddlePositions[side] = (float)((double)paddlePositions[side] + (double)(kPi / 8.0f));
		}
		else
		{
			paddlePositions[side] = 0.0f;
		}
	}
}

float EntityBoat::getRowingTime(int_t side, float partialTicks) const
{
	const bool rowing = (side == 0 ? paddleLeft : paddleRight) && riddenByEntity != nullptr;
	if (!rowing)
		return 0.0f;
	return (float)clampedLerp((double)paddlePositions[side] - (double)(kPi / 8.0f),
	                          (double)paddlePositions[side], (double)partialTicks);
}

bool EntityBoat::isBoatUnderWater() const
{
	return status == Status::UnderWater || status == Status::UnderFlowingWater;
}

EntityBoat::Status EntityBoat::getStatus()
{
	Status under = Status::InAir;
	if (isUnderwater(under))
	{
		waterLevel = boundingBox->maxY;
		return under;
	}
	if (checkInWater())
	{
		return Status::InWater;
	}
	const float friction = getGroundFriction();
	if (friction > 0.0f)
	{
		landFriction = friction;
		return Status::OnLand;
	}
	return Status::InAir;
}

float EntityBoat::getWaterLevelAbove()
{
	const int_t x0 = MathHelper::floor_double(boundingBox->minX);
	const int_t x1 = ceilInt(boundingBox->maxX);
	const int_t y0 = MathHelper::floor_double(boundingBox->maxY);
	const int_t y1 = ceilInt(boundingBox->maxY - lastYd);
	const int_t z0 = MathHelper::floor_double(boundingBox->minZ);
	const int_t z1 = ceilInt(boundingBox->maxZ);
	for (int_t y = y0; y < y1; y++)
	{
		float level = 0.0f;
		bool full = false;
		for (int_t x = x0; x < x1 && !full; x++)
		{
			for (int_t z = z0; z < z1; z++)
			{
				const float h = waterHeight(worldObj, x, y, z, nullptr);
				if (h > level)
				{
					level = h;
				}
				if (level >= 1.0f)
				{
					full = true;
					break;
				}
			}
		}
		if (!full && level < 1.0f)
		{
			return (float)y + level;
		}
	}
	return (float)(y1 + 1);
}

float EntityBoat::getGroundFriction()
{
	AxisAlignedBB *thin = AxisAlignedBB::getBoundingBoxFromPool(boundingBox->minX, boundingBox->minY - 0.001,
		boundingBox->minZ, boundingBox->maxX, boundingBox->minY, boundingBox->maxZ);
	const int_t xa = MathHelper::floor_double(thin->minX) - 1;
	const int_t xb = ceilInt(thin->maxX) + 1;
	const int_t ya = MathHelper::floor_double(thin->minY) - 1;
	const int_t yb = ceilInt(thin->maxY) + 1;
	const int_t za = MathHelper::floor_double(thin->minZ) - 1;
	const int_t zb = ceilInt(thin->maxZ) + 1;
	float friction = 0.0f;
	int_t count = 0;
	std::vector<AxisAlignedBB *> boxes;
	for (int_t x = xa; x < xb; x++)
	{
		for (int_t z = za; z < zb; z++)
		{
			const int_t edges = ((x != xa && x != xb - 1) ? 0 : 1) + ((z != za && z != zb - 1) ? 0 : 1);
			if (edges == 2)
				continue;
			for (int_t y = ya; y < yb; y++)
			{
				if (edges > 0 && (y == ya || y == yb - 1))
					continue;
				const int_t id = worldObj->getBlockId(x, y, z);
				if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE)
					continue;
				Block *block = Block::blocksList[id];
				if (block == nullptr || id == Block::waterlily->blockID)
					continue;
				boxes.clear();
				block->getCollidingBoundingBoxes(worldObj, x, y, z, thin, boxes);
				if (!boxes.empty())
				{
					friction += block->slipperiness;
					count++;
				}
			}
		}
	}
	// Java divides 0 by 0 here (NaN, which then counts as in the air).
	return count > 0 ? friction / (float)count : 0.0f;
}

bool EntityBoat::checkInWater()
{
	const int_t x0 = MathHelper::floor_double(boundingBox->minX);
	const int_t x1 = ceilInt(boundingBox->maxX);
	const int_t y0 = MathHelper::floor_double(boundingBox->minY);
	const int_t y1 = ceilInt(boundingBox->minY + 0.001);
	const int_t z0 = MathHelper::floor_double(boundingBox->minZ);
	const int_t z1 = ceilInt(boundingBox->maxZ);
	bool inWater = false;
	waterLevel = 4.9E-324; // Java Double.MIN_VALUE
	for (int_t x = x0; x < x1; x++)
	{
		for (int_t y = y0; y < y1; y++)
		{
			for (int_t z = z0; z < z1; z++)
			{
				const float h = waterHeight(worldObj, x, y, z, nullptr);
				if (h >= 0.0f)
				{
					const float level = (float)y + h;
					if ((double)level > waterLevel)
					{
						waterLevel = (double)level;
					}
					inWater |= boundingBox->minY < (double)level;
				}
			}
		}
	}
	return inWater;
}

bool EntityBoat::isUnderwater(Status &out)
{
	const double top = boundingBox->maxY + 0.001;
	const int_t x0 = MathHelper::floor_double(boundingBox->minX);
	const int_t x1 = ceilInt(boundingBox->maxX);
	const int_t y0 = MathHelper::floor_double(boundingBox->maxY);
	const int_t y1 = ceilInt(top);
	const int_t z0 = MathHelper::floor_double(boundingBox->minZ);
	const int_t z1 = ceilInt(boundingBox->maxZ);
	bool under = false;
	for (int_t x = x0; x < x1; x++)
	{
		for (int_t y = y0; y < y1; y++)
		{
			for (int_t z = z0; z < z1; z++)
			{
				bool source = false;
				const float h = waterHeight(worldObj, x, y, z, &source);
				if (h >= 0.0f && top < (double)((float)y + h))
				{
					if (!source)
					{
						out = Status::UnderFlowingWater;
						return true;
					}
					under = true;
				}
			}
		}
	}
	if (under)
	{
		out = Status::UnderWater;
	}
	return under;
}

void EntityBoat::floatBoat()
{
	double gravity = -0.03999999910593033; // -0.04F
	double buoyancy = 0.0;
	invFriction = 0.05f;
	const double bbHeight = (double)height;
	if (oldStatus == Status::InAir && status != Status::InAir && status != Status::OnLand)
	{
		waterLevel = boundingBox->minY + bbHeight;
		setBottomY((double)(getWaterLevelAbove() - height) + 0.101);
		motionY = 0.0;
		lastYd = 0.0;
		status = Status::InWater;
		return;
	}
	if (status == Status::InWater)
	{
		buoyancy = (waterLevel - boundingBox->minY) / bbHeight;
		invFriction = 0.9f;
	}
	else if (status == Status::UnderFlowingWater)
	{
		gravity = -7.0E-4;
		invFriction = 0.9f;
	}
	else if (status == Status::UnderWater)
	{
		buoyancy = 0.009999999776482582; // 0.01F
		invFriction = 0.45f;
	}
	else if (status == Status::InAir)
	{
		invFriction = 0.9f;
	}
	else if (status == Status::OnLand)
	{
		invFriction = landFriction;
		if (riddenByEntity != nullptr && riddenByEntity->isPlayer())
		{
			landFriction /= 2.0f;
		}
	}
	motionX *= (double)invFriction;
	motionY += gravity;
	motionZ *= (double)invFriction;
	deltaRotation *= invFriction;
	if (buoyancy > 0.0)
	{
		motionY = (motionY + buoyancy * 0.06153846016296973) * 0.75;
	}
}

void EntityBoat::controlBoat()
{
	// Boat.controlBoat runs on the driving client only (LocalPlayer.rideTick
	// hands it the keys). In this engine any player driving is local in single
	// player, and on a server isControlledByLocalInstance already checked it
	// is ours. moveStrafing > 0 is left, as in Java's Input.leftImpulse.
	inputLeft = inputRight = inputUp = inputDown = false;
	if (riddenByEntity == nullptr)
	{
		return;
	}
	if (EntityLivingBase *rider = dynamic_cast<EntityLivingBase *>(riddenByEntity))
	{
		if (rider->isPlayer())
		{
			// The pad stick is analog: Java's keys are on/off, so a quarter of the way counts.
			inputUp = rider->moveForward > 0.25f;
			inputDown = rider->moveForward < -0.25f;
			inputLeft = rider->moveStrafing > 0.25f;
			inputRight = rider->moveStrafing < -0.25f;
		}
	}
	float force = 0.0f;
	if (inputLeft)
	{
		deltaRotation--;
	}
	if (inputRight)
	{
		deltaRotation++;
	}
	if (inputRight != inputLeft && !inputUp && !inputDown)
	{
		force += 0.005f;
	}
	rotationYaw += deltaRotation;
	if (inputUp)
	{
		force += 0.04f;
	}
	if (inputDown)
	{
		force -= 0.005f;
	}
	const float yawRadians = modernYawFromLegacy(rotationYaw) * (kPi / 180.0f);
	motionX += (double)(MathHelper::sin(-yawRadians) * force);
	motionZ += (double)(MathHelper::cos(yawRadians) * force);
	paddleLeft = (inputRight && !inputLeft) || inputUp;
	paddleRight = (inputLeft && !inputRight) || inputUp;
}

// Java 1.16.5 Boat.positionRider.
void EntityBoat::updatePassengerPosition(Entity *passenger)
{
	if (passenger == nullptr || !isRiddenBy(passenger))
	{
		return;
	}
	float along = 0.0f;
	if (riddenByEntity != nullptr && secondPassenger != nullptr)
	{
		along = passenger == riddenByEntity ? 0.2f : -0.6f;
		if (dynamic_cast<EntityAnimal *>(passenger) != nullptr)
		{
			along = (float)((double)along + 0.2);
		}
	}
	// Java: getPassengersRidingOffset() -0.1 (0.01 once removed) plus the
	// passenger's getMyRidingOffset(): -0.35 for a player. A 1.6.4 rider's
	// equivalent is getYOffset() - yOffset (-0.5 for a player, 0 for most mobs).
	double ridingOffset = isDead ? 0.009999999776482582 : -0.1;
	ridingOffset += passenger->isPlayer() ? -0.35 : passenger->getYOffset() - (double)passenger->yOffset;
	const float yawRadians = modernYawFromLegacy(rotationYaw) * (kPi / 180.0f);
	// Vec3(along, 0, 0).yRot(-yRot - PI/2) is `along` blocks towards the bow.
	const double offX = -(double)MathHelper::sin(yawRadians) * (double)along;
	const double offZ = (double)MathHelper::cos(yawRadians) * (double)along;
	const double feetY = boundingBox->minY + ridingOffset;
	passenger->setPosition(posX + offX, feetY + (double)passenger->yOffset - (double)passenger->ySize, posZ + offZ);
	if (!usesModernPhysics())
	{
		// Legacy servers steer by where the rider looks: keep the 1.6.4 view.
		return;
	}
	passenger->rotationYaw += deltaRotation;
	EntityLivingBase *living = EntityLivingBase::asLivingBase(passenger);
	if (living != nullptr)
	{
		living->rotationYawHead += deltaRotation;
	}
	clampRotation(passenger);
	if (living != nullptr && dynamic_cast<EntityAnimal *>(passenger) != nullptr &&
	    riddenByEntity != nullptr && secondPassenger != nullptr)
	{
		// Two aboard: an animal sits sideways, to one side or the other by id.
		const float turn = (passenger->entityId % 2 == 0) ? 90.0f : 270.0f;
		living->renderYawOffset += turn;
		living->rotationYawHead += turn;
	}
}

void EntityBoat::updateRiderPosition()
{
	updatePassengerPosition(riddenByEntity);
}

// Java 1.16.5 Boat.clampRotation: passengers look at most 105 degrees off the bow.
void EntityBoat::clampRotation(Entity *passenger)
{
	const float bow = modernYawFromLegacy(rotationYaw);
	EntityLivingBase *living = EntityLivingBase::asLivingBase(passenger);
	if (living != nullptr)
	{
		living->renderYawOffset = bow;
	}
	const float off = MathHelper::wrapAngleTo180_float(passenger->rotationYaw - bow);
	float clamped = off;
	if (clamped < -105.0f)
		clamped = -105.0f;
	if (clamped > 105.0f)
		clamped = 105.0f;
	passenger->prevRotationYaw += clamped - off;
	passenger->rotationYaw += clamped - off;
	if (living != nullptr)
	{
		living->rotationYawHead = passenger->rotationYaw;
	}
}

void EntityBoat::onPassengerTurned(Entity *passenger)
{
	if (usesModernPhysics() && isRiddenBy(passenger))
	{
		clampRotation(passenger);
	}
}

bool EntityBoat::turnsRiderView() const
{
	// The modern boat turns its passengers itself (updatePassengerPosition adds
	// deltaRotation); the 1.6.4 half-speed follow would turn them twice.
	return !usesModernPhysics();
}

bool EntityBoat::addPassenger(Entity *entity)
{
	if (entity == nullptr || entity == this || isDead)
	{
		return false;
	}
	if (entity->ridingEntity == this)
	{
		return true;
	}
	if (riddenByEntity == nullptr)
	{
		entity->mountEntity(this);
		return entity->ridingEntity == this;
	}
	if (secondPassenger != nullptr)
	{
		return false;
	}
	// Leave any other mount first (also resets the rider's turn deltas).
	entity->mountEntity(nullptr);
	entity->ridingEntity = this;
	if (entity->isPlayer() && !riddenByEntity->isPlayer())
	{
		secondPassenger = riddenByEntity;
		riddenByEntity = entity;
	}
	else
	{
		secondPassenger = entity;
	}
	return true;
}

void EntityBoat::detachRider(Entity *rider)
{
	if (rider != nullptr && rider == secondPassenger)
	{
		secondPassenger = nullptr;
		return;
	}
	riddenByEntity = nullptr;
	if (secondPassenger != nullptr && !isDead)
	{
		riddenByEntity = secondPassenger;
		secondPassenger = nullptr;
	}
}

void EntityBoat::pushOrPickUpEntities()
{
	// Boat.tick: entities touching the boat (inflate 0.2, -0.01, 0.2) are pushed,
	// or boarded when nobody drives it or a mob does: a living, non-player,
	// non-water mob narrower than the boat that rides nothing.
	const std::vector<Entity *> list = worldObj->getEntitiesWithinAABBExcludingEntity(
		this, boundingBox->expand(0.20000000298023224, -0.009999999776482582, 0.20000000298023224));
	if (list.empty())
	{
		return;
	}
	const bool canBoard = riddenByEntity == nullptr || !riddenByEntity->isPlayer();
	for (Entity *entity : list)
	{
		if (entity == nullptr || entity->isDead || !entity->canBePushed())
		{
			continue;
		}
		if (entity->isRiddenBy(this))
		{
			continue;
		}
		const bool seatFree = riddenByEntity == nullptr || secondPassenger == nullptr;
		if (canBoard && seatFree && !isBoatUnderWater() && entity->ridingEntity == nullptr &&
		    entity->riddenByEntity == nullptr && entity->width < kJavaBoatWidth && entity->isLiving() &&
		    !entity->isPlayer() && dynamic_cast<EntityWaterMob *>(entity) == nullptr)
		{
			addPassenger(entity);
		}
		else
		{
			pushEntity(entity);
		}
	}
}

void EntityBoat::pushEntity(Entity *entity)
{
	// Boat.push: another boat when it overlaps in height, anything else only
	// when its feet are not above the boat's bottom.
	if (dynamic_cast<EntityBoat *>(entity) != nullptr)
	{
		if (entity->boundingBox->minY < boundingBox->maxY)
		{
			applyEntityCollision(entity);
		}
	}
	else if (entity->boundingBox->minY <= boundingBox->minY)
	{
		applyEntityCollision(entity);
	}
}

// Java 1.16.5 Boat.checkFallDamage: no break when hitting a wall any more; a
// fall of more than 3 blocks onto land breaks it into planks and sticks and
// hurts whoever rides it (Entity.causeFallDamage passes it on).
void EntityBoat::updateFallState(double d, bool flag)
{
	if (!usesModernPhysics())
	{
		Entity::updateFallState(d, flag);
		return;
	}
	lastYd = motionY;
	if (ridingEntity != nullptr)
	{
		return;
	}
	if (flag)
	{
		if (fallDistance > 3.0f)
		{
			if (status != Status::OnLand)
			{
				fallDistance = 0.0f;
				return;
			}
			if (!worldObj->multiplayerWorld && !isDead)
			{
				const int_t damage = MathHelper::ceiling_float_int(fallDistance - 3.0f);
				Entity *riders[2] = {riddenByEntity, secondPassenger};
				for (Entity *rider : riders)
				{
					if (rider != nullptr && damage > 0)
					{
						rider->attackEntityFrom(DamageSource::fall, (float)damage);
					}
				}
				ejectPassengers();
				for (int_t i = 0; i < 3; i++)
				{
					dropItemWithOffset(Block::planks->blockID, 1, 0.0f);
				}
				for (int_t i = 0; i < 2; i++)
				{
					dropItemWithOffset(Item::stick->shiftedIndex, 1, 0.0f);
				}
				setEntityDead();
			}
		}
		fallDistance = 0.0f;
	}
	else if (d < 0.0 &&
	         worldObj->getBlockMaterial(MathHelper::floor_double(posX),
	                                    MathHelper::floor_double(boundingBox->minY) - 1,
	                                    MathHelper::floor_double(posZ)) != Material::water)
	{
		fallDistance = (float)((double)fallDistance - d);
	}
}

// ---------------------------------------------------------------------------
// Java 1.6.4 boat, kept for 1.6.4 servers (see the class comment).
// ---------------------------------------------------------------------------

void EntityBoat::onUpdateLegacy()
{
	Entity::onUpdate();
	if (getTimeSinceHit() > 0)
	{
		setTimeSinceHit(getTimeSinceHit() - 1);
	}
	if (getDamageTaken() > 0)
	{
		setDamageTaken(getDamageTaken() - 1);
	}
	prevPosX = posX;
	prevPosY = posY;
	prevPosZ = posZ;
	// The paddles of the modern model row while this client's rider pushes forward.
	{
		EntityLivingBase *rider = EntityLivingBase::asLivingBase(riddenByEntity);
		paddleLeft = paddleRight = rider != nullptr && rider->moveForward > 0.0f;
		tickPaddles();
	}
	int i = 5;
	double d = 0.0;
	for (int j = 0; j < i; j++)
	{
		double d5 = (boundingBox->minY + ((boundingBox->maxY - boundingBox->minY) * (double)(j + 0)) / (double)i) - 0.125;
		double d9 = (boundingBox->minY + ((boundingBox->maxY - boundingBox->minY) * (double)(j + 1)) / (double)i) - 0.125;
		AxisAlignedBB *axisalignedbb = AxisAlignedBB::getBoundingBoxFromPool(boundingBox->minX, d5, boundingBox->minZ, boundingBox->maxX, d9, boundingBox->maxZ);
		if (worldObj->isAABBInMaterial(axisalignedbb, Material::water))
		{
			d += 1.0 / (double)i;
		}
	}
	const double horizontalSpeed = JavaMath::sqrt(motionX * motionX + motionZ * motionZ);
	// Java 1.6.4 EntityBoat.java:187 (and 1.5.2): splash only above 0.2625.
	// The old 0.15 came from Beta and threw spray at walking pace.
	if (horizontalSpeed > 0.26249999999999996)
	{
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
		const float directionRadians = rotationYaw * 3.1415927f / 180.0f;
		const float directionX = std::cos(directionRadians);
		const float directionZ = std::sin(directionRadians);
#else
		double directionX = JavaMath::cos(((double)rotationYaw * 3.1415926535897931) / 180.0);
		double directionZ = JavaMath::sin(((double)rotationYaw * 3.1415926535897931) / 180.0);
#endif
		for (int_t particle = 0; (double)particle < 1.0 + horizontalSpeed * 60.0; ++particle)
		{
			double randomSide = (double)(rand.nextFloat() * 2.0f - 1.0f);
			double sideOffset = (double)(rand.nextInt(2) * 2 - 1) * 0.7;
			if (rand.nextBoolean())
			{
				double particleX = posX - directionX * randomSide * 0.8 + directionZ * sideOffset;
				double particleZ = posZ - directionZ * randomSide * 0.8 - directionX * sideOffset;
				worldObj->spawnParticle("splash", particleX, posY - 0.125, particleZ, motionX, motionY, motionZ);
			}
			else
			{
				double particleX = posX + directionX + directionZ * randomSide * 0.7;
				double particleZ = posZ + directionZ - directionX * randomSide * 0.7;
				worldObj->spawnParticle("splash", particleX, posY - 0.125, particleZ, motionX, motionY, motionZ);
			}
		}
	}

	if (worldObj->multiplayerWorld && interpolateFromServer)
	{
		interpolateFromServerTick();
		return;
	}
	if (d < 1.0)
	{
		double d1 = d * 2.0 - 1.0;
		motionY += 0.039999999105930328 * d1;
	}
	else
	{
		if (motionY < 0.0)
		{
			motionY /= 2.0;
		}
		motionY += 0.0070000002160668373;
	}
	// Java 1.6.4 EntityBoat.java:236-268. The rider steers with moveForward
	// (stick/W forward only, there is no reverse) towards where he looks, and
	// speedMultiplier ramps the push from 0.07 up to 0.35. The port used to
	// add rider->motion * 0.2 clamped per axis to 0.4 (Beta physics, older
	// than 1.5.2), which made the boat faster on diagonals and let you back up.
	// The local player's moveForward comes from MovementInputFromOptions, so
	// the Xbox pad (player 1 and split screen player 2) drives it the same as
	// a horse. On a 1.6.4 server this predicts what the server does with our
	// Packet27 (EntityClientPlayerMP).
	if (riddenByEntity != nullptr)
	{
		if (EntityLivingBase *rider = dynamic_cast<EntityLivingBase *>(riddenByEntity))
		{
			const double forward = (double)rider->moveForward;
			if (forward > 0.0)
			{
				const double yawRadians = (double)(riddenByEntity->rotationYaw * 3.1415927f / 180.0f);
				const double dirX = -JavaMath::sin(yawRadians);
				const double dirZ = JavaMath::cos(yawRadians);
				motionX += dirX * speedMultiplier * 0.05000000074505806;
				motionZ += dirZ * speedMultiplier * 0.05000000074505806;
			}
		}
	}
	double newSpeed = JavaMath::sqrt(motionX * motionX + motionZ * motionZ);
	if (newSpeed > 0.35)
	{
		const double scale = 0.35 / newSpeed;
		motionX *= scale;
		motionZ *= scale;
		newSpeed = 0.35;
	}
	if (newSpeed > horizontalSpeed && speedMultiplier < 0.35)
	{
		speedMultiplier += (0.35 - speedMultiplier) / 35.0;
		if (speedMultiplier > 0.35)
		{
			speedMultiplier = 0.35;
		}
	}
	else
	{
		speedMultiplier -= (speedMultiplier - 0.07) / 35.0;
		if (speedMultiplier < 0.07)
		{
			speedMultiplier = 0.07;
		}
	}
	if (onGround)
	{
		motionX *= 0.5;
		motionY *= 0.5;
		motionZ *= 0.5;
	}
	moveEntity(motionX, motionY, motionZ);
	// Java 1.6.4 breaks the boat against a wall here, but only on the server
	// (!isRemote); this path only runs on a 1.6.4 server's client, so the
	// server decides and the client just slows down.
	if (!(isCollidedHorizontally && horizontalSpeed > 0.2))
	{
		motionX *= 0.99000000953674316;
		motionY *= 0.94999998807907104;
		motionZ *= 0.99000000953674316;
	}
	rotationPitch = 0.0f;
#if PLATFORM_FLOAT_ENTITY_CORE_MATH
	float d4 = rotationYaw;
	const float d7 = static_cast<float>(prevPosX - posX);
	const float d11 = static_cast<float>(prevPosZ - posZ);
	if (d7 * d7 + d11 * d11 > 0.001f)
	{
		d4 = (std::atan2(d11, d7) * 180.0f) / 3.1415927f;
	}
	float d13;
	for (d13 = d4 - rotationYaw; d13 >= 180.0f; d13 -= 360.0f) {}
	for (; d13 < -180.0f; d13 += 360.0f) {}
	if (d13 > 20.0f)
	{
		d13 = 20.0f;
	}
	if (d13 < -20.0f)
	{
		d13 = -20.0f;
	}
	rotationYaw += d13;
#else
	double d4 = rotationYaw;
	double d7 = prevPosX - posX;
	double d11 = prevPosZ - posZ;
	if (d7 * d7 + d11 * d11 > 0.001)
	{
		d4 = (float)((JavaMath::atan2(d11, d7) * 180.0) / 3.1415926535897931);
	}
	double d13;
	for (d13 = d4 - (double)rotationYaw; d13 >= 180.0; d13 -= 360.0) {}
	for (; d13 < -180.0; d13 += 360.0) {}
	if (d13 > 20.0)
	{
		d13 = 20.0;
	}
	if (d13 < -20.0)
	{
		d13 = -20.0;
	}
	rotationYaw = (float)((double)rotationYaw + d13);
#endif
	setRotation(rotationYaw, rotationPitch);
	// Java 1.6.4 EntityBoat.java:300-327 (pushing boats, breaking snow,
	// dropping a dead rider) runs only on the server (!isRemote); this path
	// is a 1.6.4 server's client, so none of it happens here.
}

void EntityBoat::writeEntityToNBT(NBTTagCompound *nbttagcompound)
{
}

void EntityBoat::readEntityFromNBT(NBTTagCompound *nbttagcompound)
{
}

double EntityBoat::getMountedYOffset()
{
	return (double)height * 0.0 - 0.30000001192092896;
}

bool EntityBoat::interact(EntityPlayer *entityplayer)
{
	if (worldObj->multiplayerWorld)
	{
		// The server seats us (Packet7 use entity -> Packet39 attach).
		return true;
	}
	if (entityplayer->ridingEntity == this)
	{
		// Using your own boat again gets you off, as the port always did
		// (sneak also does, EntityPlayerSP::updateRidden).
		entityplayer->mountEntity(nullptr);
		return true;
	}
	// Java 1.16.5 Boat.interact: sneaking does not board, nor does a boat that
	// has been under water for 3 s; otherwise a free seat (canAddPassenger).
	if (entityplayer->isSneaking() || outOfControlTicks >= 60.0f || isBoatUnderWater())
	{
		return false;
	}
	addPassenger(entityplayer);
	return true;
}

float EntityBoat::getShadowSize()
{
	return 0.0f;
}

#if XBOX_AUTOPILOT
#include <cstdio>
#include "EntityPig.h"
#include "GameSettings.h"
#include "Minecraft.h"
#include "platform/Log.h"

bool EntityBoat::autopilotTestWanted()
{
	static int wanted = -1;
	if (wanted < 0)
	{
		FILE *f = std::fopen("D:\\barco.txt", "r");
		wanted = f != nullptr ? 1 : 0;
		if (f != nullptr)
			std::fclose(f);
	}
	return wanted == 1;
}

void EntityBoat::autopilotTestTick(Minecraft *mc)
{
	if (!autopilotTestWanted() || mc == nullptr || mc->theWorld == nullptr || mc->thePlayer == nullptr ||
	    mc->theWorld->multiplayerWorld)
		return;
	static World *s_world = nullptr;
	static int s_tick = 0;
	static EntityBoat *s_boat = nullptr;
	static int s_px = 0, s_pz = 0, s_surface = 0;
	if (s_world != mc->theWorld)
	{
		s_world = mc->theWorld;
		s_tick = 0;
		s_boat = nullptr;
	}
	EntityPlayerSP *player = mc->thePlayer;
	World *world = mc->theWorld;
	++s_tick;
	if (s_tick == 100)
	{
		// A 25x25 pool, 2 deep, the water's top block one below the player's feet.
		s_px = MathHelper::floor_double(player->posX);
		s_pz = MathHelper::floor_double(player->posZ);
		const int feet = MathHelper::floor_double(player->boundingBox->minY);
		s_surface = feet - 1;
		for (int x = -12; x <= 12; x++)
			for (int z = -12; z <= 12; z++)
			{
				const bool rim = x == -12 || x == 12 || z == -12 || z == 12;
				for (int y = feet - 3; y <= feet + 2; y++)
				{
					int id = 0;
					if (y == feet - 3 || (rim && y <= feet))
						id = Block::stone->blockID;
					else if (y <= feet - 1)
						id = Block::waterStill->blockID;
					world->setBlockWithNotify(s_px + x, y, s_pz + z, id);
				}
			}
		mc->gameSettings->thirdPersonView = 1;
		MC_LOG_INFO("boat.test", "pool at %d %d %d\n", s_px, s_surface, s_pz);
	}
	else if (s_tick == 140)
	{
		// Dropped onto the water: Boat.floatBoat lands it from the air.
		s_boat = new EntityBoat(world, (double)s_px + 0.5, (double)s_surface + 1.2, (double)s_pz + 0.5);
		s_boat->rotationYaw = legacyYawFromModern(player->rotationYaw);
		if (!world->entityJoinedWorld(s_boat))
		{
			delete s_boat;
			s_boat = nullptr;
		}
		EntityPig *pig = new EntityPig(world);
		pig->setLocationAndAngles((double)s_px + 0.5, (double)s_surface + 1.2, (double)s_pz + 0.5, 0.0f, 0.0f);
		if (!world->entityJoinedWorld(pig))
			delete pig;
	}
	if (s_boat == nullptr)
		return;
	if (s_boat->isDead)
	{
		// The world frees it soon after: forget it now.
		MC_LOG_INFO("boat.test", "t=%d boat gone\n", s_tick);
		MC_LOG_INFO("boat.test", "[PROBE] END\n");
		s_boat = nullptr;
		return;
	}
	if (s_tick == 200)
	{
		const bool ok = s_boat->interact(player);
		MC_LOG_INFO("boat.test", "player boards ok=%d\n", ok ? 1 : 0);
	}
	// Rows the boat (read by controlBoat before the player's own tick sets
	// these again from the pad): forward, forward+left, left, right, back, stop.
	const int t = s_tick - 220;
	if (t >= 0 && player->ridingEntity == s_boat && t < 420)
	{
		float fwd = 0.0f, strafe = 0.0f;
		if (t < 25) fwd = 1.0f;
		else if (t < 120) { fwd = 1.0f; strafe = 1.0f; }
		else if (t < 180) strafe = 1.0f;
		else if (t < 210) strafe = -1.0f;
		else if (t < 270) fwd = -1.0f;
		player->moveForward = fwd;
		player->moveStrafing = strafe;
	}
	if (s_tick == 660 && player->ridingEntity == s_boat)
	{
		player->mountEntity(nullptr);
		MC_LOG_INFO("boat.test", "player gets off\n");
	}
	if (s_tick == 720)
	{
		Entity *pig = s_boat->riddenByEntity;
		for (int i = 0; i < 6 && !s_boat->isDead; i++)
			s_boat->attackEntityFrom(player, 1.0f);
		MC_LOG_INFO("boat.test", "hit: dead=%d mobOut=%d\n", s_boat->isDead ? 1 : 0,
		            (pig != nullptr && pig->ridingEntity == nullptr) ? 1 : 0);
		if (s_boat->isDead)
		{
			// updateEntities frees it right after this hook: forget it now.
			MC_LOG_INFO("boat.test", "[PROBE] END\n");
			s_boat = nullptr;
			return;
		}
	}
	if (s_tick >= 140 && s_tick % 10 == 0)
	{
		Entity *a = s_boat->riddenByEntity;
		Entity *b = s_boat->secondPassenger;
		MC_LOG_INFO("boat.test",
			"t=%d pos=%.2f %.2f %.2f yaw=%.1f mot=%.3f %.3f %.3f st=%d seat0=%s seat1=%s y0=%.2f y1=%.2f pad=%d%d pyaw=%.1f hp1=%.1f\n",
			s_tick, s_boat->posX, s_boat->boundingBox->minY, s_boat->posZ, s_boat->rotationYaw,
			s_boat->motionX, s_boat->motionY, s_boat->motionZ, (int)s_boat->status,
			a == nullptr ? "-" : (a->isPlayer() ? "player" : "mob"),
			b == nullptr ? "-" : (b->isPlayer() ? "player" : "mob"),
			a != nullptr ? a->boundingBox->minY : 0.0, b != nullptr ? b->boundingBox->minY : 0.0,
			s_boat->paddleLeft ? 1 : 0, s_boat->paddleRight ? 1 : 0, player->rotationYaw,
			(b != nullptr && b->isLiving()) ? static_cast<EntityLivingBase *>(b)->getHealth() : -1.0f);
	}
}
#endif
