#include "LegacyOptionText.h"

#include "LegacyOptionStyle.h"
#include "LegacyUiTheme.h"
#include "net/minecraft/src/FontRenderer.h"

namespace
{
int_t legacyOptionEdgeColor(int_t color)
{
    const LegacyUiTheme &theme = legacyUiTheme();
    if (color == theme.selectedTextColor)
        return theme.selectedTextEdgeColor;
    if (color == theme.disabledTextColor)
        return static_cast<int_t>(0xffc8c8c8u);
    if ((color & 0x00ffffff) >= 0x00d0d0d0)
        return static_cast<int_t>(0xff202020u);
    return theme.normalTextEdgeColor;
}
}

void legacyDrawOptionText(FontRenderer *font, const std::string &text, int_t x, int_t y, int_t color)
{
    if (font == nullptr)
        return;

    // 4J's option labels read more like a tiny embossed pixel font than the
    // heavy drop shadow used by Java Gui::drawString(). Draw one restrained
    // lower-right edge, then the actual glyph at the requested colour.
    const int_t edge = legacyOptionEdgeColor(color);
#if defined(PS2_PLATFORM)
    // At 640x448 a light edge under darker text (the embossed look) reads as a
    // blurred double glyph (user 03-12-2026, checkbox labels). Keep only the
    // dark drop edges; a light one is skipped and the glyph stays sharp.
    const int_t edgeSum = ((edge >> 16) & 0xff) + ((edge >> 8) & 0xff) + (edge & 0xff);
    const int_t textSum = ((color >> 16) & 0xff) + ((color >> 8) & 0xff) + (color & 0xff);
    if (edgeSum <= textSum)
        font->drawString(text, x + 1, y + 1, edge);
#else
    font->drawString(text, x + 1, y + 1, edge);
#endif
    font->drawString(text, x, y, color);
}

void legacyDrawCenteredOptionText(FontRenderer *font, const std::string &text, int_t centerX, int_t y, int_t color)
{
    if (font == nullptr)
        return;
    legacyDrawOptionText(font, text, centerX - font->getStringWidth(text) / 2, y, color);
}

void legacyDrawListRowText(FontRenderer *font, const std::string &text, int_t x, int_t y, int_t color)
{
    if (font == nullptr)
        return;
    font->drawString(text, x + 1, y + 1, static_cast<int_t>(0xff2a2a2au));
    font->drawString(text, x, y, color);
}
