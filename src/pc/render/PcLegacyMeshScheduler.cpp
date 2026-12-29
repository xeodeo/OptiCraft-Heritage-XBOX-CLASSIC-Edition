#include "pc/render/PcLegacyMeshScheduler.h"

#if PLATFORM_INCREMENTAL_TERRAIN_BUILD

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "java/Arithmetic.h"
#include "net/minecraft/src/Chunk.h"
#include "net/minecraft/src/EntityLivingBase.h"
#include "net/minecraft/src/ExtendedBlockStorage.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/WorldRenderer.h"
#include "pc/tuning/PcLegacyTuning.h"
#include "platform/Log.h"
#include "platform/PlatformCompat.h"
#include "platform/PlatformTuning.h"

namespace
{
    struct PcLegacyMeshCandidate
    {
        WorldRenderer *renderer;
        float distance;
        bool active;
        bool inFrustum;
        bool firstBuild; // in view and nothing published yet: a hole on screen
    };

    static std::vector<PcLegacyMeshCandidate> s_candidates;
    // Sections whose neighbour columns are not loaded yet: they cannot be built.
    static std::vector<PcLegacyMeshCandidate> s_waiting;
    static std::size_t s_waitingTurn = 0;

    // Which columns are loaded, looked up once per scheduler call. Slots are the
    // column modulo 32, wider than any renderer grid plus its border.
    class PcLegacyColumnLookup
    {
    public:
        explicit PcLegacyColumnLookup(World *w) : world(w) { ++stamp; }

        // Same test as pcLegacyBuildRendererStep: the 3x3 columns, or only its own
        // when the section is air.
        bool canBuild(WorldRenderer *renderer)
        {
            const int_t cx = JavaArithmetic::intShr(renderer->posX, 4);
            const int_t cz = JavaArithmetic::intShr(renderer->posZ, 4);
            Column &own = column(cx, cz);
            if (own.chunk == nullptr)
                return false;
            if (own.ready < 0)
            {
                own.ready = 1;
                for (int_t dx = -1; dx <= 1 && own.ready != 0; ++dx)
                    for (int_t dz = -1; dz <= 1; ++dz)
                        if (column(cx + dx, cz + dz).chunk == nullptr)
                        {
                            own.ready = 0;
                            break;
                        }
            }
            if (own.ready != 0)
                return true;
            if (renderer->posY < 0 || own.chunk->isEmptyChunk())
                return false;
            const ExtendedBlockStorage *storage = own.chunk->getBlockStorage(JavaArithmetic::intShr(renderer->posY, 4));
            return storage == nullptr || storage->getIsEmpty();
        }

    private:
        struct Column
        {
            std::uint32_t stamp;
            int_t x, z;
            Chunk *chunk;
            int ready; // -1 not worked out yet
        };

        Column &column(int_t cx, int_t cz)
        {
            Column &c = columns[(cx & 31) * 32 + (cz & 31)];
            if (c.stamp != stamp || c.x != cx || c.z != cz)
            {
                c.stamp = stamp;
                c.x = cx;
                c.z = cz;
                c.chunk = world->chunkExists(cx, cz) ? world->getChunkFromChunkCoords(cx, cz) : nullptr;
                c.ready = -1;
            }
            return c;
        }

        World *world;
        static Column columns[32 * 32];
        static std::uint32_t stamp;
    };
    PcLegacyColumnLookup::Column PcLegacyColumnLookup::columns[32 * 32];
    std::uint32_t PcLegacyColumnLookup::stamp = 0;

    // Scheduler counters since the last take (Xbox profile report).
    static long s_statPending = 0;
    static long s_statSteps = 0;
    static long s_statPublished = 0;
    static long s_statStepUs = 0;
    static long s_statCalls = 0;
    // Why queued sections were not even offered to the builder (220: the
    // console log showed queue=321 steps=0 for minutes, and a queue of 100-228
    // that never drained). clean = already built, frustum = frustum-only pass,
    // far / offFrustum = memory-pressure gates, populate = population defer.
    static long s_skipClean = 0;
    static long s_skipFrustum = 0;
    static long s_skipFar = 0;
    static long s_skipOffFrustum = 0;
    static long s_skipPopulate = 0;
    static long s_skipHidden = 0;
    // True when the last section published was a rebuild of one already on screen.
    // Nearest-first alone starved the rest: next to flowing lava a few close
    // sections are dirtied faster than they are rebuilt, so a Nether fortress kept
    // sections in view that were never built at all while standing still (console
    // log 26-12: 214 publishes in 5 s, the same 10 still missing). Rebuilds and
    // first builds in view now take turns.
    static bool s_firstBuildTurn = false;
    // Which sections keep getting rebuilt: publishes per renderer since the
    // last take (diagnostics for sections that never settle). Off by default.
#ifndef XBOX_MESH_DIAGNOSTICS
#define XBOX_MESH_DIAGNOSTICS 0
#endif
    struct HotRenderer { WorldRenderer *renderer; int count; };
    static HotRenderer s_hot[16];
    static int s_hotCount = 0;
    void noteHotPublish(WorldRenderer *renderer)
    {
        for (int i = 0; i < s_hotCount; ++i)
            if (s_hot[i].renderer == renderer) { ++s_hot[i].count; return; }
        if (s_hotCount < 16)
            s_hot[s_hotCount++] = {renderer, 1};
    }

