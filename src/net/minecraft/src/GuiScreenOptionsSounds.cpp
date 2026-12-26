#include "GuiScreenOptionsSounds.h"

#include <algorithm>

#include "GameSettings.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "platform/RenderAPI.h"

namespace
{
// Category ids in Java order (SoundCategory.getCategoryId): master 0, music 1, then the
// GameSettings::SoundCategory entries shifted by 2.
const int_t kMaster = 0;
const int_t kMusic = 1;

float *volumeFor(GameSettings *s, int_t id)
{
	if (id == kMaster)
		return &s->soundVolume;
	if (id == kMusic)
		return &s->musicVolume;
	return &s->soundCategoryVolume[id - 2];
}

std::string categoryKey(int_t id)
{
	if (id == kMaster)
		return "soundCategory.master";
	if (id == kMusic)
		return "soundCategory.music";
	return std::string("soundCategory.") + GameSettings::soundCategoryName(id - 2);
}

// Java 1.7.10 GuiScreenOptionsSounds$Button: a slider bound to one category.
class SoundSlider : public GuiButton
{
public:
	SoundSlider(int_t id, int_t x, int_t y, int_t w, GameSettings *s)
		: GuiButton(id, x, y, w, 20, ""), settings(s)
	{
		refreshText();
	}

	void refreshText()
	{
		const float v = *volumeFor(settings, id);
		StringTranslate *tr = StringTranslate::getInstance();
		// getSoundVolume: "OFF" at zero, else the percentage.
		const std::string value = v == 0.0f ? tr->translateKey("options.off")
		                                    : std::to_string(static_cast<int>(v * 100.0f)) + "%";
		displayString = tr->translateKey(categoryKey(id)) + ": " + value;
	}

	bool mousePressed(Minecraft *mc, int_t mouseX, int_t mouseY) override
	{
		if (!GuiButton::mousePressed(mc, mouseX, mouseY))
			return false;
		setFromMouse(mc, mouseX);
		dragging = true;
		return true;
	}

	void mouseReleased(int_t, int_t) override
	{
		// Java plays the button sound on release (func_146113_a in mouseReleased).
		dragging = false;
	}

	bool adjustKeyboard(Minecraft *mc, int_t direction) override
	{
		if (direction == 0)
			return false;
		float *v = volumeFor(settings, id);
		const float before = *v;
		*v = std::max(0.0f, std::min(1.0f, *v + (direction < 0 ? -0.05f : 0.05f)));
		if (*v == before)
			return false;
		changed(mc);
		return true;
	}

protected:
	int_t getHoverState(bool) override { return 0; }

	void mouseDragged(Minecraft *mc, int_t mouseX, int_t) override
	{
		if (dragging && mouseX > -1000)
			setFromMouse(mc, mouseX);
		const float v = *volumeFor(settings, id);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		drawTexturedModalRect(xPosition + static_cast<int_t>(v * static_cast<float>(width - 8)), yPosition, 0, 66, 4, 20);
		drawTexturedModalRect(xPosition + static_cast<int_t>(v * static_cast<float>(width - 8)) + 4, yPosition, 196, 66, 4, 20);
	}

private:
	void setFromMouse(Minecraft *mc, int_t mouseX)
	{
		float v = static_cast<float>(mouseX - (xPosition + 4)) / static_cast<float>(width - 8);
		*volumeFor(settings, id) = std::max(0.0f, std::min(1.0f, v));
		changed(mc);
	}

	void changed(Minecraft *mc)
	{
		refreshText();
		// Master and music change the streams already playing.
		if ((id == kMaster || id == kMusic) && mc != nullptr && mc->sndManager != nullptr)
			mc->sndManager->onSoundOptionsChanged();
	}

	GameSettings *settings;
	bool dragging = false;
};
} // namespace

GuiScreenOptionsSounds::GuiScreenOptionsSounds(GuiScreen *parent, GameSettings *s)
	: parentScreen(parent), settings(s)
{
}

void GuiScreenOptionsSounds::initGui()
{
	StringTranslate *tr = StringTranslate::getInstance();
	title = tr->translateKey("options.sounds.title");
	// GuiScreenOptionsSounds.initGui: master spans the first row, then two columns.
	controlList.push_back(new SoundSlider(kMaster, width / 2 - 155, height / 6 - 12, 310, settings));
	int_t slot = 2;
	for (int_t id = kMusic; id < 2 + GameSettings::SOUND_CATEGORY_COUNT; ++id, ++slot)
		controlList.push_back(new SoundSlider(id, width / 2 - 155 + (slot % 2) * 160, height / 6 - 12 + 24 * (slot >> 1),
		                                      150, settings));
	controlList.push_back(new GuiButton(200, width / 2 - 100, height / 6 + 168, tr->translateKey("gui.done")));
}

void GuiScreenOptionsSounds::actionPerformed(GuiButton *button)
{
	if (button != nullptr && button->enabled && button->id == 200)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(parentScreen);
	}
}

void GuiScreenOptionsSounds::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	drawDefaultBackground();
	drawCenteredString(fontRenderer, title, width / 2, 15, 0xFFFFFF);
	GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
