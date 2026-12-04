// New "101" title screen, from erluza 997144c6 / 7dfa6be1 (OptiCraft Heritage,
// base 1.2.5). Ported by hand: there is no shared history with erluza's tree, so
// every engine call below was checked against our 1.5.2 API. See NewMainMenu.h
// for what differs from his file.
#include "NewMainMenu.h"

#include "Minecraft.h"
#include "GameSettings.h"
#include "SoundManager.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "ModelBiped.h"
#include "ModelPlayer.h"
#include "ModelRenderer.h"
#include "Tessellator.h"
#include "UiStrings.h"
#include "StringTranslate.h"
#include "MathHelper.h"
#include "skin/SkinManager.h"
#include "legacy/LegacyMainMenuLayout.h"
#include "legacy/LegacyUiAssets.h"
#include "java/System.h"
#include "platform/RenderAPI.h"
#include "pc/lwjgl/Keyboard.h"

#include <algorithm>
#include <cmath>

namespace
{
// Only the PNGs the title actually draws. erluza's arrow_down.png, logo1/logo2
// and the welcome_blocks/copper/netherite art are not shipped: the arrow was
// never drawn, the logo is ours, and the welcome art shows 1.16 content
// (copper, netherite) that this 1.5.2 port does not have.
const char *const NEW_MENU_TEXTURES[] = {
    "/gui/newmainmenu/icons.png",
    "/gui/newmainmenu/tabbar.png",
    "/gui/newmainmenu/tab_selected.png",
    "/gui/newmainmenu/player_card.png",
    "/gui/newmainmenu/player_card_focus.png",
    "/gui/newmainmenu/play_panel.png",
    "/gui/newmainmenu/button_play.png",
    "/gui/newmainmenu/button_exit.png",
    "/gui/newmainmenu/welcome_panel.png",
};
}

NewMainMenu::NewMainMenu(Minecraft *minecraft)
    : m_model32(nullptr)
    , m_model64(nullptr)
    , m_model64Slim(nullptr)
    , m_focus(Item::Play)
    , m_hover(Item::Count)
    , m_lastWidth(-1)
    , m_lastHeight(-1)
    , m_splashX(0)
    , m_splashY(0)
    , m_icons(NEW_MENU_TEXTURES[0])
    , m_tabBar(NEW_MENU_TEXTURES[1])
    , m_tabSelected(NEW_MENU_TEXTURES[2])
    , m_playerCard(NEW_MENU_TEXTURES[3])
    , m_playerCardFocus(NEW_MENU_TEXTURES[4])
    , m_playPanel(NEW_MENU_TEXTURES[5])
    , m_playButton(NEW_MENU_TEXTURES[6])
    , m_exitButton(NEW_MENU_TEXTURES[7])
{
    mc = minecraft;
    fontRenderer = minecraft != nullptr ? minecraft->fontRenderer : nullptr;
    zLevel = 0.0f;
}

NewMainMenu::~NewMainMenu()
{
    delete m_model32;
    delete m_model64;
    delete m_model64Slim;
}

void NewMainMenu::releaseTextures(Minecraft *minecraft)
{
    if (minecraft == nullptr || minecraft->renderEngine == nullptr)
        return;
    for (const char *path : NEW_MENU_TEXTURES)
        minecraft->renderEngine->releaseTexture(path);
}

void NewMainMenu::reset()
{
    m_focus = Item::Play;
    m_hover = Item::Count;
    m_lastWidth = -1;
    m_lastHeight = -1;
}

std::string NewMainMenu::playerName() const
{
    if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->playerName.empty())
        return mc->gameSettings->playerName;
    return "Player";
}