    class PcLegacyFrameMeshBudget
    {
    public:
        explicit PcLegacyFrameMeshBudget(int_t requestedUpdateLimit)
            : startUs(PlatformCompat::getMonotonicMicros()),
              spentStepUs(0),
              steps(0),
              maxSteps(std::max(1, std::min(
                  PC_LEGACY_SCHEDULER_MAX_STEPS_PER_FRAME,
                  std::max(1, requestedUpdateLimit) * PC_LEGACY_SCHEDULER_STEPS_PER_UPDATE_UNIT)))
        {
        }

        bool exhausted() const
        {
            if (steps >= maxSteps)
                return true;

            if (PLATFORM_CHUNK_BUILD_BUDGET_MS <= 0)
                return false;

            const std::uint64_t budgetUs =
                static_cast<std::uint64_t>(PLATFORM_CHUNK_BUILD_BUDGET_MS) * 1000u;
            const std::uint64_t nowUs = PlatformCompat::getMonotonicMicros();
            std::uint64_t elapsedUs = spentStepUs;
            if (startUs != 0 && nowUs > startUs)
                elapsedUs = std::max(elapsedUs, nowUs - startUs);

            if (elapsedUs >= budgetUs)
                return true;

            return steps > 0 &&
                elapsedUs + static_cast<std::uint64_t>(PLATFORM_CHUNK_BUILD_STEP_US) > budgetUs;
        }

        void run(WorldRenderer *renderer)
        {
            const std::uint64_t stepStartUs = PlatformCompat::getMonotonicMicros();
            const int_t publishedBefore = WorldRenderer::chunksUpdated;
            renderer->updateRenderer();
            const std::uint64_t stepEndUs = PlatformCompat::getMonotonicMicros();
            s_statPublished += static_cast<long>(WorldRenderer::chunksUpdated - publishedBefore);
            if (XBOX_MESH_DIAGNOSTICS && WorldRenderer::chunksUpdated != publishedBefore)
                noteHotPublish(renderer);
            ++s_statSteps;
            if (stepEndUs > stepStartUs)
                s_statStepUs += static_cast<long>(stepEndUs - stepStartUs);

#if PLATFORM_XBOX && MC_LOG_LEVEL > 0
            // Basalt deltas (user 10-12-2026): "build" 200-340 ms in one frame.
            // Name the section, whether it published, and how much fluid it holds.
            if (stepEndUs > stepStartUs && stepEndUs - stepStartUs > 30000u && renderer->worldObj != nullptr)
            {
                int fluid = 0, solid = 0;
                for (int_t y = renderer->posY; y < renderer->posY + 16; ++y)
                    for (int_t z = renderer->posZ; z < renderer->posZ + 16; ++z)
                        for (int_t x = renderer->posX; x < renderer->posX + 16; ++x)
                        {
                            if (!renderer->worldObj->blockExists(x, y, z))
                                continue;
                            const int_t id = renderer->worldObj->getBlockId(x, y, z);
                            if (id >= 8 && id <= 11)
                                ++fluid;
                            else if (id != 0)
                                ++solid;
                        }
                MC_LOG_WARN("xbox.mesh", "slow mesh step %.1fms at %d %d %d: published=%d fluid=%d other=%d\n",
                            (stepEndUs - stepStartUs) / 1000.0, (int)renderer->posX, (int)renderer->posY,
                            (int)renderer->posZ, (int)(WorldRenderer::chunksUpdated != publishedBefore), fluid, solid);
                const PcLegacyStepTimes &t = g_pcLegacyStepTimes;
                MC_LOG_WARN("xbox.mesh", "  phases: dep=%.1fms(n=%u new=%u) begin=%.1fms blocks=%u special=%.1fms(n=%u slowest id=%d %.1fms) capture=%.1fms\n",
                            t.depUs / 1000.0, (unsigned)t.deps, (unsigned)t.depsCreated, t.beginUs / 1000.0, (unsigned)t.blocks,
                            t.specialUs / 1000.0, (unsigned)t.specialBlocks, t.slowBlockId, t.slowBlockUs / 1000.0,
                            t.captureUs / 1000.0);
            }
#endif
            ++steps;
            if (stepEndUs > stepStartUs)
                spentStepUs += stepEndUs - stepStartUs;
        }

