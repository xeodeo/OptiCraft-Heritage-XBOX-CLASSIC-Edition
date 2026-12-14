#pragma once

#include "ModelBiped.h"

// net.minecraft.src.ModelZombie
class ModelZombie : public ModelBiped
{
public:
	ModelZombie();
	// Java 1.5.2 ModelZombie.java:6 - armor layer constructor (64x32 armor sheet when isArmor is true).
	ModelZombie(float scale, bool isArmor);

	void setRotationAngles(float f, float f1, float f2, float f3, float f4, float f5) override;
};
