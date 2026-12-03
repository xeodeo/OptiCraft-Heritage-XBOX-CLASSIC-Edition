#include "FontRenderer.h"
#include "GuiCreateWorld.h"
#include "GuiCreateFlatWorld.h"
#include "GuiTextField.h"
#include "GuiButton.h"
#include "StringTranslate.h"
#include "StatCollector.h"
#include "ChatAllowedCharacters.h"
#include "MathHelper.h"
#include "ISaveFormat.h"
#include "WorldInfo.h"
#include "WorldSettings.h"
#include "WorldType.h"
#include "PlayerControllerSP.h"
#include "PlayerControllerCreative.h"
#include "Minecraft.h"
#include "GameSettings.h"
#include "java/Random.h"
#include "java/String.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/PlatformConfig.h"
#include <algorithm>

GuiCreateWorld::GuiCreateWorld(GuiScreen *parent)
    : generatorOptionsToUse("")
    , parentScreen(parent)
    , textboxWorldName(nullptr)
    , textboxSeed(nullptr)
    , gameMode("survival")
    , generateStructures(true)
    , newFeatures(false)
    , hardcore(false)
    , createClicked(false)
    , moreOptions(false)
    , gameModeButton(nullptr)
    , moreWorldOptionsButton(nullptr)
    , generateStructuresButton(nullptr)
    , worldTypeButton(nullptr)
    , customizeTypeButton(nullptr)
    , worldSizeButton(nullptr)
    , bonusItemsButton(nullptr)
    , allowCommandsButton(nullptr)
    , newFeaturesButton(nullptr)
    , bonusItems(false)
    , commandsAllowed(false)
    , commandsToggled(false)
    , limitedWorld(false)
    , worldSizeType(0)
    , seed("")
    , localizedNewWorldText(StatCollector::translateToLocal("selectWorld.newWorld"))
    , worldTypeIndex(0)
{
}

GuiCreateWorld::~GuiCreateWorld()
{
    delete textboxWorldName;
    delete textboxSeed;
}

void GuiCreateWorld::updateScreen()
{
    textboxWorldName->updateCursorCounter();
    textboxSeed->updateCursorCounter();
}

void GuiCreateWorld::initGui()
{
    StringTranslate *tr = StringTranslate::getInstance();
    WorldType::initialize();
    lwjgl::Keyboard::enableRepeatEvents(true);
    controlList.clear();

    controlList.push_back(new GuiButton(0, width / 2 - 155, height - 28, 150, 20,
        tr->translateKey("selectWorld.create")));
    controlList.push_back(new GuiButton(1, width / 2 + 5, height - 28, 150, 20,
        tr->translateKey("gui.cancel")));
    controlList.push_back(gameModeButton = new GuiButton(2, width / 2 - 75, 100, 150, 20,
        tr->translateKey("selectWorld.gameMode")));
    controlList.push_back(moreWorldOptionsButton = new GuiButton(3, width / 2 - 75, 196, 150, 20,
        tr->translateKey(moreOptions ? "gui.done" : "selectWorld.moreWorldOptions")));
    controlList.push_back(generateStructuresButton = new GuiButton(4, width / 2 - 155, 96, 150, 20,
        tr->translateKey("selectWorld.mapFeatures")));
    generateStructuresButton->enabled2 = false;
    controlList.push_back(worldTypeButton = new GuiButton(5, width / 2 + 5, 96, 150, 20,
        tr->translateKey("selectWorld.mapType")));
    worldTypeButton->enabled2 = false;
    controlList.push_back(allowCommandsButton = new GuiButton(6, width / 2 - 155, 122, 150, 20,
        tr->translateKey("selectWorld.allowCommands")));
    allowCommandsButton->enabled2 = false;
    controlList.push_back(customizeTypeButton = new GuiButton(10, width / 2 + 5, 122, 150, 20,
        tr->translateKey("selectWorld.customizeType")));
    customizeTypeButton->enabled2 = false;
    controlList.push_back(worldSizeButton = new GuiButton(7, width / 2 - 155, 148, 150, 20, ""));
    worldSizeButton->enabled2 = false;
    controlList.push_back(bonusItemsButton = new GuiButton(8, width / 2 + 5, 148, 150, 20, ""));
    bonusItemsButton->enabled2 = false;
    // From erluza 997144c6: per-world 26.3 NewFeatures toggle (defaults to OFF).
    controlList.push_back(newFeaturesButton = new GuiButton(12, width / 2 - 75, 172, 150, 20, ""));
    newFeaturesButton->enabled2 = false;

    delete textboxWorldName;
    textboxWorldName = new GuiTextField(this, fontRenderer, width / 2 - 100, 60, 200, 20, "");
    textboxWorldName->setFocused(!moreOptions);
    textboxWorldName->setText(localizedNewWorldText);

    delete textboxSeed;
    textboxSeed = new GuiTextField(this, fontRenderer, width / 2 - 100, 60, 200, 20, "");
    textboxSeed->setText(seed);

    updateFolderName();
    updateButtonText();
    updateMoreOptionsVisibility();
}

