#include "RenderPiglin.h"

#include <cmath>
#include <string>

#include "Block.h"
#include "EntityPiglin.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemCrossbow.h"
#include "ItemRenderer.h"
#include "ItemStack.h"
#include "ModelPiglin.h"
#include "ModelRenderer.h"
#include "NewFeatures.h"
#include "RenderBlocks.h"
#include "RenderManager.h"
#include "platform/RenderAPI.h"

RenderPiglin::RenderPiglin(bool b)
    : RenderLiving(new ModelPiglin(), 0.5f), brute(b)
{
    model = static_cast<ModelPiglin *>(mainModel);
    armorOuter = new ModelPiglinArmor(1.02f, model);
    armorInner = new ModelPiglinArmor(0.5f, model);
}

RenderPiglin::~RenderPiglin()
{
    renderPassModel = nullptr;
    delete armorOuter;
    delete armorInner;
}

void RenderPiglin::renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    const int texture = NewFeatures::entityTextureId(brute ? NewFeatures::ENTITY_PIGLIN_BRUTE : NewFeatures::ENTITY_PIGLIN);
    if (texture <= 0)
        return; // no newfeatures.pak: nothing to draw with
    renderBindTexture(texture);
    if (!entity->isInvisible())
        mainModel->render(entity, f, f1, f2, f3, f4, f5);
    else
        mainModel->setRotationAngles(f, f1, f2, f3, f4, f5);
}

void RenderPiglin::rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2)
{
    // LivingEntityRenderer.setupRotations: isShaking adds
    // cos(tickCount * 3.25) * PI * 0.4 to the body rotation.
    EntityAbstractPiglin *p = dynamic_cast<EntityAbstractPiglin *>(entity);
    if (p != nullptr && p->isConverting())
        f1 += (float)(std::cos((double)entity->ticksExisted * 3.25) * 3.141592653589793 * (double)0.4f);
    RenderLiving::rotateCorpse(entity, f, f1, f2);
}

int RenderPiglin::shouldRenderPass(EntityLivingBase *entity, int pass, float)
{
    // HumanoidArmorLayer: pass 0 head, 1 chest, 2 legs (inner model), 3 feet,
    // with the same armour textures RenderPlayer.setArmorModel binds.
    EntityAbstractPiglin *p = dynamic_cast<EntityAbstractPiglin *>(entity);
    if (p == nullptr || pass < 0 || pass > 3)
        return -1;
    static const int slots[4] = {EntityAbstractPiglin::HEAD, EntityAbstractPiglin::CHEST, EntityAbstractPiglin::LEGS,
                                 EntityAbstractPiglin::FEET};
    ItemStack *stack = p->getItemBySlot(slots[pass]);
    if (stack == nullptr || stack->stackSize <= 0)
        return -1;
    ItemArmor *armor = dynamic_cast<ItemArmor *>(stack->getItem());
    if (armor == nullptr)
        return -1;
    static const char *const prefix[] = {"cloth", "chain", "iron", "diamond", "gold"};
    if (const char *custom = armor->getCustomArmorTexture(pass != 2 ? 1 : 2))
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
        if (armor->renderIndex < 0)
            return -1;
        loadTexture(std::string("/armor/") + prefix[armor->renderIndex] + "_" + (pass != 2 ? "1" : "2") + ".png");
    }
    ModelPiglinArmor *m = pass != 2 ? armorOuter : armorInner;
    m->bipedHead->showModel = pass == 0;
    m->bipedHeadwear->showModel = pass == 0;
    m->bipedBody->showModel = pass == 1 || pass == 2;
    m->bipedRightArm->showModel = pass == 1;
    m->bipedLeftArm->showModel = pass == 1;
    m->bipedRightLeg->showModel = pass == 2 || pass == 3;
    m->bipedLeftLeg->showModel = pass == 2 || pass == 3;
    setRenderPassModel(m);
    if (armor->material == EnumArmorMaterial::CLOTH)
    {
        const int color = armor->getColor(stack);
        renderColor3f((float)((color >> 16) & 255) / 255.0f, (float)((color >> 8) & 255) / 255.0f, (float)(color & 255) / 255.0f);
        return stack->isItemEnchanted() ? 31 : 16;
    }
    renderColor3f(1.0f, 1.0f, 1.0f);
    return stack->isItemEnchanted() ? 15 : 1;
}

