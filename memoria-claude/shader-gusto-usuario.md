---
name: shader-gusto-usuario
description: How the user wants the Xbox shader to look (sun, lens spots, wind); apply it when porting the shader to 1.6.4, 1.5.2 and 1.2.5
metadata:
  type: feedback
---

Confirmed 26-12-2026 from the videos: keep the lens spots, keep the slower wind sway. Rejected: the six-ray star around
the sun ("no me gustan, así no se ve en PC, son más difuminados") and a sun that is too strong when looking straight at it.
The replacement is a round, diffuse haze (`unevenGlow` in `SunGlare.cpp`); the user had not judged it yet that day.

**Why:** the reference is how PC shader packs look: soft, never line-like or exaggerated.
**How to apply:** port these same values to the other versions, and show a before/after video before changing the look.
Check that the video window really opened. Related: [[shaders-usar-cualquiera]], [[paridad-consolas]].
