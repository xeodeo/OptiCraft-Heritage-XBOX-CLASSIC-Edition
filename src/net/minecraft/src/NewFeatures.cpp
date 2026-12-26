#include "NewFeatures.h"
#include "Blocks164.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "Block.h"
#include "BlockFire.h"
#include "BlockVine.h"
#include "BlockSoulFire1165.h"
#include "CraftingManager.h"
#include "CreativeTabs.h"
#include "EnumArmorMaterial.h"
#include "EnumToolMaterial.h"
#include "FurnaceRecipes.h"
#include "GameResources.h"
#include "IRecipe.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemAxe.h"
#include "ItemBlock.h"
#include "ItemHoe.h"
#include "ItemPickaxe.h"
#include "ItemSpade.h"
#include "ItemSpear.h"
#include "ItemStack.h"
#include "ItemSword.h"
#include "Material.h"
#include "Minecraft.h"
#include "NewFeature1165Blocks.h"
#include "NewFeature1165Items.h"
#include "NewFeatureBed.h"
#include "NewFeatureBedItem.h"
#include "NewFeatureBlock.h"
#include "NewFeatureButton.h"
#include "NewFeatureCutout.h"
#include "NewFeatureFence.h"
#include "NewFeatureGlass.h"
#include "NewFeaturePlant.h"
#include "NewFeaturePressurePlate.h"
#include "NewFeatureSign.h"
#include "NewFeatureSignItem.h"
#include "NewFeatureSlab.h"
#include "NewFeatureSlabItem.h"
#include "NewFeatureTrapDoor.h"
#include "NewFeatureStairDisplay.h"
#include "NewFeatureStairDisplayItem.h"
#include "NewFeatureStairs.h"
#include "NewFeatureTintedGlass.h"
#include "NewFeaturesData.h"
#include "RenderEngine.h"
#include "World.h"
#include "WorldInfo.h"
#include "java/BufferedImage.h"
#include "java/File.h"
#include "platform/Log.h"
#include "protocol/PreFlatteningMappings.h"
#include "platform/PlatformTuning.h"
#include "platform/Storage.h"
#include "platform/storage/PakArchive.h"
#include "stb_image.h"
#if PLATFORM_PS2
#include "ps2/storage/assets/Ps2Assets.h"
#endif

// From erluza 997144c6: NewFeatures registry, remapped contiguously to 512..875
// (blocks) and 2300..2352 (items) for 1.5.2 -> 1.12.2 and ChocoCraft compatibility.
static_assert(kNewFeatureDefCount == NewFeatures::BLOCK_COUNT,
              "NewFeaturesData.h and NewFeatures::BLOCK_COUNT disagree: regenerate or fix the id layout");
static_assert(NewFeatures::LAST_BLOCK_ID < Block::BLOCK_REGISTRY_SIZE,
              "NewFeatures block ids must fit the console block registry");

