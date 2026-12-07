#pragma once

#include "ModelPlayer.h"

class Entity;

// from Mojang 1.16.5 net.minecraft.client.model.PiglinModel (a PlayerModel
// with a 10-wide head, snout, tusks and two ears, texture 64x64) and the
// HumanoidModel.setupAnim / AnimationUtils it runs. The 1.5.2 ModelBiped
// animation differs from 1.16.5 (leg pivots, riding legs, arm poses), so the
// pose is computed here in full instead of calling ModelBiped's.
class ModelPiglin : public ModelPlayer
{
public:
    ModelPiglin();
    ~ModelPiglin() override;

    void render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5) override;
    void render(float f, float f1, float f2, float f3, float f4, float f5) override;
    void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;

    ModelRenderer *earRight;
    ModelRenderer *earLeft;

private:
    void setupAnim(Entity *entity, float limbSwing, float limbSwingAmount, float ageInTicks, float netHeadYaw, float headPitch);

    Entity *current = nullptr;
};

// HumanoidArmorLayer's HumanoidModel(0.5F) / HumanoidModel(1.02F): the 64x32
// armour model that takes the piglin's pose (HumanoidModel.copyPropertiesTo).
class ModelPiglinArmor : public ModelBiped
{
public:
    ModelPiglinArmor(float scale, ModelPiglin *source);
    void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;

private:
    ModelPiglin *source;
};
