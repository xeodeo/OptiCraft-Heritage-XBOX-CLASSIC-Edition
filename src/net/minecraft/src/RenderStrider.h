#pragma once

#include "RenderLiving.h"

// From Mojang 1.16.5 net.minecraft.client.renderer.entity.StriderRenderer:
// StriderModel, shadow 0.5 (0.25 baby), strider.png / strider_cold.png when
// out of lava (with shaking rotation), and strider_saddle.png saddle layer.
class RenderStrider : public RenderLiving
{
public:
    RenderStrider();
    ~RenderStrider() override;

protected:
    void renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    int shouldRenderPass(EntityLivingBase *entity, int pass, float partialTick) override;
    void preRenderCallback(EntityLivingBase *entity, float partialTick) override;
    void rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2) override;
};
