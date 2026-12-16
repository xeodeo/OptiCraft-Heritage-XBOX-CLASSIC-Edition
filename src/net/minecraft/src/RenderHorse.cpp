#include "RenderHorse.h"

#include <algorithm>
#include <cstring>
#include <memory>

#include "Entity.h"
#include "EntityLivingBase.h"
#include "IHorse.h"
#include "Minecraft.h"
#include "ModelBase.h"
#include "RenderEngine.h"
#include "RenderManager.h"
#include "TexturePackList.h"
#include "java/BufferedImage.h"
#include "java/System.h"
#include "platform/RenderAPI.h"

namespace
{
// Java 1.6.4 EntityHorse texture tables. The PNGs are the ones of
// assets/minecraft/textures/entity/horse/, kept with their 1.6.4 names under
// the 1.5.2-style /mob/ folder (scripts/port164/add_horse_assets.py).
const char *const kHorseTextures[] = {
    "/mob/horse/horse_white.png",
    "/mob/horse/horse_creamy.png",
    "/mob/horse/horse_chestnut.png",
    "/mob/horse/horse_brown.png",
    "/mob/horse/horse_black.png",
    "/mob/horse/horse_gray.png",
    "/mob/horse/horse_darkbrown.png",
};
const char *const kHorseTextureKeys[] = {"hwh", "hcr", "hch", "hbr", "hbl", "hgr", "hdb"};
const char *const kMarkingTextures[] = {
    nullptr,
    "/mob/horse/horse_markings_white.png",
    "/mob/horse/horse_markings_whitefield.png",
    "/mob/horse/horse_markings_whitedots.png",
    "/mob/horse/horse_markings_blackdots.png",
};
const char *const kMarkingKeys[] = {"", "wo_", "wmo", "wdo", "bdo"};
const char *const kArmorTextures[] = {
    nullptr,
    "/mob/horse/armor/horse_armor_iron.png",
    "/mob/horse/armor/horse_armor_gold.png",
    "/mob/horse/armor/horse_armor_diamond.png",
};
const char *const kArmorKeys[] = {"", "meo", "goo", "dio"};

// Not in Java (it keeps every combination): the cap of composed textures.
// 12 x 128x128 x RGBA x 2 copies = 1.5 MB. A herd shares its coat (Java 1.6.4
// EntityHorseGroupData), so this is plenty; bigger pack textures just keep fewer.
constexpr std::size_t kMaxLayered = 12;
constexpr std::size_t kLayeredBudgetBytes = 1536u * 1024u;
// An entry drawn this recently is still on screen: rather than delete and
// rebuild textures every frame, a horse that does not fit is drawn with its
// plain coat for now (no markings/armour) until one frees up.
constexpr long_t kInUseMs = 2000;

int clampIndex(int value, int count)
{
    return value >= 0 && value < count ? value : 0;
}

// Java LayeredTexture draws each layer with Graphics.drawImage over the first:
// plain "source over" alpha blending. A layer of another size (a texture pack
// mixing resolutions) is stretched to the base; Java would draw it at 1:1.
void blendOver(std::vector<int_t> &dst, int_t dw, int_t dh, const std::vector<int_t> &src, int_t sw, int_t sh)
{
    for (int_t y = 0; y < dh; ++y)
    {
        const int_t sy = static_cast<int_t>(static_cast<long long>(y) * sh / dh);
        for (int_t x = 0; x < dw; ++x)
        {
            const int_t sx = static_cast<int_t>(static_cast<long long>(x) * sw / dw);
            const unsigned int s = static_cast<unsigned int>(src[static_cast<std::size_t>(sy) * sw + sx]);
            const unsigned int sa = s >> 24;
            if (sa == 0)
                continue;
            unsigned int &d = reinterpret_cast<unsigned int &>(dst[static_cast<std::size_t>(y) * dw + x]);
            if (sa == 255)
            {
                d = s;
                continue;
            }
            const unsigned int da = d >> 24;
            const unsigned int inv = 255 - sa;
            const unsigned int outA = sa + (da * inv + 127) / 255;
            unsigned int out = outA << 24;
            for (int shift = 0; shift <= 16; shift += 8)
            {
                const unsigned int sc = (s >> shift) & 0xFF;
                const unsigned int dc = (d >> shift) & 0xFF;
                // Colours weighted by their alpha, then un-premultiplied.
                const unsigned int num = sc * sa * 255 + dc * da * inv;
                const unsigned int c = outA != 0 ? num / (outA * 255) : 0;
                out |= std::min(c, 255u) << shift;
            }
            d = out;
        }
    }
}

bool readLayer(RenderEngine *engine, const std::string &path, std::vector<int_t> &pixels, int_t &w, int_t &h)
{
    // The selected pack first; a pack without horse textures (every pre-1.6 one)
    // falls back to the game's own.
    if (engine->readTextureImageDataWithSize(path, pixels, w, h) && w > 0 && h > 0)
        return true;
    return engine->readDefaultTextureImageDataWithSize(path, pixels, w, h) && w > 0 && h > 0;
}
}

