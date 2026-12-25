#pragma once

#include "Entity.h"
#include "java/Type.h"

class World;
class NBTTagCompound;
class AxisAlignedBB;
class EntityPlayer;

// net.minecraft.src.EntityBoat
//
// Buzon 225: the boat behaves like Java 1.9-1.16.5 (Boat.java in
// mcp-diff/src1165c): two seats, it picks up mobs, rows with paddles, turns with
// left/right, backs up, and does not break against the shore. The old 1.6.4 code
// stays in onUpdateLegacy() for native 1.6.4 servers (and 1.7/1.8 through the
// translator): there the server moves the boat with the 1.6.4 physics from our
// Packet27, so predicting it with the modern physics would rubber-band.
//
// rotationYaw keeps the 1.6.4 meaning (it points to the stern: Java 1.6.4
// EntityBoat.java:283 takes atan2 of prevPos - pos), because 1.6.4 servers send
// it and saves shared with 1.5.2 store it. Java 1.9+ yRot = rotationYaw + 90.
class EntityBoat : public Entity
{
public:
	EntityBoat(World *world);
	EntityBoat(World *world, double d, double d1, double d2);

	static constexpr int_t CLASS_ID = 3;
	int_t getEntityClassID() const override { return CLASS_ID; }

protected:
	void entityInit() override;
	bool canTriggerWalking() override { return false; }

public:
	AxisAlignedBB *getCollisionBox(Entity *entity) override;
	AxisAlignedBB *getBoundingBox() override { return boundingBox; }
	bool canBeCollidedWith() override;
	bool attackEntityFrom(Entity *entity, float i) override;
	bool attackEntityFrom(const DamageSource &source, float damage) override;
	void performHurtAnimation() override;
	bool canBePushed() override { return true; }
	double getMountedYOffset() override;
	bool interact(EntityPlayer *entityplayer) override;
	void updateRiderPosition() override;

	// Second seat (see Entity::getSecondPassenger).
	Entity *getSecondPassenger() const override { return secondPassenger; }
	void detachRider(Entity *rider) override;
	void updatePassengerPosition(Entity *passenger) override;
	void onPassengerTurned(Entity *passenger) override;
	bool turnsRiderView() const override;
	// Java 1.16.5 Entity.startRiding + Boat.canAddPassenger: front seat if free,
	// otherwise the back one; a player always takes the front from a mob
	// (Entity.addPassenger). Also used for 1.9+ server passenger lists.
	bool addPassenger(Entity *entity);

	int_t getForwardDirection() const;
	void setForwardDirection(int_t value);
	int_t getTimeSinceHit() const;
	void setTimeSinceHit(int_t value);
	int_t getDamageTaken() const;
	void setDamageTaken(int_t value);

	// Java 1.16.5 Boat.getRowingTime: paddle angle for the model (0 = left, 1 = right).
	float getRowingTime(int_t side, float partialTicks) const;
	// Java 1.16.5 Boat.isUnderWater (the renderer skips the water patch then).
	bool isBoatUnderWater() const;
	// Modern physics here: single player / split screen, or a 1.9+ server through
	// the translator (Packet::clientDrivesVehicle), where the client drives.
	bool usesModernPhysics() const;
	// Java 1.9+ yaw <-> this engine's 1.6.4 yaw (see the class comment).
	static float modernYawFromLegacy(float yaw) { return yaw + 90.0f; }
	static float legacyYawFromModern(float yaw) { return yaw - 90.0f; }
#if XBOX_AUTOPILOT
	// Test builds only: D:\barco.txt digs a pool, puts a pig and the player in a
	// boat and rows it (forward, turn, back up), logging "boat.test" (buzon 225).
	static bool autopilotTestWanted();
	static void autopilotTestTick(class Minecraft *mc);
#endif

protected:
	void setPositionAndRotation2(double d, double d1, double d2, float f, float f1, int_t i) override;
	void updateFallState(double d, bool flag) override;

public:
	void setVelocity(double d, double d1, double d2) override;
	void onUpdate() override;
	void writeEntityToNBT(NBTTagCompound *nbttagcompound) override;
	void readEntityFromNBT(NBTTagCompound *nbttagcompound) override;
	float getShadowSize() override;

private:
	enum class Status { InWater, UnderWater, UnderFlowingWater, OnLand, InAir };

	void onUpdateLegacy();
	void onUpdateModern();
	void interpolateFromServerTick();
	void ejectPassengers();
	bool isControlledByLocalInstance() const;
	Status getStatus();
	float getWaterLevelAbove();
	float getGroundFriction();
	bool checkInWater();
	bool isUnderwater(Status &status);
	void floatBoat();
	void controlBoat();
	void tickPaddles();
	void pushOrPickUpEntities();
	void pushEntity(Entity *entity);
	void clampRotation(Entity *passenger);
	void setBottomY(double y);

	int_t boatTicks;        // field_9394_d
	double boatX;           // field_9393_e
	double boatY;           // field_9392_f
	double boatZ;           // field_9391_g
	double boatYaw;         // field_9390_h
	double boatPitch;       // field_9389_i
	double velocityX;       // field_9388_j
	double velocityY;       // field_9387_k
	double velocityZ;       // field_9386_l
	// Java 1.6.4 EntityBoat.speedMultiplier (EntityBoat.java:7): paddling
	// power that grows to 0.35 while the boat speeds up and decays back to
	// 0.07, so a boat starts slow and gains speed while you keep pressing
	// forward. Not saved: Java does not write it to NBT either.
	double speedMultiplier = 0.07;
	// Java 1.6.4 EntityBoat.field_70279_a (EntityBoat.java:6, set from
	// NetClientHandler.handleAttachEntity:620-631). On a server the client
	// only interpolates a boat someone else rides; once this client's own
	// player gets in, it runs the boat physics itself (prediction) and only
	// takes the server position when it is more than a block away. It stays
	// in that mode after getting out, as in Java, until another player boards.
	bool interpolateFromServer = true;

	// Java 1.16.5 Boat fields. Not saved (Java only saves the wood type, and the
	// port has a single oak boat), so boats stay readable by 1.5.2.
	Entity *secondPassenger = nullptr;
	float paddlePositions[2] = {0.0f, 0.0f};
	bool paddleLeft = false;
	bool paddleRight = false;
	float invFriction = 0.05f;
	float outOfControlTicks = 0.0f;
	float deltaRotation = 0.0f;
	bool inputLeft = false;
	bool inputRight = false;
	bool inputUp = false;
	bool inputDown = false;
	double waterLevel = 0.0;
	float landFriction = 0.0f;
	Status status = Status::InWater;
	Status oldStatus = Status::InWater;
	double lastYd = 0.0;
};