namespace
{
std::vector<Block *> s_blocks;
bool s_registered = false;
bool s_itemsRegistered = false;
bool s_assetsAttempted = false;
bool s_assetsReady = false;
int s_textureId = -1;
int s_texture2Id = -1;
int s_soulFireTextureId = -1;
// assets/soul_fire_anim.png: 1.16.5 soul_fire_0.png and soul_fire_1.png (16x512,
// 32 frames each) side by side, RGBA. 64 KB kept for the animation.
std::vector<unsigned char> s_soulFireStrip;
constexpr int kSoulStripW = 32;
constexpr int kSoulStripH = 512;
int s_bedTextureId = -1;
int s_itemTextureId = -1;
// from Mojang 1.16.5 SpectralArrowRenderer: entity/projectiles/spectral_arrow.png.
int s_spectralArrowTextureId = -1;
int s_entityTextureIds[NewFeatures::ENTITY_TEXTURE_COUNT] = {-1, -1, -1, -1, -1, -1, -1, -1};
const char *const kEntityTextureKeys[NewFeatures::ENTITY_TEXTURE_COUNT] = {
    "hoglin", "zoglin", "piglin", "piglin_brute", "shield_base_nopattern",
    "strider", "strider_cold", "strider_saddle"
};
int s_signTextureIds[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
int s_armorTextureIds[4] = {-1, -1, -1, -1};
Item *s_bedSignItems[kNewFeatureItemDefCount] = {};
Item *s_craftItems[kNewFeatureCraftItemCount] = {};
const IRecipe *s_ironIngotFromNuggets = nullptr;
std::vector<const IRecipe *> s_newFeatureOnlyRecipes;
bool s_xrayBlock[Block::BLOCK_REGISTRY_SIZE] = {};
bool s_xrayTableBuilt = false;

const char *const kSignKeys[12] = {
    "acacia", "bamboo", "birch", "cherry", "crimson", "dark_oak",
    "jungle", "mangrove", "pale_oak", "poplar", "spruce", "warped",
};
const char *const kArmorKeys[4] = {"copper_1", "copper_2", "netherite_1", "netherite_2"};

// 1.6.4 (buzon-xbox 203): (javaId << 4 | meta) + 1 for each def that Java
// 1.6.4 now provides, 0 for the rest. Filled once by registerBlocks() on the
// main thread, read-only afterwards (chunk loader threads read it).
std::int16_t s_java164[kNewFeatureDefCount] = {};
int s_skippedFor164 = 0;

// Java 1.6.4 block that replaces a NewFeatures key, as (id << 4 | meta), or -1.
// Stained clay metadata is the wool colour order (BlockColored, 0 = white).
int java164ForKey(const char *key)
{
    // Java 1.7.10 (buzon-xbox 227): the blocks it made vanilla. Stairs keep
    // their saved facing (remapSectionToJava164); logs/leaves had no axis or
    // decay bits in NewFeatures, so their metadata is just the type.
    static const struct { const char *key; int packed; } k1710[] = {
        {"acacia_log", 162 << 4 | 0}, {"dark_oak_log", 162 << 4 | 1},
        {"acacia_leaves", 161 << 4 | 0}, {"dark_oak_leaves", 161 << 4 | 1},
        {"acacia_planks", 5 << 4 | 4}, {"dark_oak_planks", 5 << 4 | 5},
        {"acacia_stairs", 163 << 4}, {"dark_oak_stairs", 164 << 4},
        {"coarse_dirt", 3 << 4 | 1}, {"podzol", 3 << 4 | 2}, {"red_sand", 12 << 4 | 1},
    };
    for (const auto &e : k1710)
        if (std::strcmp(key, e.key) == 0)
            return e.packed;
    if (std::strcmp(key, "hay_block") == 0)
        return 170 << 4; // Java BlockHay; NewFeatures hay had no axis, so meta 0 (upright)
    if (std::strcmp(key, "coal_block") == 0)
        return 173 << 4;
    if (std::strcmp(key, "terracotta") == 0)
        return 172 << 4;
    static const char *const kColours[16] = {
        "white", "orange", "magenta", "light_blue", "yellow", "lime", "pink", "gray",
        "light_gray", "cyan", "purple", "blue", "brown", "green", "red", "black",
    };
    // <colour>_terracotta -> 159 stained clay; 1.7.10 <colour>_stained_glass -> 95.
    static const struct { const char *suffix; int blockId; } kColoured[] = {
        {"_terracotta", 159}, {"_stained_glass", 95},
    };
    const std::size_t len = std::strlen(key);
    for (const auto &c : kColoured)
    {
        const std::size_t suffixLen = std::strlen(c.suffix);
        if (len <= suffixLen || std::strcmp(key + len - suffixLen, c.suffix) != 0)
            continue;
        for (int m = 0; m < 16; ++m)
        {
            const std::size_t colourLen = std::strlen(kColours[m]);
            if (colourLen == len - suffixLen && std::strncmp(key, kColours[m], colourLen) == 0)
                return c.blockId << 4 | m;
        }
    }
    return -1; // glazed terracotta and the rest stay NewFeatures
}

// protocol::g_remapNativePacked hook: server tables (.ocproto, pre-Flattening)
// still name the NewFeatures ids; send them to the Java block instead.
std::uint16_t remapPackedToJava164(std::uint16_t packed)
{
    const int java = NewFeatures::java164Replacement(packed >> 4);
    if (java < 0)
        return packed;
    // Acacia/dark oak stairs: the table's metadata is the facing and the upside
    // down bit. Dropping it turned every one of them to face east on any server
    // from 1.7 to 26.x (remapSectionToJava164 keeps it for saved chunks).
    if ((java >> 4) == 163 || (java >> 4) == 164)
        return static_cast<std::uint16_t>((java & ~0xf) | (packed & 0xf));
    return static_cast<std::uint16_t>(java);
}

inline int defIndexToBlockId(int defIndex)
{
    return NewFeatures::DEF_FIRST_BLOCK_ID + defIndex;
}

inline const NewFeatureDef *findDefByBlockId(int blockId)
{
    const int idx = blockId - NewFeatures::DEF_FIRST_BLOCK_ID;
    if (idx < 0 || idx >= kNewFeatureDefCount)
        return nullptr;
    return &kNewFeatureDefs[idx];
}

int mapErluzaBlockId(int erluzaId)
{
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        if (kNewFeatureDefs[i].id == erluzaId)
            return defIndexToBlockId(i);
    }
    return -1;
}

int mapErluzaBedSignRawId(int erluzaRawId)
{
    for (int i = 0; i < kNewFeatureItemDefCount; ++i)
    {
        if (kNewFeatureItemDefs[i].id == erluzaRawId)
            return NewFeatures::BED_SIGN_ITEM_FIRST_RAW + i;
    }
    return -1;
}

int mapErluzaBedSignShiftedId(int erluzaRawId)
{
    const int raw = mapErluzaBedSignRawId(erluzaRawId);
    return raw >= 0 ? (raw + 256) : -1;
}

int mapErluzaStairDisplayId(int erluzaDisplayId)
{
    for (int i = 0; i < kNewFeatureStairDisplayCount; ++i)
    {
        if (kNewFeatureStairDisplayIds[i] == erluzaDisplayId)
            return NewFeatures::STAIR_DISPLAY_FIRST_ID + i;
    }
    return -1;
}

// From erluza 8087fd86: the generator writes the 26.3 Nether light as a light
// level (magma 3, crying obsidian 10, soul fire 10, fungus 1) while the older
// rows use Block::setLightValue's 0..1 fraction (1.0 = shroomlight, sea
// lantern). Passing a level straight to setLightValue() would store 15*10 =
// 150 and break light propagation, so plants and any value above 1 are levels.
float defLightFraction(const NewFeatureDef &def)
{
    if (def.light <= 0.0f)
        return 0.0f;
    if (def.kind == 8 || def.light > 1.0f)
        return std::min(def.light, 15.0f) / 15.0f;
    return def.light;
}

// From erluza 8087fd86: named pointers the Nether generator and plants use.
void assignNetherPointer(const char *key, Block *block)
{
    if (key == nullptr || block == nullptr)
        return;
    if (std::strcmp(key, "crimson_nylium") == 0) Block::crimsonNylium = block;
    else if (std::strcmp(key, "warped_nylium") == 0) Block::warpedNylium = block;
    else if (std::strcmp(key, "crimson_fungus") == 0) Block::crimsonFungus = block;
    else if (std::strcmp(key, "warped_fungus") == 0) Block::warpedFungus = block;
    else if (std::strcmp(key, "crimson_roots") == 0) Block::crimsonRoots = block;
    else if (std::strcmp(key, "warped_roots") == 0) Block::warpedRoots = block;
    else if (std::strcmp(key, "nether_sprouts") == 0) Block::netherSprouts = block;
    else if (std::strcmp(key, "weeping_vines") == 0) Block::weepingVines = block;
    else if (std::strcmp(key, "twisting_vines") == 0) Block::twistingVines = block;
    else if (std::strcmp(key, "weeping_vines_plant") == 0) Block::weepingVinesPlant = block;
    else if (std::strcmp(key, "twisting_vines_plant") == 0) Block::twistingVinesPlant = block;
    else if (std::strcmp(key, "magma_block") == 0) Block::magmaBlock = block;
    else if (std::strcmp(key, "crying_obsidian") == 0) Block::cryingObsidian = block;
    else if (std::strcmp(key, "soul_fire") == 0) Block::soulFire = block;
    else if (std::strcmp(key, "soul_torch") == 0) Block::soulTorch = block;
    else if (std::strcmp(key, "soul_lantern") == 0) Block::soulLantern = block;
    else if (std::strcmp(key, "respawn_anchor") == 0) Block::respawnAnchor = block;
    else if (std::strcmp(key, "soul_soil") == 0) Block::soulSoil = block;
    else if (std::strcmp(key, "blackstone") == 0) Block::blackstone = block;
    else if (std::strcmp(key, "polished_blackstone") == 0) Block::polishedBlackstone = block;
    else if (std::strcmp(key, "basalt") == 0) Block::basalt = block;
    else if (std::strcmp(key, "crimson_stem") == 0) Block::crimsonStem = block;
    else if (std::strcmp(key, "warped_stem") == 0) Block::warpedStem = block;
    else if (std::strcmp(key, "nether_wart_block") == 0) Block::netherWartBlock = block;
    else if (std::strcmp(key, "warped_wart_block") == 0) Block::warpedWartBlock = block;
    else if (std::strcmp(key, "shroomlight") == 0) Block::shroomlight = block;
    else if (std::strcmp(key, "nether_gold_ore") == 0) Block::netherGoldOre = block;
    else if (std::strcmp(key, "bone_block") == 0) Block::boneBlock = block;
    else if (std::strcmp(key, "gilded_blackstone") == 0) Block::gildedBlackstone = block;
}

Item *findCraftItem(const char *key)
{
    for (int i = 0; i < kNewFeatureCraftItemCount; ++i)
    {
        if (s_craftItems[i] != nullptr && std::strcmp(kNewFeatureCraftItemDefs[i].key, key) == 0)
            return s_craftItems[i];
    }
    return nullptr;
}

bool containsWord(const char *haystack, const char *needle)
{
    return haystack != nullptr && needle != nullptr && std::strstr(haystack, needle) != nullptr;
}

void buildXrayTable()
{
    if (s_xrayTableBuilt)
        return;
    s_xrayTableBuilt = true;

    std::fill(s_xrayBlock, s_xrayBlock + Block::BLOCK_REGISTRY_SIZE, false);

    Block *vanillaOres[] = {
        Block::oreCoal, Block::oreIron, Block::oreGold, Block::oreDiamond,
        Block::oreRedstone, Block::oreRedstoneGlowing, Block::oreLapis,
        Block::oreEmerald, Block::oreNetherQuartz,
        Block::oreCopper, Block::ancientDebris,
    };
    for (Block *ore : vanillaOres)
    {
        if (ore != nullptr && ore->blockID >= 0 && ore->blockID < Block::BLOCK_REGISTRY_SIZE)
            s_xrayBlock[ore->blockID] = true;
    }

    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        const std::size_t length = std::strlen(def.key);
        if ((length >= 4 && std::strcmp(def.key + length - 4, "_ore") == 0) ||
            std::strcmp(def.key, "ancient_debris") == 0)
        {
            const int mappedId = defIndexToBlockId(i);
            if (mappedId >= 0 && mappedId < Block::BLOCK_REGISTRY_SIZE)
                s_xrayBlock[mappedId] = true;
        }
    }
}

// Uploads one PNG from the pak. Returns the texture id, or -1.
int loadPng(RenderEngine *engine, PakArchive &pak, const std::string &key)
{
    const PakArchive::Entry *entry = pak.find(key);
    if (entry == nullptr)
        return -1;

    std::vector<unsigned char> bytes(entry->size);
    if (!pak.read(*entry, 0, bytes.data(), entry->size) || bytes.empty())
        return -1;

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *raw = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                               &width, &height, &channels, 4);
    if (raw == nullptr || width <= 0 || height <= 0)
    {
        if (raw != nullptr)
            stbi_image_free(raw);
        return -1;
    }

    try
    {
        const std::size_t byteCount = BufferedImage::checkedRgbaByteCount(width, height);
        std::unique_ptr<unsigned char[]> pixels(new unsigned char[byteCount]);
        std::memcpy(pixels.get(), raw, byteCount);
        stbi_image_free(raw);
        BufferedImage image(width, height, std::move(pixels));
        return engine->allocateAndSetupTexture(&image);
    }
    catch (...)
    {
        stbi_image_free(raw);
        return -1;
    }
}

