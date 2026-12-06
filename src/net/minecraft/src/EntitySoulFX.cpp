#include "EntitySoulFX.h"

#include "java/Math.h"

// EntityFX(world, x, y, z, vx, vy, vz) is 1.16.5 Particle(level, x, y, z, xd, yd, zd)
// (same random spread, size 0.2, quad 0.1 * (0.5..1) * 2, lifetime 4 / (0.1..1)).
EntitySoulFX::EntitySoulFX(World *world, double x, double y, double z, double vx, double vy, double vz)
    : EntityFX(world, x, y, z, vx, vy, vz)
{
    // from Mojang 1.16.5 RisingParticle.
    motionX = motionX * 0.009999999776482582 + vx;
    motionY = motionY * 0.009999999776482582 + vy;
    motionZ = motionZ * 0.009999999776482582 + vz;
    posX += (double)((rand.nextFloat() - rand.nextFloat()) * 0.05f);
    posY += (double)((rand.nextFloat() - rand.nextFloat()) * 0.05f);
    posZ += (double)((rand.nextFloat() - rand.nextFloat()) * 0.05f);
    // As in 1.16.5 the box is not moved with this jitter: the first move puts
    // the position back on the box.
    particleMaxAge = (int_t)(8.0 / (Math::random() * 0.8 + 0.2)) + 4;
    // SoulParticle: scale(1.5F), alpha 1, frame from age.
    multiplyParticleScaleBy(1.5f);
    particleAlpha = 1.0f;
    setSpriteFromAge();
}

void EntitySoulFX::setSpriteFromAge()
{
    // SpriteSet.get(age, lifetime): frame age * (count - 1) / lifetime.
    const int_t frame = particleMaxAge > 0 ? particleAge * (FRAMES - 1) / particleMaxAge : 0;
    particleTextureIndex = FIRST_ICON + frame;
}

void EntitySoulFX::onUpdate()
{
    // from Mojang 1.16.5 RisingParticle.tick + SoulParticle.tick.
    prevPosX = posX;
    prevPosY = posY;
    prevPosZ = posZ;
    if (particleAge++ >= particleMaxAge)
    {
        setEntityDead();
        return;
    }
    moveEntity(motionX, motionY, motionZ);
    motionX *= 0.9599999785423279;
    motionY *= 0.9599999785423279;
    motionZ *= 0.9599999785423279;
    if (onGround)
    {
        motionX *= 0.699999988079071;
        motionZ *= 0.699999988079071;
    }
    setSpriteFromAge();
}

int_t EntitySoulFX::getFXLayer()
{
    return LAYER;
}
