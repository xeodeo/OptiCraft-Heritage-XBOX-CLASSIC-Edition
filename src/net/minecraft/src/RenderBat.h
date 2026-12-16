#pragma once

#include "RenderLiving.h"

// net.minecraft.src.RenderBat
class RenderBat : public RenderLiving
{
public:
	RenderBat();

protected:
	void preRenderCallback(EntityLivingBase *entityLiving, float f) override;
	void rotateCorpse(EntityLivingBase *entityLiving, float f, float f1, float f2) override;
};