// Mojang 1.16.5 soul fire (BlockSoulFire1165): keep the animation strips and
// create the 16x32 texture the fire model samples (first frames).
void loadSoulFireAnimation(RenderEngine *engine, PakArchive &pak)
{
    s_soulFireStrip.clear();
    s_soulFireTextureId = -1;
    const PakArchive::Entry *entry = pak.find("assets/soul_fire_anim.png");
    if (entry == nullptr)
        return;
    std::vector<unsigned char> bytes(entry->size);
    if (!pak.read(*entry, 0, bytes.data(), entry->size) || bytes.empty())
        return;
    int width = 0, height = 0, channels = 0;
    unsigned char *raw = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                               &width, &height, &channels, 4);
    if (raw == nullptr)
        return;
    if (width == kSoulStripW && height == kSoulStripH)
        s_soulFireStrip.assign(raw, raw + static_cast<std::size_t>(width) * height * 4);
    stbi_image_free(raw);
    if (s_soulFireStrip.empty())
        return;
    try
    {
        std::unique_ptr<unsigned char[]> pixels(new unsigned char[16 * 32 * 4]);
        NewFeatures::soulFireFrame(0, pixels.get());
        BufferedImage image(16, 32, std::move(pixels));
        s_soulFireTextureId = engine->allocateAndSetupTexture(&image);
    }
    catch (...)
    {
        s_soulFireTextureId = -1;
    }
}

bool loadExternalAssets(RenderEngine *engine)
{
    std::vector<std::string> candidates;
#if PLATFORM_PS2
    // The install folder, not the save target: a memory-card save still loads
    // the pak that sits beside the ELF/assets.pak. PakArchive routes PS2 I/O
    // through PlatformReadOnlyFile/Ps2IopLock.
    const std::string installDir = Ps2Assets::installDir();
    if (!installDir.empty())
        candidates.push_back(PlatformStorage::join(installDir, "newfeatures.pak"));
#elif PLATFORM_XBOX
    // Original Xbox: read-only disc/title root D:/ (explicit slash!) and D:/data,
    // plus writable T:/ for user-supplied pak.
    candidates.push_back("D:/newfeatures.pak");
    candidates.push_back("D:/data/newfeatures.pak");
    candidates.push_back("T:/newfeatures.pak");
#else
    const std::string exeDir = GameResources::getExeDir();
    if (!exeDir.empty())
        candidates.push_back(PlatformStorage::join(exeDir, "newfeatures.pak"));
#endif
    File *dir = Minecraft::getMinecraftDir();
    if (dir != nullptr)
        candidates.push_back(PlatformStorage::join(dir->toString(), "newfeatures.pak"));

    PakArchive pak;
    std::string path;
    for (const std::string &candidate : candidates)
    {
        if (pak.open(candidate))
        {
            path = candidate;
            break;
        }
    }
    if (path.empty())
    {
        MC_LOG_WARN("newfeatures", "newfeatures.pak not found; running with safe fallback textures\n");
        return false;
    }

    s_textureId = loadPng(engine, pak, "assets/newfeatures.png");
    s_texture2Id = loadPng(engine, pak, "assets/newfeatures2.png");
    loadSoulFireAnimation(engine, pak);
    s_bedTextureId = loadPng(engine, pak, "assets/newfeatures_beds.png");
    s_itemTextureId = loadPng(engine, pak, "assets/newfeatures_items.png");
    s_spectralArrowTextureId = loadPng(engine, pak, "assets/entity/spectral_arrow.png");
    for (int i = 0; i < NewFeatures::ENTITY_TEXTURE_COUNT; ++i)
        s_entityTextureIds[i] = loadPng(engine, pak, std::string("assets/entity/") + kEntityTextureKeys[i] + ".png");
    for (int i = 0; i < 12; ++i)
        s_signTextureIds[i] = loadPng(engine, pak, std::string("assets/signs/") + kSignKeys[i] + ".png");
    for (int i = 0; i < 4; ++i)
        s_armorTextureIds[i] = loadPng(engine, pak, std::string("assets/armor/") + kArmorKeys[i] + ".png");

    bool ready = s_textureId > 0 && s_texture2Id > 0 && s_bedTextureId > 0 && s_itemTextureId > 0;
    for (int i = 0; i < 12; ++i)
        ready = ready && s_signTextureIds[i] > 0;

    MC_LOG_INFO("newfeatures", "atlas=%d atlas2=%d beds=%d items=%d signs=%d armor=%d (%s)\n",
                s_textureId, s_texture2Id, s_bedTextureId, s_itemTextureId,
                s_signTextureIds[0], s_armorTextureIds[0], path.c_str());
    return ready;
}
}