#if PLATFORM_XBOX || PLATFORM_PS2
namespace
{
// Console save drives take only plain ASCII file names (FATX: letters, digits,
// space and !#$%&'()-.@[]^_`{}~, at most 42 characters). The default world
// name is translated ("Nowy świat", "Новый мир", ...), and a folder with those
// bytes cannot be created, which ended on the red crash screen. Each non-ASCII
// letter becomes one '_'; a name with no letter or digit left becomes "World".
// Only the folder changes: the world keeps the name the player typed.
std::string consoleSafeFolderName(const std::string& name)
{
    static const std::string kAllowed = " !#$%&'()-.@[]^_`{}~";
    std::string out;
    bool hasLetter = false;
    for (std::size_t i = 0; i < name.size(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (c >= 0x80)
        {
            // One '_' per UTF-8 character, not per byte.
            if ((c & 0xC0) != 0x80)
                out += '_';
            continue;
        }
        const bool alnum = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        hasLetter = hasLetter || alnum;
        out += (alnum || kAllowed.find(static_cast<char>(c)) != std::string::npos) ? static_cast<char>(c) : '_';
    }
    // Room for the "-" suffixes generateUnusedFolderName adds.
    if (out.size() > 32)
        out.resize(32);
    return hasLetter ? String::trimJava(out) : std::string("World");
}
}
#endif

void GuiCreateWorld::updateFolderName()
{
    folderName = String::trimJava(textboxWorldName->getText());
    for (char c : ChatAllowedCharacters::allowedCharactersArray)
        std::replace(folderName.begin(), folderName.end(), c, '_');
#if PLATFORM_XBOX || PLATFORM_PS2
    folderName = consoleSafeFolderName(folderName);
#endif
    if (MathHelper::stringNullOrLengthZero(folderName))
        folderName = "World";
    folderName = generateUnusedFolderName(mc->getSaveLoader(), folderName);
}

bool GuiCreateWorld::isFlatWorldType() const
{
    return worldTypeIndex >= 0 && worldTypeIndex < WorldType::WORLD_TYPE_COUNT &&
           WorldType::worldTypes[worldTypeIndex] == WorldType::FLAT;
}

void GuiCreateWorld::updateMoreOptionsVisibility()
{
    if (gameModeButton != nullptr)
        gameModeButton->enabled2 = !moreOptions;
    if (generateStructuresButton != nullptr)
        generateStructuresButton->enabled2 = moreOptions;
    if (worldTypeButton != nullptr)
        worldTypeButton->enabled2 = moreOptions;
    if (customizeTypeButton != nullptr)
        customizeTypeButton->enabled2 = moreOptions && isFlatWorldType();
    if (worldSizeButton != nullptr)
        worldSizeButton->enabled2 = moreOptions;
    if (bonusItemsButton != nullptr)
        bonusItemsButton->enabled2 = moreOptions;
    if (allowCommandsButton != nullptr)
        allowCommandsButton->enabled2 = moreOptions;
    if (newFeaturesButton != nullptr)
        newFeaturesButton->enabled2 = moreOptions;
    if (moreWorldOptionsButton != nullptr)
        moreWorldOptionsButton->displayString = StringTranslate::getInstance()->translateKey(
            moreOptions ? "gui.done" : "selectWorld.moreWorldOptions");
}

void GuiCreateWorld::updateButtonText()
{
    StringTranslate *tr = StringTranslate::getInstance();
    gameModeButton->displayString = tr->translateKey("selectWorld.gameMode") + " " +
        tr->translateKey("selectWorld.gameMode." + gameMode);
    gameModeDescriptionLine1 = tr->translateKey("selectWorld.gameMode." + gameMode + ".line1");
    gameModeDescriptionLine2 = tr->translateKey("selectWorld.gameMode." + gameMode + ".line2");

    generateStructuresButton->displayString = tr->translateKey("selectWorld.mapFeatures") + " " +
        tr->translateKey(generateStructures ? "options.on" : "options.off");

    WorldType *type = nullptr;
    if (worldTypeIndex >= 0 && worldTypeIndex < WorldType::WORLD_TYPE_COUNT)
        type = WorldType::worldTypes[worldTypeIndex];
    if (type == nullptr)
        type = WorldType::DEFAULT;
    worldTypeButton->displayString = tr->translateKey("selectWorld.mapType") + " " +
        tr->translateKey(type->getTranslateName());

    if (bonusItemsButton != nullptr)
    {
        bonusItemsButton->displayString = tr->translateKey("selectWorld.bonusItems") + " " +
            tr->translateKey((bonusItems && !hardcore) ? "options.on" : "options.off");
        bonusItemsButton->enabled = !hardcore;
    }

    if (allowCommandsButton != nullptr)
    {
        allowCommandsButton->displayString = tr->translateKey("selectWorld.allowCommands") + " " +
            tr->translateKey((commandsAllowed && !hardcore) ? "options.on" : "options.off");
        allowCommandsButton->enabled = !hardcore;
    }

    if (worldSizeButton != nullptr)
    {
        const bool isEs = (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);
        if (worldSizeType == 1)
        {
            worldSizeButton->displayString = isEs
                ? "Tamaño: Antiguo (256x256)"
                : "World Size: Old (256x256)";
        }
        else if (worldSizeType == 2)
        {
            worldSizeButton->displayString = isEs
                ? "Tamaño: Legacy 864x864"
                : "World Size: Legacy 864x864";
        }
        else
        {
            worldSizeButton->displayString = isEs
                ? "Tamaño: Infinito"
                : "World Size: Infinite";
        }
    }
    if (newFeaturesButton != nullptr)
    {
        const bool isEs = (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);
        const std::string state = tr != nullptr
            ? tr->translateKey(newFeatures ? "options.on" : "options.off")
            : (newFeatures ? "ON" : "OFF");
        newFeaturesButton->displayString = (isEs ? "Bloques 26.3: " : "New Features (26.3): ") + state;
    }

    // Long translations (e.g. Spanish) must not spill over the 150 px buttons.
    constexpr int_t kOptionButtonWidth = 150;
    for (GuiButton *b : {generateStructuresButton, worldTypeButton, customizeTypeButton, bonusItemsButton, allowCommandsButton, worldSizeButton, newFeaturesButton, gameModeButton})
        if (b != nullptr && fontRenderer != nullptr && !(mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI) &&
            fontRenderer->getStringWidth(b->displayString) > kOptionButtonWidth - 8)
            b->displayString = fontRenderer->trimStringToWidth(b->displayString, kOptionButtonWidth - 14) + "...";
}

std::string GuiCreateWorld::generateUnusedFolderName(ISaveFormat *fmt, const std::string &base)
{
    std::string result = base;
    for (char c : std::string("./\""))
        std::replace(result.begin(), result.end(), c, '_');

    std::size_t pos = 0;
    while ((pos = result.find("COM", pos)) != std::string::npos)
    {
        result.replace(pos, 3, "_");
        ++pos;
    }

    while (true)
    {
        WorldInfo *info = fmt->getWorldInfo(result);
        if (info == nullptr)
            break;
        delete info;
        result += "-";
    }
    return result;
}

void GuiCreateWorld::onGuiClosed()
{
    lwjgl::Keyboard::enableRepeatEvents(false);
}

void GuiCreateWorld::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == 1)
    {
        mc->displayGuiScreen(parentScreen);
    }
    else if (button->id == 0)
    {
        mc->displayGuiScreen(nullptr);
        if (createClicked)
            return;
        createClicked = true;

        Random random;
        long_t worldSeed = random.nextLong();
#if XBOX_AUTOPILOT
        // Test builds: always the same world, so the generator can be compared
        // between builds (ChunkProviderGenerate's terrain fingerprints).
        worldSeed = 20261008LL;
#endif
        const std::string seedText = textboxSeed->getText();
        if (!MathHelper::stringNullOrLengthZero(seedText))
        {
            long_t parsed = 0;
            if (String::tryParseLong(seedText, parsed))
            {
                if (parsed != 0LL)
                    worldSeed = parsed;
            }
            else
            {
                worldSeed = static_cast<long_t>(String::hashCode(seedText));
            }
        }

        int_t gameType = 0;
        delete mc->playerController;
        if (gameMode == "creative")
        {
            gameType = 1;
            mc->playerController = new PlayerControllerCreative(mc);
        }
        else
        {
            mc->playerController = new PlayerControllerSP(mc);
        }

        WorldType *type = WorldType::DEFAULT;
        if (worldTypeIndex >= 0 && worldTypeIndex < WorldType::WORLD_TYPE_COUNT &&
            WorldType::worldTypes[worldTypeIndex] != nullptr)
        {
            type = WorldType::worldTypes[worldTypeIndex];
        }

        WorldSettings settings(worldSeed, gameType, generateStructures, hardcore, type, worldSizeType);
        if (type == WorldType::FLAT && !generatorOptionsToUse.empty())
        {
            settings.setGeneratorOptions(generatorOptionsToUse);
        }
        if (bonusItems && !hardcore)
        {
            settings.enableBonusChest();
        }
        if (commandsAllowed && !hardcore)
        {
            settings.enableCommands();
        }
        if (newFeatures)
        {
            settings.enableNewFeatures(true);
        }
        for (const auto &option : gameOptions)
            settings.gameRuleOverrides.emplace_back(option.first, option.second ? "true" : "false");
        mc->startWorld(folderName, textboxWorldName->getText(), &settings);
        mc->displayGuiScreen(nullptr);
    }
    else if (button->id == 3)
    {
        moreOptions = !moreOptions;
        if (textboxWorldName != nullptr)
            textboxWorldName->setFocused(false);
        if (textboxSeed != nullptr)
            textboxSeed->setFocused(false);
        updateMoreOptionsVisibility();
    }
    else if (button->id == 10)
    {
        mc->displayGuiScreen(new GuiCreateFlatWorld(this, generatorOptionsToUse));
    }
    else if (button->id == 6)
    {
        commandsToggled = true;
        commandsAllowed = !commandsAllowed;
        updateButtonText();
    }
    else if (button->id == 7)
    {
        worldSizeType = (worldSizeType + 1) % 3;
        limitedWorld = (worldSizeType != 0);
        updateButtonText();
    }
    else if (button->id == 8)
    {
        bonusItems = !bonusItems;
        updateButtonText();
    }
    else if (button->id == 12)
    {
        newFeatures = !newFeatures;
        updateButtonText();
    }
    else if (button->id == 2)
    {
        if (gameMode == "survival")
        {
            if (!commandsToggled)
                commandsAllowed = false;
            gameMode = "hardcore";
            hardcore = true;
        }
        else if (gameMode == "hardcore")
        {
            if (!commandsToggled)
                commandsAllowed = true;
            gameMode = "creative";
            hardcore = false;
        }
        else
        {
            if (!commandsToggled)
                commandsAllowed = false;
            gameMode = "survival";
            hardcore = false;
        }
        updateButtonText();
    }
    else if (button->id == 4)
    {
        generateStructures = !generateStructures;
        updateButtonText();
    }
    else if (button->id == 5)
    {
        do
        {
            ++worldTypeIndex;
            if (worldTypeIndex >= WorldType::WORLD_TYPE_COUNT)
                worldTypeIndex = 0;
        }
        while (WorldType::worldTypes[worldTypeIndex] == nullptr ||
               !WorldType::worldTypes[worldTypeIndex]->getCanBeCreated());
        updateButtonText();
        updateMoreOptionsVisibility();
    }
}

