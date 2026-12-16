#include "RenderZombie.h"

#include <cmath>
#include "EntityPigZombie.h"
#include "EntityZombie.h"
#include "ModelZombie.h"
#include "ModelZombieVillager.h"

RenderZombie::RenderZombie()
	: RenderBiped(new ModelZombie(), 0.5f, nullptr, nullptr)
{
	zombieModel = static_cast<ModelZombie *>(mainModel);
	zombieVillagerModel = new ModelZombieVillager();
	zombieArmorChestplate = new ModelZombie(1.0f, true);
	zombieArmorLegs = new ModelZombie(0.5f, true);
	villagerArmorChestplate = new ModelZombieVillager(1.0f, 0.0f, true);
	villagerArmorLegs = new ModelZombieVillager(0.5f, 0.0f, true);
	modelArmorChestplate = zombieArmorChestplate;
	modelArmor = zombieArmorLegs;
}

RenderZombie::~RenderZombie()
{
	mainModel = nullptr;
	modelArmorChestplate = nullptr;
	modelArmor = nullptr;
	renderPassModel = nullptr;
	delete zombieModel;
	delete zombieVillagerModel;
	delete zombieArmorChestplate;
	delete zombieArmorLegs;
	delete villagerArmorChestplate;
	delete villagerArmorLegs;
}

void RenderZombie::setupZombieModel(EntityZombie *zombie)
{
	if (zombie != nullptr && zombie->isVillager() && dynamic_cast<EntityPigZombie *>(zombie) == nullptr)
	{
		mainModel = zombieVillagerModel;
		modelArmorChestplate = villagerArmorChestplate;
		modelArmor = villagerArmorLegs;
	}
	else
	{
		mainModel = zombieModel;
		modelArmorChestplate = zombieArmorChestplate;
		modelArmor = zombieArmorLegs;
	}
	modelBipedMain = static_cast<ModelBiped *>(mainModel);
}

int RenderZombie::shouldRenderPass(EntityLivingBase *entityLiving, int pass, float partialTick)
{
	setupZombieModel(dynamic_cast<EntityZombie *>(entityLiving));
	return RenderBiped::shouldRenderPass(entityLiving, pass, partialTick);
}

void RenderZombie::doRenderLiving(EntityLivingBase *entityLiving, double d, double d1, double d2, float f, float f1)
{
	setupZombieModel(dynamic_cast<EntityZombie *>(entityLiving));
	RenderBiped::doRenderLiving(entityLiving, d, d1, d2, f, f1);
}

void RenderZombie::renderEquippedItems(EntityLivingBase *entityLiving, float f)
{
	setupZombieModel(dynamic_cast<EntityZombie *>(entityLiving));
	RenderBiped::renderEquippedItems(entityLiving, f);
}

void RenderZombie::rotateCorpse(EntityLivingBase *entityLiving, float f, float f1, float f2)
{
	EntityZombie *zombie = dynamic_cast<EntityZombie *>(entityLiving);
	if (zombie != nullptr && zombie->isConverting())
	{
		f1 += static_cast<float>(std::cos(static_cast<double>(zombie->ticksExisted) * 3.25) * 3.141592653589793 * 0.25);
	}
	RenderBiped::rotateCorpse(entityLiving, f, f1, f2);
}