void NewMainMenu::draw(int_t width, int_t height, int_t mouseX, int_t mouseY, float_t,
                       bool legacyPanorama, const std::string &splashText, const std::string &versionLabel)
{
    this->width = width;
    this->height = height;
    if (mc == nullptr)
        return;
    fontRenderer = mc->fontRenderer;
    zLevel = 0.0f;

    if (width != m_lastWidth || height != m_lastHeight)
    {
        m_layout = NewMainMenuLayout::compute(width, height);
        m_lastWidth = width;
        m_lastHeight = height;
    }
    fitPlayerCard();

    m_hover = Item::Count;
    const int_t hover = hitTest(mouseX, mouseY);
    if (hover >= 0)
        m_hover = static_cast<Item>(hover);

    // PS2 04-12: the user saw a horizontal band flickering near the logo. The 2D layers (wash, logo,
    // splash) are flat quads at the same depth; with the depth test left on by the panorama/skybox the
    // GS z-fights them frame to frame. 2D needs no depth: drawCharacter() turns it on for the model only.
    renderDisable(RenderCapability::DepthTest);
    drawOverlay(legacyPanorama);
    drawLogo();
    drawSplash(splashText);
    drawPlayerCard();
    drawCharacter();
    drawTabBar();
    drawPlayPanel();
    drawVersion(versionLabel);
}

void NewMainMenu::drawOverlay(bool legacyPanorama)
{
    if (legacyPanorama)
    {
        // Same soft wash as our Legacy title (GuiMainMenu::drawScreen): the
        // strip panorama already carries the scene.
        drawGradientRect(0, 0, width, height,
                         static_cast<int_t>(0x18000000u), static_cast<int_t>(0x50000000u));
        return;
    }

    // Cubemap fallback: darken enough for the grey panels and small labels to
    // read, without hiding it (erluza's values).
    drawGradientRect(0, 0, width, height / 2,
                     static_cast<int_t>(0x70000000u), 0x00000000);
    drawGradientRect(0, height / 3, width, height,
                     0x00000000, static_cast<int_t>(0x90000000u));
}

void NewMainMenu::drawLogo()
{
    m_splashX = m_layout.splashX;
    m_splashY = m_layout.splashY;
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    // erluza drew /legacy/title.png into a fixed 995x205 box. Our title art
    // differs per console (title-ps2.png on PS2, see LegacyUiPolicy), so the
    // shared Legacy helper picks and fits it inside his logo box, and the
    // splash follows the rectangle really drawn.
    LegacyMainMenuLayout titleLayout{};
    titleLayout.titleY = m_layout.logo.y;
    titleLayout.titleMaxWidth = m_layout.logo.w;
    titleLayout.titleMaxHeight = m_layout.logo.h;
    LegacyUiRect drawn{};
    if (legacyDrawTitleTexture(mc, titleLayout, width, zLevel, &drawn) && drawn.width > 0)
    {
        m_splashX = drawn.x + drawn.width - (drawn.width * 35) / 1000;
        m_splashY = drawn.y + drawn.height - 2;
        return;
    }

    if (fontRenderer != nullptr)
    {
        const float scale = std::max(1.0f, static_cast<float>(m_layout.logo.w) / 330.0f);
        renderPushMatrix();
        renderTranslate(static_cast<float>(m_layout.logo.x + m_layout.logo.w / 2),
                        static_cast<float>(m_layout.logo.y + m_layout.logo.h / 2), 0.0f);
        renderScale(scale, scale, scale);
        fontRenderer->drawString("OPTICRAFT", -fontRenderer->getStringWidth("OPTICRAFT") / 2,
                                 -4, static_cast<int_t>(0xffffffffu));
        renderPopMatrix();
    }
}

void NewMainMenu::drawSplash(const std::string &splashText)
{
    if (fontRenderer == nullptr || splashText.empty())
        return;

    const float raw = 1.8f - MathHelper::abs(MathHelper::sin(
        (static_cast<float>(System::currentTimeMillis() % 1000LL) / 1000.0f) * 3.1415927f * 2.0f) * 0.1f);
    float scale = raw * static_cast<float>(m_layout.logo.w) / 620.0f;
    scale = std::max(0.62f, std::min(1.45f, scale));

    const float textWidth = static_cast<float>(fontRenderer->getStringWidth(splashText)) * scale;
    float centerX = static_cast<float>(m_splashX);
    if (centerX + textWidth * 0.5f > static_cast<float>(width - 4))
        centerX = static_cast<float>(width - 4) - textWidth * 0.5f;
    if (centerX - textWidth * 0.5f < 4.0f)
        centerX = 4.0f + textWidth * 0.5f;

    renderPushMatrix();
    renderTranslate(centerX, static_cast<float>(m_splashY + 5), 0.0f);
    renderRotate(-20.0f, 0.0f, 0.0f, 1.0f);
    renderScale(scale, scale, scale);
    fontRenderer->drawStringWithShadow(splashText, -fontRenderer->getStringWidth(splashText) / 2,
                                       -8, 0xffff00);
    renderPopMatrix();
}

