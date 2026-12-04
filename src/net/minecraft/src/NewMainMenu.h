#pragma once

#include "GuiScreen.h"
#include "NewMainMenuLayout.h"
#include "legacy/LegacyUiTexture.h"

#include <string>

class ModelBiped;
class ModelPlayer;

// Renderer/controller for the New "101" title screen, from erluza 997144c6
// (OptiCraft Heritage, base 1.2.5) and adapted by hand to this 1.5.2 tree.
// It is deliberately a GuiScreen subclass used only as a drawing helper (never
// registered as currentScreen) so the Gui primitives and zLevel conventions are
// available. GuiMainMenu owns it and performs the actions it reports.
//
// Differences from erluza's file:
//  - logo: legacyDrawTitleTexture() (our /legacy/title-ps2.png on PS2, the Xbox
//    title on Xbox) instead of a fixed /legacy/title.png;
//  - character and head: drawn from SkinManager::getActiveSkinTexture() with the
//    same ModelBiped/ModelPlayer pick as our GuiSkinSelector (64x32 vs 64x64 and
//    slim arms), because our SkinEntry/GuiSkinSelector API differs from his;
//  - no arrow texture and no focus outline (both unused in his draw path);
//  - labels go through uiText()/translateKey() so the Spanish build reads Spanish.
class NewMainMenu : public GuiScreen
{
public:
    enum class Action
    {
        None,
        Singleplayer,
        Multiplayer,
        Mods,
        Skins,
        Options,
        Play,
        Exit,
        PlayerSettings
    };

    explicit NewMainMenu(Minecraft *minecraft);
    ~NewMainMenu() override;

    void reset();

    void draw(int_t width, int_t height, int_t mouseX, int_t mouseY, float_t partialTick,
              bool legacyPanorama, const std::string &splashText, const std::string &versionLabel);

    Action clickAt(int_t x, int_t y, int_t button);
    Action activateFocused();
    bool keyTyped(int_t key);
    void moveFocus(int_t direction);

    // PS2 has 4 MB of VRAM: GuiMainMenu calls this when it leaves the title
    // for another screen so the menu's PNGs do not stay resident behind it.
    // LegacyUiTexture re-checks isTextureLoaded() on every resolve, so the
    // cached handles reload cleanly when the title comes back.
    static void releaseTextures(Minecraft *minecraft);

private:
    enum class Item
    {
        Play,
        Singleplayer,
        Multiplayer,
        Mods,
        Skins,
        Options,
        Exit,
        PlayerCard,
        Count
    };

    void drawOverlay(bool legacyPanorama);
    void drawLogo();
    void drawSplash(const std::string &splashText);
    void drawPlayerCard();
    void fitPlayerCard();
    void drawCharacter();
    void drawTabBar();
    void drawPlayPanel();
    void drawVersion(const std::string &versionLabel);
    void drawPlayerFace(const NewMainMenuRect &rect);
    void drawTextureRegion(int_t texture, const NewMainMenuRect &rect,
                           float_t u0, float_t v0, float_t u1, float_t v1);
    void drawShadow(int_t centerX, int_t groundY, int_t radiusX, int_t radiusY);
    int_t hitTest(int_t x, int_t y) const;
    Action actionFor(Item item) const;
    std::string playerName() const;

    NewMainMenuLayout m_layout;
    // Created on first draw, like GuiSkinSelector's preview models.
    ModelBiped *m_model32;
    ModelPlayer *m_model64;
    ModelPlayer *m_model64Slim;
    Item m_focus;
    Item m_hover;
    int_t m_lastWidth;
    int_t m_lastHeight;
    // Splash anchor: bottom-right of the logo actually drawn this frame.
    int_t m_splashX;
    int_t m_splashY;

    LegacyUiTexture m_icons;
    LegacyUiTexture m_tabBar;
    LegacyUiTexture m_tabSelected;
    LegacyUiTexture m_playerCard;
    LegacyUiTexture m_playerCardFocus;
    LegacyUiTexture m_playPanel;
    LegacyUiTexture m_playButton;
    LegacyUiTexture m_exitButton;
};
