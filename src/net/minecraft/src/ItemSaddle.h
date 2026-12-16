#pragma once

#include "Item.h"

class ItemSaddle : public Item {
public:
    ItemSaddle(int id);

    void useItemOnEntity(ItemStack* itemstack, EntityLivingBase* entityliving) override;
    void saddleEntity(ItemStack* itemstack, EntityLivingBase* entityliving) override;
    bool hitEntity(ItemStack* itemstack, EntityLivingBase* entityliving, EntityLivingBase* entityliving1) override;
};
