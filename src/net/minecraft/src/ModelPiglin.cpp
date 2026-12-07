#include "ModelPiglin.h"

#include "EntityPiglin.h"
#include "ItemCrossbow.h"
#include "MathHelper.h"
#include "Mob1165.h"
#include "ModelRenderer.h"

namespace
{
constexpr float PI_F = 3.1415927f;

void copyPose(const ModelRenderer *from, ModelRenderer *to)
{
    to->rotateAngleX = from->rotateAngleX;
    to->rotateAngleY = from->rotateAngleY;
    to->rotateAngleZ = from->rotateAngleZ;
    to->rotationPointX = from->rotationPointX;
    to->rotationPointY = from->rotationPointY;
    to->rotationPointZ = from->rotationPointZ;
}

void setPose(ModelRenderer *p, float x, float y, float z)
{
    p->rotateAngleX = p->rotateAngleY = p->rotateAngleZ = 0.0f;
    p->setRotationPoint(x, y, z);
}

float lerp(float t, float a, float b) { return a + t * (b - a); }

// AnimationUtils.bobArms.
void bobArms(ModelRenderer *right, ModelRenderer *left, float age)
{
    right->rotateAngleZ += MathHelper::cos(age * 0.09f) * 0.05f + 0.05f;
    left->rotateAngleZ -= MathHelper::cos(age * 0.09f) * 0.05f + 0.05f;
    right->rotateAngleX += MathHelper::sin(age * 0.067f) * 0.05f;
    left->rotateAngleX -= MathHelper::sin(age * 0.067f) * 0.05f;
}
}

ModelPiglin::ModelPiglin()
    : ModelPlayer(0.0f, false)
{
    // PiglinModel(0.0F, 64, 64): new body and head over the PlayerModel ones.
    delete bipedBody;
    delete bipedHead;
    delete bipedHeadwear;
    bipedBody = new ModelRenderer(this, 16, 16);
    bipedBody->addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, 0.0f);
    bipedHead = new ModelRenderer(this);
    bipedHead->setTextureOffset(0, 0)->addBox(-5.0f, -8.0f, -4.0f, 10, 8, 8, 0.0f);
    bipedHead->setTextureOffset(31, 1)->addBox(-2.0f, -4.0f, -5.0f, 4, 4, 1, 0.0f);
    bipedHead->setTextureOffset(2, 4)->addBox(2.0f, -2.0f, -5.0f, 1, 2, 1, 0.0f);
    bipedHead->setTextureOffset(2, 0)->addBox(-3.0f, -2.0f, -5.0f, 1, 2, 1, 0.0f);
    earRight = new ModelRenderer(this);
    earRight->setRotationPoint(4.5f, -6.0f, 0.0f);
    earRight->setTextureOffset(51, 6)->addBox(0.0f, 0.0f, -2.0f, 1, 5, 4, 0.0f);
    bipedHead->addChild(earRight);
    earLeft = new ModelRenderer(this);
    earLeft->setRotationPoint(-4.5f, -6.0f, 0.0f);
    earLeft->setTextureOffset(39, 6)->addBox(-1.0f, 0.0f, -2.0f, 1, 5, 4, 0.0f);
    bipedHead->addChild(earLeft);
    // this.hat = new ModelPart(this): no hat layer.
    bipedHeadwear = new ModelRenderer(this);
}

ModelPiglin::~ModelPiglin()
{
    // The ears are children of the head: ModelRenderer does not own children.
    delete earRight;
    delete earLeft;
}

void ModelPiglin::render(Entity *entity, float f, float f1, float f2, float f3, float f4, float f5)
{
    current = entity;
    ModelPlayer::render(f, f1, f2, f3, f4, f5);
    current = nullptr;
}

void ModelPiglin::render(float f, float f1, float f2, float f3, float f4, float f5)
{
    ModelPlayer::render(f, f1, f2, f3, f4, f5);
}

