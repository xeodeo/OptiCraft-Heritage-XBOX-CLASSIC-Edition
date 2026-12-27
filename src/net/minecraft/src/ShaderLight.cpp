#include "ShaderLight.h"

#include <algorithm>
#include <cmath>

namespace
{
// Night is blue and dim but never black: a TV crushes the darkest steps, and there is no eye
// adaptation as in the PC packs to bring them back.
const float kDay[3] = {1.12f, 1.02f, 0.78f};
// Daylight that no longer sees the open sky: under trees and overhangs. Cool and darker, so the
// warm sun next to it reads as sun (user 26-12: caves looked great, outdoors barely changed).
const float kShade[3] = {0.60f, 0.72f, 0.96f};
// A redder one (0.66, 0.40) turned dirt and the hand blood red once Brightness kept the hue.
const float kSunset[3] = {1.10f, 0.77f, 0.54f};
const float kNight[3] = {0.13f, 0.19f, 0.36f};
const float kRain[3] = {0.62f, 0.68f, 0.76f};
const float kTorch[3] = {1.15f, 0.66f, 0.32f};
const float kFloor[3] = {0.035f, 0.038f, 0.050f};
// Java gives the End a fixed green-grey ambient; a purple one here, about as bright.
const float kEnd[3] = {0.24f, 0.20f, 0.30f};

// Straight up to the knee, then bends; the caller clamps at 1. Bending towards 1 itself left full
// sun at 0.87, darker and greyer than without the option.
float shoulder(float x)
{
    const float knee = 0.70f;
    if (x <= knee)
        return x;
    const float over = x - knee;
    const float room = 0.80f;
    return knee + room * over / (over + room);
}
} // namespace

void ShaderLight::build(Table &table, const float *brightness, float daylight, float celestialAngle,
                        float rain, float torchFlicker, bool hasSky, bool isEnd, bool lightning)
{
    const float sunHeight = std::cos(celestialAngle * 6.2831853f);
    const float day = std::max(0.0f, std::min(1.0f, (daylight - 0.2f) / 0.8f));
    // Peaks with the sun a little over the horizon and is gone by mid-morning; rain hides the sun.
    const float low = std::max(0.0f, 1.0f - std::fabs(sunHeight - 0.12f) / 0.38f);
    const float sunset = low * low * (3.0f - 2.0f * low) * (1.0f - rain);

    float sun[3];
    for (int_t c = 0; c < 3; ++c)
    {
        float lit = kDay[c] + (kSunset[c] - kDay[c]) * sunset;
        lit += (kRain[c] - lit) * rain;
        sun[c] = kNight[c] + (lit - kNight[c]) * day;
        // Lightning lights the sky fully in Java, whatever the hour.
        if (lightning)
            sun[c] = 1.0f;
    }

    for (int_t level = 0; level < 16; ++level)
    {
        const float x = level / 15.0f;
        const float x2 = x * x;
        const float torch = (x * std::sqrt(x) * 0.72f + x2 * x2 * x2 * 0.45f) * (torchFlicker * 0.07f + 1.0f);
        // 1 from the open sky down to 0 seven levels in; night, rain and lightning have no shade.
        const float open = std::max(0.0f, std::min(1.0f, (level - 8) / 7.0f));
        const float shade = lightning ? 0.0f : (1.0f - open * open) * day * (1.0f - rain);
        for (int_t c = 0; c < 3; ++c)
        {
            table.sky[level][c] = hasSky ? brightness[level] * sun[c] * (1.0f + (kShade[c] - 1.0f) * shade) : 0.0f;
            table.torch[level][c] = torch * kTorch[c];
        }
    }
    // Nether and End have no sky light: their brightness table carries Java's ambient light, kept
    // so they do not turn darker than without the option.
    if (!hasSky)
        for (int_t level = 0; level < 16; ++level)
            for (int_t c = 0; c < 3; ++c)
                table.sky[level][c] = isEnd ? kEnd[c] : brightness[0];
}

void ShaderLight::combine(const Table &table, int_t skyLevel, int_t torchLevel, float &red, float &green, float &blue)
{
    red = shoulder(kFloor[0] + table.sky[skyLevel][0] + table.torch[torchLevel][0]);
    green = shoulder(kFloor[1] + table.sky[skyLevel][1] + table.torch[torchLevel][1]);
    blue = shoulder(kFloor[2] + table.sky[skyLevel][2] + table.torch[torchLevel][2]);
}
