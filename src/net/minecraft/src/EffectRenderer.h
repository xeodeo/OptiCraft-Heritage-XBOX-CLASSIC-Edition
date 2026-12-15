#pragma once

#include <memory>
#include <string>
#include <vector>

#include "java/Type.h"
#include "java/Random.h"

class Entity;
class EntityFX;
class EntityDiggingFX;
class RenderEngine;
class Tessellator;
class World;

// net.minecraft.src.EffectRenderer
class EffectRenderer
{
public:
    EffectRenderer(World *world, RenderEngine *renderengine);
    ~EffectRenderer();

    void addEffect(EntityFX *entityfx);
    void updateEffects();
    void renderParticles(Entity *entity, float_t f);
    void renderLitParticles(Entity *entity, float_t f);
    void clearEffects(World *world);
    void addBlockDestroyEffects(int_t i, int_t j, int_t k, int_t l, int_t i1);
    void addBlockHitEffects(int_t i, int_t j, int_t k, int_t l);
    int_t getLayerParticleCount(int_t layer) const;
    std::string getStatistics();

protected:
    World *worldObj;

private:
    // 7: NewFeatures item atlas (Mojang 1.16.5 soul particle, EntitySoulFX).
    // 8 = digging particles of the Java 1.6.4 blocks (/blocks164.png).
    static constexpr int_t kFxLayerCount = 9;
    std::vector<std::unique_ptr<EntityFX>> fxLayers[kFxLayerCount];
    int_t                    fxEvictCursor[kFxLayerCount];
    EntityFX                *currentlyUpdatingEffect;
    RenderEngine            *renderer;
    Random                   rand;
};
