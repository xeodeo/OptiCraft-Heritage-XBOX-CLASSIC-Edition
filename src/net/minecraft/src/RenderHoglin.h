#pragma once

#include "RenderLiving.h"

// from Mojang 1.16.5 HoglinRenderer / ZoglinRenderer: HoglinModel, shadow
// 0.7, textures/entity/hoglin/{hoglin,zoglin}.png (from newfeatures.pak);
// a converting hoglin shakes (LivingEntityRenderer.isShaking).
class RenderHoglin : public RenderLiving
{
public:
    explicit RenderHoglin(bool zoglin);

protected:
    void renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    void rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2) override;

private:
    bool zoglin;
};
