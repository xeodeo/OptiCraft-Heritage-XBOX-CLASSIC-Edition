#include "RenderVillager.h"

#include "EntityVillager.h"
#include "ModelVillager.h"
#include "RenderEngine.h"
#include "RenderManager.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"

RenderVillager::RenderVillager() : RenderLiving(new ModelVillager(0.0f), 0.5f)
{
    villagerModel = static_cast<ModelVillager*>(mainModel);
}

void RenderVillager::renderVillager(EntityVillager* villager, double x, double y, double z, float yaw, float partialTick)
{
    RenderLiving::doRenderLiving(villager, x, y, z, yaw, partialTick);
}

void RenderVillager::renderModel(EntityLiving* entity, float f, float f1, float f2, float f3, float f4, float f5)
{
#if !PLATFORM_OPTIFINE_RANDOM_MOBS
    if (entity != nullptr && entity->skinUrl.empty() &&
        renderManager != nullptr && renderManager->renderEngine != nullptr)
    {
        static const std::string kFarmerTex("/mob/villager/farmer.png");
        static const std::string kLibrarianTex("/mob/villager/librarian.png");
        static const std::string kPriestTex("/mob/villager/priest.png");
        static const std::string kSmithTex("/mob/villager/smith.png");
        static const std::string kButcherTex("/mob/villager/butcher.png");
        static const std::string kDefaultTex("/mob/villager/villager.png");

        EntityVillager *villager = static_cast<EntityVillager *>(entity);
        const std::string *texPath = &kDefaultTex;
        switch (villager->getProfession())
        {
        case 0: texPath = &kFarmerTex; break;
        case 1: texPath = &kLibrarianTex; break;
        case 2: texPath = &kPriestTex; break;
        case 3: texPath = &kSmithTex; break;
        case 4: texPath = &kButcherTex; break;
        default: break;
        }
        renderManager->renderEngine->bindTexture(renderManager->renderEngine->getTexture(*texPath));
        if (!entity->isInvisible())
            mainModel->render(entity, f, f1, f2, f3, f4, f5);
        else
            mainModel->setRotationAngles(f, f1, f2, f3, f4, f5);
        return;
    }
#endif
    RenderLiving::renderModel(entity, f, f1, f2, f3, f4, f5);
}

void RenderVillager::preRenderCallback(EntityLiving* entity, float partialTick)
{
    EntityVillager* villager = static_cast<EntityVillager*>(entity);
    float scale = 15.0f / 16.0f;
    if (villager->getGrowingAge() < 0)
    {
        scale *= 0.5f;
        shadowSize = 0.25f;
    }
    else
    {
        shadowSize = 0.5f;
    }
    renderScale(scale, scale, scale);
}

int RenderVillager::shouldRenderPass(EntityLiving* entity, int pass, float partialTick)
{
    return -1;
}

void RenderVillager::renderEquippedItems(EntityLiving* entity, float partialTick)
{
    RenderLiving::renderEquippedItems(entity, partialTick);
}

void RenderVillager::passSpecialRender(EntityLiving* entity, double x, double y, double z)
{
}

void RenderVillager::doRenderLiving(EntityLiving* entity, double x, double y, double z, float yaw, float partialTick)
{
    renderVillager(static_cast<EntityVillager*>(entity), x, y, z, yaw, partialTick);
}

void RenderVillager::doRender(Entity* entity, double x, double y, double z, float yaw, float partialTick)
{
    renderVillager(static_cast<EntityVillager*>(entity), x, y, z, yaw, partialTick);
}
