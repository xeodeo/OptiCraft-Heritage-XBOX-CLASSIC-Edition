#include "MapGenRuinedPortal.h"

#include <cmath>
#include <cstdint>

#include "BiomeGenBase.h"
#include "Block.h"
#include "BlockLeaves.h"
#include "BlockVine.h"
#include "LootTable1165.h"
#include "Material.h"
#include "NewFeatures.h"
#include "RuinedPortalData1165.h"
#include "TileEntityChest.h"
#include "World.h"
#include "WorldChunkManager.h"
#include "java/Random.h"

namespace
{
using namespace Structures1165;

// Mojang 1.16.5 StructureSettings / NoiseGeneratorSettings:
// Overworld ruined_portal: spacing=40, separation=15, salt=34222645.
// Nether ruined_portal:    spacing=25, separation=10, salt=34222645.
constexpr int_t kOverworldSpacing = 40;
constexpr int_t kOverworldSeparation = 15;
constexpr int_t kNetherSpacing = 25;
constexpr int_t kNetherSeparation = 10;
constexpr int_t kRuinedPortalSalt = 34222645;

int_t floorDiv(int_t a, int_t b)
{
    int_t q = a / b;
    int_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0)))
        --q;
    return q;
}

// Fast deterministic per-block hash -> [0, 1) so processor probabilities stay
// consistent across chunk boundaries without advancing a shared RNG.
std::uint32_t hashPos(int_t x, int_t y, int_t z, std::uint32_t salt)
{
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u
                    ^ static_cast<std::uint32_t>(y) * 668265263u
                    ^ static_cast<std::uint32_t>(z) * 2147483647u
                    ^ salt;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

float hashFloat(int_t x, int_t y, int_t z, std::uint32_t salt)
{
    return static_cast<float>(hashPos(x, y, z, salt) & 0xFFFFFFu) / 16777216.0f;
}

bool isLavaId(int_t blockId)
{
    return (Block::lavaStill != nullptr && blockId == Block::lavaStill->blockID)
        || (Block::lavaMoving != nullptr && blockId == Block::lavaMoving->blockID);
}

bool isWaterOrIceId(int_t blockId)
{
    return (Block::waterStill != nullptr && blockId == Block::waterStill->blockID)
        || (Block::waterMoving != nullptr && blockId == Block::waterMoving->blockID)
        || (Block::ice != nullptr && blockId == Block::ice->blockID);
}

bool isSurfaceStopBlock(int_t blockId, bool ignoreFluids)
{
    if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE)
        return false;
    Block *b = Block::blocksList[blockId];
    if (b == nullptr)
        return false;
    if (ignoreFluids && (isWaterOrIceId(blockId) || isLavaId(blockId)))
        return false;
    Material *mat = b->blockMaterial;
    if (mat == nullptr)
        return false;
    if (mat == Material::air || mat == Material::plants || mat == Material::leaves
        || mat == Material::vine || mat == Material::snow || mat == Material::fire)
        return false;
    if (Block::wood != nullptr && blockId == Block::wood->blockID)
        return false;
    return mat->getIsSolid() || (!ignoreFluids && mat->getIsLiquid());
}

bool isSolidNonProtectedGround(int_t blockId)
{
    if (blockId <= 0 || blockId >= Block::BLOCK_REGISTRY_SIZE)
        return false;
    Block *b = Block::blocksList[blockId];
    if (b == nullptr || b->blockMaterial == nullptr)
        return false;
    if (!b->blockMaterial->getIsSolid())
        return false;
    if (Block::bedrock != nullptr && blockId == Block::bedrock->blockID)
        return false;
    if (Block::obsidian != nullptr && blockId == Block::obsidian->blockID)
        return false;
    if (Block::cryingObsidian != nullptr && blockId == Block::cryingObsidian->blockID)
        return false;
    if (Block::blockGold != nullptr && blockId == Block::blockGold->blockID)
        return false;
    if (Block::chest != nullptr && blockId == Block::chest->blockID)
        return false;
    if (Block::netherrack != nullptr && blockId == Block::netherrack->blockID)
        return false;
    if (Block::magmaBlock != nullptr && blockId == Block::magmaBlock->blockID)
        return false;
    return true;
}

