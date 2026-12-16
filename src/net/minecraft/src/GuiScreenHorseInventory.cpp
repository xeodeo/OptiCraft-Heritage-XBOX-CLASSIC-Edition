#include "GuiScreenHorseInventory.h"

#include <cmath>

#include "ContainerHorseInventory.h"
#include "Entity.h"
#include "EntityLivingBase.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "IHorse.h"
#include "IInventory.h"
#include "InventoryPlayer.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "RenderManager.h"
#include "Slot.h"
#include "StatCollector.h"
#include "platform/RenderAPI.h"

namespace
{
// Java 1.6.4 horse.png layout (176 x 166 panel).
constexpr int_t PREVIEW_BOX_X = 25;   // sunken black box around the horse
constexpr int_t PREVIEW_BOX_Y = 17;
constexpr int_t PREVIEW_BOX_SIZE = 54;
constexpr int_t PREVIEW_ORIGIN_X = 51; // Java func_110423_a(x + 51, y + 60, 17, ...)
constexpr int_t PREVIEW_ORIGIN_Y = 60;
constexpr float_t PREVIEW_SCALE = 17.0f;
constexpr int_t CHEST_X = 79;          // 5 x 3 chest, drawn from (0, ySize) of horse.png
constexpr int_t CHEST_Y = 17;
constexpr int_t SADDLE_X = 7;
constexpr int_t SADDLE_Y = 17;
constexpr int_t ARMOR_X = 7;           // armour slot, drawn from (0, ySize + 54)
constexpr int_t ARMOR_Y = 35;
constexpr int_t PLAYER_INV_X = 7;
constexpr int_t PLAYER_INV_Y = 83;
constexpr int_t HOTBAR_Y = 141;

const char *const HORSE_GUI_TEXTURE = "/gui/horse.png";
}

GuiScreenHorseInventory::GuiScreenHorseInventory(InventoryPlayer *playerInv, IInventory *horseInv, Entity *horseIn,
                                                 EntityPlayer *player)
    : GuiContainer(new ContainerHorseInventory(playerInv, horseInv, horseIn), true,
                   (player != nullptr) ? player : (playerInv != nullptr ? playerInv->player : nullptr)),
      playerInventory(playerInv),
      horseInventory(horseInv),
      horseEntity(horseIn),
      horse(IHorse::from(horseIn)),
      mouseXf(0.0f),
      mouseYf(0.0f)
{
    // Java: allowUserInput = false.
    field_948_f = false;
}

bool GuiScreenHorseInventory::isLegacyUi() const
{
    return mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI;
}

void GuiScreenHorseInventory::initGui()
{
    // Java GuiContainer defaults: the horse screen keeps 176 x 166 in both looks
    // (the LCE menu has the same rows and columns, only drawn differently).
    xSize = 176;
    ySize = 166;
    GuiContainer::initGui();
}

void GuiScreenHorseInventory::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    // Java stores the pointer for the horse to look at before drawing.
    mouseXf = static_cast<float_t>(mouseX);
    mouseYf = static_cast<float_t>(mouseY);
    GuiContainer::drawScreen(mouseX, mouseY, partialTick);
}

void GuiScreenHorseInventory::drawGuiContainerForegroundLayer()
{
    // Java: the horse's name (EntityHorse.openGUI gives it as a literal), then
    // the player's inventory title. Neither is localized when already a literal.
    if (horseInventory != nullptr)
    {
        const std::string title = horseInventory->isInvNameLocalized()
            ? horseInventory->getInvName()
            : StatCollector::translateToLocal(horseInventory->getInvName());
        fontRenderer->drawString(title, 8, 6, 0x404040);
    }
    if (playerInventory != nullptr)
    {
        const std::string title = playerInventory->isInvNameLocalized()
            ? playerInventory->getInvName()
            : StatCollector::translateToLocal(playerInventory->getInvName());
        fontRenderer->drawString(title, 8, ySize - 96 + 2, 0x404040);
    }
}

