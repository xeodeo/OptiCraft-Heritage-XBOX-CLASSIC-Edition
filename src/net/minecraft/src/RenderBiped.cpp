#include "RenderBiped.h"
#include "ModelBiped.h"
#include "EntityLivingBase.h"
#include "ItemStack.h"
#include "ItemArmor.h"
#include "EnumArmorMaterial.h"
#include "Block.h"
#include "RenderBlocks.h"
#include "Item.h"
#include "NBTTagCompound.h"
#include "NewFeatures.h"
#include "RenderManager.h"
#include "ItemRenderer.h"
#include "TileEntitySkullRenderer.h"
#include "platform/RenderAPI.h"
#include "ModelRenderer.h"

namespace
{
// Static texture path tables avoid std::string heap allocations per mob/frame on 64 MB consoles.
const char* const kBipedArmorTextures[5][2] = {
    { "/armor/cloth_1.png",   "/armor/cloth_2.png"   },
    { "/armor/chain_1.png",   "/armor/chain_2.png"   },
    { "/armor/iron_1.png",    "/armor/iron_2.png"    },
    { "/armor/diamond_1.png", "/armor/diamond_2.png" },
    { "/armor/gold_1.png",    "/armor/gold_2.png"    }
};
const char* const kBipedArmorOverlayTextures[2] = {
    "/armor/cloth_1_b.png",
    "/armor/cloth_2_b.png"
};
} // namespace

RenderBiped::RenderBiped(ModelBiped* modelBiped, float f)
    : RenderLiving(modelBiped, f),
      modelBipedMain(modelBiped),
      modelArmorChestplate(new ModelBiped(1.0f)),
      modelArmor(new ModelBiped(0.5f)),
      ownsArmorModels(true)
{
}

RenderBiped::RenderBiped(ModelBiped* modelBiped, float f, ModelBiped* armorChestplate, ModelBiped* armorLegs)
    : RenderLiving(modelBiped, f),
      modelBipedMain(modelBiped),
      modelArmorChestplate(armorChestplate),
      modelArmor(armorLegs),
      ownsArmorModels(false)
{
}

RenderBiped::~RenderBiped()
{
    if (ownsArmorModels)
    {
        delete modelArmorChestplate;
        delete modelArmor;
    }
    modelArmorChestplate = nullptr;
    modelArmor = nullptr;
    renderPassModel = nullptr;
}

void RenderBiped::doRenderLiving(EntityLivingBase* entityLiving, double d, double d1, double d2, float f, float f1)
{
    // Java 1.5.2 RenderBiped.java:98-117 - sync held-item / sneak pose to main and armor models.
    const int heldFlag = (entityLiving != nullptr && entityLiving->getHeldItem() != nullptr) ? 1 : 0;
    const bool sneaking = (entityLiving != nullptr && entityLiving->isSneaking());
    if (modelBipedMain != nullptr)
    {
        modelBipedMain->heldItemRight = heldFlag;
        modelBipedMain->isSneak = sneaking;
    }
    if (entityLiving != nullptr && entityLiving->hasAnyArmor())
    {
        const bool bowPose = (modelBipedMain != nullptr && modelBipedMain->aimedBow);
        if (modelArmorChestplate != nullptr)
        {
            modelArmorChestplate->heldItemRight = heldFlag;
            modelArmorChestplate->isSneak = sneaking;
            modelArmorChestplate->aimedBow = bowPose;
        }
        if (modelArmor != nullptr)
        {
            modelArmor->heldItemRight = heldFlag;
            modelArmor->isSneak = sneaking;
            modelArmor->aimedBow = bowPose;
        }
    }

    RenderLiving::doRenderLiving(entityLiving, d, d1, d2, f, f1);

    if (modelBipedMain != nullptr)
    {
        modelBipedMain->isSneak = false;
        modelBipedMain->heldItemRight = 0;
    }
    if (modelArmorChestplate != nullptr)
    {
        modelArmorChestplate->isSneak = false;
        modelArmorChestplate->heldItemRight = 0;
        modelArmorChestplate->aimedBow = false;
    }
    if (modelArmor != nullptr)
    {
        modelArmor->isSneak = false;
        modelArmor->heldItemRight = 0;
        modelArmor->aimedBow = false;
    }
}

