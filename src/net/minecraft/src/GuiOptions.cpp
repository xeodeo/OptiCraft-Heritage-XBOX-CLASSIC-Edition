#include "net/minecraft/src/UiStrings.h"
#include "GuiTexturePacks.h"
#include "GuiOptions.h"
#include "GuiSmallButton.h"
#include "GuiSlider.h"
#include "GuiButton.h"
#include "GuiVideoSettings.h"
#include "GuiControls.h"
#include "GuiLanguage.h"
#include "GuiOptiCraftOptions.h"
#include "mods/GuiMods.h"
#include "GameSettings.h"
#include "StringTranslate.h"
#include "Minecraft.h"
#include "World.h"
#include "WorldInfo.h"
#include "SuperSecretSettings.h"
#include "GuiScreenOptionsSounds.h"

namespace
{
// Java 1.7.10 GuiOptions$1.
class GuiSuperSecretButton : public GuiButton
{
public:
	GuiSuperSecretButton(int_t id, int_t x, int_t y, int_t w, int_t h, const std::string &text)
		: GuiButton(id, x, y, w, h, text) {}
	const char *getPressSound(Minecraft *mc) override { return supersecret::randomSound(mc); }
};
const int_t kSuperSecretButtonId = 8675309;
}

GuiOptions::GuiOptions(GuiScreen *parent, GameSettings *settings)
	: screenTitle(uiText("Options"))
	, parentScreen(parent)
	, options(settings)
{
}

void GuiOptions::initGui()
{
	// Avoid cross-translation-unit static initialization order dependencies.
	// Java 1.7.10 moved Music and Sound into GuiScreenOptionsSounds (button 106 below).
	EnumOptions *shownOptions[] = {
		EnumOptions::INVERT_MOUSE,
		EnumOptions::SENSITIVITY,
		EnumOptions::FOV,
		EnumOptions::DIFFICULTY
	};

	StringTranslate *tr = StringTranslate::getInstance();
	screenTitle = tr->translateKey("options.title");
	int_t i = 0;
	for (EnumOptions *opt : shownOptions)
	{
		int_t bx = (width / 2 - 155) + (i % 2) * 160;
		int_t by = height / 6 + 24 * (i >> 1);
		if (!opt->getEnumFloat())
		{
			GuiSmallButton *optionButton = new GuiSmallButton(opt->returnEnumOrdinal(), bx, by, opt, options->getKeyBinding(opt));
			if (opt == EnumOptions::DIFFICULTY && mc != nullptr && mc->theWorld != nullptr &&
			    mc->theWorld->getWorldInfo() != nullptr && mc->theWorld->getWorldInfo()->isHardcoreModeEnabled())
			{
				optionButton->enabled = false;
				optionButton->displayString = tr->translateKey("options.difficulty") + ": " + tr->translateKey("options.difficulty.hardcore");
			}
			controlList.push_back(optionButton);
		}
		else
		{
			controlList.push_back(new GuiSlider(opt->returnEnumOrdinal(), bx, by, opt, options->getKeyBinding(opt), options->getOptionFloatValue(opt)));
		}
		i++;
	}
	// Java 1.7.10 GuiOptions.initGui:49-50: "Music & Sounds..." left, Super Secret Settings right
	// (literal English text in Java too; only where the post effects exist).
	controlList.push_back(new GuiButton(106, width / 2 - 155, height / 6 + 48, 150, 20, tr->translateKey("options.sounds")));
	if (supersecret::available())
		controlList.push_back(new GuiSuperSecretButton(kSuperSecretButtonId, width / 2 + 5, height / 6 + 48, 150, 20,
		                                               "Super Secret Settings..."));
	controlList.push_back(new GuiButton(101, width / 2 - 100, height / 6 + 90, tr->translateKey("options.video")));
	controlList.push_back(new GuiButton(100, width / 2 - 100, height / 6 + 114, 98, 20, tr->translateKey("options.controls")));
	controlList.push_back(new GuiButton(104, width / 2 + 2, height / 6 + 114, 98, 20, uiText("Mods & Textures")));
	controlList.push_back(new GuiButton(103, width / 2 - 100, height / 6 + 138, 98, 20, tr->translateKey("options.language")));
	controlList.push_back(new GuiButton(102, width / 2 + 2, height / 6 + 138, 98, 20, uiText("OptiCraft Options...")));
	// Texture packs now live only inside "Mods & Textures" (user 23-11).
	controlList.push_back(new GuiButton(200, width / 2 - 100, height / 6 + 168, tr->translateKey("gui.done")));
}

void GuiOptions::actionPerformed(GuiButton *button)
{
	if (!button->enabled) return;

	if (button->id < 100 && dynamic_cast<GuiSmallButton *>(button))
	{
		options->setOptionValue(static_cast<GuiSmallButton *>(button)->returnEnumOptions(), 1);
		button->displayString = options->getKeyBinding(EnumOptions::getEnumOptions(button->id));
	}
	if (button->id == kSuperSecretButtonId)
	{
		supersecret::press(mc);
	}
	if (button->id == 106)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiScreenOptionsSounds(this, options));
	}
	if (button->id == 101)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiVideoSettings(this, options));
	}
	if (button->id == 100)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiControls(this, options));
	}
	if (button->id == 103)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiLanguage(this, options));
	}
	if (button->id == 102)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiOptiCraftOptions(this, options));
	}
	if (button->id == 104)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(new GuiMods(this));
	}
	if (button->id == 105)
	{
		mc->displayGuiScreen(new GuiTexturePacks(this));
	}
	if (button->id == 200)
	{
		mc->gameSettings->saveOptions();
		mc->displayGuiScreen(parentScreen);
	}
}

void GuiOptions::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	drawDefaultBackground();
	drawCenteredString(fontRenderer, screenTitle, width / 2, 20, 0xffffff);
	GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
