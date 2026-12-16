#include "EntitySpectralArrow.h"

#include "EntityLivingBase.h"
#include "NBTTagCompound.h"
#include "NewFeature1165Items.h"
#include "PotionEffect.h"
#include "World.h"

EntitySpectralArrow::EntitySpectralArrow(World *world) : EntityArrow(world)
{
}

EntitySpectralArrow::EntitySpectralArrow(World *world, double x, double y, double z) : EntityArrow(world, x, y, z)
{
}

EntitySpectralArrow::EntitySpectralArrow(World *world, EntityLivingBase *shooter, float velocity)
    : EntityArrow(world, shooter, velocity)
{
}

void EntitySpectralArrow::onUpdate()
{
    EntityArrow::onUpdate();
    // SpectralArrow.tick: INSTANT_EFFECT (1.5.2 "instantSpell") while not in ground.
    if (!isDead && !inGround)
        worldObj->spawnParticle("instantSpell", posX, posY, posZ, 0.0, 0.0, 0.0);
}

Item *EntitySpectralArrow::getArrowItem()
{
    return Mojang1165Items::spectralArrow;
}

void EntitySpectralArrow::doPostHurtEffects(EntityLivingBase *target)
{
    // SpectralArrow.doPostHurtEffects: MobEffectInstance(GLOWING, duration, 0).
    if (target != nullptr && Mojang1165Effects::glowing != nullptr)
        target->addPotionEffect(new PotionEffect(Mojang1165Effects::GLOWING_ID, duration, 0));
}

void EntitySpectralArrow::writeEntityToNBT(NBTTagCompound *compound)
{
    EntityArrow::writeEntityToNBT(compound);
    compound->setInteger("Duration", duration);
}

void EntitySpectralArrow::readEntityFromNBT(NBTTagCompound *compound)
{
    EntityArrow::readEntityFromNBT(compound);
    if (compound->hasKey("Duration"))
        duration = compound->getInteger("Duration");
}
