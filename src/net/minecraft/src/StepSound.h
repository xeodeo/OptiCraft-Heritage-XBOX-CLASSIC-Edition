#pragma once

#include "java/Type.h"
#include "java/String.h"

// net.minecraft.src.StepSound
class StepSound
{
public:
	StepSound(const jstring &s, float f, float f1);
	virtual ~StepSound() = default;

	virtual float getVolume();
	virtual float getPitch();
	virtual jstring getStepSound();
	virtual jstring getBreakSound();
	virtual jstring getPlaceSound();
	// Mojang 1.16.5 SoundType has separate hit (digging) and fall sounds; 1.5.2
	// plays the step sound for both, which is what these return here.
	virtual jstring getHitSound();
	virtual jstring getFallSound();

	// Compatibility alias for older OptiCraft callers.
	virtual jstring stepSoundDir();

	const jstring motionZ;
	const float motionY;
	const float rotationYaw;
};

// from Mojang 1.16.5 SoundType: one 1.16.5 sound event per use (see
// SoundEvents1165), for the NewFeatures blocks (LANTERN, CHAIN, LODESTONE...).
class StepSound1165 : public StepSound
{
public:
	// prefix "block.lantern" gives block.lantern.break/.step/.place/.hit/.fall.
	StepSound1165(const jstring &prefix, float volume, float pitch);
	jstring getStepSound() override;
	jstring getBreakSound() override;
	jstring getPlaceSound() override;
	jstring getHitSound() override;
	jstring getFallSound() override;
};

class StepSoundAnvil : public StepSound
{
public:
	StepSoundAnvil(const jstring &s, float f, float f1);
	jstring getBreakSound() override;
	jstring getPlaceSound() override;
};
