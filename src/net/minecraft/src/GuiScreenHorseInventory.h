#pragma once

#include "GuiContainer.h"

class Entity;
class EntityLivingBase;
class IHorse;
class IInventory;
class InventoryPlayer;

// net.minecraft.src.GuiScreenHorseInventory (Java 1.6.4), in both interfaces:
//  - Java: textures/gui/container/horse.png (here /gui/horse.png), as 1.6.4.
//  - Legacy (gameSettings->legacyUI): the LCE TU19 horse menu
//    (IUIScene_HorseInventoryMenu / UIControl_MinecraftHorse): same slots, drawn
//    with the Legacy panel and sunken slots of GuiInventory/XboxCraftingScreen,
//    the saddle/armour silhouettes in the empty slots and the horse turning to
//    follow the cursor in a black box.
// Saddle, armour (horses only) and the donkey/mule chest (3 x 5) in both.
//
// Opened by EntityPlayerSP::displayGUIHorse, which EntityHorse.openGUI calls
// (part B). In multiplayer Java 1.6.4 opens it from Packet100OpenWindow type 11
// with the entity id (protocol 78, phase 9).
class GuiScreenHorseInventory : public GuiContainer
{
public:
    GuiScreenHorseInventory(InventoryPlayer *playerInventory, IInventory *horseInventory, Entity *horse,
                            EntityPlayer *player = nullptr);

    void initGui() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

    // Java 1.6.4 GuiInventory.func_110423_a: draws a living entity at (x, y) of
    // the screen, turned towards the pointer. Shared with the Legacy look.
    static void drawEntityOnScreen(int_t x, int_t y, float_t scale, float_t lookX, float_t lookY,
                                   EntityLivingBase *entity);

protected:
    void drawGuiContainerForegroundLayer() override;
    void drawGuiContainerBackgroundLayer(float_t partialTick) override;

private:
    bool isLegacyUi() const;
    void drawLegacyBackground(int_t guiX, int_t guiY);
    void drawLegacySunkenBox(int_t x, int_t y, int_t w, int_t h, int_t fillColor);

    IInventory *playerInventory;
    IInventory *horseInventory;
    Entity *horseEntity;
    IHorse *horse;
    float_t mouseXf;
    float_t mouseYf;
};
