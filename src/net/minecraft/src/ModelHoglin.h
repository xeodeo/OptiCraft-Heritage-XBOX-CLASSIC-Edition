#pragma once

#include "ModelBase.h"

class ModelRenderer;

// from Mojang 1.16.5 net.minecraft.client.model.HoglinModel (an
// AgeableListModel(true, 8, 6, 1.9, 2, 24), texture 128x64), shared by the
// hoglin and the zoglin as in 1.16.5.
class ModelHoglin : public ModelBase
{
public:
    ModelHoglin();

    void render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5) override;

private:
    void setupAnim(Entity *entity, float limbSwing, float limbSwingAmount, float netHeadYaw);

    ModelRenderer *head;
    ModelRenderer *rightEar;
    ModelRenderer *leftEar;
    ModelRenderer *body;
    ModelRenderer *frontRightLeg;
    ModelRenderer *frontLeftLeg;
    ModelRenderer *backRightLeg;
    ModelRenderer *backLeftLeg;
    ModelRenderer *mane;
};