void GuiCreateWorld::keyTyped(char_t c, int_t key)
{
    if (textboxWorldName->getFocused() && !moreOptions)
    {
        textboxWorldName->textboxKeyTyped(c, key);
        localizedNewWorldText = textboxWorldName->getText();
    }
    else if (textboxSeed->getFocused() && moreOptions)
    {
        textboxSeed->textboxKeyTyped(c, key);
        seed = textboxSeed->getText();
    }

    if (c == '\r')
        actionPerformed(controlList[0]);

    controlList[0]->enabled = !textboxWorldName->getText().empty();
    updateFolderName();
}

void GuiCreateWorld::mouseClicked(int_t x, int_t y, int_t button)
{
    GuiScreen::mouseClicked(x, y, button);
    if (!moreOptions)
        textboxWorldName->mouseClicked(x, y, button);
    else
        textboxSeed->mouseClicked(x, y, button);
}

void GuiCreateWorld::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    StringTranslate *tr = StringTranslate::getInstance();
    drawDefaultBackground();
    drawCenteredString(fontRenderer, tr->translateKey("selectWorld.create"), width / 2, 20, 0xffffff);

    if (!moreOptions)
    {
        drawString(fontRenderer, tr->translateKey("selectWorld.enterName"), width / 2 - 100, 47, 0xa0a0a0);
        drawString(fontRenderer, tr->translateKey("selectWorld.resultFolder") + " " + folderName,
            width / 2 - 100, 85, 0xa0a0a0);
        textboxWorldName->drawTextBox();
        drawString(fontRenderer, gameModeDescriptionLine1, width / 2 - 100, 122, 0xa0a0a0);
        drawString(fontRenderer, gameModeDescriptionLine2, width / 2 - 100, 134, 0xa0a0a0);
    }
    else
    {
        drawString(fontRenderer, tr->translateKey("selectWorld.enterSeed"), width / 2 - 100, 47, 0xa0a0a0);
        drawString(fontRenderer, tr->translateKey("selectWorld.seedInfo"), width / 2 - 100, 83, 0xa0a0a0);
        drawString(fontRenderer, tr->translateKey("selectWorld.mapFeatures.info"), width / 2 - 155, 172, 0xa0a0a0);
        textboxSeed->drawTextBox();
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

void GuiCreateWorld::selectNextField()
{
    if (moreOptions)
    {
        textboxSeed->setFocused(true);
        textboxWorldName->setFocused(false);
    }
    else
    {
        textboxWorldName->setFocused(true);
        textboxSeed->setFocused(false);
    }
}
