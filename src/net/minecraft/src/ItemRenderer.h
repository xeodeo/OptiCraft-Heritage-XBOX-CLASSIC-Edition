#pragma once

class Minecraft;
class ItemStack;
class EntityLivingBase;
class EntityPlayerSP;
class RenderBlocks;
class MapItemRenderer;
class Tessellator;

// from Mojang 1.16.5 ItemTransform (a model "display" entry): translation
// already in blocks (json / 16), rotation in degrees (X, Y, Z), scale.
struct ItemTransform1165 {
    float rotX, rotY, rotZ;
    float tx, ty, tz;
    float scale;
};

class ItemRenderer {
public:
    // from Mojang 1.16.5 crossbow.json display (right hand).
    static const ItemTransform1165 kCrossbowFirstPersonRight;
    static const ItemTransform1165 kCrossbowThirdPersonRight;

    ItemRenderer(Minecraft* minecraft);
    ~ItemRenderer();

    void renderItem(EntityLivingBase* entityliving, ItemStack* itemstack);
    void renderItem(EntityLivingBase* entityliving, ItemStack* itemstack, int renderPass);
    // A flat item with a 1.16.5 model transform instead of the 1.5.2 one (leftHand mirrors for offhand).
    void renderItem(EntityLivingBase* entityliving, ItemStack* itemstack, int renderPass, const ItemTransform1165* display, bool leftHand = false);
    void renderItemInFirstPerson(float f);
    void renderOverlays(float f);
    void updateEquippedItem();
    void resetEquippedProgress();
    void resetEquippedProgressAfterBlockPlace();
    void resetEquippedProgressAfterItemUse();
    void resetOffhandEquippedProgress();
    void refreshItem();

private:
    void renderHandItemInFirstPerson(EntityPlayerSP* player, ItemStack* itemstack, float equipped, float partialTick, float brightness, bool leftHand);
    void emitItemIn2DGeometry(Tessellator* tessellator, float maxU, float minV, float minU, float maxV);
    void renderItemIn2D(Tessellator* tessellator, float maxU, float minV, float minU, float maxV);
#ifdef PS2_PLATFORM
    bool renderCachedBowIn2D(Tessellator* tessellator, int icon, float maxU, float minV, float minU, float maxV);
#endif
    void renderInsideOfBlock(float f, int i);
    void renderWarpedTextureOverlay(float f);
    void renderFireInFirstPerson(float f);

public:
    Minecraft* mc;
    ItemStack* itemToRender;
    float equippedProgress;
    float prevEquippedProgress;
    // 1.16.5 ItemInHandRenderer offhand state (untouched when offhand is empty).
    ItemStack* offhandItemToRender;
    float offhandEquippedProgress;
    float prevOffhandEquippedProgress;
    RenderBlocks* renderBlocksInstance;
    MapItemRenderer* field_28131_f;
    int field_20099_f;
    // Id and damage of the stack last drawn in the hand: itemToRender may already be freed (see adoptReplacedStack).
    int renderedItemId = -1;
    int renderedItemDamage = 0;
    void adoptReplacedStack(ItemStack* current, int currentSlot);
#ifdef PS2_PLATFORM
    int ps2BowMeshHandle;
    int ps2BowMeshIcon;
#endif
};