void NewMainMenu::fitPlayerCard()
{
    if (fontRenderer == nullptr)
        return;

    const int_t baseWidth = m_layout.playerCard.w;
    const int_t desiredWidth = fontRenderer->getStringWidth(playerName()) + 20;
    const int_t maxRight = m_layout.logo.x > m_layout.playerCard.x
        ? m_layout.logo.x - 8 : m_layout.playerCard.right();
    const int_t maxWidth = std::min<int_t>(160, std::max<int_t>(baseWidth, maxRight - m_layout.playerCard.x));
    m_layout.playerCard.w = std::min<int_t>(maxWidth, std::max<int_t>(baseWidth, desiredWidth));
    m_layout.playerFace.x = m_layout.playerCard.x + (m_layout.playerCard.w - m_layout.playerFace.w) / 2;
}

void NewMainMenu::drawPlayerCard()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const bool selected = m_focus == Item::PlayerCard || m_hover == Item::PlayerCard;
    const int_t cardTexture = (selected ? m_playerCardFocus : m_playerCard).resolve(mc->renderEngine);
    if (cardTexture >= 0)
        legacyDrawUiTextureNineSlice(cardTexture, m_layout.playerCard.x, m_layout.playerCard.y,
                                     m_layout.playerCard.w, m_layout.playerCard.h, 24, 24, 4, zLevel);
    else
        drawGradientRect(m_layout.playerCard.x, m_layout.playerCard.y,
                         m_layout.playerCard.right(), m_layout.playerCard.bottom(),
                         static_cast<int_t>(selected ? 0xff3a6a30u : 0xff3a3a40u),
                         static_cast<int_t>(0xff1a1a1eu));

    drawRect(m_layout.playerFace.x - 1, m_layout.playerFace.y - 1,
             m_layout.playerFace.right() + 1, m_layout.playerFace.bottom() + 1,
             static_cast<int_t>(0xff101012u));
    drawPlayerFace(m_layout.playerFace);

    if (fontRenderer == nullptr)
        return;

    const std::string name = playerName();
    const int_t textX = m_layout.playerCard.x + 5;
    const int_t available = std::max<int_t>(1, m_layout.playerCard.w - 10);
    const int_t nameY = m_layout.playerFace.bottom() + 4;
    const int_t nameWidth = fontRenderer->getStringWidth(name);
    const float scale = nameWidth <= available
        ? 1.0f
        : std::max(0.55f, static_cast<float>(available) / static_cast<float>(nameWidth));

    if (scale >= 0.999f)
    {
        fontRenderer->drawString(name, textX + (available - nameWidth) / 2,
                                 nameY, static_cast<int_t>(0xffffffffu));
    }
    else
    {
        const int_t scaledWidth = static_cast<int_t>(static_cast<float>(nameWidth) * scale);
        renderPushMatrix();
        renderTranslate(static_cast<float>(textX + (available - scaledWidth) / 2),
                        static_cast<float>(nameY), 0.0f);
        renderScale(scale, scale, 1.0f);
        fontRenderer->drawString(name, 0, 0, static_cast<int_t>(0xffffffffu));
        renderPopMatrix();
    }
}

