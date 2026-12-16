#include "ModelHorse.h"

#include <algorithm>

#include "Entity.h"
#include "EntityLivingBase.h"
#include "IHorse.h"
#include "MathHelper.h"
#include "ModelRenderer.h"
#include "platform/RenderAPI.h"

// Java 1.6.4 ModelHorse.java, ported line by line. Java writes these as
// (float)(Math.PI / n); naming them keeps the long animation code readable.
namespace
{
constexpr float PI_F = 3.14159265358979323846f;
constexpr float PI_2 = PI_F / 2.0f;
constexpr float PI_3 = PI_F / 3.0f;
constexpr float PI_6 = PI_F / 6.0f;
constexpr float PI_12 = PI_F / 12.0f;
constexpr float PI_20 = PI_F / 20.0f;
constexpr float PI_3_2 = PI_F * 3.0f / 2.0f;
constexpr float RAD_TO_DEG = 180.0f / PI_F;
}

ModelHorse::ModelHorse()
{
    textureWidth = 128;
    textureHeight = 128;
    body = new ModelRenderer(this, 0, 34);
    body->addBox(-5.0f, -8.0f, -19.0f, 10, 10, 24);
    body->setRotationPoint(0.0f, 11.0f, 9.0f);
    tailBase = new ModelRenderer(this, 44, 0);
    tailBase->addBox(-1.0f, -1.0f, 0.0f, 2, 2, 3);
    tailBase->setRotationPoint(0.0f, 3.0f, 14.0f);
    func_110682_a(tailBase, -1.134464f, 0.0f, 0.0f);
    tailMiddle = new ModelRenderer(this, 38, 7);
    tailMiddle->addBox(-1.5f, -2.0f, 3.0f, 3, 4, 7);
    tailMiddle->setRotationPoint(0.0f, 3.0f, 14.0f);
    func_110682_a(tailMiddle, -1.134464f, 0.0f, 0.0f);
    tailTip = new ModelRenderer(this, 24, 3);
    tailTip->addBox(-1.5f, -4.5f, 9.0f, 3, 4, 7);
    tailTip->setRotationPoint(0.0f, 3.0f, 14.0f);
    func_110682_a(tailTip, -1.40215f, 0.0f, 0.0f);
    backLeftLeg = new ModelRenderer(this, 78, 29);
    backLeftLeg->addBox(-2.5f, -2.0f, -2.5f, 4, 9, 5);
    backLeftLeg->setRotationPoint(4.0f, 9.0f, 11.0f);
    backLeftShin = new ModelRenderer(this, 78, 43);
    backLeftShin->addBox(-2.0f, 0.0f, -1.5f, 3, 5, 3);
    backLeftShin->setRotationPoint(4.0f, 16.0f, 11.0f);
    backLeftHoof = new ModelRenderer(this, 78, 51);
    backLeftHoof->addBox(-2.5f, 5.1f, -2.0f, 4, 3, 4);
    backLeftHoof->setRotationPoint(4.0f, 16.0f, 11.0f);
    backRightLeg = new ModelRenderer(this, 96, 29);
    backRightLeg->addBox(-1.5f, -2.0f, -2.5f, 4, 9, 5);
    backRightLeg->setRotationPoint(-4.0f, 9.0f, 11.0f);
    backRightShin = new ModelRenderer(this, 96, 43);
    backRightShin->addBox(-1.0f, 0.0f, -1.5f, 3, 5, 3);
    backRightShin->setRotationPoint(-4.0f, 16.0f, 11.0f);
    backRightHoof = new ModelRenderer(this, 96, 51);
    backRightHoof->addBox(-1.5f, 5.1f, -2.0f, 4, 3, 4);
    backRightHoof->setRotationPoint(-4.0f, 16.0f, 11.0f);
    frontRightLeg = new ModelRenderer(this, 44, 29);
    frontRightLeg->addBox(-1.9f, -1.0f, -2.1f, 3, 8, 4);
    frontRightLeg->setRotationPoint(4.0f, 9.0f, -8.0f);
    frontLeftShin = new ModelRenderer(this, 44, 41);
    frontLeftShin->addBox(-1.9f, 0.0f, -1.6f, 3, 5, 3);
    frontLeftShin->setRotationPoint(4.0f, 16.0f, -8.0f);
    frontLeftHoof = new ModelRenderer(this, 44, 51);
    frontLeftHoof->addBox(-2.4f, 5.1f, -2.1f, 4, 3, 4);
    frontLeftHoof->setRotationPoint(4.0f, 16.0f, -8.0f);
    field_110684_D = new ModelRenderer(this, 60, 29);
    field_110684_D->addBox(-1.1f, -1.0f, -2.1f, 3, 8, 4);
    field_110684_D->setRotationPoint(-4.0f, 9.0f, -8.0f);
    frontRightShin = new ModelRenderer(this, 60, 41);
    frontRightShin->addBox(-1.1f, 0.0f, -1.6f, 3, 5, 3);
    frontRightShin->setRotationPoint(-4.0f, 16.0f, -8.0f);
    frontRightHoof = new ModelRenderer(this, 60, 51);
    frontRightHoof->addBox(-1.6f, 5.1f, -2.1f, 4, 3, 4);
    frontRightHoof->setRotationPoint(-4.0f, 16.0f, -8.0f);
    head = new ModelRenderer(this, 0, 0);
    head->addBox(-2.5f, -10.0f, -1.5f, 5, 5, 7);
    head->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(head, PI_6, 0.0f, 0.0f);
    mouthTop = new ModelRenderer(this, 24, 18);
    mouthTop->addBox(-2.0f, -10.0f, -7.0f, 4, 3, 6);
    mouthTop->setRotationPoint(0.0f, 3.95f, -10.0f);
    func_110682_a(mouthTop, PI_6, 0.0f, 0.0f);
    mouthBottom = new ModelRenderer(this, 24, 27);
    mouthBottom->addBox(-2.0f, -7.0f, -6.5f, 4, 2, 5);
    mouthBottom->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(mouthBottom, PI_6, 0.0f, 0.0f);
    head->addChild(mouthTop);
    head->addChild(mouthBottom);
    horseLeftEar = new ModelRenderer(this, 0, 0);
    horseLeftEar->addBox(0.45f, -12.0f, 4.0f, 2, 3, 1);
    horseLeftEar->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(horseLeftEar, PI_6, 0.0f, 0.0f);
    horseRightEar = new ModelRenderer(this, 0, 0);
    horseRightEar->addBox(-2.45f, -12.0f, 4.0f, 2, 3, 1);
    horseRightEar->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(horseRightEar, PI_6, 0.0f, 0.0f);
    field_110703_f = new ModelRenderer(this, 0, 12);
    field_110703_f->addBox(-2.0f, -16.0f, 4.0f, 2, 7, 1);
    field_110703_f->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(field_110703_f, PI_6, 0.0f, PI_12);
    field_110704_g = new ModelRenderer(this, 0, 12);
    field_110704_g->addBox(0.0f, -16.0f, 4.0f, 2, 7, 1);
    field_110704_g->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(field_110704_g, PI_6, 0.0f, -PI_12);
    neck = new ModelRenderer(this, 0, 12);
    neck->addBox(-2.05f, -9.8f, -2.0f, 4, 14, 8);
    neck->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(neck, PI_6, 0.0f, 0.0f);
    field_110687_G = new ModelRenderer(this, 0, 34);
    field_110687_G->addBox(-3.0f, 0.0f, 0.0f, 8, 8, 3);
    field_110687_G->setRotationPoint(-7.5f, 3.0f, 10.0f);
    func_110682_a(field_110687_G, 0.0f, 1.570796f, 0.0f);
    field_110695_H = new ModelRenderer(this, 0, 47);
    field_110695_H->addBox(-3.0f, 0.0f, 0.0f, 8, 8, 3);
    field_110695_H->setRotationPoint(4.5f, 3.0f, 10.0f);
    func_110682_a(field_110695_H, 0.0f, 1.570796f, 0.0f);
    field_110696_I = new ModelRenderer(this, 80, 0);
    field_110696_I->addBox(-5.0f, 0.0f, -3.0f, 10, 1, 8);
    field_110696_I->setRotationPoint(0.0f, 2.0f, 2.0f);
    field_110697_J = new ModelRenderer(this, 106, 9);
    field_110697_J->addBox(-1.5f, -1.0f, -3.0f, 3, 1, 2);
    field_110697_J->setRotationPoint(0.0f, 2.0f, 2.0f);
    field_110698_K = new ModelRenderer(this, 80, 9);
    field_110698_K->addBox(-4.0f, -1.0f, 3.0f, 8, 1, 2);
    field_110698_K->setRotationPoint(0.0f, 2.0f, 2.0f);
    field_110692_M = new ModelRenderer(this, 74, 0);
    field_110692_M->addBox(-0.5f, 6.0f, -1.0f, 1, 2, 2);
    field_110692_M->setRotationPoint(5.0f, 3.0f, 2.0f);
    field_110691_L = new ModelRenderer(this, 70, 0);
    field_110691_L->addBox(-0.5f, 0.0f, -0.5f, 1, 6, 1);
    field_110691_L->setRotationPoint(5.0f, 3.0f, 2.0f);
    field_110694_O = new ModelRenderer(this, 74, 4);
    field_110694_O->addBox(-0.5f, 6.0f, -1.0f, 1, 2, 2);
    field_110694_O->setRotationPoint(-5.0f, 3.0f, 2.0f);
    field_110693_N = new ModelRenderer(this, 80, 0);
    field_110693_N->addBox(-0.5f, 0.0f, -0.5f, 1, 6, 1);
    field_110693_N->setRotationPoint(-5.0f, 3.0f, 2.0f);
    field_110700_P = new ModelRenderer(this, 74, 13);
    field_110700_P->addBox(1.5f, -8.0f, -4.0f, 1, 2, 2);
    field_110700_P->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(field_110700_P, PI_6, 0.0f, 0.0f);
    field_110699_Q = new ModelRenderer(this, 74, 13);
    field_110699_Q->addBox(-2.5f, -8.0f, -4.0f, 1, 2, 2);
    field_110699_Q->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(field_110699_Q, PI_6, 0.0f, 0.0f);
    field_110702_R = new ModelRenderer(this, 44, 10);
    field_110702_R->addBox(2.6f, -6.0f, -6.0f, 0, 3, 16);
    field_110702_R->setRotationPoint(0.0f, 4.0f, -10.0f);
    field_110701_S = new ModelRenderer(this, 44, 5);
    field_110701_S->addBox(-2.6f, -6.0f, -6.0f, 0, 3, 16);
    field_110701_S->setRotationPoint(0.0f, 4.0f, -10.0f);
    mane = new ModelRenderer(this, 58, 0);
    mane->addBox(-1.0f, -11.5f, 5.0f, 2, 16, 4);
    mane->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(mane, PI_6, 0.0f, 0.0f);
    field_110717_i = new ModelRenderer(this, 80, 12);
    field_110717_i->addBox(-2.5f, -10.1f, -7.0f, 5, 5, 12, 0.2f);
    field_110717_i->setRotationPoint(0.0f, 4.0f, -10.0f);
    func_110682_a(field_110717_i, PI_6, 0.0f, 0.0f);
}

