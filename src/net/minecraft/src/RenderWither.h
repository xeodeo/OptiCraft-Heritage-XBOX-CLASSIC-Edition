#pragma once

#include "RenderLiving.h"

class EntityWither;

// net.minecraft.src.RenderWither
class RenderWither : public RenderLiving
{
public:
	RenderWither();

	void doRenderLiving(EntityLivingBase *entity, double x, double y, double z, float yaw, float partialTick) override;

protected:
	void preRenderCallback(EntityLivingBase *entity, float partialTick) override;
	int shouldRenderPass(EntityLivingBase *entity, int pass, float partialTick) override;
	int inheritRenderPass(EntityLivingBase *entity, int pass, float partialTick) override;
};