void NewMainMenu::drawPlayerFace(const NewMainMenuRect &rect)
{
    // Our skins are always full sheets (64x32 or 64x64) bound through
    // getActiveSkinTexture(); erluza also handled 16x32 front previews, which
    // our SkinManager only uses inside the skin selector.
    const std::string path = SkinManager::getActiveSkinTexture();
    if (mc == nullptr || mc->renderEngine == nullptr || path.empty())
    {
        drawRect(rect.x, rect.y, rect.right(), rect.bottom(), static_cast<int_t>(0xff333333u));
        return;
    }

    const int_t texture = mc->renderEngine->getTexture(path);
    int_t textureWidth = 0;
    int_t textureHeight = 0;
    if (texture < 0 || mc->renderEngine->isTextureFailed(path) ||
        !mc->renderEngine->getTextureDimensions(texture, &textureWidth, &textureHeight) ||
        textureWidth <= 0 || textureHeight <= 0)
    {
        drawRect(rect.x, rect.y, rect.right(), rect.bottom(), static_cast<int_t>(0xff333333u));
        return;
    }

    const float tw = static_cast<float>(textureWidth);
    const float th = static_cast<float>(textureHeight);
    // Head front at (8,8)..(16,16), then the hat layer at (40,8)..(48,16) on
    // top, both scaled by the real sheet size (HD skins are multiples of 64).
    const float unit = tw / 64.0f;
    drawTextureRegion(texture, rect, 8.0f * unit / tw, 8.0f * unit / th, 16.0f * unit / tw, 16.0f * unit / th);
    drawTextureRegion(texture, rect, 40.0f * unit / tw, 8.0f * unit / th, 48.0f * unit / tw, 16.0f * unit / th);
}

