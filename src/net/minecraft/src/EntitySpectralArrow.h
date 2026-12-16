#pragma once

#include "EntityArrow.h"

// from Mojang 1.16.5 SpectralArrow: an arrow that gives the target Glowing
// for Duration ticks (200) and trails INSTANT_EFFECT particles while flying.
// The flight, damage and pickup are the port's arrow (EntityArrow). The
// through-walls Glowing outline is not done yet.
class EntitySpectralArrow : public EntityArrow
{
public:
    explicit EntitySpectralArrow(World *world);
    EntitySpectralArrow(World *world, double x, double y, double z);
    EntitySpectralArrow(World *world, EntityLivingBase *shooter, float velocity);

    void onUpdate() override;
    Item *getArrowItem() override;
    void doPostHurtEffects(EntityLivingBase *target) override;
    void writeEntityToNBT(NBTTagCompound *compound) override;
    void readEntityFromNBT(NBTTagCompound *compound) override;

private:
    int_t duration = 200;
};
