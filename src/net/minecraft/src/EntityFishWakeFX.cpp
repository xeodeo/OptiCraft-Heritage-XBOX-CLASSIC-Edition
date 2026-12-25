#include "EntityFishWakeFX.h"

EntityFishWakeFX::EntityFishWakeFX(World *world, double x, double y, double z, double vx, double vy, double vz)
	: EntityFX(world, x, y, z, 0.0, 0.0, 0.0)
{
	// EntityFishWakeFX.java:9-22. The 0.3 scaling and random y speed are overwritten by
	// the given velocity right after, as in Java.
	particleRed = particleGreen = particleBlue = 1.0f;
	setParticleTextureIndex(19);
	setSize(0.01f, 0.01f);
	particleMaxAge = static_cast<int_t>(8.0 / (rand.nextDouble() * 0.8 + 0.2));
	particleGravity = 0.0f;
	motionX = vx;
	motionY = vy;
	motionZ = vz;
}

void EntityFishWakeFX::onUpdate()
{
	prevPosX = posX;
	prevPosY = posY;
	prevPosZ = posZ;
	motionY -= particleGravity;
	moveEntity(motionX, motionY, motionZ);
	motionX *= 0.98f;
	motionY *= 0.98f;
	motionZ *= 0.98f;
	// The wake grows and cycles through particles.png cells 19-22 as it ages.
	const int_t age = 60 - particleMaxAge;
	const float size = static_cast<float>(age) * 0.001f;
	setSize(size, size);
	setParticleTextureIndex(19 + age % 4);
	if (particleMaxAge-- <= 0)
		setEntityDead();
}
