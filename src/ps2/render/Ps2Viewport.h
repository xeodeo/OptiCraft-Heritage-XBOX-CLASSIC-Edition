#pragma once

#ifdef PS2_PLATFORM

void ps2_viewport_set(int x, int y, int width, int height);
void ps2_viewport_get(int* values);
float ps2_viewport_width();
float ps2_viewport_height();
// renderScissorPixels: clip to a back-buffer rectangle; disable restores the
// viewport's own clip.
void ps2_scissor_pixels(bool enable, int x, int y, int width, int height);

#endif // PS2_PLATFORM