void GuiScreenHorseInventory::drawGuiContainerBackgroundLayer(float_t partialTick)
{
    (void)partialTick;
    const int_t guiX = (width - xSize) / 2;
    const int_t guiY = (height - ySize) / 2;
    const bool chested = horse != nullptr && horse->isChested();
    const bool armor = horse != nullptr && horse->func_110259_cr();

    if (isLegacyUi())
    {
        drawLegacyBackground(guiX, guiY);
    }
    else
    {
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        mc->renderEngine->bindTexture(mc->renderEngine->getTexture(HORSE_GUI_TEXTURE));
        drawTexturedModalRect(guiX, guiY, 0, 0, xSize, ySize);
        if (chested)
            drawTexturedModalRect(guiX + CHEST_X, guiY + CHEST_Y, 0, ySize, 90, 54);
        if (armor)
            drawTexturedModalRect(guiX + ARMOR_X, guiY + ARMOR_Y, 0, ySize + 54, 18, 18);
    }

    EntityLivingBase *living = dynamic_cast<EntityLivingBase *>(horseEntity);
    if (living != nullptr)
    {
        const int_t originX = guiX + PREVIEW_ORIGIN_X;
        const int_t originY = guiY + PREVIEW_ORIGIN_Y;
        drawEntityOnScreen(originX, originY, PREVIEW_SCALE,
                           static_cast<float_t>(originX) - mouseXf,
                           static_cast<float_t>(guiY + 75 - 50) - mouseYf, living);
    }
}

void GuiScreenHorseInventory::drawLegacySunkenBox(int_t x, int_t y, int_t w, int_t h, int_t fillColor)
{
    // Same bevel as GuiInventory::drawLegacySunkenBox (LCE TU19 slot art).
    constexpr int_t C_SLOT_DARK = static_cast<int_t>(0xff373737u);
    constexpr int_t C_SLOT = static_cast<int_t>(0xff8b8b8bu);
    constexpr int_t C_WHITE = static_cast<int_t>(0xffffffffu);
    drawRect(x,         y,         x + w - 1, y + 1,     C_SLOT_DARK);
    drawRect(x,         y,         x + 1,     y + h - 1, C_SLOT_DARK);
    drawRect(x + 1,     y + h - 1, x + w,     y + h,     C_WHITE);
    drawRect(x + w - 1, y + 1,     x + w,     y + h,     C_WHITE);
    drawRect(x + w - 1, y,         x + w,     y + 1,     C_SLOT);
    drawRect(x,         y + h - 1, x + 1,     y + h,     C_SLOT);
    drawRect(x + 1,     y + 1,     x + w - 1, y + h - 1, fillColor);
}

void GuiScreenHorseInventory::drawLegacyBackground(int_t guiX, int_t guiY)
{
    // Panel colours of GuiInventory::drawLegacyBackground / XboxCraftingScreen.
    constexpr int_t C_BLACK = static_cast<int_t>(0xff000000u);
    constexpr int_t C_WHITE = static_cast<int_t>(0xffffffffu);
    constexpr int_t C_BODY = static_cast<int_t>(0xffc6c6c6u);
    constexpr int_t C_SHADOW = static_cast<int_t>(0xff555555u);
    constexpr int_t C_SLOT = static_cast<int_t>(0xff8b8b8bu);

    const int_t x = guiX;
    const int_t y = guiY;
    const int_t w = xSize;
    const int_t h = ySize;
    drawRect(x + 2, y,     x + w - 2, y + h,     C_BLACK);
    drawRect(x + 1, y + 1, x + w - 1, y + h - 1, C_BLACK);
    drawRect(x,     y + 2, x + w,     y + h - 2, C_BLACK);
    drawRect(x + 2, y + 1, x + w - 2, y + 3,     C_WHITE);
    drawRect(x + 1, y + 2, x + 3,     y + h - 2, C_WHITE);
    drawRect(x + 2,     y + h - 3, x + w - 2, y + h - 1, C_SHADOW);
    drawRect(x + w - 3, y + 2,     x + w - 1, y + h - 2, C_SHADOW);
    drawRect(x + 3,     y + 3,     x + w - 3, y + h - 3, C_BODY);
    drawRect(x + 3,     y + 3,     x + 4,     y + 4,     C_WHITE);
    drawRect(x + w - 4, y + h - 4, x + w - 3, y + h - 3, C_SHADOW);
    drawRect(x + w - 3, y + 2,     x + w - 2, y + 3,     C_BODY);
    drawRect(x + 2,     y + h - 3, x + 3,     y + h - 2, C_BODY);

    const bool chested = horse != nullptr && horse->isChested();
    const bool armor = horse != nullptr && horse->func_110259_cr();

    drawLegacySunkenBox(guiX + SADDLE_X, guiY + SADDLE_Y, 18, 18, C_SLOT);
    if (armor)
        drawLegacySunkenBox(guiX + ARMOR_X, guiY + ARMOR_Y, 18, 18, C_SLOT);
    drawLegacySunkenBox(guiX + PREVIEW_BOX_X, guiY + PREVIEW_BOX_Y, PREVIEW_BOX_SIZE, PREVIEW_BOX_SIZE, C_BLACK);
    if (chested)
    {
        for (int_t r = 0; r < 3; ++r)
            for (int_t c = 0; c < 5; ++c)
                drawLegacySunkenBox(guiX + CHEST_X + c * 18, guiY + CHEST_Y + r * 18, 18, 18, C_SLOT);
    }
    for (int_t r = 0; r < 3; ++r)
        for (int_t c = 0; c < 9; ++c)
            drawLegacySunkenBox(guiX + PLAYER_INV_X + c * 18, guiY + PLAYER_INV_Y + r * 18, 18, 18, C_SLOT);
    for (int_t c = 0; c < 9; ++c)
        drawLegacySunkenBox(guiX + PLAYER_INV_X + c * 18, guiY + HOTBAR_Y, 18, 18, C_SLOT);

    // LCE shows what goes in the two horse slots (Horse_Saddle_Slot /
    // Horse_Armor_Slot); the same silhouettes are in horse.png, so take them
    // from there instead of shipping two more images. Items draw on top.
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    mc->renderEngine->bindTexture(mc->renderEngine->getTexture(HORSE_GUI_TEXTURE));
    drawTexturedModalRect(guiX + SADDLE_X + 1, guiY + SADDLE_Y + 1, SADDLE_X + 1, SADDLE_Y + 1, 16, 16);
    if (armor)
        drawTexturedModalRect(guiX + ARMOR_X + 1, guiY + ARMOR_Y + 1, 1, ySize + 54 + 1, 16, 16);
}

