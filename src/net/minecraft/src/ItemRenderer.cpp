#include "ItemRenderer.h"
#include "Minecraft.h"
#include "ItemStack.h"
#include "Item.h"
#include "Block.h"
#include "NewFeatures.h"
#include "BlockFire.h"
#include "Material.h"
#include "MathHelper.h"
#include "RenderBlocks.h"
#include "MapItemRenderer.h"
#include "OpenGlHelper.h"
#include "Tessellator.h"
#include "RenderHelper.h"
#include "RenderManager.h"
#include "RenderPlayer.h"
#include "EntityLivingBase.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "MapData.h"
#include "ItemMap.h"
#include "InventoryPlayer.h"
#include "platform/RenderAPI.h"
#include "platform/Resources.h"
#include "java/System.h"
#include "ItemCrossbow.h"
#include "ItemShield.h"

namespace {
// Mod block items that ship their own flat icon (ChocoCraft straw) draw it
// instead of a 3D block.
bool hasCustomItemIcon(Item *item)
{
    const char *tex = item != nullptr ? item->getCustomIconTexture() : nullptr;
    return tex != nullptr && !PlatformResources::resolveAsset(tex).empty();
}
}




namespace {
    bool isRenderableStack(ItemStack* stack) {
        return stack != nullptr && stack->isValid();
    }

    // itemToRender outlives the slot it came from: on a server the inventory
    // packets replace (and delete) ItemStacks, and the next frame read the
    // freed stack's NBT (crash in hasEffect -> isItemEnchanted). Only trust
    // the pointer while the player's inventory still holds it; this compares
    // addresses and never touches the stack itself.
    bool isHeldByInventory(const EntityPlayer* player, const ItemStack* stack) {
        if (stack == nullptr || player == nullptr || player->inventory == nullptr)
            return false;
        const InventoryPlayer* inventory = player->inventory;
        for (int i = 0; i < 36; ++i)
            if (inventory->mainInventory[i] == stack)
                return true;
        for (int i = 0; i < 4; ++i)
            if (inventory->armorInventory[i] == stack)
                return true;
        if (inventory->offhandInventory == stack)
            return true;
        return inventory->itemStack == stack;
    }
}

ItemRenderer::ItemRenderer(Minecraft* minecraft)
    : itemToRender(nullptr)
    , equippedProgress(0.0f)
    , prevEquippedProgress(0.0f)
    , offhandItemToRender(nullptr)
    , offhandEquippedProgress(0.0f)
    , prevOffhandEquippedProgress(0.0f)
    , field_20099_f(-1)
#ifdef PS2_PLATFORM
    , ps2BowMeshHandle(0)
    , ps2BowMeshIcon(-1)
#endif
    {
    renderBlocksInstance = new RenderBlocks();
    mc = minecraft;
    field_28131_f = new MapItemRenderer(minecraft->fontRenderer, minecraft->gameSettings, minecraft->renderEngine);
}

ItemRenderer::~ItemRenderer() {
#ifdef PS2_PLATFORM
    if (ps2BowMeshHandle != 0) {
        renderDestroyPersistentMesh(ps2BowMeshHandle);
        ps2BowMeshHandle = 0;
    }
#endif
    delete renderBlocksInstance;
    delete field_28131_f;
}

void ItemRenderer::renderItem(EntityLivingBase* entityliving, ItemStack* itemstack) {
    renderItem(entityliving, itemstack, 0);
}

const ItemTransform1165 ItemRenderer::kCrossbowFirstPersonRight = {
    -90.0f, 0.0f, -55.0f, 1.13f / 16.0f, 3.2f / 16.0f, 1.13f / 16.0f, 0.68f};
const ItemTransform1165 ItemRenderer::kCrossbowThirdPersonRight = {
    -90.0f, 0.0f, -60.0f, 2.0f / 16.0f, 0.1f / 16.0f, -3.0f / 16.0f, 0.9f};

void ItemRenderer::renderItem(EntityLivingBase* entityliving, ItemStack* itemstack, int renderPass) {
    renderItem(entityliving, itemstack, renderPass, nullptr, false);
}