namespace NewFeatures
{
void registerBlocks()
{
    if (s_registered || Material::rock == nullptr)
        return;
    s_registered = true;
    s_xrayTableBuilt = false;
    s_blocks.clear();
    s_blocks.reserve(kNewFeatureDefCount);

    static const char *const kStairDisplayNames[] = {
        "stair_display_0", "stair_display_1", "stair_display_2", "stair_display_3"
    };
    for (int i = 0; i < STAIR_DISPLAY_COUNT; ++i)
        new NewFeatureStairDisplay(STAIR_DISPLAY_FIRST_ID + i, kStairDisplayNames[i]);

    s_skippedFor164 = 0;
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        const int blockId = defIndexToBlockId(i);
        // 1.6.4: Java has this block now (Blocks164); do not register a second
        // copy. blocksList[blockId] stays null, so creative tabs, the item pass
        // and findBlockByKey() skip it, and saved ids are converted on load.
        const int java164 = java164ForKey(def.key);
        s_java164[i] = static_cast<std::int16_t>(java164 >= 0 ? java164 + 1 : 0);
        if (java164 >= 0)
        {
            ++s_skippedFor164;
            continue;
        }
        // Materials 4 (plants) and 5 (vine/fire) come from erluza 8087fd86.
        Material *mat = def.material == 1 ? Material::leaves
                      : def.material == 2 ? Material::glass
                      : def.material == 3 ? Material::wood
                      : def.material == 4 ? Material::plants
                      : def.material == 5 ? Material::vine
                      // Mojang 1.16.5 Material.METAL / HEAVY_METAL (lantern,
                      // chain, lodestone): 1.5.2 iron and anvil, both need a pickaxe.
                      : def.material == 6 ? Material::iron
                      : def.material == 7 ? Material::anvil
                      : Material::rock;
        StepSound *sound = def.material == 1 ? Block::soundGrassFootstep
                          : def.material == 2 ? Block::soundGlassFootstep
                          : def.material == 3 ? Block::soundWoodFootstep
                          : def.material == 4 ? Block::soundGrassFootstep
                          : def.material == 5 ? Block::soundGrassFootstep
                          : def.material == 6 || def.material == 7 ? Block::soundMetalFootstep
                          : Block::soundStoneFootstep;
        // from Mojang 1.16.5 Blocks: LODESTONE uses SoundType.LODESTONE and
        // SOUL_SOIL SoundType.SOUL_SOIL (1.16.5 sound events, SoundEvents1165).
        if (std::strcmp(def.key, "lodestone") == 0)
            sound = Mojang1165Sounds::lodestone();
        else if (std::strcmp(def.key, "soul_soil") == 0)
            sound = Mojang1165Sounds::soulSoil();
        const char *atlas = def.textureSet == 3 ? "/newfeatures2.png" : "/newfeatures.png";
        const float light = defLightFraction(def);
        if (def.kind == 1)
        {
            Block *block = new NewFeatureCutout(blockId, def.tile, mat, def.key,
                                                def.hardness, def.resistance,
                                                sound, light, atlas);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (def.kind == 2)
        {
            s_blocks.push_back(new NewFeatureGlass(blockId, def.tile, def.key,
                                                   def.hardness, def.resistance,
                                                   def.light, atlas));
        }
        else if (def.kind == 3)
        {
            s_blocks.push_back(new NewFeatureTintedGlass(blockId, def.tile, def.key,
                                                         def.hardness, def.resistance));
        }
        else if (def.kind == 4)
        {
            const int droppedItemId = mapErluzaBedSignShiftedId(def.itemId);
            s_blocks.push_back(new NewFeatureBed(blockId, def.tile, droppedItemId, def.key));
        }
        else if (def.kind == 5 || def.kind == 6)
        {
            const int droppedItemId = mapErluzaBedSignShiftedId(def.itemId);
            s_blocks.push_back(new NewFeatureSign(blockId, def.kind == 5, def.variant,
                                                  droppedItemId, def.tile, def.key));
        }
        else if (def.kind == 7)
        {
            Block *model = def.material == 3 ? Block::planks : Block::stone;
            StepSound *stairSound = def.material == 3 ? Block::soundWoodFootstep
                                  : def.material == 4 ? Block::soundMetalFootstep
                                  : Block::soundStoneFootstep;
            const int displayId = mapErluzaStairDisplayId(def.itemId);
            s_blocks.push_back(new NewFeatureStairs(blockId, def.tile, def.topTile,
                                                    def.bottomTile, model, stairSound,
                                                    def.key, def.hardness, def.resistance,
                                                    displayId, def.variant));
        }
        // Kinds 8..14 from erluza 8087fd86 (Nether plants, slabs, fence,
        // trapdoor, button, pressure plate). Slab ids in the table are erluza's
        // (2215..2232); they are remapped to our contiguous ids here.
        // Mojang 1.16.5 SoulFireBlock: the fire model, animated, burns (07-12).
        else if (def.kind == 8 && std::strcmp(def.key, "soul_fire") == 0)
        {
            Block *block = new BlockSoulFire1165(blockId, def.tile, def.key, light);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (def.kind == 8)
        {
            Block *block = new NewFeaturePlant(blockId, def.tile, mat, def.key,
                                               def.hardness, def.resistance, light,
                                               atlas, def.variant);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (def.kind == 9 || def.kind == 10)
        {
            const int singleId = def.kind == 9 ? blockId : mapErluzaBlockId(def.variant);
            s_blocks.push_back(new NewFeatureSlab(blockId, def.tile, def.topTile, def.bottomTile,
                                                  mat, def.key, def.hardness, def.resistance, sound,
                                                  atlas, def.kind == 10, singleId));
        }
        else if (def.kind == 11)
        {
            s_blocks.push_back(new NewFeatureFence(blockId, def.tile, mat, def.key,
                                                   def.hardness, def.resistance, atlas));
        }
        else if (def.kind == 12)
        {
            s_blocks.push_back(new NewFeatureTrapDoor(blockId, def.tile, mat, def.key,
                                                      def.hardness, def.resistance, atlas));
        }
        else if (def.kind == 13)
        {
            s_blocks.push_back(new NewFeatureButton(blockId, def.tile, def.key,
                                                    def.hardness, def.resistance, atlas));
        }
        else if (def.kind == 14)
        {
            s_blocks.push_back(new NewFeaturePressurePlate(blockId, def.tile, def.key,
                                                           def.hardness, def.resistance, atlas));
        }
        // Kinds 15..17: Mojang 1.16.5 Lantern, ChainBlock and WallBlock
        // (buzon 166, blocks the bastion and ruined portal templates use).
        else if (def.kind == 15)
        {
            Block *block = new NewFeatureLantern(blockId, def.tile, def.key, def.hardness, def.resistance,
                                                 light, atlas, def.itemIcon);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (def.kind == 16)
        {
            Block *block = new NewFeatureChain(blockId, def.tile, def.key, def.hardness, def.resistance,
                                               atlas, def.itemIcon);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (def.kind == 17)
        {
            // WallBlock(Properties.copy(base)): blackstone_wall copies blackstone,
            // stone_brick_wall the (1.5.2) stone bricks.
            Block *base = std::strcmp(def.key, "blackstone_wall") == 0 ? Block::blackstone : Block::stoneBrick;
            Block *block = new NewFeatureWall(blockId, base, def.key, def.hardness, def.resistance);
            s_blocks.push_back(block);
            assignNetherPointer(def.key, block);
        }
        else if (std::strcmp(def.key, "copper_ore") == 0)
        {
            Block *ore = new NewFeatureCopperOre(blockId, def.tile, def.topTile, def.bottomTile,
                                                 mat, def.key, def.hardness, def.resistance,
                                                 sound, light, atlas);
            s_blocks.push_back(ore);
            Block::oreCopper = ore;
        }
        else
        {
            Block *block = new NewFeatureBlock(blockId, def.tile, def.topTile, def.bottomTile,
                                               mat, def.key, def.hardness, def.resistance,
                                               sound, light, atlas);
            s_blocks.push_back(block);
            if (std::strcmp(def.key, "ancient_debris") == 0)
                Block::ancientDebris = block;
            else if (std::strcmp(def.key, "netherite_block") == 0)
                Block::netheriteBlock = block;
            assignNetherPointer(def.key, block);
        }
    }

    if (Block::fire != nullptr)
        registerFlammableBlocks(Block::fire);

    s_xrayTableBuilt = false;
    buildXrayTable();
    protocol::g_remapNativePacked = &remapPackedToJava164;
    protocol::g_nativeStairItemBlock = &java164ForStairItem;
}

int java164ForStairItem(int itemId, int damage)
{
    // A saved StairDisplay item (display block id + variant) whose stair Java
    // now owns: the matching def's Java block (1.7.10 acacia/dark oak stairs).
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        if (def.kind == 7 && def.variant == damage && mapErluzaStairDisplayId(def.itemId) == itemId)
            return java164ForKey(def.key);
    }
    return -1;
}

int java164Replacement(int blockId)
{
    const int idx = blockId - DEF_FIRST_BLOCK_ID;
    if (idx < 0 || idx >= kNewFeatureDefCount)
        return -1;
    return s_java164[idx] - 1;
}

void remapSectionToJava164(std::vector<byte_t> &blocks, std::vector<byte_t> &add, std::vector<byte_t> &meta)
{
    const std::size_t count = std::min(blocks.size(), std::min(add.size(), meta.size()) * 2);
    for (std::size_t i = 0; i < count; ++i)
    {
        const int shift = (i & 1) ? 4 : 0;
        const std::size_t half = i >> 1;
        const int high = (static_cast<std::uint8_t>(add[half]) >> shift) & 0xf;
        if (high < (DEF_FIRST_BLOCK_ID >> 8))
            continue; // below 512: vanilla, never a NewFeatures id
        const int id = high << 8 | static_cast<std::uint8_t>(blocks[i]);
        const int java = java164Replacement(id);
        if (java < 0)
            continue;
        blocks[i] = static_cast<byte_t>(java >> 4);
        add[half] = static_cast<byte_t>(static_cast<std::uint8_t>(add[half]) & (0xf0 >> shift));
        int newMeta = java & 0xf;
        // 1.7.10 acacia/dark oak stairs: NewFeatures stairs used BlockStairs'
        // metadata (facing + upside down), keep it.
        if ((java >> 4) == 163 || (java >> 4) == 164)
            newMeta = (static_cast<std::uint8_t>(meta[half]) >> shift) & 0xf;
        meta[half] = static_cast<byte_t>((static_cast<std::uint8_t>(meta[half]) & (0xf0 >> shift)) |
                                         (newMeta << shift));
    }
}

void registerFlammableBlocks(BlockFire *fire)
{
    if (fire == nullptr)
        return;
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        const int blockId = defIndexToBlockId(i);
        if (def.material == 1)
        {
            // Leaves burn at vanilla leaves rate.
            fire->setBurnRate(blockId, 30, 60);
        }
        else if (def.material == 3)
        {
            // Nether wood (crimson/warped) is fireproof; overworld woods/planks/stairs burn.
            if (containsWord(def.key, "crimson") || containsWord(def.key, "warped"))
                continue;
            if (containsWord(def.key, "log") || containsWord(def.key, "wood") || containsWord(def.key, "stem"))
                fire->setBurnRate(blockId, 5, 5);
            else
                fire->setBurnRate(blockId, 5, 20);
        }
    }
}

bool isFireproof1165(int blockId)
{
    // Built once from the same keys registerFlammableBlocks skips, plus the
    // vines and sprouts (material vine/plants here, fireproof in 1.16.5).
    static bool table[Block::BLOCK_REGISTRY_SIZE];
    static bool built = false;
    if (!built)
    {
        for (int i = 0; i < kNewFeatureDefCount; ++i)
        {
            const NewFeatureDef &def = kNewFeatureDefs[i];
            const int id = defIndexToBlockId(i);
            if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE)
                continue;
            table[id] = containsWord(def.key, "crimson") || containsWord(def.key, "warped") ||
                        containsWord(def.key, "weeping_vines") || containsWord(def.key, "twisting_vines") ||
                        containsWord(def.key, "nether_sprouts");
        }
        built = true;
    }
    return blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE && table[blockId];
}

void loadAssets(RenderEngine *engine)
{
    if (s_assetsAttempted || engine == nullptr)
        return;
    s_assetsAttempted = true;
    s_assetsReady = loadExternalAssets(engine);
}

void registerItems()
{
    if (s_itemsRegistered)
        return;
    s_itemsRegistered = true;

    for (int i = 0; i < kNewFeatureItemDefCount; ++i)
    {
        const NewFeatureItemDef &def = kNewFeatureItemDefs[i];
        const int rawId = BED_SIGN_ITEM_FIRST_RAW + i;
        const int mappedBlockId = mapErluzaBlockId(def.blockId);
        const int mappedWallId = def.wallBlockId >= 0 ? mapErluzaBlockId(def.wallBlockId) : -1;
        if (def.kind == 0)
            s_bedSignItems[i] = new NewFeatureBedItem(rawId, mappedBlockId, def.icon, def.key);
        else
            s_bedSignItems[i] = new NewFeatureSignItem(rawId, mappedBlockId, mappedWallId, def.icon, def.key);
    }

    for (int i = 0; i < STAIR_DISPLAY_COUNT; ++i)
    {
        const int_t displayId = STAIR_DISPLAY_FIRST_ID + i;
        new NewFeatureStairDisplayItem(displayId - 256, displayId);
    }

    // All NewFeatures blocks live at 516..923, outside Block::initialize()'s
    // 0..255 automatic ItemBlock pass, so create ItemBlock for every placeable
    // full/cutout/glass block (kind <= 3) here. Kinds 8 and 11..14 (erluza
    // 8087fd86) are plain ItemBlocks too: their GUI icon is the block's own
    // tile in /newfeatures2.png (RenderItem binds the block atlas for blocks
    // without an item icon name), so the item atlas icon erluza adds is unused.
    // Kind 9 (single slab) gets the merging slab item; kind 10 has no item.
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        const int blockId = defIndexToBlockId(i);
        if (Item::itemsList[blockId] != nullptr)
            continue;
        // 1.6.4: blocks Java already has (hay, coal block, terracotta) are not
        // registered (61096d8e), so blocksList[blockId] is null. An ItemBlock for
        // them crashed at boot in StatList::initItemStats -> getItemName (16-12,
        // xemu: read of 0 in ItemBlock::getItemName for id 714).
        if (Block::blocksList[blockId] == nullptr)
            continue;
        if (def.kind <= 3 || def.kind == 8 || (def.kind >= 11 && def.kind <= 14) || def.kind == 17)
            new ItemBlock(blockId - 256);
        else if (def.kind == 15 || def.kind == 16)
        {
            // Lantern and chain items are item/generated sprites in 1.16.5
            // (item/lantern.png, item/chain.png), not the block model.
            Item *item = new ItemBlock(blockId - 256);
            item->setIconIndex(def.itemIcon);
            item->setTextureFile("/newfeatures_items.png");
        }
        else if (def.kind == 9)
            new NewFeatureSlabItem(blockId - 256, blockId, mapErluzaBlockId(def.itemId));
    }

    for (int i = 0; i < kNewFeatureCraftItemCount; ++i)
    {
        const NewFeatureCraftItemDef &def = kNewFeatureCraftItemDefs[i];
        const int rawId = CRAFT_ITEM_FIRST_RAW + i;
        const EnumToolMaterial toolMaterial = def.material == 0
            ? EnumToolMaterial::COPPER : EnumToolMaterial::NETHERITE;
        const EnumArmorMaterial armorMaterial = def.material == 0
            ? EnumArmorMaterial::COPPER : EnumArmorMaterial::NETHERITE;
        Item *item = nullptr;
        switch (def.kind)
        {
        case 0: item = new Item(rawId); break;
        case 1: item = new ItemSword(rawId, toolMaterial); break;
        case 2: item = new ItemPickaxe(rawId, toolMaterial); break;
        case 3: item = new ItemAxe(rawId, toolMaterial); break;
        case 4: item = new ItemSpade(rawId, toolMaterial); break;
        case 5: item = new ItemHoe(rawId, toolMaterial); break;
        case 6:
        case 7:
        case 8:
        case 9:
            item = new ItemArmor(rawId, armorMaterial,
                                 def.material == 0 ? 5 : 6, def.kind - 6);
            break;
        case 10: item = new ItemSpear(rawId, toolMaterial); break;
        default: break;
        }
        if (item == nullptr)
            continue;
        item->setTextureFile("/newfeatures_items.png");
        item->setIconIndex(def.icon);
        item->setItemName(def.key);
        s_craftItems[i] = item;
    }

    // Mojang 1.16.5 items with classes of their own (ids 2354+).
    Mojang1165Items::registerItems();
}

void initCreativeTabs()
{
    if (CreativeTabs::tabBlock == nullptr)
        return;

    Mojang1165Items::initCreativeTabs();

    // Assign stair display blocks to Building Blocks (getSubBlocks expands all 56 stairs).
    for (int i = 0; i < STAIR_DISPLAY_COUNT; ++i)
    {
        Block *display = Block::blocksList[STAIR_DISPLAY_FIRST_ID + i];
        if (display != nullptr)
            display->setCreativeTab(CreativeTabs::tabBlock);
    }

    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        Block *block = Block::blocksList[defIndexToBlockId(i)];
        if (block == nullptr)
            continue;
        if (def.kind == 0)
            block->setCreativeTab(CreativeTabs::tabBlock);
        else if (def.kind == 1)
            block->setCreativeTab(def.material == 1 ? CreativeTabs::tabDecorations : CreativeTabs::tabBlock);
        else if (def.kind == 2 || def.kind == 3)
            block->setCreativeTab(CreativeTabs::tabBlock);
        // From erluza 8087fd86 (there they only appear in the 26.3 creative,
        // which we do not port): same tabs as the vanilla 1.5.2 equivalents.
        // The vine body blocks (*_vines_plant) have no item in 1.16.5 and stay
        // out of the creative tabs.
        else if ((def.kind == 8 && std::strstr(def.key, "_vines_plant") == nullptr) || def.kind == 11)
            block->setCreativeTab(CreativeTabs::tabDecorations);
        else if (def.kind == 9)
            block->setCreativeTab(CreativeTabs::tabBlock);
        else if (def.kind >= 12 && def.kind <= 14)
            block->setCreativeTab(CreativeTabs::tabRedstone);
        // 1.16.5 CreativeModeTab.TAB_DECORATIONS: lanterns, chain, walls.
        else if (def.kind >= 15 && def.kind <= 17)
            block->setCreativeTab(CreativeTabs::tabDecorations);
        // Beds (4), signs (5,6), raw stairs (7) and double slabs (10) are
        // represented by their items / StairDisplay / single slab.
    }

