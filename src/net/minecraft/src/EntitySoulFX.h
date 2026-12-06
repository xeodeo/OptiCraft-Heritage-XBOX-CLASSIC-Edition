#pragma once

#include "EntityFX.h"

// from Mojang 1.16.5 SoulParticle (RisingParticle, ParticleTypes.SOUL): the
// soul speed particle. Its 11 frames (particle/soul_0..10) are in the
// NewFeatures item atlas at FIRST_ICON, drawn in EffectRenderer layer 7.
class EntitySoulFX : public EntityFX
{
public:
    static constexpr int_t FIRST_ICON = 112;
    static constexpr int_t FRAMES = 11;
    static constexpr int_t LAYER = 7;

    EntitySoulFX(World *world, double x, double y, double z, double vx, double vy, double vz);

    void onUpdate() override;
    int_t getFXLayer() override;

private:
    void setSpriteFromAge();
};
