// From erluza 997144c6, copied as is (see NewMainMenuLayout.h).
#include "NewMainMenuLayout.h"

#include <algorithm>
#include <cmath>

namespace
{
int_t scaled(int_t value, float factor)
{
    return static_cast<int_t>(std::lround(static_cast<float>(value) * factor));
}

int_t clampInt(int_t value, int_t minimum, int_t maximum)
{
    return std::max(minimum, std::min(value, maximum));
}
}

NewMainMenuLayout NewMainMenuLayout::compute(int_t width, int_t height)
{
    NewMainMenuLayout layout;
    if (width <= 0 || height <= 0)
        return layout;

    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const bool wide = aspect >= 1.55f;
    const int_t margin = std::max<int_t>(8, scaled(height, 0.025f));
    const int_t gap = std::max<int_t>(6, scaled(height, 0.022f));

    // Footer hint row (matches legacyHintRowY for the single-screen menu).
    layout.footerY = height - 15;
    layout.versionX = width - margin;
    layout.versionY = height - 10;

    // Bottom navigation bar.
    const int_t tabBarH = clampInt(scaled(height, 0.052f), 20, 28);
    const int_t tabBarBottom = layout.footerY - std::max<int_t>(8, scaled(height, 0.075f));
    const int_t tabBarY = tabBarBottom - tabBarH;
    const int_t tabBarX = margin;

    // Play/Exit stone panel sits above the bar on the right.
    const int_t panelW = std::min(scaled(width, wide ? 0.22f : 0.24f), scaled(height, 0.42f));
    const int_t panelX = width - margin - panelW;
    const int_t panelH = scaled(panelW, 0.58f);
    const int_t panelY = tabBarY - gap - panelH;
    const int_t tabBarW = std::max<int_t>(1, panelX - gap - tabBarX);

    layout.tabBar = {tabBarX, tabBarY, tabBarW, tabBarH};
    layout.iconSize = clampInt(scaled(tabBarH, 1.7f), 34, 44);
    for (int_t i = 0; i < TAB_COUNT; ++i)
    {
        const int_t x0 = tabBarX + (tabBarW * i) / TAB_COUNT;
        const int_t x1 = tabBarX + (tabBarW * (i + 1)) / TAB_COUNT;
        layout.tabs[i] = {x0, tabBarY, std::max<int_t>(1, x1 - x0), tabBarH};
    }

    layout.playPanel = {panelX, panelY, panelW, panelH};
    const int_t pad = std::max<int_t>(4, scaled(panelW, 0.05f));
    const int_t buttonX = panelX + pad;
    const int_t buttonW = std::max<int_t>(1, panelW - pad * 2);
    const int_t playH = scaled(panelH, 0.48f);
    const int_t exitH = scaled(panelH, 0.24f);
    const int_t buttonGap = std::max<int_t>(3, pad / 2);
    layout.playButton = {buttonX, panelY + pad, buttonW, playH};
    layout.exitButton = {buttonX, layout.playButton.bottom() + buttonGap, buttonW, exitH};

    // Logo (assets/legacy/title.png is 995x205).
    constexpr float LOGO_ASPECT = 995.0f / 205.0f;
    int_t logoW = scaled(width, wide ? 0.56f : 0.54f);
    int_t logoH = static_cast<int_t>(std::lround(static_cast<float>(logoW) / LOGO_ASPECT));
    const int_t maxLogoH = scaled(height, 0.22f);
    if (logoH > maxLogoH)
    {
        logoH = maxLogoH;
        logoW = static_cast<int_t>(std::lround(static_cast<float>(logoH) * LOGO_ASPECT));
    }
    layout.logo = {(width - logoW) / 2, scaled(height, 0.055f), logoW, logoH};
    layout.splashX = layout.logo.right() - scaled(logoW, 0.035f);
    layout.splashY = layout.logo.bottom() - 2;

    // Compact vertical profile tile on both aspects: head above, name below.
    // In 16:9 it deliberately stays modest (max 160 px wide) instead of
    // stretching into the logo's empty space.
    const int_t cardH = clampInt(scaled(height, 0.125f), 48, 60);
    const int_t cardY = scaled(height, 0.055f);
    const int_t maxCardW = std::max<int_t>(1, layout.logo.x - 8 - margin);
    const int_t baseCardW = clampInt(scaled(width, 0.16f), 100, 128);
    const int_t cardW = std::min(baseCardW, maxCardW);
    layout.playerCard = {margin, cardY, cardW, cardH};
    const int_t faceSize = std::min<int_t>(30, cardH - 24);
    layout.playerFace = {layout.playerCard.x + (cardW - faceSize) / 2,
                         cardY + 6, faceSize, faceSize};

    // The 3D skin preview stands above the Play panel.
    const int_t charHeight = scaled(height, 0.22f);
    layout.characterGroundY = panelY - std::max<int_t>(2, scaled(height, 0.008f));
    layout.character = {panelX + panelW / 2 - scaled(charHeight, 0.34f),
                        layout.characterGroundY - charHeight,
                        scaled(charHeight, 0.68f), charHeight};

    return layout;
}