void NewMainMenu::drawCharacter()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t centerX = m_layout.character.x + m_layout.character.w / 2;
    drawShadow(centerX, m_layout.characterGroundY,
               std::max<int_t>(6, m_layout.character.w / 3),
               std::max<int_t>(2, m_layout.character.h / 28));

    std::string texPath = SkinManager::getActiveSkinTexture();
    if (texPath.empty())
        texPath = SkinManager::getDefaultSkinTexture();
    int_t texture = mc->renderEngine->getTexture(texPath);
    if (texture < 0 || mc->renderEngine->isTextureFailed(texPath))
    {
        texPath = SkinManager::getDefaultSkinTexture();
        texture = mc->renderEngine->getTexture(texPath);
    }
    if (texture < 0)
        return;

    // Same model pick as GuiSkinSelector::drawLegacyCharacter3D: erluza's
    // single ModelBiped(0) would draw 64x64 sheets with the wrong UVs here.
    int_t tw = 64;
    int_t th = 32;
    mc->renderEngine->getTextureDimensions(texture, &tw, &th);
    ModelBiped *model = nullptr;
    if (tw > 0 && tw == th)
    {
        if (SkinManager::isSlimSkinTexture(texPath))
        {
            if (m_model64Slim == nullptr)
                m_model64Slim = new ModelPlayer(0.0f, true);
            model = m_model64Slim;
        }
        else
        {
            if (m_model64 == nullptr)
                m_model64 = new ModelPlayer(0.0f, false);
            model = m_model64;
        }
    }
    else
    {
        if (m_model32 == nullptr)
            m_model32 = new ModelBiped(0.0f, 0.0f, 64, 32);
        model = m_model32;
    }

    renderClear(RenderClearMask::Depth);
    renderEnable(RenderCapability::DepthTest);
    renderDepthFunc(RenderCompare::LessEqual);
    renderDepthMask(true);
    renderEnable(RenderCapability::AlphaTest);
    renderAlphaFunc(RenderCompare::Greater, 0.1f);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::RescaleNormal);
    renderEnable(RenderCapability::ColorMaterial);

    mc->renderEngine->bindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    model->isChild = false;
    model->isRiding = false;
    model->aimedBow = false;
    model->heldItemLeft = 0;
    model->heldItemRight = 0;
    model->isSneak = false;
    model->onGround = 0.0f;
    if (model->bipedHeadwear != nullptr)
        model->bipedHeadwear->rotationPointY = 0.0f;

    // The model is 2 units tall (32 px * 1/16) and scaled by 0.9375 below, so
    // this makes it fill erluza's character box exactly.
    const float scale = static_cast<float>(m_layout.character.h) / (2.0f * 0.9375f);
    const float yaw = 20.0f; // three-quarter view, facing the menu
    renderPushMatrix();
    renderTranslate(static_cast<float>(centerX), static_cast<float>(m_layout.characterGroundY), 50.0f);
    renderScale(-scale, scale, scale);
    renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
    renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
    RenderHelper::enableStandardItemLighting();
    renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
    renderRotate(180.0f - yaw, 0.0f, 1.0f, 0.0f);
    renderScale(-1.0f, -1.0f, 1.0f);
    renderScale(0.9375f, 0.9375f, 0.9375f);
    renderTranslate(0.0f, -24.0f * 0.0625f - 0.0078125f, 0.0f);
    model->render(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0625f);
    SkinManager::renderLceSkinBoxes(texPath, model, 0.0625f, false);
    renderPopMatrix();

    RenderHelper::disableStandardItemLighting();
    renderDisable(RenderCapability::RescaleNormal);
    renderDisable(RenderCapability::ColorMaterial);
    renderDisable(RenderCapability::DepthTest);
    renderDepthMask(true);
    renderDisable(RenderCapability::Blend);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::AlphaTest);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void NewMainMenu::drawTabBar()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t barTexture = m_tabBar.resolve(mc->renderEngine);
    if (barTexture >= 0)
        legacyDrawUiTextureNineSlice(barTexture, m_layout.tabBar.x, m_layout.tabBar.y,
                                     m_layout.tabBar.w, m_layout.tabBar.h, 24, 24, 4, zLevel);
    else
        drawGradientRect(m_layout.tabBar.x, m_layout.tabBar.y,
                         m_layout.tabBar.right(), m_layout.tabBar.bottom(),
                         static_cast<int_t>(0xffb0b0b0u), static_cast<int_t>(0xff666666u));

    const Item tabItems[NewMainMenuLayout::TAB_COUNT] = {
        Item::Singleplayer, Item::Multiplayer, Item::Mods, Item::Skins, Item::Options
    };
    StringTranslate *tr = StringTranslate::getInstance();
    const std::string labels[NewMainMenuLayout::TAB_COUNT] = {
        tr != nullptr ? tr->translateKey("menu.singleplayer") : std::string("Singleplayer"),
        tr != nullptr ? tr->translateKey("menu.multiplayer") : std::string("Multiplayer"),
        uiText("Mods"),
        uiText("Skins"),
        uiText("Options")
    };

    // One size for every tab (erluza): scaling each label on its own made
    // "Singleplayer" and "Multiplayer" visibly different heights.
    int_t maxLabelWidth = 1;
    int_t minTabWidth = m_layout.tabs[0].w;
    if (fontRenderer != nullptr)
    {
        for (const std::string &label : labels)
            maxLabelWidth = std::max<int_t>(maxLabelWidth, fontRenderer->getStringWidth(label));
    }
    for (int_t i = 1; i < NewMainMenuLayout::TAB_COUNT; ++i)
        minTabWidth = std::min<int_t>(minTabWidth, m_layout.tabs[i].w);
    const int_t labelSpace = std::max<int_t>(1, minTabWidth - 8);
    float labelScale = 1.0f;
    if (maxLabelWidth > labelSpace)
        labelScale = std::max(0.60f, static_cast<float>(labelSpace) / static_cast<float>(maxLabelWidth));

    const int_t iconTexture = m_icons.resolve(mc->renderEngine);
    int_t iconTextureWidth = 0;
    int_t iconTextureHeight = 0;
    const bool iconsAvailable = iconTexture >= 0 &&
        mc->renderEngine->getTextureDimensions(iconTexture, &iconTextureWidth, &iconTextureHeight) &&
        iconTextureWidth > 0 && iconTextureHeight > 0;

    for (int_t i = 0; i < NewMainMenuLayout::TAB_COUNT; ++i)
    {
        const NewMainMenuRect &tab = m_layout.tabs[i];
        const bool selected = m_focus == tabItems[i] || m_hover == tabItems[i];
        if (selected)
        {
            const int_t selectedTexture = m_tabSelected.resolve(mc->renderEngine);
            if (selectedTexture >= 0)
                legacyDrawUiTextureNineSlice(selectedTexture, tab.x + 1, tab.y + 1,
                                             std::max<int_t>(1, tab.w - 2), std::max<int_t>(1, tab.h - 2),
                                             24, 24, 4, zLevel);
            else
                drawRect(tab.x + 1, tab.y + 1, tab.right() - 1, tab.bottom() - 1,
                         static_cast<int_t>(0xff4a9a3au));
        }

        if (iconsAvailable)
        {
            const int_t iconX = tab.x + (tab.w - m_layout.iconSize) / 2;
            const int_t iconPad = (m_layout.iconSize * 10) / 64;
            const int_t iconY = tab.y - m_layout.iconSize + iconPad;
            // icons.png is 512x64: five 96-wide slots, each with a 64x64
            // visual cell at x=16..80 (erluza's manifest.txt).
            const float u0 = static_cast<float>(i * 96 + 16) / static_cast<float>(iconTextureWidth);
            const float u1 = static_cast<float>(i * 96 + 80) / static_cast<float>(iconTextureWidth);
            drawTextureRegion(iconTexture, {iconX, iconY, m_layout.iconSize, m_layout.iconSize},
                              u0, 0.0f, u1, 1.0f);
        }

        if (fontRenderer != nullptr)
        {
            const std::string &label = labels[i];
            const int_t available = std::max<int_t>(1, tab.w - 2);
            const bool fits = static_cast<float>(fontRenderer->getStringWidth(label)) * labelScale
                <= static_cast<float>(available);
            const std::string visible = fits
                ? label
                : fontRenderer->trimStringToWidth(
                    label, static_cast<int_t>(static_cast<float>(available) / labelScale));
            const int_t color = static_cast<int_t>(selected ? 0xffffffffu : 0xff303030u);

            renderPushMatrix();
            renderTranslate(static_cast<float>(tab.x + tab.w / 2),
                            static_cast<float>(tab.y + tab.h / 2), 0.0f);
            renderScale(labelScale, labelScale, 1.0f);
            fontRenderer->drawString(visible, -fontRenderer->getStringWidth(visible) / 2, -4, color);
            renderPopMatrix();
        }
    }
}