    for (int i = 0; i < kNewFeatureItemDefCount; ++i)
    {
        if (s_bedSignItems[i] != nullptr)
            s_bedSignItems[i]->setCreativeTab(CreativeTabs::tabDecorations);
    }

    for (int i = 0; i < kNewFeatureCraftItemCount; ++i)
    {
        Item *item = s_craftItems[i];
        if (item == nullptr)
            continue;
        const int kind = kNewFeatureCraftItemDefs[i].kind;
        if (kind == 0)
            item->setCreativeTab(CreativeTabs::tabMaterials);
        else if (kind >= 2 && kind <= 5)
            item->setCreativeTab(CreativeTabs::tabTools);
        else
            item->setCreativeTab(CreativeTabs::tabCombat);
    }
}

namespace
{
// Helpers for NewFeatureRecipes263.inc. A null stack means "not registered
// here" and the recipe is skipped.
ItemStack *nfStack(const char *key, int count, bool ingredient)
{
    for (int i = 0; i < kNewFeatureItemDefCount; ++i)
    {
        if (s_bedSignItems[i] != nullptr && std::strcmp(kNewFeatureItemDefs[i].key, key) == 0)
            return new ItemStack(s_bedSignItems[i], count, 0);
    }
    if (Item *item = findCraftItem(key))
        return new ItemStack(item, count, 0);
    // 1.6.4: a key Java now owns. As an ingredient it is the Java block with
    // its colour (stained clay -> glazed terracotta in the furnace still
    // works); as a result it is dropped, because the Java recipe already makes
    // it (Blocks164: 9 wheat, 9 coal, clay in the furnace, clay + dye). Checked
    // before the stairs below: 1.7.10 owns the acacia/dark oak stairs.
    const int java164 = java164ForKey(key);
    if (java164 >= 0)
        return ingredient ? new ItemStack(java164 >> 4, count, java164 & 0xf) : nullptr;
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        if (def.kind != 7 || std::strcmp(def.key, key) != 0)
            continue;
        // Stairs are carried as a StairDisplay item + variant damage.
        return new ItemStack(mapErluzaStairDisplayId(def.itemId), count, def.variant);
    }
    Block *block = findBlockByKey(key);
    if (block == nullptr)
        return nullptr;
    return new ItemStack(block, count, ingredient ? -1 : 0);
}
ItemStack *nfOut(const char *key, int count) { return nfStack(key, count, false); }
ItemStack *nfIn(const char *key) { return nfStack(key, 1, true); }
ItemStack *nfVan(Block *block, int damage) { return block != nullptr ? new ItemStack(block, 1, damage) : nullptr; }
ItemStack *nfVan(Item *item, int damage) { return item != nullptr ? new ItemStack(item, 1, damage) : nullptr; }
ItemStack *nfVanOut(Block *block, int count, int damage) { return block != nullptr ? new ItemStack(block, count, damage) : nullptr; }
ItemStack *nfVanOut(Item *item, int count, int damage) { return item != nullptr ? new ItemStack(item, count, damage) : nullptr; }

