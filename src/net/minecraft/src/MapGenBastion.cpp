#include "MapGenBastion.h"

#include <cstdint>
#include <memory>

#include "BastionData1165.h"
#include "Block.h"
#include "EntityHoglin.h"
#include "EntityPiglin.h"
#include "Item.h"
#include "ItemStack.h"
#include "LootTable1165.h"
#include "Nether1165Generator.h"
#include "NewFeature1165Items.h"
#include "NewFeatures.h"
#include "TileEntityChest.h"
#include "TileEntityMobSpawner.h"
#include "World.h"
#include "java/Random.h"
#include "java/System.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"

namespace
{
using namespace Structures1165;

// Mojang 1.16.5 StructureSettings.DEFAULTS.get(BASTION_REMNANT):
// spacing=27, separation=4, salt=30084232; start Y=33; max jigsaw depth=6;
// max assembly distance=80 blocks from start center.
constexpr int_t kBastionSpacing = 27;
constexpr int_t kBastionSeparation = 4;
constexpr int_t kBastionSalt = 30084232;
constexpr int_t kBastionStartY = 33;
constexpr int_t kBastionMaxDepth = 6;
constexpr int_t kBastionMaxDist = 80;
// Bounded piece limit: real 1.16.5 bastions assemble ~48..178 pieces (treasure
// room is largest). 256 fits every real bastion with zero truncation while
// keeping assembly stack usage strictly bounded on 64 MB Xbox / 32 MB PS2.
constexpr int_t kMaxBastionPieces = 256;
constexpr int_t kMaxPoolWeighted = 32;
constexpr int_t kMaxTemplateJigsaws = 32;

int_t floorDiv(int_t a, int_t b)
{
    int_t q = a / b;
    int_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0)))
        --q;
    return q;
}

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

bool boxContains(const StructureBoundingBox &outer, const StructureBoundingBox &inner)
{
    return inner.minX >= outer.minX && inner.maxX <= outer.maxX
        && inner.minY >= outer.minY && inner.maxY <= outer.maxY
        && inner.minZ >= outer.minZ && inner.maxZ <= outer.maxZ;
}

