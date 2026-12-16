#include "RenderStrider.h"

#include <cmath>

#include "EntityStrider.h"
#include "ModelStrider.h"
#include "NewFeatures.h"
#include "platform/RenderAPI.h"

RenderStrider::RenderStrider()
    : RenderLiving(new ModelStrider(0.0f), 0.5f)
{
    // Slight inflation on the saddle overlay prevents z-fighting on D3D8 / PS2 GS.
    setRenderPassModel(new ModelStrider(0.15f));
}

RenderStrider::~RenderStrider()
{
    delete renderPassModel;
    renderPassModel = nullptr;
}

void RenderStrider::renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    EntityStrider *strider = dynamic_cast<EntityStrider *>(entity);
    const bool cold = strider != nullptr && strider->isCold();
    const int texture = NewFeatures::entityTextureId(cold ? NewFeatures::ENTITY_STRIDER_COLD : NewFeatures::ENTITY_STRIDER);
    if (texture <= 0)
        return; // no newfeatures.pak: nothing to draw with
    renderBindTexture(texture);
    if (!entity->isInvisible())
        mainModel->render(entity, f, f1, f2, f3, f4, f5);
    else
        mainModel->setRotationAngles(f, f1, f2, f3, f4, f5);
}

int RenderStrider::shouldRenderPass(EntityLivingBase *entity, int pass, float)
{
    if (pass != 0)
        return -1;
    EntityStrider *strider = dynamic_cast<EntityStrider *>(entity);
    if (strider == nullptr || !strider->getSaddled())
        return -1;
    const int saddleTex = NewFeatures::entityTextureId(NewFeatures::ENTITY_STRIDER_SADDLE);
    if (saddleTex <= 0)
        return -1;
    renderBindTexture(saddleTex);
    return 1;
}

void RenderStrider::preRenderCallback(EntityLivingBase *entity, float)
{
    // Exact Mojang 1.16.5 StriderRenderer.scale().
    if (entity != nullptr && entity->isChild())
    {
        renderScale(0.5f, 0.5f, 0.5f);
        shadowSize = 0.25f;
    }
    else
    {
        shadowSize = 0.5f;
    }
}

void RenderStrider::rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2)
{
    // Exact Mojang 1.16.5 LivingEntityRenderer.setupRotations (isShaking == isSuffocating).
    EntityStrider *strider = dynamic_cast<EntityStrider *>(entity);
    if (strider != nullptr && strider->isCold())
        f1 += static_cast<float>(std::cos(static_cast<double>(entity->ticksExisted) * 3.25) * 3.141592653589793 * 0.4);
    RenderLiving::rotateCorpse(entity, f, f1, f2);
}