bool nfAllPresent(ItemStack *out, std::initializer_list<RecipeArg> args)
{
    if (out == nullptr)
        return false;
    for (const RecipeArg &arg : args)
    {
        if (arg.kind == RecipeArg::KIND_STACK && arg.stack == nullptr)
            return false;
    }
    return true;
}
void nfShaped(CraftingManager *manager, ItemStack *out, std::initializer_list<RecipeArg> args)
{
    if (nfAllPresent(out, args))
        manager->addRecipe(out, args);
}
void nfShapeless(CraftingManager *manager, ItemStack *out, std::initializer_list<RecipeArg> args)
{
    if (nfAllPresent(out, args))
        manager->addShapelessRecipe(out, args);
}
void nfSmelt(ItemStack *in, ItemStack *out, float xp)
{
    if (in != nullptr && out != nullptr)
    {
        // Java stained clay is one id for 16 colours: key the glazed terracotta
        // recipes by colour too, or the last colour would win for all of them.
        if (Block::stainedClay != nullptr && in->itemID == Block::stainedClay->blockID)
            FurnaceRecipes::smelting()->addSmelting(in->itemID, in->getItemDamage(), out, xp);
        else
            FurnaceRecipes::smelting()->addSmelting(in->itemID, out, xp);
    }
    delete in;
}
}

void addRecipes(CraftingManager *manager)
{
    if (manager == nullptr)
        return;
    registerBlocks();
    registerItems();
    // Blocks skipped for 1.6.4 (Java has them) count as present.
    if (s_blocks.size() + static_cast<std::size_t>(s_skippedFor164) < kNewFeatureDefCount)
        return;

    // Every crafting/smelting recipe of Minecraft 26.3 whose result is one of
    // our blocks/items (user 06-12-2026: crimson stem -> planks was missing and
    // a few hand-written ones were invented). Generated from the 26.3 jar by
    // tools/make_recipes_263.py; what has no 1.5.2 equivalent is listed in
    // tools/recipes_263_report.txt, nothing is made up.
    const std::size_t firstGenerated = manager->getRecipeList().size();
#include "NewFeatureRecipes263.inc"
    // Generated recipes with a 1.5.2 output (sticks, crafting table... from
    // our new planks): only in worlds with NewFeatures, like their inputs.
    const std::vector<IRecipe *> &list = manager->getRecipeList();
    for (std::size_t i = firstGenerated; i < list.size(); ++i)
    {
        ItemStack *out = list[i]->getRecipeOutput();
        if (out != nullptr && !isNewFeatureItem(out->itemID))
            s_newFeatureOnlyRecipes.push_back(list[i]);
    }

    // Netherite gear: 26.3 makes it on the smithing table (diamond piece +
    // netherite ingot + upgrade template), which 1.5.2 does not have. Kept as
    // the same inputs in the crafting grid, without the template, until the
    // user decides (06-12). The netherite spear needs a diamond spear, which
    // does not exist here, so it has no recipe.
    Item *netheriteIngot = findCraftItem("netherite_ingot");
    if (netheriteIngot != nullptr)
    {
        const struct { const char *out; Item *diamond; } upgrades[] = {
            { "netherite_sword", Item::swordDiamond }, { "netherite_pickaxe", Item::pickaxeDiamond },
            { "netherite_axe", Item::axeDiamond }, { "netherite_shovel", Item::shovelDiamond },
            { "netherite_hoe", Item::hoeDiamond }, { "netherite_helmet", Item::helmetDiamond },
            { "netherite_chestplate", Item::plateDiamond }, { "netherite_leggings", Item::legsDiamond },
            { "netherite_boots", Item::bootsDiamond },
        };
        for (const auto &u : upgrades)
        {
            Item *out = findCraftItem(u.out);
            if (out != nullptr && u.diamond != nullptr)
                manager->addShapelessRecipe(new ItemStack(out, 1), { u.diamond, netheriteIngot });
        }
    }

    // from Mojang 1.16.5 recipes iron_nugget, iron_ingot_from_nuggets and
    // iron_nugget_from_smelting (0.1 xp). The 1.16.5 list also has the iron
    // horse armor, which the port does not have.
    // (iron_nugget and iron_nugget_from_smelting come from the generated list.)
    Item *ironNugget = findCraftItem("iron_nugget");
    if (ironNugget != nullptr && Item::ingotIron != nullptr)
    {
        manager->addRecipe(new ItemStack(Item::ingotIron, 1), { "###", "###", "###", '#', ironNugget });
        // Its output is a 1.5.2 item: remembered so worlds without NewFeatures
        // (no nuggets there) do not list it.
        s_ironIngotFromNuggets = manager->getRecipeList().back();
    }

    Mojang1165Items::addRecipes(manager);
}

bool available()
{
    return s_assetsReady;
}

int rawCopperItemId()
{
    Item *item = findCraftItem("raw_copper");
    return item != nullptr ? item->shiftedIndex : 0;
}

int copperIngotItemId()
{
    Item *item = findCraftItem("copper_ingot");
    return item != nullptr ? item->shiftedIndex : 0;
}

int netheriteIngotItemId()
{
    Item *item = findCraftItem("netherite_ingot");
    return item != nullptr ? item->shiftedIndex : 0;
}

int textureId()
{
    return s_textureId;
}

int textureId2()
{
    return s_texture2Id;
}


int soulFireTextureId()
{
    return s_soulFireTextureId;
}