    private:
        std::uint64_t startUs;
        std::uint64_t spentStepUs;
        int_t steps;
        int_t maxSteps;
    };
}

// Scheduler counters since the last take (Xbox profile report).

void pcLegacyTakeMeshSchedulerStats(long *calls, long *pending, long *steps, long *published, long *stepUs)
{
    *calls = s_statCalls;
    *pending = s_statPending;
    *steps = s_statSteps;
    *published = s_statPublished;
    *stepUs = s_statStepUs;
    s_statCalls = s_statPending = s_statSteps = s_statPublished = s_statStepUs = 0;
    for (int i = 0; XBOX_MESH_DIAGNOSTICS && i < s_hotCount; ++i)
    {
        if (s_hot[i].count >= 4)
            MC_LOG_INFO("xbox.mesh", "  rebuilt %d times: section %d,%d,%d\n", s_hot[i].count,
                        s_hot[i].renderer->posX, s_hot[i].renderer->posY, s_hot[i].renderer->posZ);
    }
    s_hotCount = 0;
}

void pcLegacyTakeMeshSkipStats(long out[6])
{
    out[0] = s_skipClean;
    out[1] = s_skipFrustum;
    out[2] = s_skipFar;
    out[3] = s_skipOffFrustum;
    out[4] = s_skipPopulate;
    out[5] = s_skipHidden;
    s_skipClean = s_skipFrustum = s_skipFar = s_skipOffFrustum = s_skipPopulate = s_skipHidden = 0;
}

