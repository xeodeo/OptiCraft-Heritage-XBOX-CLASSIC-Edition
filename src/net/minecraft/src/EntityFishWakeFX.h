#pragma once

#include "EntityFX.h"

// Java 1.7.10 net/minecraft/client/particle/EntityFishWakeFX.java: the "wake" particle,
// the little white trail a fish leaves on the surface while it swims to the bobber.
class EntityFishWakeFX : public EntityFX
{
public:
	EntityFishWakeFX(World *world, double x, double y, double z, double vx, double vy, double vz);
	void onUpdate() override;
};
