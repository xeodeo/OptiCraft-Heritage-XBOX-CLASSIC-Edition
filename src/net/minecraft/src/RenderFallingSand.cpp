#include "RenderFallingSand.h"
#include "EntityFallingSand.h"
#include "Block.h"
#include "Blocks164.h"
#include "BlockAnvil.h"
#include "World.h"
#include "MathHelper.h"
#include "platform/RenderAPI.h"
#include "java/Arithmetic.h"

RenderFallingSand::RenderFallingSand() {
    shadowSize = 0.5f;
}

void RenderFallingSand::doRenderFallingSand(EntityFallingSand* entityfallingsand, double d, double d1, double d2, float f, float f1) {
    (void)f;
    (void)f1;
    renderPushMatrix();
    renderTranslate((float)d, (float)d1, (float)d2);
    Block* block = Block::blocksList[entityfallingsand->blockID];
    // Red sand (1.7.10 sand metadata 1) falls with its /blocks164.png picture.
    loadTexture(Blocks164::usesAtlasFor(block, entityfallingsand->metadata) ? Blocks164::ATLAS_FILE : "/terrain.png");
    World* world = entityfallingsand->worldObj;
    const int_t blockX = MathHelper::floor_double(entityfallingsand->posX);
    const int_t blockY = MathHelper::floor_double(entityfallingsand->posY);
    const int_t blockZ = MathHelper::floor_double(entityfallingsand->posZ);
    renderDisable(RenderCapability::Lighting);
    if (block != nullptr && block->getRenderType() == 35)
    {
        renderBlocks->blockAccess = world;
        Tessellator* tessellator = &Tessellator::instance;
        tessellator->startDrawingQuads();
        tessellator->setTranslation(static_cast<float>(JavaArithmetic::intSub(0, blockX)) - 0.5f,
                                     static_cast<float>(JavaArithmetic::intSub(0, blockY)) - 0.5f,
                                     static_cast<float>(JavaArithmetic::intSub(0, blockZ)) - 0.5f);
        renderBlocks->renderBlockAnvilMetadata(dynamic_cast<BlockAnvil*>(block), blockX, blockY, blockZ, entityfallingsand->metadata);
        tessellator->setTranslation(0.0, 0.0, 0.0);
        tessellator->draw();
    }
    else if (block == Block::dragonEgg)
    {
        renderBlocks->blockAccess = world;
        Tessellator* tessellator = &Tessellator::instance;
        tessellator->startDrawingQuads();
        tessellator->setTranslation(static_cast<float>(JavaArithmetic::intSub(0, blockX)) - 0.5f,
                                     static_cast<float>(JavaArithmetic::intSub(0, blockY)) - 0.5f,
                                     static_cast<float>(JavaArithmetic::intSub(0, blockZ)) - 0.5f);
        renderBlocks->renderBlockByRenderType(block, blockX, blockY, blockZ);
        tessellator->setTranslation(0.0, 0.0, 0.0);
        tessellator->draw();
    }
    else
    {
        renderBlocks->renderBlockFallingSand(block, world, blockX, blockY, blockZ, entityfallingsand->metadata);
    }
    renderEnable(RenderCapability::Lighting);
    renderPopMatrix();
}

void RenderFallingSand::doRender(Entity* entity, double d, double d1, double d2, float f, float f1) {
    doRenderFallingSand((EntityFallingSand*)entity, d, d1, d2, f, f1);
}
