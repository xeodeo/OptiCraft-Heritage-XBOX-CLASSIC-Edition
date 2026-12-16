#pragma once

#include <string>
#include <vector>

#include "LegacyLanguageModel.h"
#include "LegacyOptionsScreen.h"

class GuiButton;

// Legacy (console-style) language picker. Java 1.6.4 GuiLanguage is one
// scrolling list of every language the resource pack declares (57 with a
// .lang file in our 1.6.4 pak); this is the same list driven by the pad:
// Up/Down scroll one row past the edges, Left/Right jump a screenful.
class LegacyLanguageOptions : public LegacyOptionsScreen
{
public:
    LegacyLanguageOptions(GuiScreen *parent, GameSettings *settings,
        LegacyOptionsBackgroundMode backgroundMode = LegacyOptionsBackgroundMode::Panorama);

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void handleMouseInput() override;

protected:
    void actionPerformed(GuiButton *button) override;
    void moveLegacySelection(int_t direction) override;
    void adjustLegacySelection(int_t direction) override;

private:
    void rebuildButtons();
    void applyLanguage(const LegacyLanguageEntry &entry);
    // Moves the window so the first visible entry is `offset`, keeping the
    // pad focus on the same screen row (or on `focusRow` when >= 0).
    void scrollTo(int_t offset, int_t focusRow);
    int_t maxScrollOffset() const;

    std::vector<LegacyLanguageEntry> entries;
    int_t scrollOffset;
    int_t visibleRows;
};
