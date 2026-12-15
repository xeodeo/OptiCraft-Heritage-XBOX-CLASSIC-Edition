#pragma once

// Output resolution of the Xbox build, decided once at startup.
//
// The same XBE ships twice in the game folder: default.xbe always runs at
// 640x480, and a copy with "720" in its file name (OptiCraft_720p.xbe) asks
// for 1280x720 progressive. 720p is only used when the dashboard has it
// enabled (component cable, XC_VIDEO_FLAGS_HDTV_720p); otherwise that copy
// falls back to 640x480 as well.
namespace XboxVideoMode
{
int width();
int height();
bool isHd();

// 4:3 inside the 720p frame (user 15-12: a 4:3 TV fed by component cables may
// accept 720p and squash it). The game then draws into a 960x720 column centred
// in the 1280x720 back buffer and the sides stay black. Only in 720p.
void setPillarbox(bool on);
bool pillarbox();
int viewWidth();   // width the game sees: 960 with bars, else width()
int viewOffsetX(); // left bar width in pixels
}
