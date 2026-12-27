#include "RenderBoat.h"
#include "ModelBoat.h"
#include "EntityBoat.h"
#include "MathHelper.h"
#include "ModelBase.h"
#include "Entity.h"
#include "RenderEngine.h"
#include "RenderManager.h"
#include "platform/RenderAPI.h"

#include <vector>

namespace
{
// Water patches queued by renderBoat, drawn by flushWaterPatches.
struct PendingWaterPatch
{
    RenderBoat *renderer;
    float x, y, z;
    float yaw;
    float hurtAngle;
};
std::vector<PendingWaterPatch> s_pendingWaterPatches;

// Java 1.16.5 BoatRenderer texture (oak; the port has one boat). Kept at the
// 1.9+ path so a pack that has it overrides it; it ships in the 1.6.4 data/pak.
const char *const kModernBoatTexture = "/textures/entity/boat/oak.png";
}

RenderBoat::RenderBoat() {
    shadowSize = 0.5f;
    modelBoat = new ModelBoat();
}

RenderBoat::~RenderBoat()
{
    delete modelBoat;
    modelBoat = nullptr;
}

bool RenderBoat::modernTextureAvailable() {
    RenderEngine *engine = renderManager != nullptr ? renderManager->renderEngine : nullptr;
    if (engine == nullptr)
        return false;
    engine->getTexture(kModernBoatTexture);
    return !engine->isTextureFailed(kModernBoatTexture);
}

void RenderBoat::renderBoat(EntityBoat* entityBoat, double d, double d1, double d2, float f, float f1) {
    ModelBoat *model = static_cast<ModelBoat *>(modelBoat);
    if (!modernTextureAvailable()) {
        renderLegacyBoat(entityBoat, d, d1, d2, f, f1);
        return;
    }
    // Java 1.16.5 BoatRenderer.render. Java's position is the bottom of the box,
    // this engine's posY is yOffset (0.3) above it; its yaw is Java's yRot - 90.
    renderPushMatrix();
    renderTranslate((float)d, (float)(d1 - (double)entityBoat->yOffset + 0.375), (float)d2);
    renderRotate(180.0f - EntityBoat::modernYawFromLegacy(f), 0.0f, 1.0f, 0.0f);
    float f2 = (float)entityBoat->getTimeSinceHit() - f1;
    float f3 = (float)entityBoat->getDamageTaken() - f1;
    if (f3 < 0.0f) {
        f3 = 0.0f;
    }
    if (f2 > 0.0f) {
        renderRotate(((MathHelper::sin(f2) * f2 * f3) / 10.0f) * (float)entityBoat->getForwardDirection(), 1.0f, 0.0f, 0.0f);
    }
    renderScale(-1.0f, -1.0f, 1.0f);
    renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
    loadTexture(kModernBoatTexture);
    model->renderModern(entityBoat, f1, 0.0625f);
    renderPopMatrix();
    if (!entityBoat->isBoatUnderWater()) {
        // RenderType.waterMask is batched in Java and drawn after the entities;
        // drawn here, a passenger rendered after the boat would lose its legs.
        const float hurtAngle = f2 > 0.0f
            ? ((MathHelper::sin(f2) * f2 * f3) / 10.0f) * (float)entityBoat->getForwardDirection()
            : 0.0f;
        s_pendingWaterPatches.push_back({this, (float)d, (float)(d1 - (double)entityBoat->yOffset + 0.375),
                                         (float)d2, EntityBoat::modernYawFromLegacy(f), hurtAngle});
    }
}

void RenderBoat::discardWaterPatches() {
    s_pendingWaterPatches.clear();
}

// Depth only (colour writes off), after all entities and before the 1.6.4
// translucent pass that draws the water, so the water surface stays out of the hull.
void RenderBoat::flushWaterPatches() {
    if (s_pendingWaterPatches.empty())
        return;
    renderColorMask(false, false, false, false);
    for (const PendingWaterPatch &patch : s_pendingWaterPatches) {
        renderPushMatrix();
        renderTranslate(patch.x, patch.y, patch.z);
        renderRotate(180.0f - patch.yaw, 0.0f, 1.0f, 0.0f);
        if (patch.hurtAngle != 0.0f)
            renderRotate(patch.hurtAngle, 1.0f, 0.0f, 0.0f);
        renderScale(-1.0f, -1.0f, 1.0f);
        renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
        patch.renderer->loadTexture(kModernBoatTexture);
        static_cast<ModelBoat *>(patch.renderer->modelBoat)->renderWaterPatch(0.0625f);
        renderPopMatrix();
    }
    renderColorMask(true, true, true, true);
    s_pendingWaterPatches.clear();
}

void RenderBoat::renderLegacyBoat(EntityBoat* entityBoat, double d, double d1, double d2, float f, float f1) {
    renderPushMatrix();
    renderTranslate((float)d, (float)d1, (float)d2);
    renderRotate(180.0f - f, 0.0f, 1.0f, 0.0f);

    float f2 = (float)entityBoat->getTimeSinceHit() - f1;
    float f3 = (float)entityBoat->getDamageTaken() - f1;
    if (f3 < 0.0f) {
        f3 = 0.0f;
    }
    if (f2 > 0.0f) {
        renderRotate(((MathHelper::sin(f2) * f2 * f3) / 10.0f) * (float)entityBoat->getForwardDirection(), 1.0f, 0.0f, 0.0f);
    }

    loadTexture("/item/boat.png");

    renderScale(-1.0f, -1.0f, 1.0f);
    modelBoat->render(0.0f, 0.0f, -0.1f, 0.0f, 0.0f, 0.0625f);

    renderPopMatrix();
}

void RenderBoat::doRender(Entity* entity, double d, double d1, double d2, float f, float f1) {
    renderBoat((EntityBoat*)entity, d, d1, d2, f, f1);
}
