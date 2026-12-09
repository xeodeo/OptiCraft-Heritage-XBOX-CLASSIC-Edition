#pragma once

#include "ModelBase.h"

class ModelRenderer;

// From Mojang 1.16.5 net.minecraft.client.model.StriderModel (64x128 texture,
// body + 6 animated bristles + 2 long legs; shared by base skin and saddle layer).
class ModelStrider : public ModelBase
{
public:
    explicit ModelStrider(float bodyInflate = 0.0f);

    void render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5) override;

private:
    void setupAnim(Entity *entity, float limbSwing, float limbSwingAmount, float ageInTicks,
                   float netHeadYaw, float headPitch);

    ModelRenderer *rightLeg;
    ModelRenderer *leftLeg;
    ModelRenderer *body;
    ModelRenderer *bristle0;
    ModelRenderer *bristle1;
    ModelRenderer *bristle2;
    ModelRenderer *bristle3;
    ModelRenderer *bristle4;
    ModelRenderer *bristle5;
};
