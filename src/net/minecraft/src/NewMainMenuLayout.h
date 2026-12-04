// From erluza 997144c6 (OptiCraft Heritage "101" title screen), copied as is:
// pure geometry with no platform or engine dependency, so it ports unchanged.
#pragma once

#include "java/Type.h"

struct NewMainMenuRect
{
    int_t x = 0;
    int_t y = 0;
    int_t w = 0;
    int_t h = 0;

    bool contains(int_t px, int_t py) const
    {
        return px >= x && py >= y && px < x + w && py < y + h;
    }
    int_t right() const { return x + w; }
    int_t bottom() const { return y + h; }
};

// Pure, platform-neutral layout for the New Heritage title screen. Keeping the
// geometry here makes the 4:3 and 16:9 compositions testable without a display.
struct NewMainMenuLayout
{
    static constexpr int_t TAB_COUNT = 5;

    NewMainMenuRect logo;
    NewMainMenuRect playerCard;
    NewMainMenuRect playerFace;
    NewMainMenuRect character;
    NewMainMenuRect tabBar;
    NewMainMenuRect tabs[TAB_COUNT];
    NewMainMenuRect playPanel;
    NewMainMenuRect playButton;
    NewMainMenuRect exitButton;
    int_t iconSize = 0;
    int_t characterGroundY = 0;
    int_t splashX = 0;
    int_t splashY = 0;
    int_t footerY = 0;
    int_t versionX = 0;
    int_t versionY = 0;

    static NewMainMenuLayout compute(int_t width, int_t height);
};
