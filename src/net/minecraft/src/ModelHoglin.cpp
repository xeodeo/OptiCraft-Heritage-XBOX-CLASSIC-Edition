#include "ModelHoglin.h"

#include <cmath>

#include "EntityHoglin.h"
#include "EntityZoglin.h"
#include "MathHelper.h"
#include "ModelRenderer.h"
#include "platform/RenderAPI.h"

ModelHoglin::ModelHoglin()
{
    textureWidth = 128;
    textureHeight = 64;
    body = new ModelRenderer(this, 1, 1);
    body->setRotationPoint(0.0f, 7.0f, 0.0f);
    body->addBox(-8.0f, -7.0f, -13.0f, 16, 14, 26);
    mane = new ModelRenderer(this, 90, 33);
    mane->setRotationPoint(0.0f, -14.0f, -5.0f);
    mane->addBox(0.0f, 0.0f, -9.0f, 0, 10, 19, 0.001f);
    body->addChild(mane);
    head = new ModelRenderer(this, 61, 1);
    head->setRotationPoint(0.0f, 2.0f, -12.0f);
    head->addBox(-7.0f, -3.0f, -19.0f, 14, 6, 19);
    rightEar = new ModelRenderer(this, 1, 1);
    rightEar->setRotationPoint(-6.0f, -2.0f, -3.0f);
    rightEar->addBox(-6.0f, -1.0f, -2.0f, 6, 1, 4);
    rightEar->rotateAngleZ = (float)(-3.141592653589793 * 2.0 / 9.0);
    head->addChild(rightEar);
    leftEar = new ModelRenderer(this, 1, 6);
    leftEar->setRotationPoint(6.0f, -2.0f, -3.0f);
    leftEar->addBox(0.0f, -1.0f, -2.0f, 6, 1, 4);
    leftEar->rotateAngleZ = (float)(3.141592653589793 * 2.0 / 9.0);
    head->addChild(leftEar);
    ModelRenderer *rightTusk = new ModelRenderer(this, 10, 13);
    rightTusk->setRotationPoint(-7.0f, 2.0f, -12.0f);
    rightTusk->addBox(-1.0f, -11.0f, -1.0f, 2, 11, 2);
    head->addChild(rightTusk);
    ModelRenderer *leftTusk = new ModelRenderer(this, 1, 13);
    leftTusk->setRotationPoint(7.0f, 2.0f, -12.0f);
    leftTusk->addBox(-1.0f, -11.0f, -1.0f, 2, 11, 2);
    head->addChild(leftTusk);
    head->rotateAngleX = 0.87266463f;
    frontRightLeg = new ModelRenderer(this, 66, 42);
    frontRightLeg->setRotationPoint(-4.0f, 10.0f, -8.5f);
    frontRightLeg->addBox(-3.0f, 0.0f, -3.0f, 6, 14, 6);
    frontLeftLeg = new ModelRenderer(this, 41, 42);
    frontLeftLeg->setRotationPoint(4.0f, 10.0f, -8.5f);
    frontLeftLeg->addBox(-3.0f, 0.0f, -3.0f, 6, 14, 6);
    backRightLeg = new ModelRenderer(this, 21, 45);
    backRightLeg->setRotationPoint(-5.0f, 13.0f, 10.0f);
    backRightLeg->addBox(-2.5f, 0.0f, -2.5f, 5, 11, 5);
    backLeftLeg = new ModelRenderer(this, 0, 45);
    backLeftLeg->setRotationPoint(5.0f, 13.0f, 10.0f);
    backLeftLeg->addBox(-2.5f, 0.0f, -2.5f, 5, 11, 5);
}

static float lerp(float delta, float start, float end) { return start + delta * (end - start); }

void ModelHoglin::setupAnim(Entity *entity, float limbSwing, float limbSwingAmount, float netHeadYaw)
{
    // from Mojang 1.16.5 HoglinModel.setupAnim.
    rightEar->rotateAngleZ = (float)(-3.141592653589793 * 2.0 / 9.0) - limbSwingAmount * MathHelper::sin(limbSwing);
    leftEar->rotateAngleZ = (float)(3.141592653589793 * 2.0 / 9.0) + limbSwingAmount * MathHelper::sin(limbSwing);
    head->rotateAngleY = netHeadYaw * (float)(3.141592653589793 / 180.0);
    int ticks = 0;
    if (EntityHoglin *h = dynamic_cast<EntityHoglin *>(entity))
        ticks = h->getAttackAnimationRemainingTicks();
    else if (EntityZoglin *z = dynamic_cast<EntityZoglin *>(entity))
        ticks = z->getAttackAnimationRemainingTicks();
    const float t = 1.0f - (float)std::abs(10 - 2 * ticks) / 10.0f;
    head->rotateAngleX = lerp(t, 0.87266463f, (float)(-3.141592653589793 / 9.0));
    if (isChild)
    {
        head->rotationPointY = lerp(t, 2.0f, 5.0f);
        mane->rotationPointZ = -3.0f;
    }
    else
    {
        head->rotationPointY = 2.0f;
        mane->rotationPointZ = -7.0f;
    }
    frontRightLeg->rotateAngleX = MathHelper::cos(limbSwing) * 1.2f * limbSwingAmount;
    frontLeftLeg->rotateAngleX = MathHelper::cos(limbSwing + 3.1415927f) * 1.2f * limbSwingAmount;
    backRightLeg->rotateAngleX = frontLeftLeg->rotateAngleX;
    backLeftLeg->rotateAngleX = frontRightLeg->rotateAngleX;
}

void ModelHoglin::render(Entity *entity, float f, float f1, float, float f3, float, float f5)
{
    setupAnim(entity, f, f1, f3);
    // from Mojang 1.16.5 AgeableListModel.renderToBuffer.
    if (isChild)
    {
        renderPushMatrix();
        const float hs = 1.5f / 1.9f;
        renderScale(hs, hs, hs);
        renderTranslate(0.0f, 8.0f / 16.0f, 6.0f / 16.0f);
        head->render(f5);
        renderPopMatrix();
        renderPushMatrix();
        const float bs = 1.0f / 2.0f;
        renderScale(bs, bs, bs);
        renderTranslate(0.0f, 24.0f / 16.0f, 0.0f);
        body->render(f5);
        frontRightLeg->render(f5);
        frontLeftLeg->render(f5);
        backRightLeg->render(f5);
        backLeftLeg->render(f5);
        renderPopMatrix();
    }
    else
    {
        head->render(f5);
        body->render(f5);
        frontRightLeg->render(f5);
        frontLeftLeg->render(f5);
        backRightLeg->render(f5);
        backLeftLeg->render(f5);
    }
}
