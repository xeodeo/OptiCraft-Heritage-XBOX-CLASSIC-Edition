#pragma once

#include "IInventory.h"

class ItemStack;
class EntityPlayer;
class Block;
class Entity;
class NBTTagList;

class InventoryPlayer : public IInventory {
public:
    ItemStack** mainInventory;
    ItemStack** armorInventory;
    // 1.16.5 Inventory.offhand: index 40 like Mojang (after the 36 main and
    // 4 armor slots). getSizeInventory() stays 40 so the armor slot numbers
    // and the 1.5.2 server window (45 slots) do not move.
    static const int kOffhandSlot = 40;
    ItemStack* offhandInventory;
    int currentItem;
    bool inventoryChanged;
    EntityPlayer* player;
    ItemStack* itemStack;

    InventoryPlayer(EntityPlayer* player);
    ~InventoryPlayer() override;
    
    ItemStack* getCurrentItem();
    int getInventorySlotContainItem(int itemID);
    int getInventorySlotContainItemAndDamage(int itemID, int damage);
    int storeItemStack(ItemStack* stack);
    int getFirstEmptyStack();
    void setCurrentItem(int itemID, bool createIfMissing);
    void setCurrentItem(int itemID, int damage, bool matchDamage, bool createIfMissing);
    void changeCurrentItem(int direction);
    int storePartialItemStack(ItemStack* stack);
    void decrementAnimations();
    bool consumeInventoryItem(int itemID);
    bool hasItem(int itemID);
    bool addItemStackToInventory(ItemStack* stack);
    float getStrVsBlock(Block* block);
    NBTTagList* writeToNBT(NBTTagList* tagList);
    void readFromNBT(NBTTagList* tagList);
    int getTotalArmorValue();
    void damageArmor(int amount);
    void dropAllItems();
    int clearInventory(int itemId, int metadata);
    ItemStack* armorItemInSlot(int slot);
    int getDamageVsEntity(Entity* entity);
    bool canHarvestBlock(Block* block);
    void setItemStack(ItemStack* stack);
    ItemStack* getItemStack();
    bool isUseableByPlayer(EntityPlayer* player) const;
    bool hasItemStack(ItemStack* stack) const;
    void openChest();
    void closeChest();
    bool doesXZShowFog(ItemStack* stack);
    void copyInventory(const InventoryPlayer* other);
    ItemStack* getOffhandItem() const { return offhandInventory; }
    // 1.16.5 SWAP_ITEM_WITH_OFFHAND (F): main-hand stack <-> offhand stack.
    void swapOffhand();
    
    // IInventory implementation
    int_t getSizeInventory() override;
    ItemStack* getStackInSlot(int_t slot) override;
    ItemStack *getStackInSlotOnClosing(int_t i) override;
    ItemStack* decrStackSize(int_t slot, int_t amount) override;
    void setInventorySlotContents(int_t slot, ItemStack* stack) override;
    std::string getInvName() override;
    int_t getInventoryStackLimit() override;
    void onInventoryChanged() override;
    bool canInteractWith(EntityPlayer* player) override;
};