template <typename T>
void shuffleArray(T *arr, int_t count, Random &random)
{
    for (int_t i = count - 1; i > 0; --i)
    {
        const int_t j = random.nextInt(i + 1);
        T tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

// Mojang 1.16.5 ProcessorLists.java:372-587 (first matching rule wins).
void applyBastionProcessor(
    BastionProcessor1165 proc,
    BlockKind1165 &kind,
    std::uint8_t &meta,
    int_t ly,
    int_t wx, int_t wy, int_t wz,
    std::uint32_t seedSalt)
{
    if (proc == BPROC_NONE || kind == BK_VOID || kind == BK_AIR)
        return;

    auto roll = [&](std::uint32_t ruleIdx, float prob) -> bool {
        return hashFloat(wx, wy, wz, seedSalt ^ (ruleIdx * 0x9E3779B9u)) < prob;
    };

    auto tryRemoveAddGilded = [&](std::uint32_t baseRule) {
        if (kind == BK_GILDED_BLACKSTONE && roll(baseRule, 0.5f))
        {
            kind = BK_BLACKSTONE;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(baseRule + 1u, 0.01f))
        {
            kind = BK_GILDED_BLACKSTONE;
            meta = 0;
        }
    };

    switch (proc)
    {
    case BPROC_BOTTOM_RAMPART:
        if (kind == BK_MAGMA_BLOCK && roll(1u, 0.75f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_CRACKED_POLISHED_BLACKSTONE_BRICKS && roll(2u, 0.15f))
        {
            kind = BK_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_TREASURE_ROOMS:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.35f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_CHISELED_POLISHED_BLACKSTONE && roll(2u, 0.10f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_HOUSING:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(2u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_SIDE_WALL_DEGRADATION:
        if (kind == BK_CHISELED_POLISHED_BLACKSTONE && roll(1u, 0.50f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        if (kind == BK_GOLD_BLOCK && roll(2u, 0.10f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_STABLE_DEGRADATION:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.10f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(2u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_GENERIC_DEGRADATION:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(2u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        if (kind == BK_GOLD_BLOCK && roll(3u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(4u);
        break;

    case BPROC_RAMPART_DEGRADATION:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.40f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(2u, 0.01f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(3u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(4u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        if (kind == BK_GOLD_BLOCK && roll(5u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(6u);
        break;

    case BPROC_ENTRANCE_REPLACEMENT:
        if (kind == BK_CHISELED_POLISHED_BLACKSTONE && roll(1u, 0.50f))
        {
            kind = BK_AIR;
            meta = 0;
            return;
        }
        if (kind == BK_GOLD_BLOCK && roll(2u, 0.60f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        tryRemoveAddGilded(3u);
        break;

    case BPROC_BRIDGE:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS && roll(1u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        if (kind == BK_BLACKSTONE && roll(2u, 0.0001f))
        {
            kind = BK_AIR;
            meta = 0;
        }
        break;

    case BPROC_ROOF:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS)
        {
            if (roll(1u, 0.30f))
            {
                kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
                meta = 0;
                return;
            }
            if (roll(2u, 0.15f))
            {
                kind = BK_AIR;
                meta = 0;
                return;
            }
            if (roll(3u, 0.30f))
            {
                kind = BK_BLACKSTONE;
                meta = 0;
                return;
            }
        }
        break;

    case BPROC_HIGH_WALL:
        if (kind == BK_POLISHED_BLACKSTONE_BRICKS)
        {
            if (roll(1u, 0.01f))
            {
                kind = BK_AIR;
                meta = 0;
                return;
            }
            if (roll(2u, 0.50f))
            {
                kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
                meta = 0;
                return;
            }
            if (roll(3u, 0.30f))
            {
                kind = BK_BLACKSTONE;
                meta = 0;
                return;
            }
        }
        if (kind == BK_GILDED_BLACKSTONE && roll(4u, 0.50f))
        {
            kind = BK_BLACKSTONE;
            meta = 0;
        }
        break;

    case BPROC_HIGH_RAMPART:
        if (kind == BK_GOLD_BLOCK && roll(1u, 0.30f))
        {
            kind = BK_CRACKED_POLISHED_BLACKSTONE_BRICKS;
            meta = 0;
            return;
        }
        // AxisAlignedLinearPosTest(0.0f, 0.05f, 0, 100, Axis.Y): erode higher ramparts.
        if (kind != BK_CHEST && kind != BK_SPAWNER_MAGMA)
        {
            float t = static_cast<float>(ly) / 100.0f;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            if (roll(2u, t * 0.05f))
            {
                kind = BK_AIR;
                meta = 0;
                return;
            }
        }
        if (kind == BK_GILDED_BLACKSTONE && roll(3u, 0.50f))
        {
            kind = BK_BLACKSTONE;
            meta = 0;
        }
        break;

    default:
        break;
    }
}

void spawnBastionEntity(World *world, Random &random, EntityKind1165 kind, int_t wx, int_t wy, int_t wz)
{
    if (world == nullptr || world->multiplayerWorld)
        return;

    const double px = static_cast<double>(wx) + 0.5;
    const double py = static_cast<double>(wy);
    const double pz = static_cast<double>(wz) + 0.5;
    const float yaw = random.nextFloat() * 360.0f;

    if (kind == ENT1165_PIGLIN_CROSSBOW || kind == ENT1165_PIGLIN_SWORD)
    {
        EntityPiglin *piglin = new EntityPiglin(world);
        piglin->setLocationAndAngles(px, py, pz, yaw, 0.0f);
        piglin->initCreature();
        // Bastion template piglins are persistent adults with the template's weapon.
        piglin->setBaby(false);
        Item *weapon = (kind == ENT1165_PIGLIN_CROSSBOW && Mojang1165Items::crossbow != nullptr)
            ? Mojang1165Items::crossbow
            : Item::swordGold;
        if (weapon != nullptr)
            piglin->setItemSlot(EntityAbstractPiglin::MAINHAND, new ItemStack(weapon));
        piglin->setPersistenceRequired();
        world->entityJoinedWorld(piglin);
    }
    else if (kind == ENT1165_PIGLIN_BRUTE)
    {
        EntityPiglinBrute *brute = new EntityPiglinBrute(world);
        // setLocationAndAngles MUST precede initCreature() so Mem::HOME records
        // the bastion patrol position rather than (0, 0, 0).
        brute->setLocationAndAngles(px, py, pz, yaw, 0.0f);
        brute->initCreature();
        brute->setPersistenceRequired();
        world->entityJoinedWorld(brute);
    }
    else if (kind == ENT1165_HOGLIN)
    {
        EntityHoglin *hoglin = new EntityHoglin(world);
        hoglin->setLocationAndAngles(px, py, pz, yaw, 0.0f);
        hoglin->initCreature();
        hoglin->setPersistenceRequired();
        world->entityJoinedWorld(hoglin);
    }
}

struct PlacedPieceNode
{
    std::uint8_t templateId;
    BastionProcessor1165 processor;
    Rot1165 rot;
    int_t originX;
    int_t originY;
    int_t originZ;
    StructureBoundingBox box;
    int_t scopeOwner; // -1 = outer maxBounds; >= 0 = index of enclosing parent piece
};

struct BfsQueueEntry
{
    int_t pieceIdx;
    std::uint8_t depth;
};

} // namespace

// --- ComponentBastionPiece ---

ComponentBastionPiece::ComponentBastionPiece(
    std::uint8_t tplId,
    BastionProcessor1165 proc,
    Rot1165 r,
    int_t ox,
    int_t oy,
    int_t oz)
    : StructureComponent(0),
      templateId(tplId),
      processor(proc),
      rot(r),
      originX(ox),
      originY(oy),
      originZ(oz)
{
    const TemplateDesc1165 &desc = kBastionTemplates[templateId];
    boundingBox.reset(new StructureBoundingBox(
        computeTemplateBounds(desc, MIRROR_NONE, rot, 0, 0, originX, originY, originZ)));
}

bool ComponentBastionPiece::addComponentParts(World *world, Random &random, const StructureBoundingBox &chunkBounds)
{
    if (world == nullptr || templateId >= 167)
        return false;

    const TemplateDesc1165 &desc = kBastionTemplates[templateId];
    const std::uint32_t seedSalt = static_cast<std::uint32_t>(world->getSeed() & 0xFFFFFFFFULL);

    // Stream template voxels directly from .rdata RLE blob with zero heap allocations.
    // BK_AIR IS placed (matching 1.16.5 BlockIgnoreProcessor.STRUCTURE_BLOCK) so
    // bastion interiors carve cleanly through Nether terrain; BK_VOID is skipped.
    forEachTemplateVoxel(desc, kBastionRle, [&](int_t lx, int_t ly, int_t lz, std::uint8_t palIdx) {
        int_t wx, wy, wz;
        transformLocalPos(lx, ly, lz, MIRROR_NONE, rot, 0, 0, originX, originY, originZ, wx, wy, wz);
        if (!chunkBounds.isVecInside(wx, wy, wz) || wy <= 1 || wy >= 126)
            return;

        const TemplateState1165 &st = kBastionPalette[palIdx];
        BlockKind1165 kind = st.kind;
        std::uint8_t meta = transformMeta(st.rotKind, st.meta, MIRROR_NONE, rot);

        applyBastionProcessor(processor, kind, meta, ly, wx, wy, wz, seedSalt);

        int_t blockId = -1;
        int_t outMeta = 0;
        if (!resolveBlock1165(kind, meta, blockId, outMeta))
            return;

        world->setBlockAndMetadata(wx, wy, wz, blockId, outMeta);

        if (kind == BK_SPAWNER_MAGMA)
        {
            TileEntityMobSpawner *spawner =
                dynamic_cast<TileEntityMobSpawner *>(world->getBlockTileEntity(wx, wy, wz));
            if (spawner != nullptr)
                spawner->setMobID("LavaSlime");
        }
    });

    // Populate any loot chests inside chunkBounds.
    for (std::uint8_t ci = 0; ci < desc.chestCount; ++ci)
    {
        const TemplateChest1165 &ch = kBastionChests[desc.chestStart + ci];
        int_t wx, wy, wz;
        transformLocalPos(ch.x, ch.y, ch.z, MIRROR_NONE, rot, 0, 0, originX, originY, originZ, wx, wy, wz);
        if (!chunkBounds.isVecInside(wx, wy, wz))
            continue;
        if (Block::chest != nullptr && world->getBlockId(wx, wy, wz) == Block::chest->blockID)
        {
            TileEntityChest *te = dynamic_cast<TileEntityChest *>(world->getBlockTileEntity(wx, wy, wz));
            if (te != nullptr)
                LootTable1165::fillChest(ch.lootTable, te, random);
        }
    }

    // Spawn bastion inhabitants (piglins, piglin brutes, hoglins) inside chunkBounds.
    for (std::uint8_t ei = 0; ei < desc.entityCount; ++ei)
    {
        const TemplateEntity1165 &ent = kBastionEntities[desc.entityStart + ei];
        int_t wx, wy, wz;
        transformLocalPos(ent.x, ent.y, ent.z, MIRROR_NONE, rot, 0, 0, originX, originY, originZ, wx, wy, wz);
        if (!chunkBounds.isVecInside(wx, wy, wz) || wy <= 1 || wy >= 125)
            continue;
#if PLATFORM_XBOX || PLATFORM_PS2
        // Consoles spawn half of the template inhabitants (26-41 per bastion in
        // 1.16.5). Console 09-12-2026: the Nether already sits at 6-10 MB free
        // and 31 skeletons by a fortress ran it out of memory; piglins carry a
        // Brain each. The pick hashes the position, not the Random, so the
        // chests and blocks placed after this stay the same as on PC.
        if (((wx * 31 + wz * 17 + wy * 7) & 1) != 0)
            continue;
#endif
        spawnBastionEntity(world, random, ent.kind, wx, wy, wz);
    }

    return true;
}

// --- StructureBastionStart ---

StructureBastionStart::StructureBastionStart(World *world, Random &random, int_t chunkX, int_t chunkZ)
{
    (void)world;
#if MC_LOG_LEVEL >= 1
    const long_t startNs = System::nanoTime();
#endif

    // Pick one of the 4 bastion variants from pool 0 (minecraft:bastion/starts).
    const BastionPool1165 &startPool = kBastionPools[0];
    int_t totalStartWeight = 0;
    for (std::uint8_t i = 0; i < startPool.entryCount; ++i)
        totalStartWeight += kBastionPoolEntries[startPool.entryStart + i].weight;

    int_t pick = random.nextInt(totalStartWeight > 0 ? totalStartWeight : 1);
    const BastionPoolEntry1165 *startEntry = &kBastionPoolEntries[startPool.entryStart];
    for (std::uint8_t i = 0; i < startPool.entryCount; ++i)
    {
        const BastionPoolEntry1165 &e = kBastionPoolEntries[startPool.entryStart + i];
        pick -= e.weight;
        if (pick < 0)
        {
            startEntry = &e;
            break;
        }
    }

    const Rot1165 startRot = static_cast<Rot1165>(random.nextInt(4));
    const int_t startX = chunkX * 16;
    const int_t startY = kBastionStartY;
    const int_t startZ = chunkZ * 16;

    const StructureBoundingBox startBox = computeTemplateBounds(
        kBastionTemplates[startEntry->templateId], MIRROR_NONE, startRot, 0, 0, startX, startY, startZ);

    const int_t centerX = (startBox.minX + startBox.maxX) / 2;
    const int_t centerZ = (startBox.minZ + startBox.maxZ) / 2;
    const StructureBoundingBox maxBounds(
        centerX - kBastionMaxDist, startBox.minY - kBastionMaxDist, centerZ - kBastionMaxDist,
        centerX + kBastionMaxDist, startBox.minY + kBastionMaxDist, centerZ + kBastionMaxDist);

    // Bounded single-allocation BFS assembly (no VoxelShapes, <512 B stack frame,
    // ~13 KB temporary buffer freed immediately on return).
    // Each piece tracks scopeOwner (enclosing parent box or -1 for maxBounds),
    // which is equivalent to 1.16.5 JigsawPlacement's per-parent innerFree / outerFree
    // VoxelShape AABB carving.
    std::unique_ptr<PlacedPieceNode[]> placed(new PlacedPieceNode[kMaxBastionPieces]);
    std::unique_ptr<BfsQueueEntry[]> queue(new BfsQueueEntry[kMaxBastionPieces]);
    int_t placedCount = 0;
    int_t qHead = 0;
    int_t qTail = 0;

    placed[placedCount++] = {
        startEntry->templateId, startEntry->processor, startRot,
        startX, startY, startZ, startBox, -1
    };
    queue[qTail++] = { 0, 0 };

    while (qHead < qTail && placedCount < kMaxBastionPieces)
    {
        const BfsQueueEntry cur = queue[qHead++];
        if (cur.depth >= kBastionMaxDepth)
            continue;

        const PlacedPieceNode &parent = placed[cur.pieceIdx];
        const TemplateDesc1165 &pDesc = kBastionTemplates[parent.templateId];
        if (pDesc.jigsawCount == 0)
            continue;

        int_t pJigIdx[kMaxTemplateJigsaws];
        const int_t pJigCount = pDesc.jigsawCount < kMaxTemplateJigsaws
            ? static_cast<int_t>(pDesc.jigsawCount)
            : kMaxTemplateJigsaws;
        for (int_t i = 0; i < pJigCount; ++i)
            pJigIdx[i] = static_cast<int_t>(pDesc.jigsawStart) + i;
        shuffleArray(pJigIdx, pJigCount, random);

        for (int_t ji = 0; ji < pJigCount && placedCount < kMaxBastionPieces; ++ji)
        {
            const TemplateJigsaw1165 &jA = kBastionJigsaws[pJigIdx[ji]];
            if (jA.poolId >= 60)
                continue;

            int_t ax, ay, az;
            transformLocalPos(jA.x, jA.y, jA.z, MIRROR_NONE, parent.rot, 0, 0,
                              parent.originX, parent.originY, parent.originZ, ax, ay, az);
            const std::uint8_t frontA = rotateDir(jA.frontDir, parent.rot);
            const std::uint8_t topA = rotateDir(jA.topDir, parent.rot);

            int_t stepX, stepY, stepZ;
            dirStep(frontA, stepX, stepY, stepZ);
            const int_t tx = ax + stepX;
            const int_t ty = ay + stepY;
            const int_t tz = az + stepZ;

            const bool isInsideParent = parent.box.isVecInside(tx, ty, tz);
            const int_t scope = isInsideParent ? cur.pieceIdx : parent.scopeOwner;
            const StructureBoundingBox &container = (scope >= 0) ? placed[scope].box : maxBounds;

            // Expand weighted pool entries into stack buffer and shuffle (max total weight = 15).
            const BastionPool1165 &pool = kBastionPools[jA.poolId];
            std::uint16_t candEntries[kMaxPoolWeighted];
            int_t candCount = 0;
            for (std::uint8_t e = 0; e < pool.entryCount && candCount < kMaxPoolWeighted; ++e)
            {
                const std::uint16_t idx = static_cast<std::uint16_t>(pool.entryStart + e);
                const std::uint8_t w = kBastionPoolEntries[idx].weight;
                for (std::uint8_t k = 0; k < w && candCount < kMaxPoolWeighted; ++k)
                    candEntries[candCount++] = idx;
            }
            shuffleArray(candEntries, candCount, random);

            bool attached = false;
            for (int_t ci = 0; ci < candCount && !attached; ++ci)
            {
                const BastionPoolEntry1165 &ce = kBastionPoolEntries[candEntries[ci]];
                const TemplateDesc1165 &cDesc = kBastionTemplates[ce.templateId];
                if (cDesc.jigsawCount == 0)
                    continue;

                Rot1165 rots[4] = { ROT_NONE, ROT_CW_90, ROT_CW_180, ROT_CCW_90 };
                shuffleArray(rots, 4, random);

                int_t cJigIdx[kMaxTemplateJigsaws];
                const int_t cJigCount = cDesc.jigsawCount < kMaxTemplateJigsaws
                    ? static_cast<int_t>(cDesc.jigsawCount)
                    : kMaxTemplateJigsaws;
                for (int_t i = 0; i < cJigCount; ++i)
                    cJigIdx[i] = static_cast<int_t>(cDesc.jigsawStart) + i;

                for (int_t ri = 0; ri < 4 && !attached; ++ri)
                {
                    const Rot1165 cRot = rots[ri];
                    shuffleArray(cJigIdx, cJigCount, random);

                    for (int_t cji = 0; cji < cJigCount; ++cji)
                    {
                        const TemplateJigsaw1165 &jB = kBastionJigsaws[cJigIdx[cji]];
                        if (jA.targetId != jB.nameId)
                            continue;
                        const std::uint8_t frontB = rotateDir(jB.frontDir, cRot);
                        if (frontA != oppositeDir(frontB))
                            continue;
                        if (jA.rollable == 0)
                        {
                            const std::uint8_t topB = rotateDir(jB.topDir, cRot);
                            if (topA != topB)
                                continue;
                        }

                        int_t rx, ry, rz;
                        transformLocalPos(jB.x, jB.y, jB.z, MIRROR_NONE, cRot, 0, 0, 0, 0, 0, rx, ry, rz);
                        const int_t cox = tx - rx;
                        const int_t coy = ty - ry;
                        const int_t coz = tz - rz;

                        const StructureBoundingBox cBox = computeTemplateBounds(
                            cDesc, MIRROR_NONE, cRot, 0, 0, cox, coy, coz);

                        if (!boxContains(container, cBox))
                            continue;

                        bool collides = false;
                        for (int_t k = 0; k < placedCount; ++k)
                        {
                            if (placed[k].scopeOwner == scope && placed[k].box.intersectsWith(cBox))
                            {
                                collides = true;
                                break;
                            }
                        }
                        if (collides)
                            continue;

                        const int_t newIdx = placedCount++;
                        placed[newIdx] = {
                            ce.templateId, ce.processor, cRot,
                            cox, coy, coz, cBox, scope
                        };
                        queue[qTail++] = { newIdx, static_cast<std::uint8_t>(cur.depth + 1) };
                        attached = true;
                        break;
                    }
                }
            }
        }
    }

    components.reserve(static_cast<std::size_t>(placedCount));
    for (int_t i = 0; i < placedCount; ++i)
    {
        const PlacedPieceNode &p = placed[i];
        components.push_back(new ComponentBastionPiece(
            p.templateId, p.processor, p.rot, p.originX, p.originY, p.originZ));
    }
    updateBoundingBox();

#if MC_LOG_LEVEL >= 1
    const long_t elapsedUs = (System::nanoTime() - startNs) / 1000LL;
    MC_LOG_INFO("bastion", "assembled chunk=(%d,%d) startTpl=%u pieces=%d time=%.2fms",
                chunkX, chunkZ, static_cast<unsigned>(startEntry->templateId),
                placedCount, static_cast<double>(elapsedUs) / 1000.0);
#endif
}

// --- MapGenBastion ---

MapGenBastion::MapGenBastion(const Nether1165::Generator *modernGen)
    : modernGenerator(modernGen)
{
}

bool MapGenBastion::canSpawnStructureAtCoords(int_t chunkX, int_t chunkZ)
{
    if (worldObj == nullptr || modernGenerator == nullptr || !NewFeatures::enabledForWorld(worldObj))
        return false;

    // 1. Mojang 1.16.5 StructureFeature.getPotentialFeatureChunk (spacing=27, sep=4, salt=30084232).
    const int_t rx = floorDiv(chunkX, kBastionSpacing);
    const int_t rz = floorDiv(chunkZ, kBastionSpacing);
    const long_t regionSeed = static_cast<long_t>(rx) * 341873128712LL
                            + static_cast<long_t>(rz) * 132897987541LL
                            + worldObj->getSeed()
                            + static_cast<long_t>(kBastionSalt);
    Random regionRng(regionSeed);
    const int_t candX = rx * kBastionSpacing + regionRng.nextInt(kBastionSpacing - kBastionSeparation);
    const int_t candZ = rz * kBastionSpacing + regionRng.nextInt(kBastionSpacing - kBastionSeparation);
    if (chunkX != candX || chunkZ != candZ)
        return false;

    // 2. Mojang 1.16.5 BastionFeature.isFeatureChunk: 60% bastion (nextInt(5) >= 2).
    Random featureRng(worldObj->getSeed());
    const long_t a = featureRng.nextLong();
    const long_t b = featureRng.nextLong();
    featureRng.setSeed((static_cast<long_t>(chunkX) * a) ^ (static_cast<long_t>(chunkZ) * b) ^ worldObj->getSeed());
    if (featureRng.nextInt(5) < 2)
        return false;

    // 3. Biome filter (VanillaBiomes.java): allowed in all 1.16.5 Nether biomes
    // EXCEPT Basalt Deltas. Pure math via Nether1165::Generator (zero chunk loading).
    const int_t biome = modernGenerator->noiseBiome((chunkX * 16 + 8) >> 2, (chunkZ * 16 + 8) >> 2);
    if (biome == Nether1165::BASALT_DELTAS)
        return false;

    return true;
}

StructureStart *MapGenBastion::getStructureStart(int_t chunkX, int_t chunkZ)
{
    return new StructureBastionStart(worldObj, rand, chunkX, chunkZ);
}
