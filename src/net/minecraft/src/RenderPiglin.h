#pragma once

#include "RenderLiving.h"

class ItemStack;
class ModelPiglin;
class ModelPiglinArmor;

// from Mojang 1.16.5 PiglinRenderer (HumanoidMobRenderer, shadow 0.5) with its
// HumanoidArmorLayer (HumanoidModel 0.5 / 1.02) and ItemInHandLayer (main hand
// right, off hand left). Textures textures/entity/piglin/{piglin,piglin_brute}.png
// from newfeatures.pak; a converting piglin shakes (isShaking).
class RenderPiglin : public RenderLiving
{
public:
    explicit RenderPiglin(bool brute);
    ~RenderPiglin() override;

protected:
    void renderModel(EntityLivingBase *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    void rotateCorpse(EntityLivingBase *entity, float f, float f1, float f2) override;
    int shouldRenderPass(EntityLivingBase *entity, int pass, float f) override;
    void renderEquippedItems(EntityLivingBase *entity, float f) override;

private:
    void renderArmWithItem(EntityLivingBase *entity, ItemStack *stack, bool left);

    bool brute;
    ModelPiglin *model;
    ModelPiglinArmor *armorOuter;
    ModelPiglinArmor *armorInner;
};
