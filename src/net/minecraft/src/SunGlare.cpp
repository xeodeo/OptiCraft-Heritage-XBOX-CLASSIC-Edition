#include "SunGlare.h"

#include <algorithm>
#include <cmath>

#include "Block.h"
#include "EntityLivingBase.h"
#include "GameSettings.h"
#include "Material.h"
#include "MathHelper.h"
#include "ScaledResolution.h"
#include "Tessellator.h"
#include "Vec3D.h"
#include "World.h"
#include "WorldProvider.h"
#include "Minecraft.h"
#include "platform/RenderAPI.h"

namespace
{

constexpr float kTurn = 6.2831853f;

float clamp01(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// White-gold at noon, orange when low.
void sunColour(float height, float &r, float &g, float &b)
{
    const float low = clamp01(1.0f - height / 0.45f);
    r = 1.0f;
    g = 0.93f - 0.40f * low;
    b = 0.72f - 0.54f * low;
}

// Bright in the middle, nothing at the rim.
void fan(float x, float y, float radius, int sides, float r, float g, float b, float alpha)
{
    Tessellator &t = Tessellator::instance;
    t.startDrawing(6);
    t.setColorRGBA_F(r, g, b, alpha);
    t.addVertex(x, y, 0.0f);
    t.setColorRGBA_F(r, g, b, 0.0f);
    for (int i = 0; i <= sides; ++i)
    {
        const float a = -kTurn * i / sides; // the GUI's y points down: this order keeps the front face
        t.addVertex(x + MathHelper::cos(a) * radius, y + MathHelper::sin(a) * radius, 0.0f);
    }
    t.draw();
}

void skyFan(float y, float radius, float r, float g, float b, float alpha)
{
    Tessellator &t = Tessellator::instance;
    t.startDrawing(6);
    t.setColorRGBA_F(r, g, b, alpha);
    t.addVertex(0.0f, y, 0.0f);
    t.setColorRGBA_F(r, g, b, 0.0f);
    for (int i = 0; i <= 24; ++i)
    {
        const float a = kTurn * i / 24;
        t.addVertex(MathHelper::cos(a) * radius, y, MathHelper::sin(a) * radius);
    }
    t.draw();
}

// How much of the sun gets past the blocks near the camera, 0..1. One ray a frame, turning through
// five points of the disc, and averaged over time: walking behind a tree makes the glare flicker
// softly instead of switching. Blocks only, up to 40 away: hills further out are left to the sky.
float sunVisibility(World *world, double x, double y, double z, const float *dir)
{
    static float s_visible = 0.0f;
    static int s_ray = 0;
    static const float kOffset[5][2] = {{0.0f, 0.0f}, {0.05f, 0.0f}, {-0.05f, 0.0f}, {0.0f, 0.05f}, {0.0f, -0.05f}};
    s_ray = (s_ray + 1) % 5;
    // The sun moves in the x-y plane, so z and "along the path" span its disc.
    const float dx = dir[0] - dir[1] * kOffset[s_ray][0];
    const float dy = dir[1] + dir[0] * kOffset[s_ray][0];
    const float dz = kOffset[s_ray][1];
    float light = 1.0f;
    for (int step = 1; step <= 40 && light > 0.05f; ++step)
    {
        const int_t bx = MathHelper::floor_double(x + dx * step);
        const int_t by = MathHelper::floor_double(y + dy * step);
        const int_t bz = MathHelper::floor_double(z + dz * step);
        // Never ask for a chunk that is not there: that would load or generate it.
        if (by < 0 || by > 255 || !world->blockExists(bx, by, bz))
            break;
        const int_t id = world->getBlockId(bx, by, bz);
        if (id == 0)
            continue;
        if (Block::blocksList[id] != nullptr && Block::blocksList[id]->blockMaterial == Material::leaves)
            light *= 0.55f;
        else if (Block::opaqueCubeLookup[id])
            light = 0.0f;
    }
    s_visible += (light - s_visible) * 0.12f;
    return s_visible;
}

} // namespace

namespace SunGlare
{

void renderHalo(float celestialAngle, float clearSky)
{
    const float height = MathHelper::cos(celestialAngle * kTurn);
    renderShadeModel(RenderShadeModel::Smooth);
    renderDisable(RenderCapability::Texture2D);
    renderDisable(RenderCapability::CullFace);
    // Mixed towards the sun's colour, not added: the day sky and the clouds are close to white, and
    // adding light there only burns the whole view.
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    if (height > -0.2f)
    {
        float r, g, b;
        sunColour(height, r, g, b);
        const float low = clamp01(1.0f - height / 0.45f);
        const float power = clamp01((height + 0.2f) * 5.0f) * clearSky;
        skyFan(100.0f, 150.0f, r, g, b, (0.12f + 0.38f * low) * power);
        skyFan(100.0f, 55.0f, r, g, b, (0.25f + 0.40f * low) * power);
    }
    if (height < 0.2f)
        skyFan(-100.0f, 60.0f, 0.55f, 0.68f, 1.0f, 0.30f * clamp01((0.2f - height) * 5.0f) * clearSky);
    renderEnable(RenderCapability::CullFace);
    renderEnable(RenderCapability::Texture2D);
    renderShadeModel(RenderShadeModel::Flat);
    // What the sun and moon pictures, drawn next, expect.
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::One);
    renderColor4f(1.0f, 1.0f, 1.0f, clearSky);
}

void renderScreen(Minecraft *mc, float partialTicks, float fovDegrees)
{
    World *world = mc->theWorld;
    EntityLivingBase *view = mc->renderViewEntity;
    // The front third-person camera looks the other way; leave it without glare.
    if (world == nullptr || view == nullptr || world->worldProvider->worldType != 0 ||
        mc->gameSettings->thirdPersonView == 2)
        return;

    const float turn = world->getCelestialAngle(partialTicks) * kTurn;
    const float dir[3] = {-MathHelper::sin(turn), MathHelper::cos(turn), 0.0f};
    const float power = clamp01((dir[1] + 0.05f) * 8.0f) * (1.0f - world->getRainStrength(partialTicks));
    if (power <= 0.01f)
        return;

    const float yaw = (view->prevRotationYaw + (view->rotationYaw - view->prevRotationYaw) * partialTicks) * kTurn / 360.0f;
    const float pitch = (view->prevRotationPitch + (view->rotationPitch - view->prevRotationPitch) * partialTicks) * kTurn / 360.0f;
    const float sy = MathHelper::sin(yaw), cy = MathHelper::cos(yaw);
    const float sp = MathHelper::sin(pitch), cp = MathHelper::cos(pitch);
    const float ahead = -sy * cp * dir[0] - sp * dir[1] + cy * cp * dir[2];
    if (ahead <= 0.15f)
        return;
    const float right = -cy * dir[0] - sy * dir[2];
    const float up = -sy * sp * dir[0] + cp * dir[1] + cy * sp * dir[2];

    ScaledResolution size(mc->gameSettings, mc->displayWidth, mc->displayHeight);
    const float w = static_cast<float>(size.getScaledWidth());
    const float h = static_cast<float>(size.getScaledHeight());
    const float scale = h * 0.5f / (ahead * std::tan(fovDegrees * kTurn / 720.0f));
    const float x = w * 0.5f + right * scale;
    const float y = h * 0.5f - up * scale;
    // Fades while the sun leaves the picture instead of being cut at the border.
    const float outX = std::max(0.0f, std::fabs(x - w * 0.5f) - w * 0.5f);
    const float outY = std::max(0.0f, std::fabs(y - h * 0.5f) - h * 0.5f);
    const float inside = clamp01(1.0f - std::max(outX, outY) / (h * 0.35f));
    if (inside <= 0.0f)
        return;

    const float strength = power * inside *
        sunVisibility(world, view->prevPosX + (view->posX - view->prevPosX) * partialTicks,
                      view->prevPosY + (view->posY - view->prevPosY) * partialTicks + view->getEyeHeight(),
                      view->prevPosZ + (view->posZ - view->prevPosZ) * partialTicks, dir);
    if (strength <= 0.02f)
        return;

    float r, g, b;
    sunColour(dir[1], r, g, b);
    renderDisable(RenderCapability::Texture2D);
    renderDisable(RenderCapability::AlphaTest);
    renderDisable(RenderCapability::Fog);
    renderDisable(RenderCapability::DepthTest);
    renderDisable(RenderCapability::CullFace);
    renderDepthMask(false);
    renderEnable(RenderCapability::Blend);
    renderShadeModel(RenderShadeModel::Smooth);

    // Glow over whatever stands in front of the sky: mixed, like the halo, so it tints and never burns.
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    fan(x, y, h * 0.80f, 24, r, g, b, 0.34f * strength);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::One);
    fan(x, y, h * 0.15f, 16, 1.0f, 0.5f + 0.5f * g, 0.4f + 0.6f * b, 0.40f * strength);

