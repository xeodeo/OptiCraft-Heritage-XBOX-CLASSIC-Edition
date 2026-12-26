#pragma once

// Super Secret Settings (Java 1.7.10 EntityRenderer.activateNextShader, shaders/post/*.json) on the
// Xbox: the GLSL post effects redone with NV2A register-combiner pixel shaders. See XboxPostFx.cpp.

namespace postfx
{

// Java 1.7.10 EntityRenderer.shaderResourceLocations, same order. The ones the NV2A cannot do at
// 60 fps are listed but never selected (isAvailable() == false).
enum Effect
{
    NOTCH = 0,
    FXAA,
    ART,
    BUMPY,
    BLOBS2,
    PENCIL,
    COLOR_CONVOLVE,
    DECONVERGE,
    FLIP,
    INVERT,
    NTSC,
    OUTLINE,
    PHOSPHOR,
    SCAN_PINCUSHION,
    SOBEL,
    BITS,
    DESATURATE,
    GREEN,
    BLUR,
    WOBBLE,
    BLOBS,
    ANTIALIAS,
    EFFECT_COUNT,
    OFF = EFFECT_COUNT
};

bool isAvailable(int effect);
// "notch", "fxaa", ... (the json file name), for logs and the toast.
const char *effectName(int effect);

// Applies `effect` to the world picture now in the back buffer (call after renderWorld, before the
// HUD). `timeSeconds` drives wobble. OFF frees every resource and returns at once.
void apply(int effect, float timeSeconds);
// Frees render targets and look-up textures (effect switched off, world closed).
void release();

} // namespace postfx
