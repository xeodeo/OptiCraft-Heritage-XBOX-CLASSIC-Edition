#include "ModelBiped.h"

#include "MathHelper.h"
#include "ModelRenderer.h"
#include "platform/RenderAPI.h"

ModelBiped::~ModelBiped()
{
	delete bipedHead;
	delete bipedHeadwear;
	delete bipedBody;
	delete bipedRightArm;
	delete bipedLeftArm;
	delete bipedRightLeg;
	delete bipedLeftLeg;
	delete bipedEars;
	delete bipedCloak;
}

ModelBiped::ModelBiped() : ModelBiped(0.0f)
{
}

ModelBiped::ModelBiped(float f) : ModelBiped(f, 0.0f)
{
}

ModelBiped::ModelBiped(float f, float f1) : ModelBiped(f, f1, 64, 32)
{
}

ModelBiped::ModelBiped(float f, float f1, int texW, int texH)
{
	textureWidth = texW;
	textureHeight = texH;
	heldItemLeft = 0;
	heldItemRight = 0;
	isSneak = false;
	aimedBow = false;
	bipedCloak = new ModelRenderer(this, 0, 0);
	bipedCloak->setTextureSize(texW, texH);
	bipedCloak->addBox(-5.0f, 0.0f, -1.0f, 10, 16, 1, f);
	bipedEars = new ModelRenderer(this, 24, 0);
	bipedEars->setTextureSize(texW, texH);
	bipedEars->addBox(-3.0f, -6.0f, -1.0f, 6, 6, 1, f);
	bipedHead = new ModelRenderer(this, 0, 0);
	bipedHead->setTextureSize(texW, texH);
	bipedHead->addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, f);
	bipedHead->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedHeadwear = new ModelRenderer(this, 32, 0);
	bipedHeadwear->setTextureSize(texW, texH);
	bipedHeadwear->addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, f + 0.5f);
	bipedHeadwear->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedBody = new ModelRenderer(this, 16, 16);
	bipedBody->setTextureSize(texW, texH);
	bipedBody->addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, f);
	bipedBody->setRotationPoint(0.0f, 0.0f + f1, 0.0f);
	bipedRightArm = new ModelRenderer(this, 40, 16);
	bipedRightArm->setTextureSize(texW, texH);
	bipedRightArm->addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4, f);
	bipedRightArm->setRotationPoint(-5.0f, 2.0f + f1, 0.0f);
	bipedLeftArm = new ModelRenderer(this, 40, 16);
	bipedLeftArm->setTextureSize(texW, texH);
	bipedLeftArm->mirror = true;
	bipedLeftArm->addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4, f);
	bipedLeftArm->setRotationPoint(5.0f, 2.0f + f1, 0.0f);
	bipedRightLeg = new ModelRenderer(this, 0, 16);
	bipedRightLeg->setTextureSize(texW, texH);
	bipedRightLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, f);
	bipedRightLeg->setRotationPoint(-2.0f, 12.0f + f1, 0.0f);
	bipedLeftLeg = new ModelRenderer(this, 0, 16);
	bipedLeftLeg->setTextureSize(texW, texH);
	bipedLeftLeg->mirror = true;
	bipedLeftLeg->addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, f);
	bipedLeftLeg->setRotationPoint(2.0f, 12.0f + f1, 0.0f);
}

void ModelBiped::render(float f, float f1, float f2, float f3, float f4, float f5)
{
	setRotationAngles(f, f1, f2, f3, f4, f5);
	if (isChild)
	{
		float f6 = 2.0f;
		renderPushMatrix();
		renderScale(1.5f / f6, 1.5f / f6, 1.5f / f6);
		renderTranslate(0.0f, 16.0f * f5, 0.0f);
		bipedHead->render(f5);
		renderPopMatrix();
		renderPushMatrix();
		renderScale(1.0f / f6, 1.0f / f6, 1.0f / f6);
		renderTranslate(0.0f, 24.0f * f5, 0.0f);
		bipedBody->render(f5);
		bipedRightArm->render(f5);
		bipedLeftArm->render(f5);
		bipedRightLeg->render(f5);
		bipedLeftLeg->render(f5);
		bipedHeadwear->render(f5);
		renderPopMatrix();
	}
	else
	{
		bipedHead->render(f5);
		bipedBody->render(f5);
		bipedRightArm->render(f5);
		bipedLeftArm->render(f5);
		bipedRightLeg->render(f5);
		bipedLeftLeg->render(f5);
		bipedHeadwear->render(f5);
	}
}