bool soulFireFrame(int tick, unsigned char *rgba)
{
    if (s_soulFireStrip.size() != static_cast<std::size_t>(kSoulStripW * kSoulStripH * 4) || rgba == nullptr)
        return false;
    // soul_fire_0.png.mcmeta plays frames 16..31 then 0..15; soul_fire_1 has
    // no frame list, so it plays 0..31.
    const int frame0 = (tick + 16) & 31;
    const int frame1 = tick & 31;
    for (int y = 0; y < 32; ++y)
    {
        const int column = y < 16 ? 0 : 16;
        const int sourceY = y < 16 ? frame0 * 16 + y : frame1 * 16 + (y - 16);
        std::memcpy(rgba + y * 16 * 4,
                    s_soulFireStrip.data() + (static_cast<std::size_t>(sourceY) * kSoulStripW + column) * 4,
                    16 * 4);
    }
    return true;
}

bool usesSecondAtlas(int blockID)
{
    const NewFeatureDef *def = findDefByBlockId(blockID);
    return def != nullptr && def->textureSet == 3;
}

int textureIdForBlock(Block *block)
{
    if (block == nullptr || !isNewFeatureBlock(block->blockID))
        return -1;
    if (isBedBlock(block->blockID))
        return s_bedTextureId;
    // A 1.16.5 wall draws with its base block's texture, which can be the
    // first atlas (blackstone) or the vanilla /terrain.png (stone bricks).
    const NewFeatureDef *def = findDefByBlockId(block->blockID);
    if (def != nullptr && def->kind == 17)
    {
        const char *file = block->getTextureFile();
        if (std::strcmp(file, "/newfeatures2.png") == 0)
            return s_texture2Id;
        if (std::strcmp(file, "/newfeatures.png") == 0)
            return s_textureId;
        return -1;
    }
    return usesSecondAtlas(block->blockID) ? s_texture2Id : s_textureId;
}

int bedTextureId()
{
    return s_bedTextureId;
}

int itemTextureId()
{
    return s_itemTextureId;
}

int spectralArrowTextureId()
{
    return s_spectralArrowTextureId;
}

int craftItemId(const char *key)
{
    Item *item = findCraftItem(key);
    return item != nullptr ? item->shiftedIndex : -1;
}

int entityTextureId(int which)
{
    return which >= 0 && which < ENTITY_TEXTURE_COUNT ? s_entityTextureIds[which] : -1;
}

int armorTextureForRenderIndex(int renderIndex, bool leggings)
{
    if (renderIndex < 5 || renderIndex > 6)
        return -1;
    const int index = (renderIndex - 5) * 2 + (leggings ? 1 : 0);
    return s_armorTextureIds[index];
}

int signTextureForBlock(int blockID)
{
    const NewFeatureDef *def = findDefByBlockId(blockID);
    if (def == nullptr || (def->kind != 5 && def->kind != 6))
        return -1;
    if (def->variant < 0 || def->variant >= 12)
        return -1;
    return s_signTextureIds[def->variant];
}

int textureForBlock(RenderEngine *engine, Block *block, int metadata)
{
    if (block == nullptr)
        return -1;
    if (metadata >= 0 && engine != nullptr && Blocks164::usesAtlasFor(block, metadata))
        return engine->getTexture(Blocks164::ATLAS_FILE);
    if (isNewFeatureBlock(block->blockID))
    {
        if (available())
        {
            const int id = textureIdForBlock(block);
            if (id > 0)
                return id;
        }
        // Safe fallback when newfeatures.pak is absent: bind vanilla /terrain.png.
        return engine != nullptr ? engine->getTexture("/terrain.png") : -1;
    }
    if (engine == nullptr)
        return -1;
    return engine->getTexture(block->getTextureFile());
}

int textureForItem(RenderEngine *engine, Item *item)
{
    if (item == nullptr)
        return -1;
    if (std::strcmp(item->getTextureFile(), "/newfeatures_items.png") == 0)
    {
        if (available() && s_itemTextureId > 0)
            return s_itemTextureId;
        // Safe fallback when newfeatures.pak is absent: bind vanilla /gui/items.png.
        return engine != nullptr ? engine->getTexture("/gui/items.png") : -1;
    }
    if (engine == nullptr)
        return -1;
    return engine->getTexture(item->getTextureFile());
}

const std::vector<Block *> &blocks()
{
    return s_blocks;
}

Block *findBlockByKey(const char *key)
{
    if (key == nullptr)
        return nullptr;
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        if (std::strcmp(kNewFeatureDefs[i].key, key) == 0)
        {
            const int id = defIndexToBlockId(i);
            return (id >= 0 && id < Block::BLOCK_REGISTRY_SIZE) ? Block::blocksList[id] : nullptr;
        }
    }
    return nullptr;
}

bool isNewFeatureBlock(int blockId)
{
    return blockId >= STAIR_DISPLAY_FIRST_ID && blockId <= LAST_BLOCK_ID;
}

bool isPlainFeatureBlock(int blockId)
{
    const NewFeatureDef *def = findDefByBlockId(blockId);
    return def != nullptr && (def->kind <= 3 || def->kind == 8 || def->kind == 9 ||
                              (def->kind >= 11 && def->kind <= 14));
}

bool isXrayBlock(int blockId)
{
    if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE)
        return false;
    if (!s_xrayTableBuilt)
        buildXrayTable();
    return s_xrayBlock[blockId];
}

bool isBedBlock(int blockId)
{
    const NewFeatureDef *def = findDefByBlockId(blockId);
    return def != nullptr && def->kind == 4;
}

bool isSignBlock(int blockId)
{
    const NewFeatureDef *def = findDefByBlockId(blockId);
    return def != nullptr && (def->kind == 5 || def->kind == 6);
}

bool isStairBlock(int blockId)
{
    const NewFeatureDef *def = findDefByBlockId(blockId);
    return def != nullptr && def->kind == 7;
}

bool isStairDisplayBlock(int blockId)
{
    return blockId >= STAIR_DISPLAY_FIRST_ID && blockId <= STAIR_DISPLAY_LAST_ID;
}

namespace
{
const NewFeatureDef *stairDefForDisplay(int displayBlockId, int damage, int *outMappedBlockId = nullptr)
{
    if (damage < 0 || damage > 15)
        return nullptr;
    const int displayIndex = displayBlockId - NewFeatures::STAIR_DISPLAY_FIRST_ID;
    if (displayIndex < 0 || displayIndex >= NewFeatures::STAIR_DISPLAY_COUNT)
        return nullptr;

    static const NewFeatureDef *byDisplay[4][16] = {};
    static int byDisplayBlockId[4][16] = {};
    static bool built = false;
    if (!built)
    {
        for (int a = 0; a < 4; ++a)
            for (int b = 0; b < 16; ++b)
                byDisplayBlockId[a][b] = -1;
        for (int i = 0; i < kNewFeatureDefCount; ++i)
        {
            const NewFeatureDef &def = kNewFeatureDefs[i];
            if (def.kind != 7)
                continue;
            // Stairs Java now owns (1.7.10 acacia/dark oak) are not offered.
            if (java164ForKey(def.key) >= 0)
                continue;
            const int mappedDisplay = mapErluzaStairDisplayId(def.itemId);
            const int slot = mappedDisplay - NewFeatures::STAIR_DISPLAY_FIRST_ID;
            if (slot >= 0 && slot < NewFeatures::STAIR_DISPLAY_COUNT && def.variant >= 0 && def.variant < 16)
            {
                byDisplay[slot][def.variant] = &def;
                byDisplayBlockId[slot][def.variant] = defIndexToBlockId(i);
            }
        }
        built = true;
    }
    if (outMappedBlockId != nullptr)
        *outMappedBlockId = byDisplayBlockId[displayIndex][damage];
    return byDisplay[displayIndex][damage];
}
}

int stairBlockForDisplay(int displayBlockId, int damage)
{
    int mappedId = -1;
    stairDefForDisplay(displayBlockId, damage, &mappedId);
    return mappedId;
}

int stairTextureForDisplay(int displayBlockId, int damage, int side)
{
    const NewFeatureDef *def = stairDefForDisplay(displayBlockId, damage);
    if (def == nullptr)
        return -1;
    if (side == 1 && def->topTile >= 0)
        return def->topTile;
    if (side == 0 && def->bottomTile >= 0)
        return def->bottomTile;
    return def->tile;
}

