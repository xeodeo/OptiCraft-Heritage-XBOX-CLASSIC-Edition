#include "ContainerHorseInventory.h"

#include "Entity.h"
#include "EntityPlayer.h"
#include "IHorse.h"
#include "IInventory.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"

namespace
{
// Same trick as GuiInventory's hidden crafting slots.
constexpr int_t HIDDEN_SLOT_POS = -2000;
}

SlotHorseSaddle::SlotHorseSaddle(IInventory *inventory, int_t index, int_t x, int_t y)
    : Slot(inventory, index, x, y)
{
}

bool SlotHorseSaddle::isItemValid(ItemStack *itemstack)
{
    return Slot::isItemValid(itemstack) && itemstack != nullptr && Item::saddle != nullptr &&
           itemstack->itemID == Item::saddle->shiftedIndex && !getHasStack();
}

SlotHorseArmor::SlotHorseArmor(IInventory *inventory, int_t index, int_t x, int_t y, IHorse *horseIn)
    : Slot(inventory, index, x, y),
      horse(horseIn)
{
}

bool SlotHorseArmor::isItemValid(ItemStack *itemstack)
{
    return Slot::isItemValid(itemstack) && itemstack != nullptr && func_111238_b() &&
           IHorse::func_110211_v(itemstack->itemID);
}

bool SlotHorseArmor::func_111238_b() const
{
    return horse != nullptr && horse->func_110259_cr();
}

ContainerHorseInventory::ContainerHorseInventory(InventoryPlayer *playerInventory, IInventory *horseInv, Entity *horseIn)
    : horseInventory(horseInv),
      horseEntity(horseIn),
      horse(IHorse::from(horseIn))
{
    // Java 1.6.4: chest rows = 3, and the player inventory moves up by (3-4)*18.
    const int_t rows = 3;
    const int_t playerShift = (rows - 4) * 18;
    if (horseInventory != nullptr)
    {
        horseInventory->openChest();
        addSlot(new SlotHorseSaddle(horseInventory, 0, 8, 18));
        SlotHorseArmor *armor = new SlotHorseArmor(horseInventory, 1, 8, 36, horse);
        if (!armor->func_111238_b())
        {
            armor->xDisplayPosition = HIDDEN_SLOT_POS;
            armor->yDisplayPosition = HIDDEN_SLOT_POS;
        }
        addSlot(armor);
        if (horse != nullptr && horse->isChested())
        {
            for (int_t row = 0; row < rows; ++row)
            {
                for (int_t col = 0; col < 5; ++col)
                    addSlot(new Slot(horseInventory, 2 + col + row * 5, 80 + col * 18, 18 + row * 18));
            }
        }
    }

    for (int_t row = 0; row < 3; ++row)
    {
        for (int_t col = 0; col < 9; ++col)
            addSlot(new Slot(playerInventory, col + row * 9 + 9, 8 + col * 18, 102 + row * 18 + playerShift));
    }
    for (int_t col = 0; col < 9; ++col)
        addSlot(new Slot(playerInventory, col, 8 + col * 18, 160 + playerShift));
}

ContainerHorseInventory::~ContainerHorseInventory()
{
}

bool ContainerHorseInventory::isUsableByPlayer(EntityPlayer *entityplayer)
{
    // Java canInteractWith: the inventory agrees, the horse lives and is within 8 blocks.
    return horseInventory != nullptr && horseEntity != nullptr && entityplayer != nullptr &&
           horseInventory->canInteractWith(entityplayer) && horseEntity->isEntityAlive() &&
           horseEntity->getDistanceToEntity(entityplayer) < 8.0f;
}

ItemStack *ContainerHorseInventory::getStackInSlot(int_t i)
{
    if (i < 0 || i >= static_cast<int_t>(slots.size()) || horseInventory == nullptr)
        return nullptr;
    Slot *slot = slots[i];
    if (slot == nullptr || !slot->getHasStack())
        return nullptr;

    ItemStack *slotStack = slot->getStack();
    ItemStack *result = slotStack->copy();
    const int_t horseSize = horseInventory->getSizeInventory();
    bool moved;
    if (i < horseSize)
        // Horse -> player, last slot first (Java).
        moved = mergeItemStack(slotStack, horseSize, static_cast<int_t>(slots.size()), true);
    else if (getSlot(1)->isItemValid(slotStack) && !getSlot(1)->getHasStack())
        moved = mergeItemStack(slotStack, 1, 2, false);
    else if (getSlot(0)->isItemValid(slotStack))
        moved = mergeItemStack(slotStack, 0, 1, false);
    else
        moved = horseSize > 2 && mergeItemStack(slotStack, 2, horseSize, false);

    if (!moved)
    {
        delete result;
        return nullptr;
    }

    if (slotStack->stackSize == 0)
        slot->putStack(nullptr);
    else
        slot->onSlotChanged();
    return result;
}

void ContainerHorseInventory::onCraftGuiClosed(EntityPlayer *entityplayer)
{
    Container::onCraftGuiClosed(entityplayer);
    if (horseInventory != nullptr)
        horseInventory->closeChest();
}