void ModelBiped::setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5)
{
	bipedHead->rotateAngleY = f3 / 57.295776f;
	bipedHead->rotateAngleX = f4 / 57.295776f;
	bipedHeadwear->rotateAngleY = bipedHead->rotateAngleY;
	bipedHeadwear->rotateAngleX = bipedHead->rotateAngleX;
	bipedRightArm->rotateAngleX = MathHelper::cos(f * 0.6662f + 3.1415927f) * 2.0f * f1 * 0.5f;
	bipedLeftArm->rotateAngleX = MathHelper::cos(f * 0.6662f) * 2.0f * f1 * 0.5f;
	bipedRightArm->rotateAngleZ = 0.0f;
	bipedLeftArm->rotateAngleZ = 0.0f;
	bipedRightLeg->rotateAngleX = MathHelper::cos(f * 0.6662f) * 1.4f * f1;
	bipedLeftLeg->rotateAngleX = MathHelper::cos(f * 0.6662f + 3.1415927f) * 1.4f * f1;
	bipedRightLeg->rotateAngleY = 0.0f;
	bipedLeftLeg->rotateAngleY = 0.0f;
	if (isRiding)
	{
		bipedRightArm->rotateAngleX += -0.6283185f;
		bipedLeftArm->rotateAngleX += -0.6283185f;
		bipedRightLeg->rotateAngleX = -1.2566371f;
		bipedLeftLeg->rotateAngleX = -1.2566371f;
		bipedRightLeg->rotateAngleY = 0.3141593f;
		bipedLeftLeg->rotateAngleY = -0.3141593f;
	}
	bipedRightArm->rotateAngleY = 0.0f;
	bipedLeftArm->rotateAngleY = 0.0f;
	if (heldItemLeft == 4)
	{
		// from Mojang 1.16.5 HumanoidModel.poseLeftArm ArmPose.BLOCK (shield raised).
		bipedLeftArm->rotateAngleX = bipedLeftArm->rotateAngleX * 0.5f - 0.9424779f;
		bipedLeftArm->rotateAngleY = 0.5235988f;
	}
	else if (heldItemLeft != 0)
	{
		bipedLeftArm->rotateAngleX = bipedLeftArm->rotateAngleX * 0.5f - 0.3141593f * static_cast<float>(heldItemLeft);
	}
	if (heldItemRight == 4)
	{
		// from Mojang 1.16.5 HumanoidModel.poseRightArm ArmPose.BLOCK (shield raised).
		bipedRightArm->rotateAngleX = bipedRightArm->rotateAngleX * 0.5f - 0.9424779f;
		bipedRightArm->rotateAngleY = -0.5235988f;
	}
	else if (heldItemRight != 0)
	{
		bipedRightArm->rotateAngleX = bipedRightArm->rotateAngleX * 0.5f - 0.3141593f * static_cast<float>(heldItemRight);
	}
	if (crossbowPose == 1)
	{
		// from Mojang 1.16.5 AnimationUtils.animateCrossbowCharge.
		ModelRenderer *mainArm = crossbowLeft ? bipedLeftArm : bipedRightArm;
		ModelRenderer *offArm = crossbowLeft ? bipedRightArm : bipedLeftArm;
		const float side = crossbowLeft ? -1.0f : 1.0f;
		mainArm->rotateAngleY = -0.8f * side;
		mainArm->rotateAngleX = -0.97079635f;
		offArm->rotateAngleX = mainArm->rotateAngleX;
		const float t = crossbowCharge;
		offArm->rotateAngleY = (0.4f + t * (0.85f - 0.4f)) * side;
		offArm->rotateAngleX = offArm->rotateAngleX + t * (-1.5707964f - offArm->rotateAngleX);
	}
	else if (crossbowPose == 2)
	{
		// from Mojang 1.16.5 AnimationUtils.animateCrossbowHold.
		ModelRenderer *mainArm = crossbowLeft ? bipedLeftArm : bipedRightArm;
		ModelRenderer *offArm = crossbowLeft ? bipedRightArm : bipedLeftArm;
		const float side = crossbowLeft ? -1.0f : 1.0f;
		mainArm->rotateAngleY = -0.3f * side + bipedHead->rotateAngleY;
		offArm->rotateAngleY = 0.6f * side + bipedHead->rotateAngleY;
		mainArm->rotateAngleX = -1.5707964f + bipedHead->rotateAngleX + 0.1f;
		offArm->rotateAngleX = -1.5f + bipedHead->rotateAngleX;
	}
	if (onGround > -9990.0f)
	{
		float f6 = onGround;
		bipedBody->rotateAngleY = MathHelper::sin(MathHelper::sqrt_float(f6) * 3.1415927f * 2.0f) * 0.2f;
		bipedRightArm->rotationPointZ = MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
		bipedRightArm->rotationPointX = -MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
		bipedLeftArm->rotationPointZ = -MathHelper::sin(bipedBody->rotateAngleY) * 5.0f;
		bipedLeftArm->rotationPointX = MathHelper::cos(bipedBody->rotateAngleY) * 5.0f;
		bipedRightArm->rotateAngleY += bipedBody->rotateAngleY;
		bipedLeftArm->rotateAngleY += bipedBody->rotateAngleY;
		bipedLeftArm->rotateAngleX += bipedBody->rotateAngleY;
		f6 = 1.0f - onGround;
		f6 *= f6;
		f6 *= f6;
		f6 = 1.0f - f6;
		float f7 = MathHelper::sin(f6 * 3.1415927f);
		float f8 = MathHelper::sin(onGround * 3.1415927f) * -(bipedHead->rotateAngleX - 0.7f) * 0.75f;
		bipedRightArm->rotateAngleX -= f7 * 1.2f + f8;
		bipedRightArm->rotateAngleY += bipedBody->rotateAngleY * 2.0f;
		bipedRightArm->rotateAngleZ = MathHelper::sin(onGround * 3.1415927f) * -0.4f;
	}
	if (isSneak)
	{
		bipedBody->rotateAngleX = 0.5f;
		bipedRightLeg->rotateAngleX -= 0.0f;
		bipedLeftLeg->rotateAngleX -= 0.0f;
		bipedRightArm->rotateAngleX += 0.4f;
		bipedLeftArm->rotateAngleX += 0.4f;
		bipedRightLeg->rotationPointZ = 4.0f;
		bipedLeftLeg->rotationPointZ = 4.0f;
		bipedRightLeg->rotationPointY = 9.0f;
		bipedLeftLeg->rotationPointY = 9.0f;
		bipedHead->rotationPointY = 1.0f;
	}
	else
	{
		bipedBody->rotateAngleX = 0.0f;
		bipedRightLeg->rotationPointZ = 0.0f;
		bipedLeftLeg->rotationPointZ = 0.0f;
		bipedRightLeg->rotationPointY = 12.0f;
		bipedLeftLeg->rotationPointY = 12.0f;
		bipedHead->rotationPointY = 0.0f;
	}
	bipedRightArm->rotateAngleZ += MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
	bipedLeftArm->rotateAngleZ -= MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
	bipedRightArm->rotateAngleX += MathHelper::sin(f2 * 0.067f) * 0.05f;
	bipedLeftArm->rotateAngleX -= MathHelper::sin(f2 * 0.067f) * 0.05f;
	if (aimedBow || aimedBowLeft)
	{
		const float bowYawOffset = 0.0f;
		const float bowPitchOffset = 0.0f;
		bipedRightArm->rotateAngleZ = 0.0f;
		bipedLeftArm->rotateAngleZ = 0.0f;
		if (aimedBowLeft)
		{
			// from Mojang 1.16.5 HumanoidModel.poseLeftArm BOW_AND_ARROW.
			bipedRightArm->rotateAngleY = -0.1f + bipedHead->rotateAngleY - 0.4f;
			bipedLeftArm->rotateAngleY = 0.1f + bipedHead->rotateAngleY;
		}
		else
		{
			bipedRightArm->rotateAngleY = -(0.1f - bowYawOffset * 0.6f) + bipedHead->rotateAngleY;
			bipedLeftArm->rotateAngleY = 0.1f - bowYawOffset * 0.6f + bipedHead->rotateAngleY + 0.4f;
		}
		bipedRightArm->rotateAngleX = -1.5707964f + bipedHead->rotateAngleX;
		bipedLeftArm->rotateAngleX = -1.5707964f + bipedHead->rotateAngleX;
		bipedRightArm->rotateAngleX -= bowYawOffset * 1.2f - bowPitchOffset * 0.4f;
		bipedLeftArm->rotateAngleX -= bowYawOffset * 1.2f - bowPitchOffset * 0.4f;
		bipedRightArm->rotateAngleZ += MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
		bipedLeftArm->rotateAngleZ -= MathHelper::cos(f2 * 0.09f) * 0.05f + 0.05f;
		bipedRightArm->rotateAngleX += MathHelper::sin(f2 * 0.067f) * 0.05f;
		bipedLeftArm->rotateAngleX -= MathHelper::sin(f2 * 0.067f) * 0.05f;
	}
}

void ModelBiped::renderEars(float f)
{
	bipedEars->rotateAngleY = bipedHead->rotateAngleY;
	bipedEars->rotateAngleX = bipedHead->rotateAngleX;
	bipedEars->rotationPointX = 0.0f;
	bipedEars->rotationPointY = 0.0f;
	bipedEars->render(f);
}

void ModelBiped::renderCloak(float f)
{
	bipedCloak->render(f);
}
