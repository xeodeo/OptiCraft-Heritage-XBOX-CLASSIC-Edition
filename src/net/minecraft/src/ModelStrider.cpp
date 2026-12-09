#include "ModelStrider.h"

#include <algorithm>

#include "Entity.h"
#include "MathHelper.h"
#include "ModelRenderer.h"

namespace
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;
}

ModelStrider::ModelStrider(float bodyInflate)
{
    textureWidth = 64;
    textureHeight = 128;

    // Exact Mojang 1.16.5 StriderModel geometry (StriderModel.java:22-60).
    rightLeg = new ModelRenderer(this, 0, 32);
    rightLeg->setRotationPoint(-4.0f, 8.0f, 0.0f);
    rightLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 16, 4, bodyInflate);

    leftLeg = new ModelRenderer(this, 0, 55);
    leftLeg->setRotationPoint(4.0f, 8.0f, 0.0f);
    leftLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 16, 4, bodyInflate);

    body = new ModelRenderer(this, 0, 0);
    body->setRotationPoint(0.0f, 1.0f, 0.0f);
    body->addBox(-8.0f, -6.0f, -8.0f, 16, 14, 16, bodyInflate);

    // 0.001f scale on 0-thick bristles matches ModelHoglin::mane so zero-height
    // boxes keep valid non-zero face normals in TexturedQuad::emitInto.
    const float bristleScale = bodyInflate > 0.0f ? bodyInflate : 0.001f;

    bristle0 = new ModelRenderer(this, 16, 65);
    bristle0->setRotationPoint(-8.0f, 4.0f, -8.0f);
    bristle0->mirror = true;
    bristle0->addBox(-12.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle0->rotateAngleZ = -1.2217305f;

    bristle1 = new ModelRenderer(this, 16, 49);
    bristle1->setRotationPoint(-8.0f, -1.0f, -8.0f);
    bristle1->mirror = true;
    bristle1->addBox(-12.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle1->rotateAngleZ = -1.134464f;

    bristle2 = new ModelRenderer(this, 16, 33);
    bristle2->setRotationPoint(-8.0f, -5.0f, -8.0f);
    bristle2->mirror = true;
    bristle2->addBox(-12.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle2->rotateAngleZ = -0.87266463f;

    bristle3 = new ModelRenderer(this, 16, 33);
    bristle3->setRotationPoint(8.0f, -6.0f, -8.0f);
    bristle3->addBox(0.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle3->rotateAngleZ = 0.87266463f;

    bristle4 = new ModelRenderer(this, 16, 49);
    bristle4->setRotationPoint(8.0f, -2.0f, -8.0f);
    bristle4->addBox(0.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle4->rotateAngleZ = 1.134464f;

    bristle5 = new ModelRenderer(this, 16, 65);
    bristle5->setRotationPoint(8.0f, 3.0f, -8.0f);
    bristle5->addBox(0.0f, 0.0f, 0.0f, 12, 0, 16, bristleScale);
    bristle5->rotateAngleZ = 1.2217305f;

    body->addChild(bristle0);
    body->addChild(bristle1);
    body->addChild(bristle2);
    body->addChild(bristle3);
    body->addChild(bristle4);
    body->addChild(bristle5);
}

void ModelStrider::setupAnim(Entity *entity, float limbSwing, float limbSwingAmount,
                             float ageInTicks, float netHeadYaw, float headPitch)
{
    // Exact Mojang 1.16.5 StriderModel.setupAnim (StriderModel.java:63-104).
    const float swingAmt = std::min(0.25f, limbSwingAmount);
    if (entity == nullptr || entity->riddenByEntity == nullptr)
    {
        body->rotateAngleX = headPitch * kDegToRad;
        body->rotateAngleY = netHeadYaw * kDegToRad;
    }
    else
    {
        body->rotateAngleX = 0.0f;
        body->rotateAngleY = 0.0f;
    }

    body->rotateAngleZ = 0.1f * MathHelper::sin(limbSwing * 1.5f) * 4.0f * swingAmt;
    body->rotationPointY = 2.0f - 2.0f * MathHelper::cos(limbSwing * 1.5f) * 2.0f * swingAmt;

    leftLeg->rotateAngleX = MathHelper::sin(limbSwing * 0.75f) * 2.0f * swingAmt;
    rightLeg->rotateAngleX = MathHelper::sin(limbSwing * 0.75f + kPi) * 2.0f * swingAmt;
    leftLeg->rotateAngleZ = (kPi / 18.0f) * MathHelper::cos(limbSwing * 0.75f) * swingAmt;
    rightLeg->rotateAngleZ = (kPi / 18.0f) * MathHelper::cos(limbSwing * 0.75f + kPi) * swingAmt;
    leftLeg->rotationPointY = 8.0f + 2.0f * MathHelper::sin(limbSwing * 0.75f + kPi) * 2.0f * swingAmt;
    rightLeg->rotationPointY = 8.0f + 2.0f * MathHelper::sin(limbSwing * 0.75f) * 2.0f * swingAmt;

    const float wave = MathHelper::cos(limbSwing * 1.5f + kPi) * swingAmt;
    bristle0->rotateAngleZ = -1.2217305f + wave * 1.3f + 0.05f * MathHelper::sin(ageInTicks * -0.4f);
    bristle1->rotateAngleZ = -1.134464f  + wave * 1.2f + 0.10f * MathHelper::sin(ageInTicks *  0.2f);
    bristle2->rotateAngleZ = -0.87266463f + wave * 0.6f + 0.10f * MathHelper::sin(ageInTicks *  0.4f);
    bristle3->rotateAngleZ =  0.87266463f + wave * 0.6f + 0.10f * MathHelper::sin(ageInTicks *  0.4f);
    bristle4->rotateAngleZ =  1.134464f  + wave * 1.2f + 0.10f * MathHelper::sin(ageInTicks *  0.2f);
    bristle5->rotateAngleZ =  1.2217305f + wave * 1.3f + 0.05f * MathHelper::sin(ageInTicks * -0.4f);
}

void ModelStrider::render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    setupAnim(entity, f, f1, f2, f3, f4);
    body->render(f5);
    leftLeg->render(f5);
    rightLeg->render(f5);
}