void NewMainMenu::drawPlayPanel()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t panelTexture = m_playPanel.resolve(mc->renderEngine);
    if (panelTexture >= 0)
        legacyDrawUiTextureNineSlice(panelTexture, m_layout.playPanel.x, m_layout.playPanel.y,
                                     m_layout.playPanel.w, m_layout.playPanel.h, 32, 32, 5, zLevel);
    else
        drawGradientRect(m_layout.playPanel.x, m_layout.playPanel.y,
                         m_layout.playPanel.right(), m_layout.playPanel.bottom(),
                         static_cast<int_t>(0xff4a4a4au), static_cast<int_t>(0xff161616u));

    // Focused button uses the green art, the other one the grey art (erluza).
    const auto drawButton = [&](const NewMainMenuRect &rect, bool selected, const std::string &label)
    {
        const int_t texture = (selected ? m_playButton : m_exitButton).resolve(mc->renderEngine);
        if (texture >= 0)
            legacyDrawUiTextureNineSlice(texture, rect.x, rect.y, rect.w, rect.h, 24, 24, 4, zLevel);
        else
            drawRect(rect.x, rect.y, rect.right(), rect.bottom(),
                     static_cast<int_t>(selected ? 0xff4a9a3au : 0xff8a8a8au));
        if (fontRenderer != nullptr)
            fontRenderer->drawString(label,
                rect.x + (rect.w - fontRenderer->getStringWidth(label)) / 2,
                rect.y + (rect.h - 8) / 2,
                static_cast<int_t>(selected ? 0xffffffffu : 0xff303030u));
    };

    drawButton(m_layout.playButton, m_focus == Item::Play || m_hover == Item::Play, uiText("Play"));
    drawButton(m_layout.exitButton, m_focus == Item::Exit || m_hover == Item::Exit, uiText("Exit"));
}

void NewMainMenu::drawVersion(const std::string &versionLabel)
{
    if (fontRenderer == nullptr || versionLabel.empty())
        return;
    const int_t x = width - fontRenderer->getStringWidth(versionLabel) - 6;
    fontRenderer->drawString(versionLabel, x, height - 10, static_cast<int_t>(0xffddddddu));
}

