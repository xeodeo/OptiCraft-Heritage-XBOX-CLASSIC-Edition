#include "ReiMinimapMod.h"
#include "ReiMinimap.h"
#include "GuiMinimapMenu.h"
#if XBOX_AUTOPILOT
#include <cstdio>
#endif

ReiMinimapMod::ReiMinimapMod()
    : m_enabled(false)
{
}

bool ReiMinimapMod::isEnabled() const
{
    return m_enabled;
}

void ReiMinimapMod::setEnabled(bool state)
{
    m_enabled = state;
    ReiMinimap::getInstance().setEnabled(state);
}

GuiScreen *ReiMinimapMod::createConfigScreen(GuiScreen *parent)
{
    return new GuiMinimapMenu(parent, 0);
}

void ReiMinimapMod::onInit(Minecraft *mc)
{
    ReiMinimap::getInstance().init(mc);
    ReiMinimap::getInstance().setEnabled(m_enabled);
}

void ReiMinimapMod::onTick()
{
    if (!m_enabled)
        return;
    ReiMinimap::getInstance().update();
}

void ReiMinimapMod::onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick)
{
    if (!m_enabled)
        return;
#if XBOX_AUTOPILOT
    // Test builds: D:/nominimap.txt hides the map (clean screenshots).
    static int hidden = -1;
    if (hidden < 0)
    {
        FILE *f = std::fopen("D:\\nominimap.txt", "r");
        hidden = f != nullptr ? 1 : 0;
        if (f != nullptr)
            std::fclose(f);
    }
    if (hidden == 1)
        return;
#endif
    ReiMinimap::getInstance().render(gui, screenWidth, screenHeight, partialTick);
}