bool isAirOrReplaceableLiquid(int_t blockId)
{
    if (blockId == 0)
        return true;
    if (isWaterOrIceId(blockId) || isLavaId(blockId))
        return true;
    if (blockId > 0 && blockId < Block::BLOCK_REGISTRY_SIZE && Block::blocksList[blockId] != nullptr)
    {
        Material *mat = Block::blocksList[blockId]->blockMaterial;
        if (mat == Material::plants || mat == Material::vine || mat == Material::snow || mat == Material::fire)
            return true;
    }
    return false;
}

// Mojang 1.16.5 BlackstoneReplaceProcessor (used for Nether ruined portals).
void applyBlackstoneReplace(BlockKind1165 &kind, std::uint8_t &meta)
{
    switch (kind)
    {
    case BK_STONE:
    case BK_COBBLESTONE:
    case BK_MOSSY_COBBLESTONE:
        kind = BK_BLACKSTONE;
        meta = 0;
        break;
    case BK_STONE_BRICKS:
    case BK_MOSSY_STONE_BRICKS:
        kind = BK_POLISHED_BLACKSTONE_BRICKS;
        meta = 0;
        break;
    case BK_CRACKED_STONE_BRICKS:
        kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
        meta = 0;
        break;
    case BK_CHISELED_STONE_BRICKS:
        kind = BK_CHISELED_POLISHED_BLACKSTONE;
        meta = 0;
        break;
    case BK_STONE_BRICK_STAIRS:
    case BK_MOSSY_STONE_BRICK_STAIRS:
        kind = BK_POLISHED_BLACKSTONE_BRICK_STAIRS;
        break;
    case BK_STONE_BRICK_SLAB:
        kind = BK_POLISHED_BLACKSTONE_BRICK_SLAB;
        meta = static_cast<std::uint8_t>(meta & 8u);
        break;
    case BK_STONE_BRICK_DOUBLE_SLAB:
        kind = BK_POLISHED_BLACKSTONE_BRICK_DOUBLE_SLAB;
        meta = 0;
        break;
    case BK_STONE_SLAB:
        kind = BK_BLACKSTONE_SLAB;
        meta = static_cast<std::uint8_t>(meta & 8u);
        break;
    case BK_STONE_DOUBLE_SLAB:
        kind = BK_BLACKSTONE_DOUBLE_SLAB;
        meta = 0;
        break;
    case BK_STONE_BRICK_WALL:
        // polished_blackstone_brick_wall is absent in NewFeatures; degrade to blackstone_wall.
        kind = BK_BLACKSTONE_WALL;
        meta = 0;
        break;
    case BK_IRON_BARS:
        kind = BK_CHAIN;
        meta = 0; // vertical Y axis
        break;
    default:
        break;
    }
}

RuinedPortalType1165 classifyOverworldBiome(BiomeGenBase *biome)
{
    if (biome == nullptr)
        return RP_TYPE_STANDARD;
    if (biome == BiomeGenBase::desert || biome == BiomeGenBase::desertHills)
        return RP_TYPE_DESERT;
    if (biome == BiomeGenBase::jungle || biome == BiomeGenBase::jungleHills)
        return RP_TYPE_JUNGLE;
    if (biome == BiomeGenBase::swampland)
        return RP_TYPE_SWAMP;
    if (biome == BiomeGenBase::extremeHills || biome == BiomeGenBase::extremeHillsEdge
        || biome == BiomeGenBase::iceMountains)
        return RP_TYPE_MOUNTAIN;
    if (biome == BiomeGenBase::ocean || biome == BiomeGenBase::frozenOcean)
        return RP_TYPE_OCEAN;
    return RP_TYPE_STANDARD;
}

} // namespace

// --- ComponentRuinedPortal ---

