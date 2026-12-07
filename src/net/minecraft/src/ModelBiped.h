#pragma once

#include "ModelBase.h"

class ModelRenderer;

// net.minecraft.src.ModelBiped
class ModelBiped : public ModelBase
{
public:
	ModelBiped();
	~ModelBiped() override;
	ModelBiped(float f);
	ModelBiped(float f, float f1);
	ModelBiped(float f, float f1, int textureWidth, int textureHeight);

	void render(float f, float f1, float f2, float f3, float f4, float f5) override;
	void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;
	void renderEars(float f);
	void renderCloak(float f);

	ModelRenderer *bipedHead;
	ModelRenderer *bipedHeadwear;
	ModelRenderer *bipedBody;
	ModelRenderer *bipedRightArm;
	ModelRenderer *bipedLeftArm;
	ModelRenderer *bipedRightLeg;
	ModelRenderer *bipedLeftLeg;
	ModelRenderer *bipedEars;
	ModelRenderer *bipedCloak;
	int heldItemLeft;
	int heldItemRight;
	bool isSneak;
	bool aimedBow;
	// from Mojang 1.16.5 HumanoidModel.ArmPose: bow aimed with left (offhand) arm,
	// and CROSSBOW_CHARGE (1) / CROSSBOW_HOLD (2) with optional left-arm flag.
	// heldItemLeft/Right == 4 is 1.16.5 shield ArmPose.BLOCK (with +/-30 deg Y).
	bool aimedBowLeft = false;
	int crossbowPose = 0;
	bool crossbowLeft = false;
	float crossbowCharge = 0.0f;
};