void NewMainMenu::drawTextureRegion(int_t texture, const NewMainMenuRect &rect,
                                    float_t u0, float_t v0, float_t u1, float_t v1)
{
    if (texture < 0 || rect.w <= 0 || rect.h <= 0)
        return;

    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    Tessellator *tessellator = &Tessellator::instance;
    tessellator->startDrawingQuads();
    tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f, 1.0f);
    tessellator->addVertexWithUV(rect.x, rect.bottom(), zLevel, u0, v1);
    tessellator->addVertexWithUV(rect.right(), rect.bottom(), zLevel, u1, v1);
    tessellator->addVertexWithUV(rect.right(), rect.y, zLevel, u1, v0);
    tessellator->addVertexWithUV(rect.x, rect.y, zLevel, u0, v0);
    tessellator->draw();

    renderDisable(RenderCapability::Blend);
}

void NewMainMenu::drawShadow(int_t centerX, int_t groundY, int_t radiusX, int_t radiusY)
{
    if (radiusX <= 0 || radiusY <= 0)
        return;
    drawGradientRect(centerX - radiusX, groundY - radiusY,
                     centerX + radiusX, groundY + radiusY,
                     static_cast<int_t>(0x55000000u), static_cast<int_t>(0x33000000u));
}

int_t NewMainMenu::hitTest(int_t x, int_t y) const
{
    for (int_t i = 0; i < NewMainMenuLayout::TAB_COUNT; ++i)
    {
        const NewMainMenuRect &tab = m_layout.tabs[i];
        if (x >= tab.x && x < tab.right() &&
            y >= tab.y - m_layout.iconSize + (m_layout.iconSize * 10) / 64 && y < tab.bottom())
            return static_cast<int_t>(Item::Singleplayer) + i;
    }
    if (m_layout.playButton.contains(x, y))
        return static_cast<int_t>(Item::Play);
    if (m_layout.exitButton.contains(x, y))
        return static_cast<int_t>(Item::Exit);
    if (m_layout.playerCard.contains(x, y))
        return static_cast<int_t>(Item::PlayerCard);
    return -1;
}

NewMainMenu::Action NewMainMenu::actionFor(Item item) const
{
    switch (item)
    {
    case Item::Play: return Action::Play;
    case Item::Singleplayer: return Action::Singleplayer;
    case Item::Multiplayer: return Action::Multiplayer;
    case Item::Mods: return Action::Mods;
    case Item::Skins: return Action::Skins;
    case Item::Options: return Action::Options;
    case Item::Exit: return Action::Exit;
    case Item::PlayerCard: return Action::PlayerSettings;
    default: return Action::None;
    }
}

NewMainMenu::Action NewMainMenu::clickAt(int_t x, int_t y, int_t button)
{
    if (button != 0)
        return Action::None;
    const int_t hit = hitTest(x, y);
    if (hit < 0)
        return Action::None;
    m_focus = static_cast<Item>(hit);
    return actionFor(m_focus);
}

NewMainMenu::Action NewMainMenu::activateFocused()
{
    return actionFor(m_focus);
}

void NewMainMenu::moveFocus(int_t direction)
{
    if (direction == 0)
        return;
    // erluza's single ring: Play, the five tabs, Exit, then the player card.
    // Left/Up step back and Right/Down step forward, clamped at both ends.
    static const Item order[] = {
        Item::Play, Item::Singleplayer, Item::Multiplayer, Item::Mods,
        Item::Skins, Item::Options, Item::Exit, Item::PlayerCard
    };
    constexpr int_t count = static_cast<int_t>(sizeof(order) / sizeof(order[0]));
    int_t index = 0;
    for (int_t i = 0; i < count; ++i)
        if (order[i] == m_focus)
            index = i;
    index += direction > 0 ? 1 : -1;
    index = std::max<int_t>(0, std::min<int_t>(count - 1, index));
    const Item next = order[index];
    if (next == m_focus)
        return;
    m_focus = next;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

bool NewMainMenu::keyTyped(int_t key)
{
    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_UP)
    {
        moveFocus(-1);
        return true;
    }
    if (key == lwjgl::Keyboard::KEY_RIGHT || key == lwjgl::Keyboard::KEY_DOWN)
    {
        moveFocus(1);
        return true;
    }
    // RETURN/SPACE: the caller reads activateFocused() and performs the action.
    return key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE;
}