const char *stairKeyForDisplay(int displayBlockId, int damage)
{
    const NewFeatureDef *def = stairDefForDisplay(displayBlockId, damage);
    return def != nullptr ? def->key : nullptr;
}

bool isBedItem(int itemId)
{
    return itemId >= BED_SIGN_ITEM_FIRST_ID && itemId < BED_SIGN_ITEM_FIRST_ID + BED_ITEM_COUNT;
}

bool isSignItem(int itemId)
{
    return itemId >= BED_SIGN_ITEM_FIRST_ID + BED_ITEM_COUNT && itemId <= BED_SIGN_ITEM_LAST_ID;
}

bool isCraftItem(int itemId)
{
    return itemId >= CRAFT_ITEM_FIRST_ID && itemId <= CRAFT_ITEM_LAST_ID;
}

bool craftItemIsEquipment(int itemId)
{
    if (!isCraftItem(itemId))
        return false;
    const int idx = itemId - CRAFT_ITEM_FIRST_ID;
    return kNewFeatureCraftItemDefs[idx].kind >= 1;
}

int bedParticleTile(int blockId)
{
    const NewFeatureDef *def = findDefByBlockId(blockId);
    return def != nullptr && def->kind == 4 ? def->tile : -1;
}

bool isNewFeatureItem(int itemId)
{
    return isNewFeatureBlock(itemId) ||
           (itemId >= BED_SIGN_ITEM_FIRST_ID && itemId <= BED_SIGN_ITEM_LAST_ID) ||
           isCraftItem(itemId) || Mojang1165Items::isItem(itemId);
}

bool isItemAllowedInCurrentWorld(int itemId)
{
    if (!isNewFeatureItem(itemId))
        return true;
    return enabledForCurrentWorld();
}

bool isBlockAllowedInCurrentWorld(int blockId)
{
    if (!isNewFeatureBlock(blockId))
        return true;
    return enabledForCurrentWorld();
}

bool isRecipeAllowedInCurrentWorld(const IRecipe *recipe)
{
    if (recipe == nullptr)
        return true;
    if (recipe == s_ironIngotFromNuggets)
        return enabledForCurrentWorld();
    if (std::find(s_newFeatureOnlyRecipes.begin(), s_newFeatureOnlyRecipes.end(), recipe) !=
        s_newFeatureOnlyRecipes.end())
        return enabledForCurrentWorld();
    ItemStack *output = const_cast<IRecipe *>(recipe)->getRecipeOutput();
    if (output == nullptr)
        return true;
    return isItemAllowedInCurrentWorld(output->itemID);
}

bool isSmeltingAllowedInCurrentWorld(int inputId, const ItemStack *output)
{
    if (isNewFeatureItem(inputId))
        return enabledForCurrentWorld();
    if (output != nullptr && isNewFeatureItem(output->itemID))
        return enabledForCurrentWorld();
    return true;
}

int legacyCraftingGroupForItem(int itemId)
{
    if (!isNewFeatureItem(itemId))
        return -1;
    // Matches LegacyCraftingGroup enum values:
    // 0=STRUCTURE, 1=TOOL, 2=FOOD, 3=ARMOUR, 4=MECHANISM, 5=TRANSPORT, 6=DECORATION
    if (isStairDisplayBlock(itemId))
        return 0; // LEGACY_CRAFT_STRUCTURE
    if (isNewFeatureBlock(itemId))
    {
        const NewFeatureDef *def = findDefByBlockId(itemId);
        if (def != nullptr)
        {
            if (def->kind == 2 || def->kind == 3 || def->kind == 4 || def->kind == 5 || def->kind == 6 ||
                def->kind == 8 || def->kind == 11 || (def->kind >= 15 && def->kind <= 17))
                return 6; // LEGACY_CRAFT_DECORATION
            if (def->kind >= 12 && def->kind <= 14)
                return 4; // LEGACY_CRAFT_MECHANISM
            if (containsWord(def->key, "bulb"))
                return 4; // LEGACY_CRAFT_MECHANISM
        }
        return 0; // LEGACY_CRAFT_STRUCTURE
    }
    if (isBedItem(itemId) || isSignItem(itemId))
        return 6; // LEGACY_CRAFT_DECORATION
    if (isCraftItem(itemId))
    {
        const int kind = kNewFeatureCraftItemDefs[itemId - CRAFT_ITEM_FIRST_ID].kind;
        if (kind == 0)
            return 6; // materials/ingots/nuggets -> Decoration (same as vanilla ingots/blocks in LCE)
        if (kind >= 1 && kind <= 5)
            return 1; // LEGACY_CRAFT_TOOL (swords too, like the vanilla ones)
        return 3; // sword, spear, armor -> LEGACY_CRAFT_ARMOUR
    }
    if (itemId == Mojang1165Items::WARPED_FUNGUS_ON_A_STICK_ID)
        return 5; // LEGACY_CRAFT_TRANSPORT (matches 1.16.5 TAB_TRANSPORTATION)
    return 6;
}

int legacyCraftingBaseTypeForItem(int itemId)
{
    // Values are the LCE base types of LegacyCraftingGroups.h (user 07-12:
    // the Nether planks belong in the planks column).
    if (!isNewFeatureItem(itemId))
        return 0;
    if (isStairDisplayBlock(itemId))
        return 15; // stairs
    if (isBedItem(itemId))
        return LEGACY_CRAFT_BASE_BED;
    if (isSignItem(itemId))
        return 32; // HangingItem (sign)
    if (isCraftItem(itemId))
    {
        static const int kByKind[] = { 30, 1, 3, 4, 2, 5, 7, 8, 9, 10, 0 };
        const int kind = kNewFeatureCraftItemDefs[itemId - CRAFT_ITEM_FIRST_ID].kind;
        return (kind >= 0 && kind < 11) ? kByKind[kind] : 0;
    }
    const NewFeatureDef *def = isNewFeatureBlock(itemId) ? findDefByBlockId(itemId) : nullptr;
    if (def == nullptr)
        return 0;
    switch (def->kind)
    {
    case 9: return 21;  // halfslab
    case 11: case 17: return 28; // fence, wall
    case 12: return 6;  // trapdoor (door)
    case 13: return 33; // button
    case 14: return 14; // pressure plate
    case 2: return 39;  // stained glass
    default: break;
    }
    const std::string key(def->key);
    auto endsWith = [&key](const char *suffix)
    {
        const std::size_t n = std::strlen(suffix);
        return key.size() >= n && key.compare(key.size() - n, n, suffix) == 0;
    };
    if (endsWith("_planks") || (endsWith("_wood") && key.compare(0, 9, "stripped_") != 0) ||
        (endsWith("_hyphae") && key.compare(0, 9, "stripped_") != 0))
        return 18; // structwoodstuff
    static const char *const kResourceBlocks[] = {
        "coal_block", "emerald_block", "copper_block", "raw_copper_block", "raw_iron_block",
        "raw_gold_block", "netherite_block",
    };
    for (const char *k : kResourceBlocks)
        if (key == k)
            return 13; // block
    return 0;
}

const char *translatedName(const std::string &key, bool spanish)
{
    for (int i = 0; i < kNewFeatureDefCount; ++i)
    {
        const NewFeatureDef &def = kNewFeatureDefs[i];
        if (key == def.key)
            return spanish ? def.spanish : def.english;
    }
    for (int i = 0; i < kNewFeatureCraftItemCount; ++i)
    {
        const NewFeatureCraftItemDef &def = kNewFeatureCraftItemDefs[i];
        if (key == def.key)
            return spanish ? def.spanish : def.english;
    }
    return Mojang1165Names::find(key, spanish);
}

bool enabledForWorld(World *world)
{
    if (world == nullptr)
        return false;
    WorldInfo *info = world->getWorldInfo();
    return info != nullptr && info->isNewFeaturesEnabled();
}

bool enabledForCurrentWorld()
{
    Minecraft *mc = Minecraft::getMinecraft();
    return mc != nullptr && enabledForWorld(mc->theWorld);
}
}
