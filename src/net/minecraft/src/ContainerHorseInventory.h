#pragma once

#include "Container.h"
#include "Slot.h"

class Entity;
class IHorse;
class IInventory;
class InventoryPlayer;

// net.minecraft.src.ContainerHorseInventory (Java 1.6.4), shared by the Java
// screen and the Legacy one (GuiScreenHorseInventory draws both).
// Slots: 0 saddle, 1 armour, [2..16 donkey/mule chest], then 27 + 9 player.
//
// `horse` is the EntityHorse (part B); it is read through IHorse so this builds
// before the entity exists.
class ContainerHorseInventory : public Container
{
public:
    ContainerHorseInventory(InventoryPlayer *playerInventory, IInventory *horseInventory, Entity *horse);
    ~ContainerHorseInventory() override;

    bool isUsableByPlayer(EntityPlayer *entityplayer) override;
    // Java transferStackInSlot (shift-click). The port's containers implement it
    // as getStackInSlot (see Container::transferStackInSlot).
    ItemStack *getStackInSlot(int_t i) override;
    void onCraftGuiClosed(EntityPlayer *entityplayer) override;

    Entity *getHorseEntity() const { return horseEntity; }
    IHorse *getHorse() const { return horse; }

private:
    IInventory *horseInventory;
    Entity *horseEntity;
    IHorse *horse;
};

// Java ContainerHorseInventorySlotSaddle: one saddle, nothing else.
class SlotHorseSaddle : public Slot
{
public:
    SlotHorseSaddle(IInventory *inventory, int_t index, int_t x, int_t y);
    bool isItemValid(ItemStack *itemstack) override;
};

// Java ContainerHorseInventorySlotArmor: horse armour, only on horses (type 0).
// Java hides it for the others with func_111238_b; here the container moves it
// off screen, which GuiContainer and the controller navigation already skip.
class SlotHorseArmor : public Slot
{
public:
    SlotHorseArmor(IInventory *inventory, int_t index, int_t x, int_t y, IHorse *horse);
    bool isItemValid(ItemStack *itemstack) override;
    bool func_111238_b() const;

private:
    IHorse *horse;
};
