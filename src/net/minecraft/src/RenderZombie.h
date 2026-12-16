#pragma once

#include "RenderBiped.h"

class ModelZombie;
class ModelZombieVillager;
class EntityZombie;

// net.minecraft.src.RenderZombie
class RenderZombie : public RenderBiped
{
public:
	RenderZombie();
	~RenderZombie() override;

	void doRenderLiving(EntityLivingBase *entityLiving, double d, double d1, double d2, float f, float f1) override;

protected:
	int shouldRenderPass(EntityLivingBase *entityLiving, int pass, float partialTick) override;
	void rotateCorpse(EntityLivingBase *entityLiving, float f, float f1, float f2) override;
	void renderEquippedItems(EntityLivingBase *entityLiving, float f) override;

private:
	void setupZombieModel(EntityZombie *zombie);

	ModelZombie *zombieModel;
	ModelZombieVillager *zombieVillagerModel;
	// Java 1.5.2 RenderZombie.java:6-9 - zombie & zombie-villager armor layers.
	ModelZombie *zombieArmorChestplate;
	ModelZombie *zombieArmorLegs;
	ModelZombieVillager *villagerArmorChestplate;
	ModelZombieVillager *villagerArmorLegs;
};