ComponentRuinedPortal::ComponentRuinedPortal(
    std::uint8_t tplId,
    RuinedPortalType1165 type,
    RuinedPortalVertical1165 vert,
    const RuinedPortalProps1165 &p,
    Mirror1165 mir,
    Rot1165 r,
    int_t ox,
    int_t oz)
    : StructureComponent(0),
      templateId(tplId),
      portalType(type),
      verticalPlacement(vert),
      props(p),
      mirror(mir),
      rot(r),
      originX(ox),
      originZ(oz),
      pivotX(0),
      pivotZ(0),
      placedY(-1)
{
    const TemplateDesc1165 &desc = kRuinedPortalTemplates[templateId];
    pivotX = static_cast<int_t>(desc.sx) / 2;
    pivotZ = static_cast<int_t>(desc.sz) / 2;

    // Expand XZ bounds by 4 blocks beyond the template so spreadNetherrack works
    // seamlessly across chunk borders without clipping at template edges.
    // Y spans [0..127] until resolvePlacedY locks the terrain-adapted Y.
    StructureBoundingBox tpl = computeTemplateBounds(desc, mirror, rot, pivotX, pivotZ, originX, 0, originZ);
    boundingBox.reset(new StructureBoundingBox(
        tpl.minX - 4, 0, tpl.minZ - 4,
        tpl.maxX + 4, 127, tpl.maxZ + 4));
}

int_t ComponentRuinedPortal::resolvePlacedY(World *world, const StructureBoundingBox &chunkBounds)
{
    if (placedY >= 0)
        return placedY;

    const TemplateDesc1165 &desc = kRuinedPortalTemplates[templateId];
    const StructureBoundingBox tpl = computeTemplateBounds(desc, mirror, rot, pivotX, pivotZ, originX, 0, originZ);

    // Deterministic RNG for Y choices (UNDERGROUND / IN_MOUNTAIN / IN_NETHER).
    Random yRand(world->getSeed() ^ (static_cast<long_t>(originX) * 341873128712LL)
                 ^ (static_cast<long_t>(originZ) * 132897987541LL) ^ 0x525059LL);

    if (verticalPlacement == RP_VERT_IN_NETHER)
    {
        // Mojang 1.16.5 RuinedPortalFeature.findSuitableY (IN_NETHER):
        // Search for an open air pocket above solid ground between Y=32 and Y=100,
        // sampling only already-loaded columns so we never trigger neighbor chunk loads.
        int_t candidates[32];
        int_t candCount = 0;

        const int_t sampleX = (tpl.minX + tpl.maxX) / 2;
        const int_t sampleZ = (tpl.minZ + tpl.maxZ) / 2;
        int_t sx = sampleX;
        int_t sz = sampleZ;
        if (!world->chunkExists(sx >> 4, sz >> 4))
        {
            sx = (chunkBounds.minX + chunkBounds.maxX) / 2;
            sz = (chunkBounds.minZ + chunkBounds.maxZ) / 2;
        }

        if (world->chunkExists(sx >> 4, sz >> 4))
        {
            const int_t maxStartY = 115 - static_cast<int_t>(desc.sy);
            const int_t hi = maxStartY < 100 ? maxStartY : 100;
            for (int_t y = 32; y <= hi && candCount < 32; ++y)
            {
                const int_t below = world->getBlockId(sx, y - 1, sz);
                const int_t at = world->getBlockId(sx, y, sz);
                const int_t above = world->getBlockId(sx, y + 1, sz);
                if (below > 0 && !isLavaId(below) && at == 0 && above == 0)
                    candidates[candCount++] = y;
            }
        }

        if (candCount > 0)
            placedY = candidates[yRand.nextInt(candCount)];
        else
            placedY = 33 + yRand.nextInt(45);
        return placedY;
    }

    // Overworld: measure surface height strictly on loaded columns intersecting tpl
    // (fallback to chunkBounds center if tpl center chunk isn't loaded yet).
    const bool ignoreFluids = (verticalPlacement == RP_VERT_ON_OCEAN_FLOOR);
    int_t minH = 126;
    int_t maxH = 4;
    int_t sumH = 0;
    int_t samples = 0;

    const int_t stepX = (tpl.getXSize() > 4) ? (tpl.getXSize() / 3) : 1;
    const int_t stepZ = (tpl.getZSize() > 4) ? (tpl.getZSize() / 3) : 1;
    for (int_t x = tpl.minX; x <= tpl.maxX; x += stepX)
    {
        for (int_t z = tpl.minZ; z <= tpl.maxZ; z += stepZ)
        {
            if (!world->chunkExists(x >> 4, z >> 4))
                continue;
            int_t h = 63;
            for (int_t y = 124; y >= 5; --y)
            {
                if (isSurfaceStopBlock(world->getBlockId(x, y, z), ignoreFluids))
                {
                    h = y + 1;
                    break;
                }
            }
            if (h < minH) minH = h;
            if (h > maxH) maxH = h;
            sumH += h;
            ++samples;
        }
    }

    if (samples == 0)
    {
        const int_t cx = (chunkBounds.minX + chunkBounds.maxX) / 2;
        const int_t cz = (chunkBounds.minZ + chunkBounds.maxZ) / 2;
        int_t h = 64;
        if (world->chunkExists(cx >> 4, cz >> 4))
        {
            for (int_t y = 124; y >= 5; --y)
            {
                if (isSurfaceStopBlock(world->getBlockId(cx, y, cz), ignoreFluids))
                {
                    h = y + 1;
                    break;
                }
            }
        }
        minH = maxH = sumH = h;
        samples = 1;
    }

    const int_t avgH = sumH / samples;
    const int_t sy = static_cast<int_t>(desc.sy);

    switch (verticalPlacement)
    {
    case RP_VERT_ON_LAND_SURFACE:
        placedY = minH - 1;
        break;
    case RP_VERT_PARTLY_BURIED:
        // Desert ruined portals sink partly into the sand (1.16.5: minY - height/2 + 1).
        placedY = minH - sy / 2 + 1;
        break;
    case RP_VERT_ON_OCEAN_FLOOR:
        placedY = minH - 1;
        break;
    case RP_VERT_IN_MOUNTAIN:
        if (avgH > 72)
            placedY = 70 + yRand.nextInt(avgH - 70);
        else
            placedY = minH - 1;
        break;
    case RP_VERT_UNDERGROUND:
    {
        const int_t maxUnder = minH - sy - 4;
        if (maxUnder > 18)
        {
            const int_t cap = maxUnder < 52 ? maxUnder : 52;
            placedY = 15 + yRand.nextInt(cap - 15 + 1);
        }
        else
        {
            placedY = 15;
        }
        break;
    }
    default:
        placedY = minH - 1;
        break;
    }

    if (placedY < 6) placedY = 6;
    if (placedY + sy > 125) placedY = 125 - sy;
    return placedY;
}