    // Rays: a few thin triangles from the sun, long and short, turning slowly with the camera. Few and
    // faint on purpose: with 14 it looked like a drawn star.
    Tessellator &t = Tessellator::instance;
    const float spin = yaw * 0.35f + pitch * 0.2f;
    t.startDrawing(4);
    for (int i = 0; i < 6; ++i)
    {
        const float a = spin + kTurn * i / 6;
        const float length = h * (i % 2 == 0 ? 0.50f : 0.30f) * (0.85f + 0.15f * MathHelper::sin(a * 3.0f + yaw * 2.0f));
        const float half = i % 2 == 0 ? 0.022f : 0.032f;
        t.setColorRGBA_F(r, g, b, 0.17f * strength);
        t.addVertex(x, y, 0.0f);
        t.setColorRGBA_F(r, g, b, 0.0f);
        t.addVertex(x + MathHelper::cos(a - half) * length, y + MathHelper::sin(a - half) * length, 0.0f);
        t.addVertex(x + MathHelper::cos(a + half) * length, y + MathHelper::sin(a + half) * length, 0.0f);
    }
    t.draw();

    // Lens spots on the line from the sun through the middle of the picture.
    struct Spot { float along, radius, r, g, b, alpha; };
    static const Spot kSpots[] = {
        {0.55f, 0.045f, 1.0f, 0.75f, 0.35f, 0.22f}, {0.85f, 0.025f, 0.6f, 1.0f, 0.6f, 0.20f},
        {1.25f, 0.075f, 0.45f, 0.75f, 1.0f, 0.16f}, {1.60f, 0.035f, 1.0f, 0.55f, 0.75f, 0.20f},
        {1.95f, 0.120f, 0.55f, 0.65f, 1.0f, 0.12f}};
    for (const Spot &s : kSpots)
        fan(x + (w * 0.5f - x) * s.along, y + (h * 0.5f - y) * s.along, h * s.radius, 8, s.r, s.g, s.b, s.alpha * strength);

    renderShadeModel(RenderShadeModel::Flat);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderDisable(RenderCapability::Blend);
    renderDepthMask(true);
    renderEnable(RenderCapability::CullFace);
    renderEnable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::AlphaTest);
    renderEnable(RenderCapability::Texture2D);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace SunGlare