void ModelPiglin::setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5)
{
    (void)f5;
    setupAnim(current, f, f1, f2, f3, f4);
}

void ModelPiglin::setupAnim(Entity *entity, float limbSwing, float amount, float age, float netHeadYaw, float headPitch)
{
    EntityAbstractPiglin *piglin = dynamic_cast<EntityAbstractPiglin *>(entity);
    const float attackTime = onGround; // the 1.5.2 name of HumanoidModel.attackTime
    const EntityAbstractPiglin::ArmPose pose = piglin != nullptr ? piglin->getArmPose() : EntityAbstractPiglin::DEFAULT;

    // body/head/arms.copyFrom(defaults) (rightArmDefault is a copy of the left
    // arm in 1.16.5; every field it sets is overwritten below).
    setPose(bipedBody, 0.0f, 0.0f, 0.0f);
    setPose(bipedHead, 0.0f, 0.0f, 0.0f);
    setPose(bipedLeftArm, 5.0f, 2.0f, 0.0f);
    setPose(bipedRightArm, -5.0f, 2.0f, 0.0f);

    // HumanoidModel.setupAnim (no elytra or swimming for these mobs).
    bipedHead->rotateAngleY = netHeadYaw * (PI_F / 180.0f);
    bipedHead->rotateAngleX = headPitch * (PI_F / 180.0f);
    bipedBody->rotateAngleY = 0.0f;
    bipedRightArm->rotationPointZ = 0.0f;
    bipedRightArm->rotationPointX = -5.0f;
    bipedLeftArm->rotationPointZ = 0.0f;
    bipedLeftArm->rotationPointX = 5.0f;
    bipedRightArm->rotateAngleX = MathHelper::cos(limbSwing * 0.6662f + PI_F) * 2.0f * amount * 0.5f;
    bipedLeftArm->rotateAngleX = MathHelper::cos(limbSwing * 0.6662f) * 2.0f * amount * 0.5f;
    bipedRightArm->rotateAngleZ = 0.0f;
    bipedLeftArm->rotateAngleZ = 0.0f;
    bipedRightLeg->rotateAngleX = MathHelper::cos(limbSwing * 0.6662f) * 1.4f * amount;
    bipedLeftLeg->rotateAngleX = MathHelper::cos(limbSwing * 0.6662f + PI_F) * 1.4f * amount;
    bipedRightLeg->rotateAngleY = 0.0f;
    bipedLeftLeg->rotateAngleY = 0.0f;
    bipedRightLeg->rotateAngleZ = 0.0f;
    bipedLeftLeg->rotateAngleZ = 0.0f;
    if (isRiding)
    {
        bipedRightArm->rotateAngleX += -PI_F / 5.0f;
        bipedLeftArm->rotateAngleX += -PI_F / 5.0f;
        bipedRightLeg->rotateAngleX = -1.4137167f;
        bipedRightLeg->rotateAngleY = PI_F / 10.0f;
        bipedRightLeg->rotateAngleZ = 0.07853982f;
        bipedLeftLeg->rotateAngleX = -1.4137167f;
        bipedLeftLeg->rotateAngleY = -PI_F / 10.0f;
        bipedLeftLeg->rotateAngleZ = -0.07853982f;
    }
    // Arm poses stay EMPTY for mobs (only the player renderer sets them).
    bipedRightArm->rotateAngleY = 0.0f;
    bipedLeftArm->rotateAngleY = 0.0f;

    // PiglinModel.setupAttackAnimation.
    if (attackTime > 0.0f && piglin != nullptr && Mob1165::kindOf(piglin) == Mob1165::PIGLIN &&
        pose == EntityAbstractPiglin::ATTACKING_WITH_MELEE_WEAPON)
    {
        // AnimationUtils.swingWeaponDown (right-handed).
        const float a = MathHelper::sin(attackTime * PI_F);
        const float b = MathHelper::sin((1.0f - (1.0f - attackTime) * (1.0f - attackTime)) * PI_F);
        bipedRightArm->rotateAngleZ = 0.0f;
        bipedLeftArm->rotateAngleZ = 0.0f;
        bipedRightArm->rotateAngleY = PI_F / 20.0f;
        bipedLeftArm->rotateAngleY = -PI_F / 20.0f;
        bipedRightArm->rotateAngleX = -1.8849558f + MathHelper::cos(age * 0.09f) * 0.15f;
        bipedLeftArm->rotateAngleX = -0.0f + MathHelper::cos(age * 0.19f) * 0.5f;
        bipedRightArm->rotateAngleX += a * 2.2f - b * 0.4f;
        bipedLeftArm->rotateAngleX += a * 1.2f - b * 0.4f;
        bobArms(bipedRightArm, bipedLeftArm, age);
    }
    else if (attackTime > 0.0f)
    {
        // HumanoidModel.setupAttackAnimation, right arm.
        float t = attackTime;
        bipedBody->rotateAngleY = MathHelper::sin(MathHelper::sqrt_float(t) * (PI_F * 2.0f)) * 0.2f;
        bipedRightArm->rotationPointZ = MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
        bipedRightArm->rotationPointX = -MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
        bipedLeftArm->rotationPointZ = -MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
        bipedLeftArm->rotationPointX = MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
        bipedRightArm->rotateAngleY += bipedBody->rotateAngleY;
        bipedLeftArm->rotateAngleY += bipedBody->rotateAngleY;
        bipedLeftArm->rotateAngleX += bipedBody->rotateAngleY;
        t = 1.0f - attackTime;
        t *= t;
        t *= t;
        t = 1.0f - t;
        const float s = MathHelper::sin(t * PI_F);
        const float h = MathHelper::sin(attackTime * PI_F) * -(bipedHead->rotateAngleX - 0.7f) * 0.75f;
        bipedRightArm->rotateAngleX = (float)((double)bipedRightArm->rotateAngleX - ((double)s * 1.2 + (double)h));
        bipedRightArm->rotateAngleY += bipedBody->rotateAngleY * 2.0f;
        bipedRightArm->rotateAngleZ += MathHelper::sin(attackTime * PI_F) * -0.4f;
    }

    // Not crouching.
    bipedBody->rotateAngleX = 0.0f;
    bipedRightLeg->rotationPointZ = 0.1f;
    bipedLeftLeg->rotationPointZ = 0.1f;
    bipedRightLeg->rotationPointY = 12.0f;
    bipedLeftLeg->rotationPointY = 12.0f;
    bipedHead->rotationPointY = 0.0f;
    bipedBody->rotationPointY = 0.0f;
    bipedLeftArm->rotationPointY = 2.0f;
    bipedRightArm->rotationPointY = 2.0f;
    bobArms(bipedRightArm, bipedLeftArm, age);

    // PiglinModel.setupAnim.
    const float earPhase = age * 0.1f + limbSwing * 0.5f;
    const float earAmount = 0.08f + amount * 0.4f;
    earRight->rotateAngleZ = -PI_F / 6.0f - MathHelper::cos(earPhase * 1.2f) * earAmount;
    earLeft->rotateAngleZ = PI_F / 6.0f + MathHelper::cos(earPhase) * earAmount;
    if (piglin != nullptr)
    {
        if (pose == EntityAbstractPiglin::DANCING)
        {
            const float d = age / 60.0f;
            earLeft->rotateAngleZ = PI_F / 6.0f + (PI_F / 180.0f) * MathHelper::sin(d * 30.0f) * 10.0f;
            earRight->rotateAngleZ = -PI_F / 6.0f - (PI_F / 180.0f) * MathHelper::cos(d * 30.0f) * 10.0f;
            bipedHead->rotationPointX = MathHelper::sin(d * 10.0f);
            bipedHead->rotationPointY = MathHelper::sin(d * 40.0f) + 0.4f;
            bipedRightArm->rotateAngleZ = (PI_F / 180.0f) * (70.0f + MathHelper::cos(d * 40.0f) * 10.0f);
            bipedLeftArm->rotateAngleZ = bipedRightArm->rotateAngleZ * -1.0f;
            bipedRightArm->rotationPointY = MathHelper::sin(d * 40.0f) * 0.5f + 1.5f;
            bipedLeftArm->rotationPointY = MathHelper::sin(d * 40.0f) * 0.5f + 1.5f;
            bipedBody->rotationPointY = MathHelper::sin(d * 40.0f) * 0.35f;
        }
        else if (pose == EntityAbstractPiglin::ATTACKING_WITH_MELEE_WEAPON && attackTime == 0.0f)
        {
            bipedRightArm->rotateAngleX = -1.8f; // holdWeaponHigh
        }
        else if (pose == EntityAbstractPiglin::CROSSBOW_HOLD)
        {
            // AnimationUtils.animateCrossbowHold (right-handed).
            bipedRightArm->rotateAngleY = -0.3f + bipedHead->rotateAngleY;
            bipedLeftArm->rotateAngleY = 0.6f + bipedHead->rotateAngleY;
            bipedRightArm->rotateAngleX = -PI_F / 2.0f + bipedHead->rotateAngleX + 0.1f;
            bipedLeftArm->rotateAngleX = -1.5f + bipedHead->rotateAngleX;
        }
        else if (pose == EntityAbstractPiglin::CROSSBOW_CHARGE)
        {
            // AnimationUtils.animateCrossbowCharge (right-handed).
            bipedRightArm->rotateAngleY = -0.8f;
            bipedRightArm->rotateAngleX = -0.97079635f;
            bipedLeftArm->rotateAngleX = bipedRightArm->rotateAngleX;
            float duration = (float)ItemCrossbow::getChargeDuration(piglin->mainHandItem());
            if (duration <= 0.0f)
                duration = 25.0f;
            float used = (float)piglin->ticksUsingItem();
            used = used < 0.0f ? 0.0f : (used > duration ? duration : used);
            const float t = used / duration;
            bipedLeftArm->rotateAngleY = lerp(t, 0.4f, 0.85f);
            bipedLeftArm->rotateAngleX = lerp(t, bipedLeftArm->rotateAngleX, -PI_F / 2.0f);
        }
        else if (pose == EntityAbstractPiglin::ADMIRING_ITEM)
        {
            bipedHead->rotateAngleX = 0.5f;
            bipedHead->rotateAngleY = 0.0f;
            bipedLeftArm->rotateAngleY = 0.5f;
            bipedLeftArm->rotateAngleX = -0.9f;
        }
    }

    copyPose(bipedLeftLeg, bipedLeftLegwear);
    copyPose(bipedRightLeg, bipedRightLegwear);
    copyPose(bipedLeftArm, bipedLeftArmwear);
    copyPose(bipedRightArm, bipedRightArmwear);
    copyPose(bipedBody, bipedBodyWear);
    copyPose(bipedHead, bipedHeadwear);
}

ModelPiglinArmor::ModelPiglinArmor(float scale, ModelPiglin *src)
    : ModelBiped(scale), source(src)
{
}

void ModelPiglinArmor::setRotationAngles(float, float, float, float, float, float)
{
    // HumanoidModel.copyPropertiesTo: the pose computed for the piglin.
    copyPose(source->bipedHead, bipedHead);
    copyPose(source->bipedHead, bipedHeadwear);
    copyPose(source->bipedBody, bipedBody);
    copyPose(source->bipedRightArm, bipedRightArm);
    copyPose(source->bipedLeftArm, bipedLeftArm);
    copyPose(source->bipedRightLeg, bipedRightLeg);
    copyPose(source->bipedLeftLeg, bipedLeftLeg);
}
