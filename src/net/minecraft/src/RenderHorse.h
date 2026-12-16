#pragma once

#include <string>
#include <vector>

#include "RenderLiving.h"
#include "java/Type.h"

class EntityLivingBase;
class IHorse;
class ModelBase;
class RenderEngine;

// net.minecraft.src.RenderHorse (Java 1.6.4).
//
// Horses are drawn with a layered texture: coat + white markings + armour,
// composed in memory (Java LayeredTexture). Java keeps one per combination
// (field_110852_a, keyed by EntityHorse.getHorseTexture()); here too, and never
// one per horse. On a 64 MB console the set is also capped (kMaxLayered /
// kLayeredBudgetBytes, least recently used out), because every composed texture
// costs its RGBA twice: the texture and the copy RenderEngine keeps to re-upload
// it when the texture pack changes.
//
// Registration (part B, buzon-xbox 204): in RenderManager.cpp, next to the pig,
//   entityRenderMap[std::type_index(typeid(EntityHorse))] = new RenderHorse(new ModelHorse(), 0.75f);
// (Java 1.6.4 RenderManager: new RenderHorse(new ModelHorse(), 0.75F)).
class RenderHorse : public RenderLiving
{
public:
    RenderHorse(ModelBase *model, float shadowSize);
    ~RenderHorse() override;

    // Java 1.6.4 EntityHorse.setHorseTexturePaths: the cache key
    // (getHorseTexture, e.g. "horse/hwhwo_dio") and the three layer paths
    // (getVariantTexturePaths; empty = no layer) in this port's texture paths
    // (/mob/horse/...). Public so EntityHorse (part B) can give the same answers.
    static std::string horseTextureKey(int type, int variant, int armor);
    static void horseTextureLayers(int type, int variant, int armor, std::string layers[3]);
    // The single-PNG texture of the types Java does not layer (donkey, mule,
    // zombie, skeleton without armour) and the white horse fallback.
    static const char *plainTexture(int type);

    // Frees every composed texture (also done when the texture pack changes).
    void clearLayeredTextures();

protected:
    // Java func_110847_a: donkeys are drawn at 0.87, mules at 0.92.
    void preRenderCallback(EntityLivingBase *entityliving, float partialTicks) override;
    // Java func_110846_a + func_110849_a: bind the horse texture, then draw.
    void renderModel(EntityLivingBase *entityliving, float f, float f1, float f2, float f3, float f4, float f5) override;

private:
    struct LayeredEntry
    {
        std::string key;
        int_t texture;
        std::size_t bytes;
        long_t lastUseMs;
    };

    void bindHorseTexture(IHorse *horse);
    int_t getLayeredTexture(RenderEngine *engine, IHorse *horse);
    int_t composeLayers(RenderEngine *engine, const std::string layers[3], std::size_t &bytes);
    bool makeRoom(RenderEngine *engine, std::size_t bytes, long_t now);

    std::vector<LayeredEntry> layered;
    std::size_t layeredBytes;
    const void *layeredPack; // texture pack the cache was built from
};