void ItemRenderer::renderItem(EntityLivingBase* entityliving, ItemStack* itemstack, int renderPass, const ItemTransform1165* display, bool leftHand) {
    if (!isRenderableStack(itemstack)) {
        return;
    }

    Item* item = itemstack->getItem();
    if (item == nullptr) {
        return;
    }

    renderPushMatrix();
    if (itemstack->itemID >= 0 && itemstack->itemID < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[itemstack->itemID] != nullptr && RenderBlocks::renderItemIn3d(Block::blocksList[itemstack->itemID]->getRenderType()) && !hasCustomItemIcon(itemstack->getItem())) {
        // From erluza 997144c6: bind external atlas for NewFeatures 3D blocks in hand.
        Block* block = Block::blocksList[itemstack->itemID];
        const int blockTexture = NewFeatures::textureForBlock(mc->renderEngine, block, itemstack->getItemDamage());
        renderBindTexture(blockTexture > 0 ? blockTexture : mc->renderEngine->getTexture("/terrain.png"));
        // Java 1.7 RenderItem/ItemRenderer blend blocks drawn as items. Without it the
        // half-transparent texels of pass-1 blocks (stained glass, ice) were written opaque, so
        // stained glass looked like a solid coloured cube in the inventory and in the hand
        // (user 17-12) while it was see-through once placed.
        const bool translucent = block->getRenderBlockPass() == 1;
        if (translucent) {
            renderEnable(RenderCapability::Blend);
            renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
        }
        renderBlocksInstance->renderBlockAsItem(block, itemstack->getItemDamage(), 1.0f);
        if (translucent)
            renderDisable(RenderCapability::Blend);
        renderBindTexture(mc->renderEngine->getTexture("/terrain.png"));
    } else {
        const char *customTex = item->getCustomIconTexture();
        const bool useCustomTex = (customTex != nullptr && !PlatformResources::resolveAsset(customTex).empty());
        const bool blockAtlas = !useCustomTex && itemstack->itemID >= 0 && itemstack->itemID < Block::BLOCK_REGISTRY_SIZE &&
            Block::blocksList[itemstack->itemID] != nullptr && Block::blocksList[itemstack->itemID]->getItemIconName() == nullptr;
        if (useCustomTex) {
            renderBindTexture(mc->renderEngine->getTexture(customTex));
        } else if (blockAtlas) {
            const int blockTexture = NewFeatures::textureForBlock(mc->renderEngine, Block::blocksList[itemstack->itemID], itemstack->getItemDamage());
            renderBindTexture(blockTexture > 0 ? blockTexture : mc->renderEngine->getTexture("/terrain.png"));
        } else {
            const int itemTexture = NewFeatures::textureForItem(mc->renderEngine, item);
            renderBindTexture(itemTexture > 0 ? itemTexture : mc->renderEngine->getTexture("/gui/items.png"));
        }
        Tessellator* tessellator = &Tessellator::instance;
        int icon = entityliving->getItemIcon(itemstack, renderPass);
        float minU = useCustomTex ? 0.0f : (static_cast<float>((icon % 16) * 16) + 0.0f) / 256.0f;
        float maxU = useCustomTex ? 1.0f : (static_cast<float>((icon % 16) * 16) + 15.99f) / 256.0f;
        float minV = useCustomTex ? 0.0f : (static_cast<float>((icon / 16) * 16) + 0.0f) / 256.0f;
        float maxV = useCustomTex ? 1.0f : (static_cast<float>((icon / 16) * 16) + 15.99f) / 256.0f;

        renderEnable(RenderCapability::RescaleNormal);
        if (display != nullptr) {
            // from Mojang 1.16.5 ItemTransform.apply(leftHand, pose) (translate,
            // Quaternion(x, y, z) = rotate X then Y then Z, scale; left hand
            // negates tx, rotY and rotZ) and ItemRenderer.render's
            // translate(-0.5, -0.5, -0.5). The item/generated layer spans x, y
            // 0..1 at z 7.5/16..8.5/16 with u growing with x; the 1.5.2 slab below
            // has u mirrored and z -1/16..0, so it is turned 180 degrees about Y
            // and moved there: translate(-0.5 + 1, -0.5, -0.5 + 7.5/16).
            const float sign = leftHand ? -1.0f : 1.0f;
            renderTranslate(sign * display->tx, display->ty, display->tz);
            renderRotate(display->rotX, 1.0f, 0.0f, 0.0f);
            renderRotate(sign * display->rotY, 0.0f, 1.0f, 0.0f);
            renderRotate(sign * display->rotZ, 0.0f, 0.0f, 1.0f);
            renderScale(display->scale, display->scale, display->scale);
            renderTranslate(0.5f, -0.5f, -0.03125f);
            renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        } else if (leftHand) {
            // Exact YZ-plane mirror of the 1.5.2 right-hand 2D slab transform
            // with determinant +1 (rotateY 180 preserves backface culling).
            renderTranslate(0.0f, -0.3f, 0.0f);
            renderScale(1.5f, 1.5f, 1.5f);
            renderRotate(-50.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(25.0f, 0.0f, 0.0f, 1.0f);
            renderTranslate(0.9375f, -0.0625f, -0.0625f);
            renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        } else {
            renderTranslate(0.0f, -0.3f, 0.0f);
            renderScale(1.5f, 1.5f, 1.5f);
            renderRotate(50.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(335.0f, 0.0f, 0.0f, 1.0f);
            renderTranslate(-0.9375f, -0.0625f, 0.0f);
        }
        // Java 1.7.10 ItemRenderer.renderItem blends any block item of render pass 1, flat ones too:
        // the stained glass pane in the hand was opaque like in the inventory (user 26-12).
        const bool translucentFlat = blockAtlas && Block::blocksList[itemstack->itemID]->getRenderBlockPass() == 1;
        if (translucentFlat) {
            renderEnable(RenderCapability::Blend);
            renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
        }
#ifdef PS2_PLATFORM
        const bool renderedCachedBow = Item::bow != nullptr && itemstack->itemID == Item::bow->shiftedIndex &&
            renderCachedBowIn2D(tessellator, icon, maxU, minV, minU, maxV);
        if (!renderedCachedBow)
#endif
            renderItemIn2D(tessellator, maxU, minV, minU, maxV);
        if (translucentFlat)
            renderDisable(RenderCapability::Blend);

#ifndef PS2_PLATFORM
        // Enchantment glint, see RenderItem::renderItemIntoGUI.
        if (itemstack->hasEffect() && renderPass == 0) {
            renderDepthFunc(RenderCompare::Equal);
            renderDisable(RenderCapability::Lighting);
            renderBindTexture(mc->renderEngine->getTexture("%blur%/misc/glint.png"));
            renderEnable(RenderCapability::Blend);
            renderBlendFunc(RenderBlendFactor::SrcColor, RenderBlendFactor::One);
            const float tint = 0.76f;
            renderColor4f(0.5f * tint, 0.25f * tint, 0.8f * tint, 1.0f);
            renderMatrixMode(RenderMatrixMode::Texture);

            renderPushMatrix();
            const float textureScale = 0.125f;
            renderScale(textureScale, textureScale, textureScale);
            float offset = static_cast<float>(System::currentTimeMillis() % 3000LL) / 3000.0f * 8.0f;
            renderTranslate(offset, 0.0f, 0.0f);
            renderRotate(-50.0f, 0.0f, 0.0f, 1.0f);
            renderItemIn2D(tessellator, 0.0f, 0.0f, 1.0f, 1.0f);
            renderPopMatrix();

            renderPushMatrix();
            renderScale(textureScale, textureScale, textureScale);
            offset = static_cast<float>(System::currentTimeMillis() % 4873LL) / 4873.0f * 8.0f;
            renderTranslate(-offset, 0.0f, 0.0f);
            renderRotate(10.0f, 0.0f, 0.0f, 1.0f);
            renderItemIn2D(tessellator, 0.0f, 0.0f, 1.0f, 1.0f);
            renderPopMatrix();

            renderMatrixMode(RenderMatrixMode::ModelView);
            renderDisable(RenderCapability::Blend);
            renderEnable(RenderCapability::Lighting);
            renderDepthFunc(RenderCompare::LessEqual);
        }
#endif

        renderDisable(RenderCapability::RescaleNormal);
    }
    renderPopMatrix();
}

void ItemRenderer::emitItemIn2DGeometry(Tessellator* tessellator, float maxU, float minV, float minU, float maxV) {
    const float size = 1.0f;
    const float thickness = 0.0625f;

    tessellator->setNormal(0.0f, 0.0f, 1.0f);
    tessellator->addVertexWithUV(0.0, 0.0, 0.0, maxU, maxV);
    tessellator->addVertexWithUV(size, 0.0, 0.0, minU, maxV);
    tessellator->addVertexWithUV(size, 1.0, 0.0, minU, minV);
    tessellator->addVertexWithUV(0.0, 1.0, 0.0, maxU, minV);

    tessellator->setNormal(0.0f, 0.0f, -1.0f);
    tessellator->addVertexWithUV(0.0, 1.0, -thickness, maxU, minV);
    tessellator->addVertexWithUV(size, 1.0, -thickness, minU, minV);
    tessellator->addVertexWithUV(size, 0.0, -thickness, minU, maxV);
    tessellator->addVertexWithUV(0.0, 0.0, -thickness, maxU, maxV);

    tessellator->setNormal(-1.0f, 0.0f, 0.0f);
    for (int i = 0; i < 16; ++i) {
        float step = static_cast<float>(i) / 16.0f;
        float u = maxU + (minU - maxU) * step - 0.001953125f;
        float x = size * step;
        tessellator->addVertexWithUV(x, 0.0, -thickness, u, maxV);
        tessellator->addVertexWithUV(x, 0.0, 0.0, u, maxV);
        tessellator->addVertexWithUV(x, 1.0, 0.0, u, minV);
        tessellator->addVertexWithUV(x, 1.0, -thickness, u, minV);
    }

    tessellator->setNormal(1.0f, 0.0f, 0.0f);
    for (int i = 0; i < 16; ++i) {
        float step = static_cast<float>(i) / 16.0f;
        float u = maxU + (minU - maxU) * step - 0.001953125f;
        float x = size * step + thickness;
        tessellator->addVertexWithUV(x, 1.0, -thickness, u, minV);
        tessellator->addVertexWithUV(x, 1.0, 0.0, u, minV);
        tessellator->addVertexWithUV(x, 0.0, 0.0, u, maxV);
        tessellator->addVertexWithUV(x, 0.0, -thickness, u, maxV);
    }

    tessellator->setNormal(0.0f, 1.0f, 0.0f);
    for (int i = 0; i < 16; ++i) {
        float step = static_cast<float>(i) / 16.0f;
        float v = maxV + (minV - maxV) * step - 0.001953125f;
        float y = size * step + thickness;
        tessellator->addVertexWithUV(0.0, y, 0.0, maxU, v);
        tessellator->addVertexWithUV(size, y, 0.0, minU, v);
        tessellator->addVertexWithUV(size, y, -thickness, minU, v);
        tessellator->addVertexWithUV(0.0, y, -thickness, maxU, v);
    }

    tessellator->setNormal(0.0f, -1.0f, 0.0f);
    for (int i = 0; i < 16; ++i) {
        float step = static_cast<float>(i) / 16.0f;
        float v = maxV + (minV - maxV) * step - 0.001953125f;
        float y = size * step;
        tessellator->addVertexWithUV(size, y, 0.0, minU, v);
        tessellator->addVertexWithUV(0.0, y, 0.0, maxU, v);
        tessellator->addVertexWithUV(0.0, y, -thickness, maxU, v);
        tessellator->addVertexWithUV(size, y, -thickness, minU, v);
    }
}

void ItemRenderer::renderItemIn2D(Tessellator* tessellator, float maxU, float minV, float minU, float maxV) {
    tessellator->startDrawingQuads();
    emitItemIn2DGeometry(tessellator, maxU, minV, minU, maxV);
    tessellator->draw();
}

#ifdef PS2_PLATFORM
bool ItemRenderer::renderCachedBowIn2D(Tessellator* tessellator, int icon, float maxU, float minV, float minU, float maxV) {
    if (ps2BowMeshHandle != 0 && ps2BowMeshIcon == icon) {
        if (renderDrawPersistentMesh(ps2BowMeshHandle))
            return true;
        renderDestroyPersistentMesh(ps2BowMeshHandle);
        ps2BowMeshHandle = 0;
        ps2BowMeshIcon = -1;
    }

    if (ps2BowMeshHandle != 0) {
        renderDestroyPersistentMesh(ps2BowMeshHandle);
        ps2BowMeshHandle = 0;
    }

    const int handle = renderCreatePersistentMesh();
    if (handle == 0)
        return false;

    tessellator->startDrawingQuads();
    emitItemIn2DGeometry(tessellator, maxU, minV, minU, maxV);
    if (!tessellator->finishPersistentMesh(handle)) {
        tessellator->cancelDrawing();
        renderDestroyPersistentMesh(handle);
        return false;
    }

    ps2BowMeshHandle = handle;
    ps2BowMeshIcon = icon;
    if (renderDrawPersistentMesh(ps2BowMeshHandle))
        return true;

    renderDestroyPersistentMesh(ps2BowMeshHandle);
    ps2BowMeshHandle = 0;
    ps2BowMeshIcon = -1;
    return false;
}
#endif

void ItemRenderer::renderItemInFirstPerson(float partialTick) {
    float equipped = prevEquippedProgress + (equippedProgress - prevEquippedProgress) * partialTick;
    EntityPlayerSP* player = mc->thePlayer;
    if (player == nullptr || mc->theWorld == nullptr) {
        return;
    }

    float pitch = player->prevRotationPitch + (player->rotationPitch - player->prevRotationPitch) * partialTick;
    renderPushMatrix();
    renderRotate(pitch, 1.0f, 0.0f, 0.0f);
    renderRotate(player->prevRotationYaw + (player->rotationYaw - player->prevRotationYaw) * partialTick, 0.0f, 1.0f, 0.0f);
    RenderHelper::enableStandardItemLighting();
    renderPopMatrix();

    float armPitch = player->prevRenderArmPitch + (player->renderArmPitch - player->prevRenderArmPitch) * partialTick;
    float armYaw = player->prevRenderArmYaw + (player->renderArmYaw - player->prevRenderArmYaw) * partialTick;
    renderRotate((player->rotationPitch - armPitch) * 0.1f, 1.0f, 0.0f, 0.0f);
    renderRotate((player->rotationYaw - armYaw) * 0.1f, 0.0f, 1.0f, 0.0f);

    ItemStack* itemstack = itemToRender;
    if (!isHeldByInventory(player, itemstack) || !isRenderableStack(itemstack)) {
        itemToRender = nullptr;
        adoptReplacedStack(player->inventory->getCurrentItem(), player->inventory->currentItem);
        itemstack = itemToRender;
    }
    ItemStack* offstack = offhandItemToRender;
    if (offstack != nullptr && (!isHeldByInventory(player, offstack) || !isRenderableStack(offstack))) {
        offstack = nullptr;
        offhandItemToRender = nullptr;
    }

    const int blockX = MathHelper::floor_double(player->posX);
    const int blockY = MathHelper::floor_double(player->posY);
    const int blockZ = MathHelper::floor_double(player->posZ);
    float brightness = 1.0f;
    int packedLight = mc->theWorld->getLightBrightnessForSkyBlocks(blockX, blockY, blockZ, 0);
    OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit,
                                            static_cast<float>(packedLight & 0xffff),
                                            static_cast<float>((packedLight >> 16) & 0xffff));
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    // from Mojang 1.16.5 ItemInHandRenderer.renderHandsWithItems: hide the
    // non-active hand while aiming a bow/crossbow or holding a loaded crossbow.
    // When offhand is empty, renderOff is false so nothing extra is drawn.
    bool renderMain = true;
    bool renderOff = offstack != nullptr;
    if (renderOff) {
        if (player->isUsingItem()) {
            ItemStack* used = player->getItemInUse();
            if (used != nullptr &&
                (ItemCrossbow::isCrossbow(used) || (Item::bow != nullptr && used->itemID == Item::bow->shiftedIndex))) {
                renderMain = !player->isUsingOffhand();
                renderOff = player->isUsingOffhand();
            }
            if (!player->isUsingOffhand() && ItemCrossbow::isCrossbow(offstack) && ItemCrossbow::isCharged(offstack)) {
                renderOff = false;
            }
        } else {
            if (ItemCrossbow::isCrossbow(itemstack) && ItemCrossbow::isCharged(itemstack)) {
                renderOff = false;
            }
            if (ItemCrossbow::isCrossbow(offstack) && ItemCrossbow::isCharged(offstack)) {
                renderMain = itemstack != nullptr;
                renderOff = !renderMain;
            }
        }
    }

    if (renderMain) {
        if (itemstack != nullptr && Item::mapItem != nullptr && itemstack->itemID == Item::mapItem->shiftedIndex) {
            renderColor4f(brightness, brightness, brightness, 1.0f);
            renderPushMatrix();
            float mapScale = 0.8f;
            float swing = player->getSwingProgress(partialTick);
            float swingSin = MathHelper::sin(swing * 3.1415927f);
            float swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
            renderTranslate(-swingSqrtSin * 0.4f,
                            MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f * 2.0f) * 0.2f,
                            -swingSin * 0.2f);

            float mapPitch = 1.0f - pitch / 45.0f + 0.1f;
            if (mapPitch < 0.0f) mapPitch = 0.0f;
            if (mapPitch > 1.0f) mapPitch = 1.0f;
            mapPitch = -MathHelper::cos(mapPitch * 3.1415927f) * 0.5f + 0.5f;
            renderTranslate(0.0f, -(1.0f - equipped) * 1.2f - mapPitch * 0.5f + 0.04f, -0.9f * mapScale);
            renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(mapPitch * -85.0f, 0.0f, 0.0f, 1.0f);
            renderEnable(RenderCapability::RescaleNormal);
            renderBindTexture(mc->renderEngine->getTextureForDownloadableImage(player->skinUrl, player->getEntityTexture()));

            for (int arm = 0; arm < 2; ++arm) {
                int side = arm * 2 - 1;
                renderPushMatrix();
                renderTranslate(0.0f, -0.6f, 1.1f * static_cast<float>(side));
                renderRotate(static_cast<float>(-45 * side), 1.0f, 0.0f, 0.0f);
                renderRotate(-90.0f, 0.0f, 0.0f, 1.0f);
                renderRotate(59.0f, 0.0f, 0.0f, 1.0f);
                renderRotate(static_cast<float>(-65 * side), 0.0f, 1.0f, 0.0f);
                Render* render = RenderManager::instance->getEntityRenderObject(player);
                RenderPlayer* playerRenderer = dynamic_cast<RenderPlayer*>(render);
                if (playerRenderer != nullptr) {
                    playerRenderer->drawFirstPersonHand(player);
                }
                renderPopMatrix();
            }

            swing = player->getSwingProgress(partialTick);
            float swingSquaredSin = MathHelper::sin(swing * swing * 3.1415927f);
            swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
            renderRotate(-swingSquaredSin * 20.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(-swingSqrtSin * 20.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(-swingSqrtSin * 80.0f, 1.0f, 0.0f, 0.0f);
            renderScale(0.38f, 0.38f, 0.38f);
            renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
            renderTranslate(-1.0f, -1.0f, 0.0f);
            renderScale(0.015625f, 0.015625f, 0.015625f);
            mc->renderEngine->bindTexture(mc->renderEngine->getTexture("/misc/mapbg.png"));
            Tessellator* tessellator = &Tessellator::instance;
            renderNormal3f(0.0f, 0.0f, -1.0f);
            tessellator->startDrawingQuads();
            const int border = 7;
            tessellator->addVertexWithUV(-border, 128 + border, 0.0, 0.0, 1.0);
            tessellator->addVertexWithUV(128 + border, 128 + border, 0.0, 1.0, 1.0);
            tessellator->addVertexWithUV(128 + border, -border, 0.0, 1.0, 0.0);
            tessellator->addVertexWithUV(-border, -border, 0.0, 0.0, 0.0);
            tessellator->draw();
            MapData* mapdata = static_cast<ItemMap*>(Item::mapItem)->getMapData(itemstack, mc->theWorld);
            if (mapdata != nullptr)
                field_28131_f->renderMap(player, mc->renderEngine, mapdata);
            renderPopMatrix();
        } else if (itemstack != nullptr && itemstack->getItem() != nullptr) {
            renderHandItemInFirstPerson(player, itemstack, equipped, partialTick, brightness, false);
        } else {
            renderColor4f(brightness, brightness, brightness, 1.0f);
            renderPushMatrix();
            const float handScale = 0.8f;
            float swing = player->getSwingProgress(partialTick);
            float swingSin = MathHelper::sin(swing * 3.1415927f);
            float swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
            renderTranslate(-swingSqrtSin * 0.3f,
                            MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f * 2.0f) * 0.4f,
                            -swingSin * 0.4f);
            renderTranslate(0.8f * handScale, -0.75f * handScale - (1.0f - equipped) * 0.6f, -0.9f * handScale);
            renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
            renderEnable(RenderCapability::RescaleNormal);
            swing = player->getSwingProgress(partialTick);
            float swingSquaredSin = MathHelper::sin(swing * swing * 3.1415927f);
            swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
            renderRotate(swingSqrtSin * 70.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(-swingSquaredSin * 20.0f, 0.0f, 0.0f, 1.0f);
            renderBindTexture(mc->renderEngine->getTextureForDownloadableImage(player->skinUrl, player->getEntityTexture()));
            renderTranslate(-1.0f, 3.6f, 3.5f);
            renderRotate(120.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(200.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
            renderTranslate(5.6f, 0.0f, 0.0f);
            Render* render = RenderManager::instance->getEntityRenderObject(player);
            RenderPlayer* playerRenderer = dynamic_cast<RenderPlayer*>(render);
            if (playerRenderer != nullptr) {
                playerRenderer->drawFirstPersonHand(player);
            }
            renderPopMatrix();
        }
    }

    if (renderOff && offstack != nullptr && offstack->getItem() != nullptr) {
        const float offEquipped = prevOffhandEquippedProgress + (offhandEquippedProgress - prevOffhandEquippedProgress) * partialTick;
        renderHandItemInFirstPerson(player, offstack, offEquipped, partialTick, brightness, true);
    }

    renderDisable(RenderCapability::RescaleNormal);
    RenderHelper::disableStandardItemLighting();
}

void ItemRenderer::renderHandItemInFirstPerson(EntityPlayerSP* player, ItemStack* itemstack, float equipped, float partialTick, float brightness, bool leftHand) {
    Item* heldItem = itemstack->getItem();
    if (heldItem == nullptr) {
        return;
    }

    const float side = leftHand ? -1.0f : 1.0f;
    const float swing = leftHand ? 0.0f : player->getSwingProgress(partialTick);
    const bool usingItem = player->getItemInUse() == itemstack && player->getItemInUseCount() > 0 &&
                           (player->isUsingOffhand() == leftHand);

    int color = heldItem->getColorFromItemStack(itemstack, 0);
    float red = static_cast<float>(color >> 16 & 0xff) / 255.0f;
    float green = static_cast<float>(color >> 8 & 0xff) / 255.0f;
    float blue = static_cast<float>(color & 0xff) / 255.0f;
    renderColor4f(brightness * red, brightness * green, brightness * blue, 1.0f);

    if (ItemShield::isShield(itemstack)) {
        // from Mojang 1.16.5 ItemInHandRenderer.renderArmWithItem + shield.json / shield_blocking.json.
        renderPushMatrix();
        const float equip = 1.0f - equipped;
        renderColor4f(brightness, brightness, brightness, 1.0f);
        if (usingItem) {
            renderTranslate(side * 0.56f, -0.52f + equip * -0.6f, -0.72f);
            renderEnable(RenderCapability::RescaleNormal);
            ItemShield::renderModel(mc->renderEngine,
                                    leftHand ? ItemShield::kFirstPersonLeftBlocking : ItemShield::kFirstPersonRightBlocking,
                                    leftHand);
        } else {
            if (swing > 0.0f) {
                const float sqrtSwing = MathHelper::sqrt_float(swing);
                renderTranslate(side * -0.4f * MathHelper::sin(sqrtSwing * 3.1415927f),
                                0.2f * MathHelper::sin(sqrtSwing * 3.1415927f * 2.0f),
                                -0.2f * MathHelper::sin(swing * 3.1415927f));
            }
            renderTranslate(side * 0.56f, -0.52f + equip * -0.6f, -0.72f);
            if (swing > 0.0f) {
                const float sqrtSwing = MathHelper::sqrt_float(swing);
                const float swingSq = MathHelper::sin(swing * swing * 3.1415927f);
                const float swingRoot = MathHelper::sin(sqrtSwing * 3.1415927f);
                renderRotate(side * (45.0f + swingSq * -20.0f), 0.0f, 1.0f, 0.0f);
                renderRotate(side * swingRoot * -20.0f, 0.0f, 0.0f, 1.0f);
                renderRotate(swingRoot * -80.0f, 1.0f, 0.0f, 0.0f);
                renderRotate(side * -45.0f, 0.0f, 1.0f, 0.0f);
            }
            renderEnable(RenderCapability::RescaleNormal);
            ItemShield::renderModel(mc->renderEngine,
                                    leftHand ? ItemShield::kFirstPersonLeft : ItemShield::kFirstPersonRight,
                                    leftHand);
        }
        renderPopMatrix();
        return;
    }

    if (ItemCrossbow::isCrossbow(itemstack)) {
        // from Mojang 1.16.5 ItemInHandRenderer.renderArmWithItem, crossbow in
        // either hand; equip is 1.16.5 equipProgress (1 - height).
        renderPushMatrix();
        const float equip = 1.0f - equipped;
        const bool charged = ItemCrossbow::isCharged(itemstack);
        if (usingItem) {
            renderTranslate(side * 0.56f, -0.52f + equip * -0.6f, -0.72f);
            renderTranslate(side * -0.4785682f, -0.094387f, 0.05731531f);
            renderRotate(-11.935f, 1.0f, 0.0f, 0.0f);
            renderRotate(side * 65.3f, 0.0f, 1.0f, 0.0f);
            renderRotate(side * -9.785f, 0.0f, 0.0f, 1.0f);
            const float used = static_cast<float>(itemstack->getMaxItemUseDuration()) -
                               (static_cast<float>(player->getItemInUseCount()) - partialTick + 1.0f);
            float pull = used / static_cast<float>(ItemCrossbow::getChargeDuration(itemstack));
            if (pull > 1.0f) {
                pull = 1.0f;
            }
            if (pull > 0.1f) {
                const float shake = MathHelper::sin((used - 0.1f) * 1.3f) * (pull - 0.1f);
                renderTranslate(0.0f, shake * 0.004f, 0.0f);
            }
            renderTranslate(0.0f, 0.0f, pull * 0.04f);
            renderScale(1.0f, 1.0f, 1.0f + pull * 0.2f);
            renderRotate(side * -45.0f, 0.0f, 1.0f, 0.0f);
        } else {
            const float sqrtSwing = MathHelper::sqrt_float(swing);
            renderTranslate(side * -0.4f * MathHelper::sin(sqrtSwing * 3.1415927f),
                            0.2f * MathHelper::sin(sqrtSwing * 3.1415927f * 2.0f),
                            -0.2f * MathHelper::sin(swing * 3.1415927f));
            renderTranslate(side * 0.56f, -0.52f + equip * -0.6f, -0.72f);
            // applyItemArmAttackTransform.
            const float swingSq = MathHelper::sin(swing * swing * 3.1415927f);
            renderRotate(side * (45.0f + swingSq * -20.0f), 0.0f, 1.0f, 0.0f);
            const float swingRoot = MathHelper::sin(sqrtSwing * 3.1415927f);
            renderRotate(side * swingRoot * -20.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(swingRoot * -80.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(side * -45.0f, 0.0f, 1.0f, 0.0f);
            if (charged && swing < 0.001f) {
                renderTranslate(side * -0.641864f, 0.0f, 0.0f);
                renderRotate(side * 10.0f, 0.0f, 1.0f, 0.0f);
            }
        }
        renderItem(player, itemstack, 0, &kCrossbowFirstPersonRight, leftHand);
        renderPopMatrix();
        return;
    }

    renderPushMatrix();
    const float handScale = 0.8f;
    EnumAction action = EnumAction::none;

    if (usingItem) {
        action = itemstack->getItemUseAction();
        if (action == EnumAction::eat || action == EnumAction::drink) {
            float useRemaining = static_cast<float>(player->getItemInUseCount()) - partialTick + 1.0f;
            float useProgress = 1.0f - useRemaining / static_cast<float>(itemstack->getMaxItemUseDuration());
            float ease = 1.0f - useProgress;
            ease *= ease * ease;
            ease *= ease * ease;
            ease *= ease * ease;
            float applied = 1.0f - ease;
            float bob = MathHelper::abs(MathHelper::cos(useRemaining / 4.0f * 3.1415927f) * 0.1f);
            if (useProgress <= 0.2f) {
                bob = 0.0f;
            }
            renderTranslate(0.0f, bob, 0.0f);
            renderTranslate(side * applied * 0.6f, -applied * 0.5f, 0.0f);
            renderRotate(side * applied * 90.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(applied * 10.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(side * applied * 30.0f, 0.0f, 0.0f, 1.0f);
        }
    } else if (swing > 0.0f) {
        float swingSin = MathHelper::sin(swing * 3.1415927f);
        float swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
        renderTranslate(side * -swingSqrtSin * 0.4f,
                        MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f * 2.0f) * 0.2f,
                        -swingSin * 0.2f);
    }

    renderTranslate(side * 0.7f * handScale, -0.65f * handScale - (1.0f - equipped) * 0.6f, -0.9f * handScale);
    renderRotate(side * 45.0f, 0.0f, 1.0f, 0.0f);
    renderEnable(RenderCapability::RescaleNormal);

    if (swing > 0.0f) {
        float swingSquaredSin = MathHelper::sin(swing * swing * 3.1415927f);
        float swingSqrtSin = MathHelper::sin(MathHelper::sqrt_float(swing) * 3.1415927f);
        renderRotate(side * -swingSquaredSin * 20.0f, 0.0f, 1.0f, 0.0f);
        renderRotate(side * -swingSqrtSin * 20.0f, 0.0f, 0.0f, 1.0f);
        renderRotate(-swingSqrtSin * 80.0f, 1.0f, 0.0f, 0.0f);
    }
    renderScale(0.4f, 0.4f, 0.4f);

    if (usingItem) {
        if (action == EnumAction::block) {
            renderTranslate(side * -0.5f, 0.2f, 0.0f);
            renderRotate(side * 30.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(-80.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(side * 60.0f, 0.0f, 1.0f, 0.0f);
        } else if (action == EnumAction::bow) {
            renderRotate(side * -18.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(side * -12.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(-8.0f, 1.0f, 0.0f, 0.0f);
            renderTranslate(side * -0.9f, 0.2f, 0.0f);
            float bowTicks = static_cast<float>(itemstack->getMaxItemUseDuration()) -
                             (static_cast<float>(player->getItemInUseCount()) - partialTick + 1.0f);
            float bowPull = bowTicks / 20.0f;
            bowPull = (bowPull * bowPull + bowPull * 2.0f) / 3.0f;
            if (bowPull > 1.0f) {
                bowPull = 1.0f;
            }
            if (bowPull > 0.1f) {
                renderTranslate(0.0f, MathHelper::sin((bowTicks - 0.1f) * 1.3f) * 0.01f * (bowPull - 0.1f), 0.0f);
            }
            renderTranslate(0.0f, 0.0f, bowPull * 0.1f);
            renderRotate(side * -335.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(side * -50.0f, 0.0f, 1.0f, 0.0f);
            renderTranslate(0.0f, 0.5f, 0.0f);
            renderScale(1.0f, 1.0f, 1.0f + bowPull * 0.2f);
            renderTranslate(0.0f, -0.5f, 0.0f);
            renderRotate(side * 50.0f, 0.0f, 1.0f, 0.0f);
            renderRotate(side * 335.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    // Carpet (user 15-12: "en la mano no se ve, esta muy abajo"). Java 1.6.4
    // draws it as its item bounds, the bottom 1/16 of the held cube, and with
    // the first-person transform above that slab sits below the bottom edge of
    // the screen (Java 1.6.4 and LCE TU19 show the same empty hand). Lift it,
    // in first person only, to where a held block's top face is drawn so it can
    // be seen; inventory, dropped item and third person keep Java's bounds.
    if (Block::carpet != nullptr && itemstack->itemID == Block::carpet->blockID) {
        renderTranslate(0.0f, 1.0f - 0.0625f, 0.0f);
    }

    if (heldItem->shouldRotateAroundWhenRendering()) {
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
    }

    if (heldItem->func_46058_c()) {
        for (int renderPass = 0; renderPass <= 1; ++renderPass) {
            int passColor = heldItem->getColorFromItemStack(itemstack, renderPass);
            float passR = static_cast<float>(passColor >> 16 & 0xff) / 255.0f;
            float passG = static_cast<float>(passColor >> 8 & 0xff) / 255.0f;
            float passB = static_cast<float>(passColor & 0xff) / 255.0f;
            renderColor4f(brightness * passR, brightness * passG, brightness * passB, 1.0f);
            renderItem(player, itemstack, renderPass, nullptr, leftHand);
        }
        renderColor4f(brightness, brightness, brightness, 1.0f);
    } else {
        renderItem(player, itemstack, 0, nullptr, leftHand);
    }

    renderPopMatrix();
}

void ItemRenderer::renderOverlays(float f) {
    renderDisable(RenderCapability::AlphaTest);
    if (mc->thePlayer->isBurning()) {
        int i = mc->renderEngine->getTexture("/terrain.png");
        renderBindTexture(i);
        renderFireInFirstPerson(f);
    }
    if (mc->thePlayer->isEntityInsideOpaqueBlock()) {
        int j  = MathHelper::floor_double(mc->thePlayer->posX);
        int l  = MathHelper::floor_double(mc->thePlayer->posY);
        int i1 = MathHelper::floor_double(mc->thePlayer->posZ);
        int k1 = mc->theWorld->getBlockId(j, l, i1);
        if (mc->theWorld->isBlockNormalCube(j, l, i1) && k1 >= 0 && k1 < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[k1] != nullptr) {
            const int insideMeta = mc->theWorld->getBlockMetadata(j, l, i1);
            const int blockTex = NewFeatures::textureForBlock(mc->renderEngine, Block::blocksList[k1], insideMeta);
            renderBindTexture(blockTex > 0 ? blockTex : mc->renderEngine->getTexture("/terrain.png"));
            renderInsideOfBlock(f, Block::blocksList[k1]->getBlockTextureFromSideAndMetadata(2, insideMeta));
        } else {
            for (int l1 = 0; l1 < 8; l1++) {
                float f1 = ((float)((l1 >> 0) % 2) - 0.5f) * mc->thePlayer->width * 0.9f;
                float f2 = ((float)((l1 >> 1) % 2) - 0.5f) * mc->thePlayer->height * 0.2f;
                float f3 = ((float)((l1 >> 2) % 2) - 0.5f) * mc->thePlayer->width * 0.9f;
                int i2 = MathHelper::floor_float((float)j + f1);
                int j2 = MathHelper::floor_float((float)l + f2);
                int k2 = MathHelper::floor_float((float)i1 + f3);
                if (mc->theWorld->isBlockNormalCube(i2, j2, k2)) {
                    k1 = mc->theWorld->getBlockId(i2, j2, k2);
                }
            }
        }
        if (Block::blocksList[k1] != nullptr) {
            renderInsideOfBlock(f, Block::blocksList[k1]->getBlockTextureFromSide(2));
        }
    }
    if (mc->thePlayer->isInsideOfMaterial(Material::water)) {
        int k = mc->renderEngine->getTexture("/misc/water.png");
        renderBindTexture(k);
        renderWarpedTextureOverlay(f);
    }
    renderEnable(RenderCapability::AlphaTest);
}

void ItemRenderer::renderInsideOfBlock(float f, int i) {
    Tessellator* tessellator = &Tessellator::instance;
    float f1 = mc->thePlayer->getEntityBrightness(f);
    f1 = 0.1f;
    renderColor4f(f1, f1, f1, 0.5f);
    renderPushMatrix();
    float f2 = -1.0f;
    float f3 =  1.0f;
    float f4 = -1.0f;
    float f5 =  1.0f;
    float f6 = -0.5f;
    float f7 = 0.0078125f;
    float f8  = (float)(i % 16) / 256.0f - f7;
    float f9  = ((float)(i % 16) + 15.99f) / 256.0f + f7;
    float f10 = (float)(i / 16) / 256.0f - f7;
    float f11 = ((float)(i / 16) + 15.99f) / 256.0f + f7;
    tessellator->startDrawingQuads();
    tessellator->addVertexWithUV(f2, f4, f6, f9, f11);
    tessellator->addVertexWithUV(f3, f4, f6, f8, f11);
    tessellator->addVertexWithUV(f3, f5, f6, f8, f10);
    tessellator->addVertexWithUV(f2, f5, f6, f9, f10);
    tessellator->draw();
    renderPopMatrix();
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void ItemRenderer::renderWarpedTextureOverlay(float f) {
    Tessellator* tessellator = &Tessellator::instance;
    float f1 = mc->thePlayer->getEntityBrightness(f);
    renderColor4f(f1, f1, f1, 0.5f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderPushMatrix();
    float f2 =  4.0f;
    float f3 = -1.0f;
    float f4 =  1.0f;
    float f5 = -1.0f;
    float f6 =  1.0f;
    float f7 = -0.5f;
    float f8 = -mc->thePlayer->rotationYaw / 64.0f;
    float f9 =  mc->thePlayer->rotationPitch / 64.0f;
    tessellator->startDrawingQuads();
    tessellator->addVertexWithUV(f3, f5, f7, f2 + f8, f2 + f9);
    tessellator->addVertexWithUV(f4, f5, f7, 0.0 + f8, f2 + f9);
    tessellator->addVertexWithUV(f4, f6, f7, 0.0 + f8, 0.0 + f9);
    tessellator->addVertexWithUV(f3, f6, f7, f2 + f8, 0.0 + f9);
    tessellator->draw();
    renderPopMatrix();
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Blend);
}

void ItemRenderer::renderFireInFirstPerson(float f) {
    Tessellator* tessellator = &Tessellator::instance;
    renderColor4f(1.0f, 1.0f, 1.0f, 0.9f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    float f1 = 1.0f;
    for (int i = 0; i < 2; i++) {
        renderPushMatrix();
        int j = Block::fire->blockIndexInTexture + i * 16;
        int k = (j & 0xf) << 4;
        int l = j & 0xf0;
        float f2 = (float)k / 256.0f;
        float f3 = ((float)k + 15.99f) / 256.0f;
        float f4 = (float)l / 256.0f;
        float f5 = ((float)l + 15.99f) / 256.0f;
        float f6 = (0.0f - f1) / 2.0f;
        float f7 = f6 + f1;
        float f8 = 0.0f - f1 / 2.0f;
        float f9 = f8 + f1;
        float f10 = -0.5f;
        renderTranslate((float)(-(i * 2 - 1)) * 0.24f, -0.3f, 0.0f);
        renderRotate((float)(i * 2 - 1) * 10.0f, 0.0f, 1.0f, 0.0f);
        tessellator->startDrawingQuads();
        tessellator->addVertexWithUV(f6, f8, f10, f3, f5);
        tessellator->addVertexWithUV(f7, f8, f10, f2, f5);
        tessellator->addVertexWithUV(f7, f9, f10, f2, f4);
        tessellator->addVertexWithUV(f6, f9, f10, f3, f4);
        tessellator->draw();
        renderPopMatrix();
    }
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Blend);
}

// On a server every hit or broken block resends the held tool with its new wear, and that packet
// deletes our ItemStack and puts another one in the slot. Java keeps the old object alive and compares
// it with the new one; here it is gone, so the hand took it for a change of item and lowered and raised
// the tool on each hit. Same slot and same item: go on with the new stack. Wear is ignored for tools
// (as Java does since 1.9): the server's number can be a hit behind ours, and that is not a new item.
void ItemRenderer::adoptReplacedStack(ItemStack* current, int currentSlot) {
    if (isRenderableStack(current) && field_20099_f == currentSlot && current->itemID == renderedItemId &&
        (current->isItemStackDamageable() || current->getItemDamage() == renderedItemDamage))
        itemToRender = current;
}

void ItemRenderer::updateEquippedItem() {
    prevEquippedProgress = equippedProgress;
    EntityPlayerSP* entityplayersp = mc->thePlayer;
    EntityPlayer* entityplayer = (EntityPlayer*)entityplayersp;
    ItemStack* itemstack1 = entityplayer->inventory->getCurrentItem();
    if (!isHeldByInventory(entityplayer, itemToRender) || !isRenderableStack(itemToRender)) {
        itemToRender = nullptr;
        adoptReplacedStack(itemstack1, entityplayer->inventory->currentItem);
    }
    if (!isRenderableStack(itemstack1)) {
        itemstack1 = nullptr;
    }
    bool flag = field_20099_f == entityplayer->inventory->currentItem && itemstack1 == itemToRender;
    if (itemToRender == nullptr && itemstack1 == nullptr) {
        flag = true;
    }
    if (itemstack1 != nullptr && itemToRender != nullptr && itemstack1 != itemToRender &&
        itemstack1->itemID == itemToRender->itemID && itemstack1->getItemDamage() == itemToRender->getItemDamage()) {
        itemToRender = itemstack1;
        flag = true;
    }
    float f = 0.4f;
    float f1 = flag ? 1.0f : 0.0f;
    float f2 = f1 - equippedProgress;
    if (f2 < -f) f2 = -f;
    if (f2 >  f) f2 =  f;
    equippedProgress += f2;
    if (equippedProgress < 0.1f) {
        itemToRender = itemstack1;
        field_20099_f = entityplayer->inventory->currentItem;
    }
    renderedItemId = itemToRender != nullptr ? itemToRender->itemID : -1;
    renderedItemDamage = itemToRender != nullptr ? itemToRender->getItemDamage() : 0;

    // 1.16.5 ItemInHandRenderer.tick for offhand (fast-path zero cost when empty).
    ItemStack* offhand = entityplayer->inventory->offhandInventory;
    if (offhand == nullptr && offhandItemToRender == nullptr) {
        prevOffhandEquippedProgress = 0.0f;
        offhandEquippedProgress = 0.0f;
        return;
    }
    prevOffhandEquippedProgress = offhandEquippedProgress;
    if (!isHeldByInventory(entityplayer, offhandItemToRender) || !isRenderableStack(offhandItemToRender)) {
        offhandItemToRender = nullptr;
    }
    if (!isRenderableStack(offhand)) {
        offhand = nullptr;
    }
    bool offSame = (offhand == offhandItemToRender);
    if (offhand != nullptr && offhandItemToRender != nullptr && offhand != offhandItemToRender &&
        offhand->itemID == offhandItemToRender->itemID && offhand->getItemDamage() == offhandItemToRender->getItemDamage()) {
        offhandItemToRender = offhand;
        offSame = true;
    }
    float offDelta = (offSame ? 1.0f : 0.0f) - offhandEquippedProgress;
    if (offDelta < -f) offDelta = -f;
    if (offDelta >  f) offDelta =  f;
    offhandEquippedProgress += offDelta;
    if (offhandEquippedProgress < 0.1f) {
        offhandItemToRender = offhand;
    }
}

void ItemRenderer::resetEquippedProgress() {
    equippedProgress = 0.0f;
}

void ItemRenderer::resetEquippedProgressAfterBlockPlace() {
    equippedProgress = 0.0f;
}

void ItemRenderer::resetEquippedProgressAfterItemUse() {
    equippedProgress = 0.0f;
}

void ItemRenderer::resetOffhandEquippedProgress() {
    offhandEquippedProgress = 0.0f;
}

void ItemRenderer::refreshItem() {
    if (mc != nullptr && mc->thePlayer != nullptr && mc->thePlayer->inventory != nullptr) {
        itemToRender = mc->thePlayer->inventory->getCurrentItem();
        field_20099_f = mc->thePlayer->inventory->currentItem;
        offhandItemToRender = mc->thePlayer->inventory->offhandInventory;
        offhandEquippedProgress = prevOffhandEquippedProgress = (offhandItemToRender != nullptr ? 1.0f : 0.0f);
    }
}
