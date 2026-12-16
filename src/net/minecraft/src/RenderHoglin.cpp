#include "RenderHoglin.h"

#include <cmath>

#include "EntityHoglin.h"
#include "ModelHoglin.h"
#include "NewFeatures.h"
#include "platform/RenderAPI.h"

RenderHoglin::RenderHoglin(bool z)
    : RenderLiving(new ModelHoglin(), 0.7f), zoglin(z)
{
}

void RenderHoglin::renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    const int texture = NewFeatures::entityTextureId(zoglin ? NewFeatures::ENTITY_ZOGLIN : NewFeatures::ENTITY_HOGLIN);
    if (texture <= 0)
        return; // no newfeatures.pak: nothing to draw with
    renderBindTexture(texture);
    if (!entity->isInvisible())
        mainModel->render(entity, f, f1, f2, f3, f4, f5);
    else
        mainModel->setRotationAngles(f, f1, f2, f3, f4, f5);
}

void RenderHoglin::rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2)
{
    // LivingEntityRenderer.setupRotations: isShaking adds
    // cos(tickCount * 3.25) * PI * 0.4 to the body rotation.
    EntityHoglin *h = zoglin ? nullptr : dynamic_cast<EntityHoglin *>(entity);
    if (h != nullptr && h->isConverting())
        f1 += (float)(std::cos((double)entity->ticksExisted * 3.25) * 3.141592653589793 * (double)0.4f);
    RenderLiving::rotateCorpse(entity, f, f1, f2);
}