RenderHorse::RenderHorse(ModelBase *model, float shadowSize)
    : RenderLiving(model, shadowSize),
      layeredBytes(0),
      layeredPack(nullptr)
{
}

RenderHorse::~RenderHorse()
{
    // Renderers are deleted at shutdown, when the RenderEngine may already be
    // gone; the textures die with the device then, only forget them.
    layered.clear();
    layeredBytes = 0;
}

std::string RenderHorse::horseTextureKey(int type, int variant, int armor)
{
    std::string key = "horse/";
    if (type == 0)
    {
        key += kHorseTextureKeys[clampIndex(variant & 0xFF, 7)];
        key += kMarkingKeys[clampIndex((variant & 0xFF00) >> 8, 5)];
    }
    else
    {
        key += "_" + std::to_string(type) + "_";
    }
    key += kArmorKeys[clampIndex(armor, 4)];
    return key;
}

void RenderHorse::horseTextureLayers(int type, int variant, int armor, std::string layers[3])
{
    layers[0].clear();
    layers[1].clear();
    layers[2].clear();
    if (type == 0)
    {
        layers[0] = kHorseTextures[clampIndex(variant & 0xFF, 7)];
        const char *marking = kMarkingTextures[clampIndex((variant & 0xFF00) >> 8, 5)];
        if (marking != nullptr)
            layers[1] = marking;
    }
    else
    {
        // Java leaves "" here (only horses wear armour, so it never happens);
        // the type's own PNG is a safer base than a failed texture.
        layers[0] = plainTexture(type);
    }
    const char *armorTexture = kArmorTextures[clampIndex(armor, 4)];
    if (armorTexture != nullptr)
        layers[2] = armorTexture;
}

const char *RenderHorse::plainTexture(int type)
{
    switch (type)
    {
    case 1: return "/mob/horse/donkey.png";
    case 2: return "/mob/horse/mule.png";
    case 3: return "/mob/horse/horse_zombie.png";
    case 4: return "/mob/horse/horse_skeleton.png";
    default: return "/mob/horse/horse_white.png";
    }
}

void RenderHorse::preRenderCallback(EntityLivingBase *entityliving, float partialTicks)
{
    IHorse *horse = IHorse::from(entityliving);
    float scale = 1.0f;
    const int type = horse != nullptr ? horse->getHorseType() : 0;
    if (type == 1)
        scale *= 0.87f;
    else if (type == 2)
        scale *= 0.92f;
    renderScale(scale, scale, scale);
    RenderLiving::preRenderCallback(entityliving, partialTicks);
}

void RenderHorse::renderModel(EntityLivingBase *entityliving, float f, float f1, float f2, float f3, float f4, float f5)
{
    if (entityliving->isInvisible())
    {
        mainModel->setRotationAngles(f, f1, f2, f3, f4, f5);
        return;
    }
    bindHorseTexture(IHorse::from(entityliving));
    mainModel->render(entityliving, f, f1, f2, f3, f4, f5);
}

void RenderHorse::bindHorseTexture(IHorse *horse)
{
    if (horse == nullptr || !horse->func_110239_cn())
    {
        loadTexture(plainTexture(horse != nullptr ? horse->getHorseType() : 0));
        return;
    }

    RenderEngine *engine = renderManager != nullptr ? renderManager->renderEngine : nullptr;
    const int_t texture = engine != nullptr ? getLayeredTexture(engine, horse) : -1;
    if (texture >= 0)
    {
        engine->bindTexture(texture);
        return;
    }
    // No room in the cache right now, or the layers could not be read: the coat alone.
    std::string layers[3];
    horseTextureLayers(horse->getHorseType(), horse->getHorseVariant(), 0, layers);
    loadTexture(layers[0]);
}