ModelHorse::~ModelHorse()
{
    // Every part was made with "this", so it is in boxList; a ModelRenderer
    // removes itself from boxList when deleted (children too: mouthTop and
    // mouthBottom are in boxList as well, addChild does not own them).
    while (!boxList.empty())
        delete boxList.back();
}

void ModelHorse::render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    (void)f; (void)f1; (void)f2; (void)f3; (void)f4;
    IHorse *horse = IHorse::from(entity);
    if (horse == nullptr)
        return;

    const int type = horse->getHorseType();
    const float eating = horse->getGrassEatingAmount(0.0f);
    const bool adult = horse->isAdultHorse();
    const bool saddled = adult && horse->isHorseSaddled();
    const bool chested = adult && horse->isChested();
    const bool longEars = type == 1 || type == 2;
    const float size = horse->getHorseSize();
    const bool ridden = entity->riddenByEntity != nullptr;

    if (saddled)
    {
        field_110717_i->render(f5);
        field_110696_I->render(f5);
        field_110697_J->render(f5);
        field_110698_K->render(f5);
        field_110691_L->render(f5);
        field_110692_M->render(f5);
        field_110693_N->render(f5);
        field_110694_O->render(f5);
        field_110700_P->render(f5);
        field_110699_Q->render(f5);
        if (ridden)
        {
            field_110702_R->render(f5);
            field_110701_S->render(f5);
        }
    }

    // A foal is not a scaled-down horse: Java scales the legs, the body and the
    // head each with their own factor (long legs, big head), in three blocks.
    if (!adult)
    {
        renderPushMatrix();
        renderScale(size, 0.5f + size * 0.5f, size);
        renderTranslate(0.0f, 0.95f * (1.0f - size), 0.0f);
    }

    backLeftLeg->render(f5);
    backLeftShin->render(f5);
    backLeftHoof->render(f5);
    backRightLeg->render(f5);
    backRightShin->render(f5);
    backRightHoof->render(f5);
    frontRightLeg->render(f5);
    frontLeftShin->render(f5);
    frontLeftHoof->render(f5);
    field_110684_D->render(f5);
    frontRightShin->render(f5);
    frontRightHoof->render(f5);

    if (!adult)
    {
        renderPopMatrix();
        renderPushMatrix();
        renderScale(size, size, size);
        renderTranslate(0.0f, 1.35f * (1.0f - size), 0.0f);
    }

    body->render(f5);
    tailBase->render(f5);
    tailMiddle->render(f5);
    tailTip->render(f5);
    neck->render(f5);
    mane->render(f5);

    if (!adult)
    {
        renderPopMatrix();
        renderPushMatrix();
        const float headScale = 0.5f + size * size * 0.5f;
        renderScale(headScale, headScale, headScale);
        if (eating <= 0.0f)
            renderTranslate(0.0f, 1.35f * (1.0f - size), 0.0f);
        else
            renderTranslate(0.0f, 0.9f * (1.0f - size) * eating + 1.35f * (1.0f - size) * (1.0f - eating),
                            0.15f * (1.0f - size) * eating);
    }

    if (longEars)
    {
        field_110703_f->render(f5);
        field_110704_g->render(f5);
    }
    else
    {
        horseLeftEar->render(f5);
        horseRightEar->render(f5);
    }

    head->render(f5);

    if (!adult)
        renderPopMatrix();

    if (chested)
    {
        field_110687_G->render(f5);
        field_110695_H->render(f5);
    }
}

