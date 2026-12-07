#pragma once

#include "Item.h"
#include "ItemRenderer.h"

class RenderEngine;

// from Mojang 1.16.5 ShieldItem and ShieldModel:
// - Durability 336, stacks to 1, CreativeModeTab.TAB_COMBAT.
// - UseAnim.BLOCK, use duration 72000; blocks damage after 5 ticks of use.
// - Repairable in the anvil with any planks (ItemTags.PLANKS).
// - Rendered in 1st person, 3rd person, GUI and dropped form with the 2-box
//   ShieldModel and textures/entity/shield_base_nopattern.png (64x64).
class ItemShield : public Item
{
public:
    explicit ItemShield(int id);

    EnumAction getItemUseAction(ItemStack *itemstack) override;
    int getMaxItemUseDuration(ItemStack *itemstack) override;
    ItemStack *onItemRightClick(ItemStack *itemstack, World *world, EntityPlayer *player) override;
    bool getIsRepairable(ItemStack *stack1, ItemStack *stack2) override;

    static bool isShield(const ItemStack *itemstack);
    static bool isPlanksBlockId(int blockId);

    // Draws the 3D Mojang 1.16.5 ShieldModel with ItemTransform.apply(leftHand),
    // translate(-0.5, -0.5, -0.5) and scale(1, -1, -1) (BlockEntityWithoutLevelRenderer).
    static void renderModel(RenderEngine *renderEngine, const ItemTransform1165 &display, bool leftHand);

    // from Mojang 1.16.5 assets/minecraft/models/item/shield.json and shield_blocking.json.
    static const ItemTransform1165 kFirstPersonRight;
    static const ItemTransform1165 kFirstPersonLeft;
    static const ItemTransform1165 kFirstPersonRightBlocking;
    static const ItemTransform1165 kFirstPersonLeftBlocking;
    static const ItemTransform1165 kThirdPersonRight;
    static const ItemTransform1165 kThirdPersonLeft;
    static const ItemTransform1165 kThirdPersonRightBlocking;
    static const ItemTransform1165 kThirdPersonLeftBlocking;
    static const ItemTransform1165 kGui;
    static const ItemTransform1165 kGround;
    static const ItemTransform1165 kFixed;
};