void pcLegacyRunMeshScheduler(
    const std::vector<WorldRenderer *> &pending,
    EntityLivingBase *viewer,
    bool frustumOnly,
    int_t requestedUpdateLimit,
    bool skipHidden,
    float maxBuildDistanceSq,
    float offFrustumMaxDistanceSq)
{
    const std::size_t fixedRendererCapacity = static_cast<std::size_t>(
        PC_LEGACY_VISIBLE_CHUNK_DIAMETER *
        PC_LEGACY_VISIBLE_CHUNK_DIAMETER *
        PC_LEGACY_VERTICAL_CHUNK_COUNT);
    if (s_candidates.capacity() < fixedRendererCapacity)
        s_candidates.reserve(fixedRendererCapacity);

    s_candidates.clear();
    s_waiting.clear();
    World *world = nullptr;
    for (WorldRenderer *candidate : pending)
        if (candidate != nullptr && candidate->worldObj != nullptr)
        {
            world = candidate->worldObj;
            break;
        }
    PcLegacyColumnLookup columns(world);
    ++s_statCalls;
    s_statPending += static_cast<long>(pending.size());
    for (WorldRenderer *candidate : pending)
    {
        if (candidate == nullptr || !candidate->needsUpdate)
        {
            ++s_skipClean;
            continue;
        }

        const bool active = candidate->isTerrainBuildInProgress();
        const bool inFrustum = candidate->isInFrustum;
        if (frustumOnly && !inFrustum && !active)
        {
            ++s_skipFrustum;
            continue;
        }

        // ArchaicFix 0.6.2 rebuildChunks: a section the flood did not reach is not
        // built until it can be seen. Caves under a surface scene were meshed for
        // nothing, time and memory both. A section never built counts as open, so
        // the flood still walks through it and digging into it queues it at once.
        // Next to the player they are built anyway: opening a wall must not pop.
        if (skipHidden && !active && !candidate->pcLegacyCpuVisible && viewer != nullptr &&
            candidate->distanceToEntitySquared(viewer) > 24.0f * 24.0f)
        {
            ++s_skipHidden;
            continue;
        }

        const float distance = viewer != nullptr
            ? candidate->distanceToEntitySquared(viewer)
            : 0.0f;

        // Under Xbox memory pressure, keep evicted distant sections from
        // rebuilding until free RAM recovers past the hysteresis exit
        // threshold. Active builds are allowed to finish (never evicted
        // mid-build), and close urgent edits stay well inside the keep radius.
        if (viewer != nullptr && !active)
        {
            if (maxBuildDistanceSq > 0.0f && distance > maxBuildDistanceSq)
            {
                ++s_skipFar;
                continue;
            }
            if (!inFrustum && offFrustumMaxDistanceSq > 0.0f && distance > offFrustumMaxDistanceSq)
            {
                ++s_skipOffFrustum;
                continue;
            }
        }

#if PC_LEGACY_DEFER_MESH_DURING_POPULATE
        // Keep an already-published distant mesh visible while incremental
        // population can still mutate this section. Nearby sections remain
        // immediate so block interaction and close terrain edits stay responsive.
        // Unpublished sections are always allowed one provisional build so a new
        // chunk never becomes a visible hole just because decoration is pending.
        if (!active && candidate->hasPublishedTerrain() && candidate->worldObj != nullptr &&
            distance > PC_LEGACY_POPULATE_MESH_DEFER_DISTANCE_SQ)
        {
            const int_t chunkX = JavaArithmetic::intShr(candidate->posX, 4);
            const int_t chunkZ = JavaArithmetic::intShr(candidate->posZ, 4);
            if (candidate->worldObj->isChunkPopulationPendingForRendering(chunkX, chunkZ))
            {
                ++s_skipPopulate;
                continue;
            }
        }
#endif
        // Buzon 263: the edge of the loaded area never gets its outer neighbours, and
        // those sections, in view and never built, sorted first and used up the few
        // steps of every frame. Nothing off screen was ever built while standing
        // still (queue stuck at 2550), and turning around showed the holes.
        const bool canBuild = active || candidate->worldObj != world || world == nullptr || columns.canBuild(candidate);
        (canBuild ? s_candidates : s_waiting).push_back({candidate, distance, active, inFrustum,
            inFrustum && !candidate->hasPublishedTerrain()});
    }

    if (s_candidates.empty() && s_waiting.empty())
        return;

    const bool firstBuildTurn = s_firstBuildTurn;
    auto priority = [firstBuildTurn](const PcLegacyMeshCandidate &a, const PcLegacyMeshCandidate &b)
    {
        const bool aActive = a.active;
        const bool bActive = b.active;
        if (aActive != bActive)
            return aActive;

        if (firstBuildTurn && a.firstBuild != b.firstBuild)
            return a.firstBuild;

        if (a.inFrustum != b.inFrustum)
            return a.inFrustum;

        if (a.distance != b.distance)
            return a.distance < b.distance;

        return a.renderer->chunkIndex < b.renderer->chunkIndex;
    };

    const std::size_t candidateCount = std::min<std::size_t>(
        s_candidates.size(), static_cast<std::size_t>(PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME));
    if (candidateCount > 0)
    {
        std::partial_sort(
            s_candidates.begin(),
            s_candidates.begin() + candidateCount,
            s_candidates.end(),
            priority);
    }

    PcLegacyFrameMeshBudget budget(requestedUpdateLimit);
    std::size_t candidateIndex = 0;
    WorldRenderer *current = nullptr;
    bool published = false;

    while (!budget.exhausted())
    {
        if (current == nullptr)
        {
            while (candidateIndex < candidateCount)
            {
                WorldRenderer *nextCandidate = s_candidates[candidateIndex++].renderer;
                if (nextCandidate != nullptr && nextCandidate->needsUpdate)
                {
                    current = nextCandidate;
                    break;
                }
            }
            if (current == nullptr)
                break;
        }

        const bool rebuild = current->hasPublishedTerrain();
        const int_t publishedBefore = WorldRenderer::chunksUpdated;
        budget.run(current);
        if (WorldRenderer::chunksUpdated != publishedBefore)
        {
            s_firstBuildTurn = rebuild;
            published = true;
        }

        if (!current->needsUpdate)
        {
            current = nullptr;
            continue;
        }

        if (current->isTerrainBuildInProgress())
            continue;

        // Dependency-gated or otherwise non-active work gets one attempt per
        // frame pass. This prevents a missing source chunk from consuming the
        // entire Legacy meshing budget while another visible section is ready.
        current = nullptr;
    }

    // One waiting section per frame still asks for its missing columns, in turns
    // among the first ones as before: that request may be what loads them.
    if (!s_waiting.empty())
    {
        const std::size_t count = std::min<std::size_t>(
            s_waiting.size(), static_cast<std::size_t>(PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME));
        std::partial_sort(s_waiting.begin(), s_waiting.begin() + count, s_waiting.end(), priority);
        budget.run(s_waiting[s_waitingTurn++ % count].renderer);
    }

    // Back to nearest-first when the turn could not start anything, so holes whose
    // source chunks have not arrived cannot hold the rebuilds back either. A build
    // still in progress keeps the turn: most sections take more than one frame.
    if (!published && (current == nullptr || !current->isTerrainBuildInProgress()))
        s_firstBuildTurn = false;
}

#endif