void ModelHorse::func_110682_a(ModelRenderer *part, float x, float y, float z)
{
    part->rotateAngleX = x;
    part->rotateAngleY = y;
    part->rotateAngleZ = z;
}

float ModelHorse::func_110683_a(float from, float to, float partialTicks)
{
    float delta = to - from;
    while (delta < -180.0f)
        delta += 360.0f;
    while (delta >= 180.0f)
        delta -= 360.0f;
    return from + partialTicks * delta;
}

void ModelHorse::setLivingAnimations(EntityLivingBase *entityliving, float var2, float var3, float var4)
{
    ModelBase::setLivingAnimations(entityliving, var2, var3, var4);
    IHorse *horse = IHorse::from(entityliving);
    if (horse == nullptr)
        return;
    EntityLivingBase *var1 = entityliving;

    float var5 = func_110683_a(var1->prevRenderYawOffset, var1->renderYawOffset, var4);
    float var6 = func_110683_a(var1->prevRotationYawHead, var1->rotationYawHead, var4);
    float var7 = var1->prevRotationPitch + (var1->rotationPitch - var1->prevRotationPitch) * var4;
    float var8 = var6 - var5;
    float var9 = var7 / RAD_TO_DEG;
    if (var8 > 20.0f)
        var8 = 20.0f;
    if (var8 < -20.0f)
        var8 = -20.0f;
    if (var3 > 0.2f)
        var9 += MathHelper::cos(var2 * 0.4f) * 0.15f * var3;

    float var11 = horse->getGrassEatingAmount(var4);
    float var12 = horse->getRearingAmount(var4);
    float var13 = 1.0f - var12;
    float var14 = horse->func_110201_q(var4);
    bool var15 = horse->isTailWagging();
    bool var16 = horse->isHorseSaddled();
    bool var17 = var1->riddenByEntity != nullptr;
    float var18 = (float)var1->ticksExisted + var4;
    float var19 = MathHelper::cos(var2 * 0.6662f + 3.141593f);
    float var20 = var19 * 0.8f * var3;
    head->rotationPointY = 4.0f;
    head->rotationPointZ = -10.0f;
    tailBase->rotationPointY = 3.0f;
    tailMiddle->rotationPointZ = 14.0f;
    field_110695_H->rotationPointY = 3.0f;
    field_110695_H->rotationPointZ = 10.0f;
    body->rotateAngleX = 0.0f;
    head->rotateAngleX = PI_6 + var9;
    head->rotateAngleY = var8 / RAD_TO_DEG;
    head->rotateAngleX = var12 * (PI_12 + var9) + var11 * 2.18166f + (1.0f - std::max(var12, var11)) * head->rotateAngleX;
    head->rotateAngleY = var12 * (var8 / RAD_TO_DEG) + (1.0f - std::max(var12, var11)) * head->rotateAngleY;
    head->rotationPointY = var12 * -6.0f + var11 * 11.0f + (1.0f - std::max(var12, var11)) * head->rotationPointY;
    head->rotationPointZ = var12 * -1.0f + var11 * -10.0f + (1.0f - std::max(var12, var11)) * head->rotationPointZ;
    tailBase->rotationPointY = var12 * 9.0f + var13 * tailBase->rotationPointY;
    tailMiddle->rotationPointZ = var12 * 18.0f + var13 * tailMiddle->rotationPointZ;
    field_110695_H->rotationPointY = var12 * 5.5f + var13 * field_110695_H->rotationPointY;
    field_110695_H->rotationPointZ = var12 * 15.0f + var13 * field_110695_H->rotationPointZ;
    body->rotateAngleX = var12 * -0.7853981f + var13 * body->rotateAngleX;
    horseLeftEar->rotationPointY = head->rotationPointY;
    horseRightEar->rotationPointY = head->rotationPointY;
    field_110703_f->rotationPointY = head->rotationPointY;
    field_110704_g->rotationPointY = head->rotationPointY;
    neck->rotationPointY = head->rotationPointY;
    mouthTop->rotationPointY = 0.02f;
    mouthBottom->rotationPointY = 0.0f;
    mane->rotationPointY = head->rotationPointY;
    horseLeftEar->rotationPointZ = head->rotationPointZ;
    horseRightEar->rotationPointZ = head->rotationPointZ;
    field_110703_f->rotationPointZ = head->rotationPointZ;
    field_110704_g->rotationPointZ = head->rotationPointZ;
    neck->rotationPointZ = head->rotationPointZ;
    mouthTop->rotationPointZ = 0.02f - var14 * 1.0f;
    mouthBottom->rotationPointZ = 0.0f + var14 * 1.0f;
    mane->rotationPointZ = head->rotationPointZ;
    horseLeftEar->rotateAngleX = head->rotateAngleX;
    horseRightEar->rotateAngleX = head->rotateAngleX;
    field_110703_f->rotateAngleX = head->rotateAngleX;
    field_110704_g->rotateAngleX = head->rotateAngleX;
    neck->rotateAngleX = head->rotateAngleX;
    mouthTop->rotateAngleX = 0.0f - 0.09424778f * var14;
    mouthBottom->rotateAngleX = 0.0f + PI_20 * var14;
    mane->rotateAngleX = head->rotateAngleX;
    horseLeftEar->rotateAngleY = head->rotateAngleY;
    horseRightEar->rotateAngleY = head->rotateAngleY;
    field_110703_f->rotateAngleY = head->rotateAngleY;
    field_110704_g->rotateAngleY = head->rotateAngleY;
    neck->rotateAngleY = head->rotateAngleY;
    mouthTop->rotateAngleY = 0.0f;
    mouthBottom->rotateAngleY = 0.0f;
    mane->rotateAngleY = head->rotateAngleY;
    field_110687_G->rotateAngleX = var20 / 5.0f;
    field_110695_H->rotateAngleX = -var20 / 5.0f;
    // Java also declares var22 = 3PI/2 and var23 = -PI/3 here, never read.
    float var21 = PI_2;
    float var24 = PI_12 * var12;
    float var25 = MathHelper::cos(var18 * 0.6f + 3.141593f);
    frontRightLeg->rotationPointY = -2.0f * var12 + 9.0f * var13;
    frontRightLeg->rotationPointZ = -2.0f * var12 + -8.0f * var13;
    field_110684_D->rotationPointY = frontRightLeg->rotationPointY;
    field_110684_D->rotationPointZ = frontRightLeg->rotationPointZ;
    backLeftShin->rotationPointY = backLeftLeg->rotationPointY + MathHelper::sin(PI_2 + var24 + var13 * -var19 * 0.5f * var3) * 7.0f;
    backLeftShin->rotationPointZ = backLeftLeg->rotationPointZ
        + MathHelper::cos(PI_3_2 + var24 + var13 * -var19 * 0.5f * var3) * 7.0f;
    backRightShin->rotationPointY = backRightLeg->rotationPointY + MathHelper::sin(PI_2 + var24 + var13 * var19 * 0.5f * var3) * 7.0f;
    backRightShin->rotationPointZ = backRightLeg->rotationPointZ
        + MathHelper::cos(PI_3_2 + var24 + var13 * var19 * 0.5f * var3) * 7.0f;
    float var26 = (-PI_3 + var25) * var12 + var20 * var13;
    float var27 = (-PI_3 + -var25) * var12 + -var20 * var13;
    frontLeftShin->rotationPointY = frontRightLeg->rotationPointY + MathHelper::sin(PI_2 + var26) * 7.0f;
    frontLeftShin->rotationPointZ = frontRightLeg->rotationPointZ + MathHelper::cos(PI_3_2 + var26) * 7.0f;
    frontRightShin->rotationPointY = field_110684_D->rotationPointY + MathHelper::sin(PI_2 + var27) * 7.0f;
    frontRightShin->rotationPointZ = field_110684_D->rotationPointZ + MathHelper::cos(PI_3_2 + var27) * 7.0f;
    backLeftLeg->rotateAngleX = var24 + -var19 * 0.5f * var3 * var13;
    backLeftShin->rotateAngleX = -0.08726646f * var12 + (-var19 * 0.5f * var3 - std::max(0.0f, var19 * 0.5f * var3)) * var13;
    backLeftHoof->rotateAngleX = backLeftShin->rotateAngleX;
    backRightLeg->rotateAngleX = var24 + var19 * 0.5f * var3 * var13;
    backRightShin->rotateAngleX = -0.08726646f * var12 + (var19 * 0.5f * var3 - std::max(0.0f, -var19 * 0.5f * var3)) * var13;
    backRightHoof->rotateAngleX = backRightShin->rotateAngleX;
    frontRightLeg->rotateAngleX = var26;
    frontLeftShin->rotateAngleX = (frontRightLeg->rotateAngleX + PI_F * std::max(0.0f, 0.2f + var25 * 0.2f)) * var12
        + (var20 + std::max(0.0f, var19 * 0.5f * var3)) * var13;
    frontLeftHoof->rotateAngleX = frontLeftShin->rotateAngleX;
    field_110684_D->rotateAngleX = var27;
    frontRightShin->rotateAngleX = (field_110684_D->rotateAngleX + PI_F * std::max(0.0f, 0.2f - var25 * 0.2f)) * var12
        + (-var20 + std::max(0.0f, -var19 * 0.5f * var3)) * var13;
    frontRightHoof->rotateAngleX = frontRightShin->rotateAngleX;
    backLeftHoof->rotationPointY = backLeftShin->rotationPointY;
    backLeftHoof->rotationPointZ = backLeftShin->rotationPointZ;
    backRightHoof->rotationPointY = backRightShin->rotationPointY;
    backRightHoof->rotationPointZ = backRightShin->rotationPointZ;
    frontLeftHoof->rotationPointY = frontLeftShin->rotationPointY;
    frontLeftHoof->rotationPointZ = frontLeftShin->rotationPointZ;
    frontRightHoof->rotationPointY = frontRightShin->rotationPointY;
    frontRightHoof->rotationPointZ = frontRightShin->rotationPointZ;
    if (var16) {
        field_110696_I->rotationPointY = var12 * 0.5f + var13 * 2.0f;
        field_110696_I->rotationPointZ = var12 * 11.0f + var13 * 2.0f;
        field_110697_J->rotationPointY = field_110696_I->rotationPointY;
        field_110698_K->rotationPointY = field_110696_I->rotationPointY;
        field_110691_L->rotationPointY = field_110696_I->rotationPointY;
        field_110693_N->rotationPointY = field_110696_I->rotationPointY;
        field_110692_M->rotationPointY = field_110696_I->rotationPointY;
        field_110694_O->rotationPointY = field_110696_I->rotationPointY;
        field_110687_G->rotationPointY = field_110695_H->rotationPointY;
        field_110697_J->rotationPointZ = field_110696_I->rotationPointZ;
        field_110698_K->rotationPointZ = field_110696_I->rotationPointZ;
        field_110691_L->rotationPointZ = field_110696_I->rotationPointZ;
        field_110693_N->rotationPointZ = field_110696_I->rotationPointZ;
        field_110692_M->rotationPointZ = field_110696_I->rotationPointZ;
        field_110694_O->rotationPointZ = field_110696_I->rotationPointZ;
        field_110687_G->rotationPointZ = field_110695_H->rotationPointZ;
        field_110696_I->rotateAngleX = body->rotateAngleX;
        field_110697_J->rotateAngleX = body->rotateAngleX;
        field_110698_K->rotateAngleX = body->rotateAngleX;
        field_110702_R->rotationPointY = head->rotationPointY;
        field_110701_S->rotationPointY = head->rotationPointY;
        field_110717_i->rotationPointY = head->rotationPointY;
        field_110700_P->rotationPointY = head->rotationPointY;
        field_110699_Q->rotationPointY = head->rotationPointY;
        field_110702_R->rotationPointZ = head->rotationPointZ;
        field_110701_S->rotationPointZ = head->rotationPointZ;
        field_110717_i->rotationPointZ = head->rotationPointZ;
        field_110700_P->rotationPointZ = head->rotationPointZ;
        field_110699_Q->rotationPointZ = head->rotationPointZ;
        field_110702_R->rotateAngleX = var9;
        field_110701_S->rotateAngleX = var9;
        field_110717_i->rotateAngleX = head->rotateAngleX;
        field_110700_P->rotateAngleX = head->rotateAngleX;
        field_110699_Q->rotateAngleX = head->rotateAngleX;
        field_110717_i->rotateAngleY = head->rotateAngleY;
        field_110700_P->rotateAngleY = head->rotateAngleY;
        field_110702_R->rotateAngleY = head->rotateAngleY;
        field_110699_Q->rotateAngleY = head->rotateAngleY;
        field_110701_S->rotateAngleY = head->rotateAngleY;
        if (var17) {
            field_110691_L->rotateAngleX = -PI_3;
            field_110692_M->rotateAngleX = -PI_3;
            field_110693_N->rotateAngleX = -PI_3;
            field_110694_O->rotateAngleX = -PI_3;
            field_110691_L->rotateAngleZ = 0.0f;
            field_110692_M->rotateAngleZ = 0.0f;
            field_110693_N->rotateAngleZ = 0.0f;
            field_110694_O->rotateAngleZ = 0.0f;
        } else {
            field_110691_L->rotateAngleX = var20 / 3.0f;
            field_110692_M->rotateAngleX = var20 / 3.0f;
            field_110693_N->rotateAngleX = var20 / 3.0f;
            field_110694_O->rotateAngleX = var20 / 3.0f;
            field_110691_L->rotateAngleZ = var20 / 5.0f;
            field_110692_M->rotateAngleZ = var20 / 5.0f;
            field_110693_N->rotateAngleZ = -var20 / 5.0f;
            field_110694_O->rotateAngleZ = -var20 / 5.0f;
        }
    }

    var21 = -1.3089f + var3 * 1.5f;
    if (var21 > 0.0f) {
        var21 = 0.0f;
    }

    if (var15) {
        tailBase->rotateAngleY = MathHelper::cos(var18 * 0.7f);
        var21 = 0.0f;
    } else {
        tailBase->rotateAngleY = 0.0f;
    }

    tailMiddle->rotateAngleY = tailBase->rotateAngleY;
    tailTip->rotateAngleY = tailBase->rotateAngleY;
    tailMiddle->rotationPointY = tailBase->rotationPointY;
    tailTip->rotationPointY = tailBase->rotationPointY;
    tailMiddle->rotationPointZ = tailBase->rotationPointZ;
    tailTip->rotationPointZ = tailBase->rotationPointZ;
    tailBase->rotateAngleX = var21;
    tailMiddle->rotateAngleX = var21;
    tailTip->rotateAngleX = -0.2618f + var21;
}