bool ComponentRuinedPortal::addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds)
{
    if (world == nullptr || templateId >= 13)
        return false;

    const int_t baseY = resolvePlacedY(world, chunkBounds);
    const TemplateDesc1165 &desc = kRuinedPortalTemplates[templateId];
    const StructureBoundingBox tplBounds = computeTemplateBounds(
        desc, mirror, rot, pivotX, pivotZ, originX, baseY, originZ);

    // Stream template voxels in-place (zero heap allocation).
    if (tplBounds.intersectsWith(chunkBounds))
    {
        const std::uint32_t seedSalt = static_cast<std::uint32_t>(world->getSeed() & 0xFFFFFFFFULL);
        forEachTemplateVoxel(desc, kRuinedPortalRle, [&](int_t lx, int_t ly, int_t lz, std::uint8_t palIdx) {
            int_t wx, wy, wz;
            transformLocalPos(lx, ly, lz, mirror, rot, pivotX, pivotZ, originX, baseY, originZ, wx, wy, wz);
            if (!chunkBounds.isVecInside(wx, wy, wz) || wy <= 1 || wy >= 127)
                return;

            const TemplateState1165 &st = kRuinedPortalPalette[palIdx];
            BlockKind1165 kind = st.kind;
            std::uint8_t meta = transformMeta(st.rotKind, st.meta, mirror, rot);

            // 1. BlockIgnoreProcessor: skip template air unless airPocket is enabled.
            if (kind == BK_AIR && !props.airPocket)
                return;

            const float rRule = hashFloat(wx, wy, wz, seedSalt ^ 0x13579BDFu);
            const float rAge = hashFloat(wx, wy, wz, seedSalt ^ 0x2468ACE0u);
            const float rAge2 = hashFloat(wx, wy, wz, seedSalt ^ 0x9E3779B9u);

            // 2. RuinedPortalPiece rule processor (gold decay, lava->magma/netherrack, netherrack->magma).
            if (kind == BK_GOLD_BLOCK)
            {
                if (rRule < 0.3f)
                {
                    kind = BK_AIR;
                    meta = 0;
                }
            }
            else if (kind == BK_LAVA)
            {
                if (props.cold)
                {
                    kind = BK_NETHERRACK;
                    meta = 0;
                }
                else if (portalType == RP_TYPE_OCEAN || rRule < 0.2f)
                {
                    kind = BK_MAGMA_BLOCK;
                    meta = 0;
                }
            }
            else if (kind == BK_NETHERRACK && !props.cold)
            {
                if (rRule < 0.07f)
                {
                    kind = BK_MAGMA_BLOCK;
                    meta = 0;
                }
            }

            // 3. BlockAgeProcessor(mossiness) + 15% obsidian -> crying_obsidian.
            if (kind == BK_STONE_BRICKS)
            {
                if (rAge < 0.5f)
                {
                    kind = (rAge2 < props.mossiness) ? BK_MOSSY_STONE_BRICKS : BK_CRACKED_STONE_BRICKS;
                    meta = (kind == BK_MOSSY_STONE_BRICKS) ? 1u : 2u;
                }
            }
            else if (kind == BK_STONE_BRICK_STAIRS)
            {
                if (rAge < 0.5f && rAge2 < props.mossiness)
                    kind = BK_MOSSY_STONE_BRICK_STAIRS;
            }
            else if (kind == BK_OBSIDIAN)
            {
                if (rAge < 0.15f)
                {
                    kind = BK_CRYING_OBSIDIAN;
                    meta = 0;
                }
            }

            // 4. LavaSubmergedBlockProcessor: non-air/non-chest blocks submerged in lava -> obsidian.
            if (kind != BK_AIR && kind != BK_CHEST && isLavaId(world->getBlockId(wx, wy, wz)))
            {
                kind = BK_OBSIDIAN;
                meta = 0;
            }

            // 5. BlackstoneReplaceProcessor (Nether ruined portals).
            if (props.replaceWithBlackstone)
                applyBlackstoneReplace(kind, meta);

            int_t blockId = -1;
            int_t outMeta = 0;
            if (!resolveBlock1165(kind, meta, blockId, outMeta))
                return;

            world->setBlockAndMetadata(wx, wy, wz, blockId, outMeta);
        });

        // Fill loot chests inside chunkBounds.
        for (std::uint8_t ci = 0; ci < desc.chestCount; ++ci)
        {
            const TemplateChest1165 &ch = kRuinedPortalChests[desc.chestStart + ci];
            int_t wx, wy, wz;
            transformLocalPos(ch.x, ch.y, ch.z, mirror, rot, pivotX, pivotZ, originX, baseY, originZ, wx, wy, wz);
            if (!chunkBounds.isVecInside(wx, wy, wz))
                continue;
            if (Block::chest != nullptr && world->getBlockId(wx, wy, wz) == Block::chest->blockID)
            {
                TileEntityChest *te = dynamic_cast<TileEntityChest *>(world->getBlockTileEntity(wx, wy, wz));
                if (te != nullptr)
                    LootTable1165::fillChest(ch.lootTable, te, random);
            }
        }
    }

    applyPostProcessing(world, random, chunkBounds, tplBounds);
    return true;
}