int RenderBiped::shouldRenderPass(EntityLivingBase* entityLiving, int pass, float)
{
    // Fast path: mobs with no armor skip all texture/model work immediately (zero overhead on unarmored crowds).
    if (entityLiving == nullptr || !entityLiving->hasAnyArmor() || pass < 0 || pass > 3)
        return -1;
    ItemStack* stack = entityLiving->getCurrentArmor(3 - pass);
    if (stack == nullptr)
        return -1;
    ItemArmor* armor = dynamic_cast<ItemArmor*>(stack->getItem());
    if (armor == nullptr)
        return -1;

    // Java 1.5.2 RenderBiped.java:29-80 - bind armor sheet and configure visible parts for pass 0..3.
    const int layerIdx = (pass == 2) ? 1 : 0;
    if (const char* custom = armor->getCustomArmorTexture(layerIdx + 1))
    {
        loadTexture(custom);
    }
    else if (armor->renderIndex >= 5)
    {
        const int texture = NewFeatures::armorTextureForRenderIndex(armor->renderIndex, pass == 2);
        if (texture <= 0)
            return -1;
        renderBindTexture(texture);
    }
    else
    {
        if (armor->renderIndex < 0 || armor->renderIndex >= 5)
            return -1;
        loadTexture(kBipedArmorTextures[armor->renderIndex][layerIdx]);
    }

    ModelBiped* model = (pass == 2) ? modelArmor : modelArmorChestplate;
    if (model == nullptr)
        return -1;
    model->bipedHead->showModel = (pass == 0);
    model->bipedHeadwear->showModel = (pass == 0);
    model->bipedBody->showModel = (pass == 1 || pass == 2);
    model->bipedRightArm->showModel = (pass == 1);
    model->bipedLeftArm->showModel = (pass == 1);
    model->bipedRightLeg->showModel = (pass == 2 || pass == 3);
    model->bipedLeftLeg->showModel = (pass == 2 || pass == 3);
    model->onGround = mainModel->onGround;
    model->isRiding = mainModel->isRiding;
    model->isChild = mainModel->isChild;
    setRenderPassModel(model);

    if (armor->material == EnumArmorMaterial::CLOTH)
    {
        const int color = armor->getColor(stack);
        const float r = static_cast<float>((color >> 16) & 255) / 255.0f;
        const float g = static_cast<float>((color >> 8) & 255) / 255.0f;
        const float b = static_cast<float>(color & 255) / 255.0f;
        renderColor3f(r, g, b);
        return stack->isItemEnchanted() ? 31 : 16;
    }
    renderColor3f(1.0f, 1.0f, 1.0f);
    return stack->isItemEnchanted() ? 15 : 1;
}

void RenderBiped::renderArmorOverlay(EntityLivingBase* entityLiving, int pass, float)
{
    if (entityLiving == nullptr || !entityLiving->hasAnyArmor() || pass < 0 || pass > 3)
        return;
    ItemStack* stack = entityLiving->getCurrentArmor(3 - pass);
    if (stack == nullptr)
        return;
    ItemArmor* armor = dynamic_cast<ItemArmor*>(stack->getItem());
    if (armor == nullptr || armor->material != EnumArmorMaterial::CLOTH)
        return;
    loadTexture(kBipedArmorOverlayTextures[pass == 2 ? 1 : 0]);
    renderColor3f(1.0f, 1.0f, 1.0f);
}

void RenderBiped::renderEquippedItemTranslate() {
    renderTranslate(0.0f, 0.1875f, 0.0f);
}

