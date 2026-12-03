#pragma once

#include "java/Type.h"

class Minecraft;

// From erluza 574be913: runtime view-distance policy.
// On PS2 this walks the 16-block rung ladder in Ps2CoreTuning.h (1..6 chunks,
// default 2 = 32 blocks, capped at 3 in multiplayer for the 32 MB budget).
// On Xbox and every other platform, every function returns the exact same
// compile-time PLATFORM_* constant as before.

// Guaranteed visible chunk radius around the player, in chunks.
int_t platformViewDistanceVisibleRadius();
int_t platformViewDistanceVisibleDiameter();

// Resident chunk window that feeds the render window (loadRadius + unloadRadius).
int_t platformViewDistanceChunkCacheRadius();
int_t platformViewDistanceChunkUnloadRadius();

// Fine-distance bounds in blocks (for Video Settings sliders and options.txt)
// and the granularity they snap to.
int_t platformViewDistanceMinFineBlocks();
int_t platformViewDistanceMaxFineBlocks();
int_t platformViewDistanceFineStepBlocks();

// Snaps a fine distance onto the platform bounds/ladder.
int_t platformViewDistanceClampFine(int_t fineBlocks);

// PS2 only: pushes the selected rung into the live world's chunk provider.
// Safe without a world; a no-op on Xbox and all other platforms.
void platformViewDistanceApplyToWorld(Minecraft *minecraft);