void ComponentRuinedPortal::applyPostProcessing(
    World *world, Random &random, const StructureBoundingBox &chunkBounds, const StructureBoundingBox &tplBounds)
{
    const int_t netherrackId = Block::netherrack != nullptr ? Block::netherrack->blockID : -1;
    const int_t magmaId = Block::magmaBlock != nullptr ? Block::magmaBlock->blockID : netherrackId;
    if (netherrackId < 0)
        return;

    // 1. Netherrack drip columns below solid blocks at the portal's base layer.
    const int_t dripMinX = tplBounds.minX > chunkBounds.minX ? tplBounds.minX : chunkBounds.minX;
    const int_t dripMaxX = tplBounds.maxX < chunkBounds.maxX ? tplBounds.maxX : chunkBounds.maxX;
    const int_t dripMinZ = tplBounds.minZ > chunkBounds.minZ ? tplBounds.minZ : chunkBounds.minZ;
    const int_t dripMaxZ = tplBounds.maxZ < chunkBounds.maxZ ? tplBounds.maxZ : chunkBounds.maxZ;
    const int_t baseY = tplBounds.minY;

    for (int_t wx = dripMinX; wx <= dripMaxX; ++wx)
    {
        for (int_t wz = dripMinZ; wz <= dripMaxZ; ++wz)
        {
            if (baseY <= 2)
                continue;
            const int_t baseBlock = world->getBlockId(wx, baseY, wz);
            if (baseBlock == 0 || isAirOrReplaceableLiquid(baseBlock))
                continue;
            if (random.nextInt(2) != 0)
                continue;

            int_t y = baseY - 1;
            int_t depth = 0;
            while (y >= 2 && depth < 16 && isAirOrReplaceableLiquid(world->getBlockId(wx, y, wz)))
            {
                const int_t id = (!props.cold && random.nextFloat() < 0.07f) ? magmaId : netherrackId;
                world->setBlockAndMetadata(wx, y, wz, id, 0);
                --y;
                ++depth;
            }
        }
    }

    // 2. Spread netherrack / magma onto surrounding ground (Mojang 1.16.5 spreadNetherrack).
    const int_t cx = (tplBounds.minX + tplBounds.maxX) / 2;
    const int_t cz = (tplBounds.minZ + tplBounds.maxZ) / 2;
    const int_t halfSpan = (tplBounds.getXSize() > tplBounds.getZSize() ? tplBounds.getXSize() : tplBounds.getZSize()) / 2;
    int_t radius = halfSpan + 3;
    if (radius > 10) radius = 10;

    const int_t spMinX = (cx - radius) > chunkBounds.minX ? (cx - radius) : chunkBounds.minX;
    const int_t spMaxX = (cx + radius) < chunkBounds.maxX ? (cx + radius) : chunkBounds.maxX;
    const int_t spMinZ = (cz - radius) > chunkBounds.minZ ? (cz - radius) : chunkBounds.minZ;
    const int_t spMaxZ = (cz + radius) < chunkBounds.maxZ ? (cz + radius) : chunkBounds.maxZ;

    for (int_t wx = spMinX; wx <= spMaxX; ++wx)
    {
        for (int_t wz = spMinZ; wz <= spMaxZ; ++wz)
        {
            const float dx = static_cast<float>(wx - cx);
            const float dz = static_cast<float>(wz - cz);
            const float dist = std::sqrt(dx * dx + dz * dz);
            const float maxR = static_cast<float>(radius);
            if (dist > maxR)
                continue;
            const float chance = 1.0f - (dist / (maxR + 1.0f));
            if (random.nextFloat() >= chance * chance * 0.85f)
                continue;

            // Find surface block near baseY without crossing unloaded chunks.
            // Allow scanning up to baseY + 8 so PARTLY_BURIED desert portals still
            // paint the sand surface above their buried base.
            const int_t scanHi = (baseY + 8 < 125) ? (baseY + 8) : 125;
            const int_t scanLo = (baseY - 4 > 2) ? (baseY - 4) : 2;
            for (int_t wy = scanHi; wy >= scanLo; --wy)
            {
                const int_t id = world->getBlockId(wx, wy, wz);
                if (isSolidNonProtectedGround(id))
                {
                    const int_t above = world->getBlockId(wx, wy + 1, wz);
                    if (isAirOrReplaceableLiquid(above))
                    {
                        const int_t rep = (!props.cold && random.nextFloat() < 0.07f) ? magmaId : netherrackId;
                        world->setBlockAndMetadata(wx, wy, wz, rep, 0);
                    }
                    break;
                }
            }
        }
    }

    // 3. Jungle / Swamp vines and Jungle overgrown leaves (strictly inside chunkBounds).
    if (!props.vines && !props.overgrown)
        return;

    const int_t vineId = Block::vine != nullptr ? Block::vine->blockID : -1;
    const int_t leavesId = Block::leaves != nullptr ? Block::leaves->blockID : -1;
    const int_t yLo = tplBounds.minY > 2 ? tplBounds.minY : 2;
    const int_t yHi = tplBounds.maxY < 125 ? tplBounds.maxY : 125;

    // 1.5.2 BlockVine metadata bits: 1=south (+Z), 2=west (-X), 4=north (-Z), 8=east (+X).
    static const int_t kVineDX[4] = {  0,  1,  0, -1 };
    static const int_t kVineDZ[4] = { -1,  0,  1,  0 };
    // Bit points toward the supporting solid block from the vine's air cell.
    static const int_t kVineBit[4] = { 1, 2, 4, 8 };

    for (int_t wx = dripMinX; wx <= dripMaxX; ++wx)
    {
        for (int_t wz = dripMinZ; wz <= dripMaxZ; ++wz)
        {
            for (int_t wy = yLo; wy <= yHi; ++wy)
            {
                const int_t id = world->getBlockId(wx, wy, wz);
                if (id <= 0 || id >= Block::BLOCK_REGISTRY_SIZE || Block::blocksList[id] == nullptr)
                    continue;
                if (!Block::blocksList[id]->isOpaqueCube())
                    continue;

                if (props.overgrown && leavesId > 0 && wy + 1 < 126 && world->getBlockId(wx, wy + 1, wz) == 0)
                {
                    if (random.nextFloat() < 0.30f)
                        world->setBlockAndMetadata(wx, wy + 1, wz, leavesId, 7); // jungle persistent (3 | 4)
                }

                if (props.vines && vineId > 0 && random.nextFloat() < 0.20f)
                {
                    const int_t side = random.nextInt(4);
                    const int_t vx = wx + kVineDX[side];
                    const int_t vz = wz + kVineDZ[side];
                    if (chunkBounds.isVecInside(vx, wy, vz) && world->getBlockId(vx, wy, vz) == 0)
                    {
                        const int_t hangLen = 1 + random.nextInt(4);
                        for (int_t h = 0; h < hangLen && wy - h > 2; ++h)
                        {
                            if (world->getBlockId(vx, wy - h, vz) != 0)
                                break;
                            world->setBlockAndMetadata(vx, wy - h, vz, vineId, kVineBit[side]);
                        }
                    }
                }
            }
        }
    }
}