int_t RenderHorse::getLayeredTexture(RenderEngine *engine, IHorse *horse)
{
    // A texture pack change makes every composed texture stale.
    Minecraft *mc = Minecraft::getMinecraft();
    const void *pack = mc != nullptr && mc->texturePackList != nullptr
        ? static_cast<const void *>(mc->texturePackList->getSelectedTexturePack()) : nullptr;
    if (pack != layeredPack)
    {
        clearLayeredTextures();
        layeredPack = pack;
    }

    const int type = horse->getHorseType();
    const int variant = horse->getHorseVariant();
    const int armor = horse->func_110241_cb();
    const std::string key = horseTextureKey(type, variant, armor);
    const long_t now = System::currentTimeMillis();
    for (LayeredEntry &entry : layered)
    {
        if (entry.key == key)
        {
            entry.lastUseMs = now;
            return entry.texture;
        }
    }

    std::string layers[3];
    horseTextureLayers(type, variant, armor, layers);
    // Size of the base layer decides the cost; check room before composing.
    std::size_t bytes = 0;
    if (!makeRoom(engine, 0, now))
        return -1;
    const int_t texture = composeLayers(engine, layers, bytes);
    if (texture < 0)
        return -1;
    layered.push_back({key, texture, bytes, now});
    layeredBytes += bytes;
    // Over budget after adding (a big pack texture): drop the oldest others.
    while (layeredBytes > kLayeredBudgetBytes && layered.size() > 1)
    {
        auto oldest = std::min_element(layered.begin(), layered.end() - 1,
            [](const LayeredEntry &a, const LayeredEntry &b) { return a.lastUseMs < b.lastUseMs; });
        if (now - oldest->lastUseMs < kInUseMs)
            break;
        engine->deleteTexture(oldest->texture);
        layeredBytes -= oldest->bytes;
        layered.erase(oldest);
    }
    return texture;
}

bool RenderHorse::makeRoom(RenderEngine *engine, std::size_t bytes, long_t now)
{
    while (!layered.empty() && (layered.size() >= kMaxLayered || layeredBytes + bytes > kLayeredBudgetBytes))
    {
        auto oldest = std::min_element(layered.begin(), layered.end(),
            [](const LayeredEntry &a, const LayeredEntry &b) { return a.lastUseMs < b.lastUseMs; });
        if (now - oldest->lastUseMs < kInUseMs)
            return false;
        engine->deleteTexture(oldest->texture);
        layeredBytes -= oldest->bytes;
        layered.erase(oldest);
    }
    return true;
}

int_t RenderHorse::composeLayers(RenderEngine *engine, const std::string layers[3], std::size_t &bytes)
{
    std::vector<int_t> image;
    int_t width = 0;
    int_t height = 0;
    for (int i = 0; i < 3; ++i)
    {
        if (layers[i].empty())
            continue;
        std::vector<int_t> pixels;
        int_t w = 0;
        int_t h = 0;
        if (!readLayer(engine, layers[i], pixels, w, h))
            continue;
        if (image.empty())
        {
            image.swap(pixels);
            width = w;
            height = h;
        }
        else
        {
            blendOver(image, width, height, pixels, w, h);
        }
    }
    if (image.empty())
        return -1;

    std::size_t byteCount = 0;
    try
    {
        byteCount = BufferedImage::checkedRgbaByteCount(width, height);
    }
    catch (...)
    {
        return -1;
    }
    std::unique_ptr<unsigned char[]> rgba(new unsigned char[byteCount]);
    for (std::size_t i = 0; i < image.size(); ++i)
    {
        const unsigned int argb = static_cast<unsigned int>(image[i]);
        rgba[i * 4 + 0] = static_cast<unsigned char>((argb >> 16) & 0xFF);
        rgba[i * 4 + 1] = static_cast<unsigned char>((argb >> 8) & 0xFF);
        rgba[i * 4 + 2] = static_cast<unsigned char>(argb & 0xFF);
        rgba[i * 4 + 3] = static_cast<unsigned char>((argb >> 24) & 0xFF);
    }
    BufferedImage composed(width, height, std::move(rgba));
    // Texture + the copy allocateAndSetupTexture keeps for re-uploads.
    bytes = byteCount * 2;
    return engine->allocateAndSetupTexture(&composed);
}

void RenderHorse::clearLayeredTextures()
{
    RenderEngine *engine = renderManager != nullptr ? renderManager->renderEngine : nullptr;
    if (engine != nullptr)
    {
        for (const LayeredEntry &entry : layered)
            engine->deleteTexture(entry.texture);
    }
    layered.clear();
    layeredBytes = 0;
}