void GuiScreenHorseInventory::drawEntityOnScreen(int_t x, int_t y, float_t scale, float_t lookX, float_t lookY,
                                                 EntityLivingBase *entity)
{
    if (entity == nullptr || RenderManager::instance == nullptr)
        return;

    renderEnable(RenderCapability::ColorMaterial);
    renderEnable(RenderCapability::RescaleNormal);
    // See GuiInventory: the 2D pass leaves depth testing off, and a 3D model
    // without it draws its back legs over the front ones.
    renderClear(RenderClearMask::Depth);
    renderEnable(RenderCapability::DepthTest);
    renderPushMatrix();
    renderTranslate(static_cast<float_t>(x), static_cast<float_t>(y), 50.0f);
    renderScale(-scale, scale, scale);
    renderRotate(180.0f, 0.0f, 0.0f, 1.0f);

    const float_t savedYawOffset = entity->renderYawOffset;
    const float_t savedYaw = entity->rotationYaw;
    const float_t savedPitch = entity->rotationPitch;
    const float_t savedPrevHead = entity->prevRotationYawHead;
    const float_t savedHead = entity->rotationYawHead;

    renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
    RenderHelper::enableStandardItemLighting();
    renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
    renderRotate(-static_cast<float_t>(std::atan(lookY / 40.0f)) * 20.0f, 1.0f, 0.0f, 0.0f);
    entity->renderYawOffset = static_cast<float_t>(std::atan(lookX / 40.0f)) * 20.0f;
    entity->rotationYaw = static_cast<float_t>(std::atan(lookX / 40.0f)) * 40.0f;
    entity->rotationPitch = -static_cast<float_t>(std::atan(lookY / 40.0f)) * 20.0f;
    entity->rotationYawHead = entity->rotationYaw;
    entity->prevRotationYawHead = entity->rotationYaw;
    renderTranslate(0.0f, entity->yOffset, 0.0f);
    RenderManager::instance->playerViewY = 180.0f;
    RenderManager::instance->renderEntityWithPosYaw(entity, 0.0, 0.0, 0.0, 0.0f, 1.0f);

    entity->renderYawOffset = savedYawOffset;
    entity->rotationYaw = savedYaw;
    entity->rotationPitch = savedPitch;
    entity->prevRotationYawHead = savedPrevHead;
    entity->rotationYawHead = savedHead;

    renderPopMatrix();
    RenderHelper::disableStandardItemLighting();
    renderDisable(RenderCapability::RescaleNormal);
}