// --- StructureRuinedPortalStart ---

StructureRuinedPortalStart::StructureRuinedPortalStart(
    World *world, Random &random, int_t chunkX, int_t chunkZ, bool isNether)
{
    RuinedPortalType1165 type = RP_TYPE_NETHER;
    bool isCold = false;
    if (!isNether)
    {
        BiomeGenBase *biome = nullptr;
        if (world != nullptr && world->getWorldChunkManager() != nullptr)
            biome = world->getWorldChunkManager()->getBiomeGenAt(chunkX * 16 + 8, chunkZ * 16 + 8);
        type = classifyOverworldBiome(biome);
        if (biome != nullptr)
            isCold = (biome->temperature < 0.15f);
    }

    // Mojang 1.16.5 RuinedPortalFeature: 5% giant (10..12), 95% normal (0..9).
    const std::uint8_t templateId = (random.nextFloat() < 0.05f)
        ? static_cast<std::uint8_t>(10 + random.nextInt(3))
        : static_cast<std::uint8_t>(random.nextInt(10));

    RuinedPortalProps1165 props;
    RuinedPortalVertical1165 vert = RP_VERT_ON_LAND_SURFACE;

    switch (type)
    {
    case RP_TYPE_DESERT:
        vert = RP_VERT_PARTLY_BURIED;
        props.airPocket = false;
        props.mossiness = 0.0f;
        props.cold = false;
        break;
    case RP_TYPE_JUNGLE:
        vert = RP_VERT_ON_LAND_SURFACE;
        props.airPocket = random.nextFloat() < 0.5f;
        props.mossiness = 0.8f;
        props.overgrown = true;
        props.vines = true;
        props.cold = false;
        break;
    case RP_TYPE_SWAMP:
        vert = RP_VERT_ON_OCEAN_FLOOR;
        props.airPocket = false;
        props.mossiness = 0.5f;
        props.vines = true;
        props.cold = false;
        break;
    case RP_TYPE_MOUNTAIN:
        if (random.nextFloat() < 0.5f)
        {
            vert = RP_VERT_ON_LAND_SURFACE;
            props.airPocket = random.nextFloat() < 0.5f;
        }
        else
        {
            vert = RP_VERT_IN_MOUNTAIN;
            props.airPocket = true;
        }
        props.mossiness = 0.2f;
        props.cold = isCold;
        break;
    case RP_TYPE_OCEAN:
        vert = RP_VERT_ON_OCEAN_FLOOR;
        props.airPocket = false;
        props.mossiness = 0.8f;
        props.cold = isCold;
        break;
    case RP_TYPE_NETHER:
        vert = RP_VERT_IN_NETHER;
        props.airPocket = random.nextFloat() < 0.5f;
        props.mossiness = 0.0f;
        props.replaceWithBlackstone = true;
        props.cold = false;
        break;
    case RP_TYPE_STANDARD:
    default:
        if (random.nextFloat() < 0.5f)
        {
            vert = RP_VERT_UNDERGROUND;
            props.airPocket = true;
        }
        else
        {
            vert = RP_VERT_ON_LAND_SURFACE;
            props.airPocket = random.nextFloat() < 0.5f;
        }
        props.mossiness = 0.2f;
        props.cold = isCold;
        break;
    }

    const Rot1165 rot = static_cast<Rot1165>(random.nextInt(4));
    const Mirror1165 mirror = (random.nextFloat() < 0.5f) ? MIRROR_NONE : MIRROR_FRONT_BACK;

    components.push_back(new ComponentRuinedPortal(
        templateId, type, vert, props, mirror, rot, chunkX * 16, chunkZ * 16));
    updateBoundingBox();
}

