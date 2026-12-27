# 246: ports three small fixes to each Xbox tree. Every replacement must match once.
import sys
def sub(path, pairs):
    b=open(path,'rb').read(); crlf=b'\r\n' in b; t=b.decode('utf-8').replace('\r\n','\n')
    for a,c in pairs:
        assert t.count(a)==1,(path,t.count(a),a[:70]); t=t.replace(a,c)
    if crlf: t=t.replace('\n','\r\n')
    open(path,'wb').write(t.encode('utf-8')); print('ok',path)
SCHED=[
("    static long s_skipPopulate = 0;\n","""    static long s_skipPopulate = 0;
    // True when the last section published was a rebuild of one already on screen.
    // Nearest-first alone starved the rest: next to flowing lava a few close
    // sections are dirtied faster than they are rebuilt, so a Nether fortress kept
    // sections in view that were never built at all while standing still (console
    // log 26-12: 214 publishes in 5 s, the same 10 still missing). Rebuilds and
    // first builds in view now take turns.
    static bool s_firstBuildTurn = false;
"""),
("        bool active;\n        bool inFrustum;\n    };","        bool active;\n        bool inFrustum;\n        bool firstBuild; // in view and nothing published yet: a hole on screen\n    };"),
("s_candidates.push_back({candidate, distance, active, inFrustum});","s_candidates.push_back({candidate, distance, active, inFrustum,\n            inFrustum && !candidate->hasPublishedTerrain()});"),
("    auto priority = [](const PcLegacyMeshCandidate &a, const PcLegacyMeshCandidate &b)\n","    const bool firstBuildTurn = s_firstBuildTurn;\n    auto priority = [firstBuildTurn](const PcLegacyMeshCandidate &a, const PcLegacyMeshCandidate &b)\n"),
("        if (a.inFrustum != b.inFrustum)\n            return a.inFrustum;\n","        if (firstBuildTurn && a.firstBuild != b.firstBuild)\n            return a.firstBuild;\n\n        if (a.inFrustum != b.inFrustum)\n            return a.inFrustum;\n"),
("    WorldRenderer *current = nullptr;\n\n    while (!budget.exhausted())","    WorldRenderer *current = nullptr;\n    // Back to nearest-first when nothing gets published, so holes whose source\n    // chunks have not arrived cannot hold the rebuilds back either.\n    s_firstBuildTurn = false;\n\n    while (!budget.exhausted())"),
("        budget.run(current);\n","        const bool rebuild = current->hasPublishedTerrain();\n        const int_t publishedBefore = WorldRenderer::chunksUpdated;\n        budget.run(current);\n        if (WorldRenderer::chunksUpdated != publishedBefore)\n            s_firstBuildTurn = rebuild;\n"),
]
REND=[
("std::vector<XboxVertex> s_scratch;\n","""// Pulls the texture coordinates of each terrain quad 1/8192 towards its centre (0.03 of
// a texel in a 256 atlas). RenderBlocks starts a face exactly on its tile's border, and
// rounding to a normalized short can land just before it: 224/256 becomes 0.874996, the
// tile above. Point sampling then draws specks of the neighbour along the block's edge
// while walking, very visible on nether brick (dark, next to light grey wool).
void insetQuadUvs(XboxVertex* v, int count)
{
    const float kInset = 1.0f / 8192.0f;
    for (int i = 0; i + 3 < count; i += 4)
    {
        float minU = v[i].u, maxU = v[i].u, minV = v[i].v, maxV = v[i].v;
        for (int k = 1; k < 4; ++k)
        {
            const XboxVertex& c = v[i + k];
            if (c.u < minU) minU = c.u;
            if (c.u > maxU) maxU = c.u;
            if (c.v < minV) minV = c.v;
            if (c.v > maxV) maxV = c.v;
        }
        // A strip thinner than the inset would turn inside out.
        const float du = maxU - minU > 4.0f * kInset ? kInset : 0.0f;
        const float dv = maxV - minV > 4.0f * kInset ? kInset : 0.0f;
        const float midU = (minU + maxU) * 0.5f;
        const float midV = (minV + maxV) * 0.5f;
        for (int k = 0; k < 4; ++k)
        {
            XboxVertex& c = v[i + k];
            c.u += c.u < midU ? du : (c.u > midU ? -du : 0.0f);
            c.v += c.v < midV ? dv : (c.v > midV ? -dv : 0.0f);
        }
    }
}

std::vector<XboxVertex> s_scratch;
"""),
("                else if (compact)\n                    writeCompact(s_scratch","                else if (compact)\n                {\n                    // Only terrain carries light per vertex; models keep their exact UVs.\n                    if (mesh.hasBrightness && mesh.primitive == RenderPrimitive::Quads)\n                        insetQuadUvs(s_scratch.data(), count);\n                    writeCompact(s_scratch"),
("reinterpret_cast<XboxCompactVertex*>(out));\n                else\n","reinterpret_cast<XboxCompactVertex*>(out));\n                }\n                else\n"),
]
src=open('wt-1710/src/net/minecraft/src/NextTickListEntry.h','rb').read().decode().replace('\r\n','\n')
i=src.index('// Same key as hashCode(), spread'); SPREAD=src[i:src.index('struct NextTickListEntryEqual')]
TICK=[("#include <cstddef>\n","#include <cstddef>\n#include <cstdint>\n"),("struct NextTickListEntryEqual\n",SPREAD+"struct NextTickListEntryEqual\n")]
WORLD=[("std::unordered_set<NextTickListEntry *, NextTickListEntryHash, NextTickListEntryEqual> scheduledTickSet;","std::unordered_set<NextTickListEntry *, NextTickListEntrySpreadHash, NextTickListEntryEqual> scheduledTickSet;")]
S='/src/net/minecraft/src/'
for w in ('wt-164','wt-xbox-igualada','wt-opti30','wt-1710'):
    sub(w+'/src/pc/render/PcLegacyMeshScheduler.cpp',SCHED); sub(w+'/src/platform/RenderAPI_D3D8_XBOX.cpp',REND)
for w in ('wt-164','wt-xbox-igualada','wt-opti30','wt-152-ps2'):
    sub(w+S+'NextTickListEntry.h',TICK); sub(w+S+'World.h',WORLD)
