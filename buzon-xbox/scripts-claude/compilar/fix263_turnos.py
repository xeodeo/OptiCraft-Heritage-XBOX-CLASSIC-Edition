import sys
p="src/pc/render/PcLegacyMeshScheduler.cpp"
s=open(p,encoding="utf-8",newline="").read(); crlf="\r\n" in s; s=s.replace("\r\n","\n")
def r(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:80]); s=s.replace(a,b)
r('#include "java/Arithmetic.h"\n','#include "java/Arithmetic.h"\n#include "net/minecraft/src/Chunk.h"\n')
r('#include "net/minecraft/src/EntityLivingBase.h"\n','#include "net/minecraft/src/EntityLivingBase.h"\n#include "net/minecraft/src/ExtendedBlockStorage.h"\n')
r("    static std::vector<PcLegacyMeshCandidate> s_candidates;\n","""    static std::vector<PcLegacyMeshCandidate> s_candidates;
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

""")
r("    s_candidates.clear();\n","    s_candidates.clear();\n    s_waiting.clear();\n    World *world = nullptr;\n    for (WorldRenderer *candidate : pending)\n        if (candidate != nullptr && candidate->worldObj != nullptr)\n        {\n            world = candidate->worldObj;\n            break;\n        }\n    PcLegacyColumnLookup columns(world);\n")
r("""        s_candidates.push_back({candidate, distance, active, inFrustum,
            inFrustum && !candidate->hasPublishedTerrain()});
""","""        // Buzon 263: the edge of the loaded area never gets its outer neighbours, and
        // those sections, in view and never built, sorted first and used up the few
        // steps of every frame. Nothing off screen was ever built while standing
        // still (queue stuck at 2550), and turning around showed the holes.
        const bool canBuild = active || candidate->worldObj != world || world == nullptr || columns.canBuild(candidate);
        (canBuild ? s_candidates : s_waiting).push_back({candidate, distance, active, inFrustum,
            inFrustum && !candidate->hasPublishedTerrain()});
""")
r("    if (s_candidates.empty())\n        return;\n","    if (s_candidates.empty() && s_waiting.empty())\n        return;\n")
r("    // Back to nearest-first when the turn could not start anything,","""    // One waiting section per frame still asks for its missing columns, in turns
    // among the first ones as before: that request may be what loads them.
    if (!s_waiting.empty())
    {
        const std::size_t count = std::min<std::size_t>(
            s_waiting.size(), static_cast<std::size_t>(PC_LEGACY_RENDERER_UPDATE_CANDIDATES_PER_FRAME));
        std::partial_sort(s_waiting.begin(), s_waiting.begin() + count, s_waiting.end(), priority);
        budget.run(s_waiting[s_waitingTurn++ % count].renderer);
    }

    // Back to nearest-first when the turn could not start anything,""")
open(p,"w",encoding="utf-8",newline="").write(s.replace("\n","\r\n") if crlf else s)