// --- MapGenRuinedPortal ---

MapGenRuinedPortal::MapGenRuinedPortal(bool nether)
    : isNether(nether)
{
}

bool MapGenRuinedPortal::canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ)
{
    if (worldObj == nullptr || !NewFeatures::enabledForWorld(worldObj))
        return false;

    const int_t spacing = isNether ? kNetherSpacing : kOverworldSpacing;
    const int_t separation = isNether ? kNetherSeparation : kOverworldSeparation;

    const int_t rx = floorDiv(chunkX, spacing);
    const int_t rz = floorDiv(chunkZ, spacing);

    // Mojang 1.16.5 WorldgenRandom.setLargeFeatureWithSalt(worldSeed, rx, rz, salt).
    const long_t regionSeed = static_cast<long_t>(rx) * 341873128712LL
                            + static_cast<long_t>(rz) * 132897987541LL
                            + worldObj->getSeed()
                            + static_cast<long_t>(kRuinedPortalSalt);
    Random regionRng(regionSeed);

    const int_t candX = rx * spacing + regionRng.nextInt(spacing - separation);
    const int_t candZ = rz * spacing + regionRng.nextInt(spacing - separation);
    return chunkX == candX && chunkZ == candZ;
}

StructureStart *MapGenRuinedPortal::getStructureStart(int_t chunkX, int_t chunkZ)
{
    return new StructureRuinedPortalStart(worldObj, rand, chunkX, chunkZ, isNether);
}
