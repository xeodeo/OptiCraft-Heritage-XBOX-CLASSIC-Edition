#include "StepSound.h"

StepSound::StepSound(const jstring &s, float f, float f1) :
	motionZ(s),
	motionY(f),
	rotationYaw(f1)
{
}

float StepSound::getVolume()
{
	return motionY;
}

float StepSound::getPitch()
{
	return rotationYaw;
}

jstring StepSound::getStepSound()
{
	return "step." + motionZ;
}

jstring StepSound::getBreakSound()
{
	return "step." + motionZ;
}

jstring StepSound::stepSoundDir()
{
	return getStepSound();
}

jstring StepSound::getPlaceSound()
{
	return getStepSound();
}

jstring StepSound::getHitSound()
{
	return getStepSound();
}

jstring StepSound::getFallSound()
{
	return getStepSound();
}

StepSound1165::StepSound1165(const jstring &prefix, float volume, float pitch) :
	StepSound(prefix, volume, pitch)
{
}

jstring StepSound1165::getStepSound()
{
	return motionZ + ".step";
}

jstring StepSound1165::getBreakSound()
{
	return motionZ + ".break";
}

jstring StepSound1165::getPlaceSound()
{
	return motionZ + ".place";
}

jstring StepSound1165::getHitSound()
{
	return motionZ + ".hit";
}

jstring StepSound1165::getFallSound()
{
	return motionZ + ".fall";
}

StepSoundAnvil::StepSoundAnvil(const jstring &s, float f, float f1) :
	StepSound(s, f, f1)
{
}

jstring StepSoundAnvil::getBreakSound()
{
	return "dig.stone";
}

jstring StepSoundAnvil::getPlaceSound()
{
	return "random.anvil_land";
}