void RenderBiped::renderEquippedItems(EntityLivingBase* entityLiving, float f) {
    // Java 1.5.2 RenderBiped.java:125-150 - render worn pumpkin/block or skull on head.
    ItemStack* headStack = entityLiving->getCurrentArmor(3);
    if (headStack != nullptr && headStack->isValid() && headStack->getItem() != nullptr &&
        dynamic_cast<ItemArmor*>(headStack->getItem()) == nullptr)
    {
        renderPushMatrix();
        if (mainModel != nullptr && mainModel->isChild)
        {
            const float s = 0.5f;
            renderTranslate(0.0f, 0.75f, 0.0f);
            renderScale(s, s, s);
        }
        modelBipedMain->bipedHead->postRender(0.0625f);
        if (headStack->itemID >= 0 && headStack->itemID < 256 && Block::blocksList[headStack->itemID] != nullptr)
        {
            if (RenderBlocks::renderItemIn3d(Block::blocksList[headStack->itemID]->getRenderType()))
            {
                const float s = 0.625f;
                renderTranslate(0.0f, -0.25f, 0.0f);
                renderRotate(90.0f, 0.0f, 1.0f, 0.0f);
                renderScale(s, -s, -s);
            }
            renderManager->itemRenderer->renderItem(entityLiving, headStack, 0);
        }
        else if (Item::skull != nullptr && headStack->itemID == Item::skull->shiftedIndex)
        {
            const float s = 1.0625f;
            renderScale(s, -s, -s);
            std::string owner;
            if (headStack->hasTagCompound() && headStack->getTagCompound()->hasKey("SkullOwner"))
                owner = headStack->getTagCompound()->getString("SkullOwner");
            if (TileEntitySkullRenderer::skullRenderer != nullptr)
                TileEntitySkullRenderer::skullRenderer->renderSkull(-0.5f, 0.0f, -0.5f, 1, 180.0f, headStack->getItemDamage(), owner);
        }
        renderPopMatrix();
    }

    ItemStack* itemStack = entityLiving->getHeldItem();
    if (itemStack != nullptr && itemStack->isValid()) {
        Item* item = itemStack->getItem();
        if (item == nullptr) return;
        renderPushMatrix();
        if (mainModel != nullptr && mainModel->isChild) {
            // Java 1.5.2 RenderBiped: a baby's held item at half size, lowered to its arm
            // (the baby pigman's sword floated at adult size: user 26-11).
            const float s = 0.5f;
            renderTranslate(0.0f, 0.625f, 0.0f);
            renderRotate(-20.0f, -1.0f, 0.0f, 0.0f);
            renderScale(s, s, s);
        }
        modelBipedMain->bipedRightArm->postRender(0.0625f);
        renderTranslate(-0.0625f, 0.4375f, 0.0625f);

        if (itemStack->itemID >= 0 && itemStack->itemID < 256 && Block::blocksList[itemStack->itemID] != nullptr && RenderBlocks::renderItemIn3d(Block::blocksList[itemStack->itemID]->getRenderType())) {
            float f1 = 0.5f;
            renderTranslate(0.0f, 0.1875f, -0.3125f);
            f1 *= 0.75f;
            renderRotate(20.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
            renderScale(f1, -f1, f1);
        } else if (Item::bow != nullptr && itemStack->itemID == Item::bow->shiftedIndex) {
            float f2 = 0.625f;
            renderTranslate(0.0f, 0.125f, 0.3125f);
            renderRotate(-20.0f, 0.0f, 1.0f, 0.0f);
            renderScale(f2, -f2, f2);
            renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
        } else if (item->isFull3D()) {
            float f2 = 0.625f;
            renderEquippedItemTranslate();
            renderScale(f2, -f2, f2);
            renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
        } else {
            float f3 = 0.375f;
            renderTranslate(0.25f, 0.1875f, -0.1875f);
            renderScale(f3, f3, f3);
            renderRotate(60.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
            renderRotate(20.0f, 0.0f, 0.0f, 1.0f);
        }

#if PLATFORM_PS2
        // The bow's equipped-item transform contains a negative Y scale, so its
        // winding is reversed relative to the normal model path. The extruded
        // item mesh is closed; culling the transformed front faces therefore
        // removes only the hidden half while keeping the visible surface.
        const bool ps2CullBowFaces = Item::bow != nullptr && itemStack->itemID == Item::bow->shiftedIndex;
        if (ps2CullBowFaces) {
            renderCullFace(RenderFace::Front);
            renderEnable(RenderCapability::CullFace);
        }
#endif
        renderManager->itemRenderer->renderItem(entityLiving, itemStack, 0);
        if (item->func_46058_c()) {
            renderManager->itemRenderer->renderItem(entityLiving, itemStack, 1);
        }
#if PLATFORM_PS2
        if (ps2CullBowFaces) {
            renderDisable(RenderCapability::CullFace);
            renderCullFace(RenderFace::Back);
        }
#endif
        renderPopMatrix();
    }
}
