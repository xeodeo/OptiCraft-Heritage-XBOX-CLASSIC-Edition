#pragma once

class Minecraft;

// "Shaders" option, sun part: the glow around the sun and moon in the sky, and the glare on the
// picture when the camera looks towards the sun (haze, veil and lens spots). PC packs do it with a
// blurred copy of the screen; here it is a few additive triangle fans, so it needs no render target.
namespace SunGlare
{

// Inside RenderGlobal::renderSky, in the turned frame where the sun is at y=+100 and the moon at -100.
void renderHalo(float celestialAngle, float clearSky);
// Over the finished world picture, before the HUD.
void renderScreen(Minecraft *mc, float partialTicks, float fovDegrees);

#if XBOX_AUTOPILOT
// Test builds: the same view without the lens spots, to compare.
extern bool testNoSpots;
#endif

} // namespace SunGlare
