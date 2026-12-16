#include "RenderLeashKnot.h"

#include <cmath>

#include "EntityHanging.h"
#include "EntityLeashKnot.h"
#include "EntityLiving.h"
#include "Tessellator.h"
#include "platform/RenderAPI.h"

namespace
{
// Java RenderLiving.func_110828_a
inline double lerp(double from, double to, double t)
{
    return from + (to - from) * t;
}
}

void RenderLeashKnot::doRender(Entity *entity, double x, double y, double z, float yaw, float partialTicks)
{
    (void)yaw;
    (void)partialTicks;
    // Java 1.6.4 RenderLeashKnot.func_110799_a
    renderPushMatrix();
    renderDisable(RenderCapability::CullFace);
    renderTranslate(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
    const float scale = 0.0625f;
    renderEnable(RenderCapability::RescaleNormal);
    renderScale(-1.0f, -1.0f, 1.0f);
    renderEnable(RenderCapability::AlphaTest);
    // textures/entity/lead_knot.png in 1.6.4; the port keeps entity-like textures under /item.
    loadTexture("/item/lead_knot.png");
    leashKnotModel.render(entity, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, scale);
    renderEnable(RenderCapability::CullFace);
    renderPopMatrix();
}

void RenderLeashKnot::renderLeash(EntityLivingBase *entityBase, double x, double y, double z, float yaw, float partialTicks)
{
    (void)yaw;
    EntityLiving *entity = EntityLiving::asLiving(entityBase);
    if (entity == nullptr || !entity->getLeashed())
        return;
    Entity *holder = entity->getLeashedToEntity();
    if (holder == nullptr)
        return;

    // Java 1.6.4 RenderLiving.func_110827_b, line by line.
    y -= (1.6 - static_cast<double>(entity->height)) * 0.5;
    Tessellator *tessellator = &Tessellator::instance;
    const double degToRad = static_cast<double>(static_cast<float>(3.141592653589793 / 180.0));
    const double holderYaw = lerp(holder->prevRotationYaw, holder->rotationYaw, partialTicks * 0.5f) * degToRad;
    const double holderPitch = lerp(holder->prevRotationPitch, holder->rotationPitch, partialTicks * 0.5f) * degToRad;
    double cosYaw = std::cos(holderYaw);
    double sinYaw = std::sin(holderYaw);
    double sinPitch = std::sin(holderPitch);
    if (dynamic_cast<EntityHanging *>(holder) != nullptr)
    {
        // A knot: the rope ends straight on the post.
        cosYaw = 0.0;
        sinYaw = 0.0;
        sinPitch = -1.0;
    }
    const double cosPitch = std::cos(holderPitch);
    const double endX = lerp(holder->prevPosX, holder->posX, partialTicks) - cosYaw * 0.7 - sinYaw * 0.5 * cosPitch;
    const double endY = lerp(holder->prevPosY + static_cast<double>(holder->getEyeHeight()) * 0.7,
                             holder->posY + static_cast<double>(holder->getEyeHeight()) * 0.7, partialTicks)
                        - sinPitch * 0.5 - 0.25;
    const double endZ = lerp(holder->prevPosZ, holder->posZ, partialTicks) - sinYaw * 0.7 + cosYaw * 0.5 * cosPitch;
    const double bodyYaw = lerp(entity->prevRenderYawOffset, entity->renderYawOffset, partialTicks) * degToRad + 3.141592653589793 / 2.0;
    const double offX = std::cos(bodyYaw) * static_cast<double>(entity->width) * 0.4;
    const double offZ = std::sin(bodyYaw) * static_cast<double>(entity->width) * 0.4;
    const double startX = lerp(entity->prevPosX, entity->posX, partialTicks) + offX;
    const double startY = lerp(entity->prevPosY, entity->posY, partialTicks);
    const double startZ = lerp(entity->prevPosZ, entity->posZ, partialTicks) + offZ;
    x += offX;
    z += offZ;
    const double dx = static_cast<double>(static_cast<float>(endX - startX));
    const double dy = static_cast<double>(static_cast<float>(endY - startY));
    const double dz = static_cast<double>(static_cast<float>(endZ - startZ));

    renderDisable(RenderCapability::Texture2D);
    renderDisable(RenderCapability::Lighting);
    renderDisable(RenderCapability::CullFace);
    const int segments = 24;
    const double thickness = 0.025;
    // Two triangle strips (two sides of the rope), brown and dark brown every other step.
    for (int strip = 0; strip < 2; ++strip)
    {
        tessellator->startDrawing(5);
        for (int i = 0; i <= segments; ++i)
        {
            if (i % 2 == 0)
                tessellator->setColorRGBA_F(0.5f, 0.4f, 0.3f, 1.0f);
            else
                tessellator->setColorRGBA_F(0.35f, 0.28f, 0.21000001f, 1.0f);
            const float t = static_cast<float>(i) / 24.0f;
            const double px = x + dx * static_cast<double>(t);
            const double py = y + dy * static_cast<double>(t * t + t) * 0.5 +
                              static_cast<double>((24.0f - static_cast<float>(i)) / 18.0f + 0.125f);
            const double pz = z + dz * static_cast<double>(t);
            if (strip == 0)
            {
                tessellator->addVertex(static_cast<tess_coord_t>(px), static_cast<tess_coord_t>(py), static_cast<tess_coord_t>(pz));
                tessellator->addVertex(static_cast<tess_coord_t>(px + thickness), static_cast<tess_coord_t>(py + thickness), static_cast<tess_coord_t>(pz));
            }
            else
            {
                tessellator->addVertex(static_cast<tess_coord_t>(px), static_cast<tess_coord_t>(py + thickness), static_cast<tess_coord_t>(pz));
                tessellator->addVertex(static_cast<tess_coord_t>(px + thickness), static_cast<tess_coord_t>(py), static_cast<tess_coord_t>(pz + thickness));
            }
        }
        tessellator->draw();
    }
    renderEnable(RenderCapability::Lighting);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::CullFace);
}