void RenderPiglin::renderEquippedItems(EntityLivingBase *entity, float)
{
    // ItemInHandLayer.render: right arm = main hand, left arm = off hand.
    EntityAbstractPiglin *p = dynamic_cast<EntityAbstractPiglin *>(entity);
    if (p == nullptr)
        return;
    ItemStack *main = p->getItemBySlot(EntityAbstractPiglin::MAINHAND);
    ItemStack *off = p->getItemBySlot(EntityAbstractPiglin::OFFHAND);
    if (main == nullptr && off == nullptr)
        return;
    renderPushMatrix();
    if (mainModel->isChild)
    {
        renderTranslate(0.0f, 0.75f, 0.0f);
        renderScale(0.5f, 0.5f, 0.5f);
    }
    renderArmWithItem(entity, main, false);
    renderArmWithItem(entity, off, true);
    renderPopMatrix();
}

void RenderPiglin::renderArmWithItem(EntityLivingBase *entity, ItemStack *stack, bool left)
{
    if (stack == nullptr || stack->stackSize <= 0 || !stack->isValid())
        return;
    Item *item = stack->getItem();
    if (item == nullptr)
        return;
    renderPushMatrix();
    (left ? model->bipedLeftArm : model->bipedRightArm)->postRender(0.0625f);
    if (ItemCrossbow::isCrossbow(stack))
    {
        // ItemInHandLayer.renderArmWithItem with crossbow.json thirdperson_righthand
        // (the only 1.16.5 item transform this port has). The off hand mirrors it.
        renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        renderTranslate((left ? -1.0f : 1.0f) / 16.0f, 0.125f, -0.625f);
        if (left)
            renderScale(-1.0f, 1.0f, 1.0f);
        renderManager->itemRenderer->renderItem(entity, stack, 0, &ItemRenderer::kCrossbowThirdPersonRight);
        renderPopMatrix();
        return;
    }
    // Other items: the 1.5.2 RenderBiped held-item transforms (the engine has no
    // item model JSON); the left hand is the right-hand transform mirrored in X.
    if (left)
    {
        renderTranslate(0.0625f, 0.4375f, 0.0625f);
        renderScale(-1.0f, 1.0f, 1.0f);
    }
    else
    {
        renderTranslate(-0.0625f, 0.4375f, 0.0625f);
    }
    if (stack->itemID >= 0 && stack->itemID < 256 && Block::blocksList[stack->itemID] != nullptr &&
        RenderBlocks::renderItemIn3d(Block::blocksList[stack->itemID]->getRenderType()))
    {
        const float s = 0.5f * 0.75f;
        renderTranslate(0.0f, 0.1875f, -0.3125f);
        renderRotate(20.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
        renderScale(s, -s, s);
    }
    else if (Item::bow != nullptr && stack->itemID == Item::bow->shiftedIndex)
    {
        const float s = 0.625f;
        renderTranslate(0.0f, 0.125f, 0.3125f);
        renderRotate(-20.0f, 0.0f, 1.0f, 0.0f);
        renderScale(s, -s, s);
        renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
    }
    else if (item->isFull3D())
    {
        const float s = 0.625f;
        renderTranslate(0.0f, 0.1875f, 0.0f);
        renderScale(s, -s, s);
        renderRotate(-100.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(45.0f, 0.0f, 1.0f, 0.0f);
    }
    else
    {
        const float s = 0.375f;
        renderTranslate(0.25f, 0.1875f, -0.1875f);
        renderScale(s, s, s);
        renderRotate(60.0f, 0.0f, 0.0f, 1.0f);
        renderRotate(-90.0f, 1.0f, 0.0f, 0.0f);
        renderRotate(20.0f, 0.0f, 0.0f, 1.0f);
    }
    renderManager->itemRenderer->renderItem(entity, stack, 0);
    if (item->func_46058_c())
        renderManager->itemRenderer->renderItem(entity, stack, 1);
    renderPopMatrix();
}
