#pragma once

#include "RenderLiving.h"

class EntityDragon;
class ModelDragon;

// net.minecraft.src.RenderDragon
class RenderDragon : public RenderLiving
{
public:

    RenderDragon();

    void doRender(Entity* entity, double x, double y, double z, float yaw, float partialTick) override;
    void doRenderLiving(EntityLivingBase* entity, double x, double y, double z, float yaw, float partialTick) override;

protected:
    void rotateCorpse(EntityLivingBase* entity, float age, float yaw, float partialTick) override;
    void renderEquippedItems(EntityLivingBase* entity, float partialTick) override;
    void renderModel(EntityLivingBase* entity, float limbSwing, float limbAmount, float age, float headYaw, float headPitch, float scale) override;
    int shouldRenderPass(EntityLivingBase* entity, int pass, float partialTick) override;

private:
    void renderDragon(EntityDragon* dragon, double x, double y, double z, float yaw, float partialTick);
    void renderHealingBeam(EntityDragon* dragon, double x, double y, double z, float partialTick);
    void renderDragonDying(EntityDragon* dragon, float partialTick);
    void rotateDragonBody(EntityDragon* dragon, float age, float yaw, float partialTick);

    ModelDragon* modelDragon;
};
