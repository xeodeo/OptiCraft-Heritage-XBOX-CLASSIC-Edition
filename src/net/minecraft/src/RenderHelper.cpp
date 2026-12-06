#include "RenderHelper.h"
#include "Vec3D.h"
#include "platform/PlatformTuning.h"
#include "platform/RenderAPI.h"
#include "platform/RenderLightingProfile.h"

#include <cmath>

std::vector<float> RenderHelper::field_1695_a(16);

RenderHelper::RenderHelper() {
}

void RenderHelper::disableStandardItemLighting() {
    renderDisable(RenderCapability::Lighting);
    renderDisable(RenderCapability::Light0);
    renderDisable(RenderCapability::Light1);
    renderDisable(RenderCapability::ColorMaterial);
}

void RenderHelper::enableStandardItemLighting() {
    renderEnable(RenderCapability::Lighting);
    renderEnable(RenderCapability::Light0);
    renderEnable(RenderCapability::Light1);
    renderEnable(RenderCapability::ColorMaterial);
    renderColorMaterial(RenderFace::FrontAndBack, RenderColorMaterialMode::AmbientAndDiffuse);
    const RenderLightingProfile lightingProfile = renderGetStandardItemLightingProfile();
    const float f = lightingProfile.ambient;
    const float f1 = lightingProfile.diffuse;
    const float f2 = 0.0f;
    // WHY: Stack float[4] arrays avoid 9 heap std::vector<float> allocations per
    // call (18/frame in GuiContainerCreative, plus entities and HUD items).
#if PLATFORM_FLOAT_VERTEX_MATH
    const float lightX = 0.2f;
    const float lightY = 1.0f;
    const float lightZ = -0.7f;
    const float inverseLightLength = 1.0f / std::sqrt(lightX * lightX + lightY * lightY + lightZ * lightZ);
    const float light0Pos[4] = {
        lightX * inverseLightLength,
        lightY * inverseLightLength,
        lightZ * inverseLightLength,
        0.0f
    };
    const float light1Pos[4] = {
        -lightX * inverseLightLength,
        lightY * inverseLightLength,
        -lightZ * inverseLightLength,
        0.0f
    };
#else
    Vec3D* vec3d = Vec3D::createVector(0.20000000298023224, 1.0, -0.69999998807907104);
    vec3d = vec3d->normalize();
    const float light0Pos[4] = {
        static_cast<float>(vec3d->xCoord),
        static_cast<float>(vec3d->yCoord),
        static_cast<float>(vec3d->zCoord),
        0.0f
    };
    vec3d = Vec3D::createVector(-0.20000000298023224, 1.0, 0.69999998807907104);
    vec3d = vec3d->normalize();
    const float light1Pos[4] = {
        static_cast<float>(vec3d->xCoord),
        static_cast<float>(vec3d->yCoord),
        static_cast<float>(vec3d->zCoord),
        0.0f
    };
#endif
    const float lightDiffuse[4] = { f1, f1, f1, 1.0f };
    const float lightAmbient[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const float lightSpecular[4] = { f2, f2, f2, 1.0f };

    renderLightfv(0, RenderLightParameter::Position, light0Pos);
    renderLightfv(0, RenderLightParameter::Diffuse, lightDiffuse);
    renderLightfv(0, RenderLightParameter::Ambient, lightAmbient);
    renderLightfv(0, RenderLightParameter::Specular, lightSpecular);

    renderLightfv(1, RenderLightParameter::Position, light1Pos);
    renderLightfv(1, RenderLightParameter::Diffuse, lightDiffuse);
    renderLightfv(1, RenderLightParameter::Ambient, lightAmbient);
    renderLightfv(1, RenderLightParameter::Specular, lightSpecular);

    renderShadeModel(RenderShadeModel::Flat);
    const float lightModelAmbient[4] = { f, f, f, 1.0f };
    renderLightModelAmbient(lightModelAmbient);
}

void RenderHelper::enableGUIStandardItemLighting() {
    renderPushMatrix();
    renderRotate(-30.0f, 0.0f, 1.0f, 0.0f);
    renderRotate(165.0f, 1.0f, 0.0f, 0.0f);
    enableStandardItemLighting();
    renderPopMatrix();
}

std::vector<float> RenderHelper::createFloatBufferFromDoubles(double d, double d1, double d2, double d3) {
    return createFloatBuffer((float)d, (float)d1, (float)d2, (float)d3);
}

std::vector<float> RenderHelper::createFloatBuffer(float f, float f1, float f2, float f3) {
    std::vector<float> buffer(4);
    buffer[0] = f;
    buffer[1] = f1;
    buffer[2] = f2;
    buffer[3] = f3;
    return buffer;
}
