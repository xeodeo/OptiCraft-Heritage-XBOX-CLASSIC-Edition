#pragma once

class Minecraft;

// Unattended benchmark for xemu test builds (see XboxBench.cpp). Only exists
// in XBOX_AUTOPILOT builds; release builds never read D:\bench.txt.
namespace XboxBench
{
bool wanted();
// Title screen: start the benchmark world. False when D:\bench.txt is absent.
bool startFromTitle(Minecraft *mc);
// Once per client tick, before the world's entities update.
void tick(Minecraft *mc);
}
