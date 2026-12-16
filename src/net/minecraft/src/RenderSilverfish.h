#pragma once

#include "RenderLiving.h"

class EntitySilverfish;

// net.minecraft.src.RenderSilverfish
class RenderSilverfish : public RenderLiving
{
public:
    RenderSilverfish();
    void doRenderLiving(EntityLivingBase* entity, double x, double y, double z, float yaw, float partialTick) override;
    void doRender(Entity* entity, double x, double y, double z, float yaw, float partialTick) override;

protected:
    float getDeathMaxRotation(EntityLivingBase* entity) override;
    int shouldRenderPass(EntityLivingBase* entity, int pass, float partialTick) override;
};
