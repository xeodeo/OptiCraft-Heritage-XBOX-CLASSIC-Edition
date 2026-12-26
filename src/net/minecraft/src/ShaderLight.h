#pragma once

#include "java/Type.h"

// "Shaders" option, light part. A PC shader pack relights the world per pixel; here the same look is
// put in the 16x16 lightmap (torch light x sky light) the GPU already multiplies over every block and
// mob, so it adds no draw, no texture and no pixel cost.
// The split in warm torch light + sun colour by hour + sky fill, and the torch curve
// (x*sqrt(x) + a sixth power near the flame), follow MakeUp - Ultra Fast (LGPL-3.0, Javier Garduno).
namespace ShaderLight
{

// Light colours of the 16 sky levels and the 16 torch levels: worked out once per update, not once
// per texel, because the lightmap is refilled while playing on a 733 MHz CPU.
struct Table
{
    float sky[16][3];
    float torch[16][3];
};

// daylight: World::func_35464_b (0.2 night .. 1 noon). celestialAngle: 0 noon, 0.5 midnight.
void build(Table &table, const float *brightness, float daylight, float celestialAngle, float rain,
           float torchFlicker, bool hasSky, bool isEnd, bool lightning);
void combine(const Table &table, int_t skyLevel, int_t torchLevel, float &red, float &green, float &blue);

} // namespace ShaderLight
