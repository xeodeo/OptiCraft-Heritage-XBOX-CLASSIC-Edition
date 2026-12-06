#if defined(PS2_PLATFORM)

#include "ps2/render/Ps2Draw2D.h"
#include "ps2/render/Ps2ClipGuard.h"

#include <gsInline.h>
#include <gsPrimitive.h>
#include <math.h>

namespace
{
    const int PS2_DRAW2D_BATCH_TRIS = 32;
    // A text string is a few dozen glyphs, and each glyph is one sprite, so a
    // whole line of text usually leaves in a single packet.
    const int PS2_DRAW2D_BATCH_SPRITES = 64;

    // Staging that outlives one ps2_draw_2d_mesh call.
    //
    // Gui::drawTexturedModalRect opens the tessellator, emits four vertices and
    // closes it again, so every heart, hunger shank and hotbar slot arrives as
    // its own draw. Measured in the tutorial world the HUD was 213 sprites and
    // 11.2ms per frame -- about 52us to put one axis-aligned quad on screen,
    // which is packet and state overhead, not rasterisation.
    //
    // The batch therefore persists across calls and is flushed by a barrier
    // rather than by the end of the call. What it must never do is outlive a
    // change to the state it was built under, so every GS register write in
    // Ps2RenderGsState calls ps2_draw_2d_flush_pending() *before* writing:
    // sprites staged under the old state have to reach the GS while that state
    // is still programmed.
    struct PendingBatch
    {
        GSGLOBAL* gsGlobal = nullptr;
        GSTEXTURE* texture = nullptr;
        void (*queueGuard)(int vertexCount) = nullptr;
        int triangles = 0;
        int sprites = 0;
        bool clampValid = false;
        Ps2ClampSel clamp = { -1, -1, -1 };
    };

    PendingBatch s_pending;
    // ps2_draw_2d_flush_pending is called from the GS state module, which the
    // flush itself reaches through gsKit. Without this the first flush would
    // re-enter and empty a batch it is already emitting.
    bool s_flushing = false;

    GSPRIMSTQPOINT s_batch[PS2_DRAW2D_BATCH_TRIS * 3] __attribute__((aligned(16)));
    GSPRIMUVPOINT s_spriteBatch[PS2_DRAW2D_BATCH_SPRITES * 2] __attribute__((aligned(16)));

    void flushPendingTriangles()
    {
        if (s_pending.triangles <= 0 || s_pending.gsGlobal == nullptr)
            return;
        const int triangles = s_pending.triangles;
        s_pending.triangles = 0;
        if (s_pending.queueGuard)
            s_pending.queueGuard(triangles * 3);
        gsKit_prim_list_triangle_goraud_texture_stq_3d(
            s_pending.gsGlobal, s_pending.texture, triangles * 3, s_batch);
    }

    void flushPendingSprites()
    {
        if (s_pending.sprites <= 0 || s_pending.gsGlobal == nullptr)
            return;
        const int sprites = s_pending.sprites;
        s_pending.sprites = 0;
        if (s_pending.queueGuard)
            s_pending.queueGuard(sprites * 2);
        gskit_prim_list_sprite_texture_uv_3d(
            s_pending.gsGlobal, s_pending.texture, sprites * 2, s_spriteBatch);
    }

    struct ArrayCursor {
        const char* base;
        int stride;
    };

    static inline ArrayCursor makeCursor(const void* base, int stride, int packedStride)
    {
        ArrayCursor cursor;
        cursor.base = static_cast<const char*>(base);
        cursor.stride = stride ? stride : packedStride;
        return cursor;
    }

    static inline const float* floatAt(const ArrayCursor& cursor, int index)
    {
        return reinterpret_cast<const float*>(cursor.base + index * cursor.stride);
    }

    static inline unsigned char clampColor(float value)
    {
        if (value <= 0.0f) return 0;
        if (value >= 1.0f) return 255;
        return static_cast<unsigned char>(value * 255.0f);
    }

    static inline void transformPoint(const float* matrix,
                                      float x, float y, float z,
                                      float& outX, float& outY, float& outZ, float& outW)
    {
        outX = matrix[0] * x + matrix[4] * y + matrix[8]  * z + matrix[12];
        outY = matrix[1] * x + matrix[5] * y + matrix[9]  * z + matrix[13];
        outZ = matrix[2] * x + matrix[6] * y + matrix[10] * z + matrix[14];
        outW = matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15];
    }

    static inline int mapDepth(float eyeZ, const Ps2Draw2DState& state)
    {
        if (!state.depthTest) {
#ifdef PS2_RENDER_STATS
            if (state.debugDepthPinned) (*state.debugDepthPinned)++;
#endif
            return state.depthMax;
        }

        const float range = state.farPlane - state.nearPlane;
        if (range == 0.0f) {
#ifdef PS2_RENDER_STATS
            if (state.debugDepthPinned) (*state.debugDepthPinned)++;
#endif
            return state.depthMax;
        }

        const float zNdc = (-2.0f * eyeZ - (state.farPlane + state.nearPlane)) / range;
        float depth = (1.0f - zNdc) * 0.5f;
        if (depth < 0.0f) depth = 0.0f;
        if (depth > 1.0f) depth = 1.0f;
        const int z = static_cast<int>(depth * static_cast<float>(state.depthMax));

#ifdef PS2_RENDER_STATS
        if (state.debugDepthTested) (*state.debugDepthTested)++;
        if (state.debugDepthLow && z < *state.debugDepthLow) *state.debugDepthLow = z;
        if (state.debugDepthHigh && z > *state.debugDepthHigh) *state.debugDepthHigh = z;
        if (state.debugEyeZLow && eyeZ < *state.debugEyeZLow) *state.debugEyeZLow = eyeZ;
        if (state.debugEyeZHigh && eyeZ > *state.debugEyeZHigh) *state.debugEyeZHigh = eyeZ;
        if (state.debugNear) *state.debugNear = state.nearPlane;
        if (state.debugFar) *state.debugFar = state.farPlane;
#endif
        return z;
    }

    static inline u64 makeColor(unsigned char r, unsigned char g,
                                unsigned char b, unsigned char a)
    {
        return GS_SETREG_RGBAQ(r, g, b, static_cast<unsigned char>(a >> 1), 0);
    }
}

void ps2_draw_2d_flush_pending()
{
    if (s_flushing)
        return;

    s_flushing = true;
    // Triangles first: a batch never holds both kinds, because each staging
    // point flushes the other, so this preserves submission order rather than
    // choosing one.
    flushPendingTriangles();
    flushPendingSprites();
    s_flushing = false;

    // Drop the cached clamp selection with the batch.
    //
    // The selection is CPU-side state that mirrors what the GS was last told,
    // and the 3D path writes CLAMP through the same register. Every reason to
    // reach this function is something else about to drive the GS, so the mirror
    // cannot be trusted afterwards; keeping it would let the next sprite sample
    // under a clamp mode the GS no longer holds. Costs one redundant clamp write
    // per batch and removes the whole class of bug.
    s_pending.clampValid = false;
}

bool ps2_draw_2d_mesh(const Ps2NativeMeshView& mesh, const Ps2Draw2DState& state)
{
    if (!state.gsGlobal || !state.modelView || !mesh.vertices || mesh.count < 1)
        return false;
    if (mesh.drawMode != PS2_NATIVE_PRIM_QUADS &&
        mesh.drawMode != PS2_NATIVE_PRIM_TRIANGLES &&
        mesh.drawMode != PS2_NATIVE_PRIM_TRIANGLE_STRIP)
        return false;
    if (mesh.vertexSize < 2)
        return false;
    if (mesh.colorEnabled && !mesh.colors)
        return false;
    if (mesh.texCoordEnabled && !mesh.texCoords)
        return false;

    const ArrayCursor vertices = makeCursor(mesh.vertices, mesh.vertexStride,
                                             mesh.vertexSize * static_cast<int>(sizeof(float)));
    const ArrayCursor texCoords = makeCursor(mesh.texCoords, mesh.texCoordStride,
                                              2 * static_cast<int>(sizeof(float)));
    const ArrayCursor colors = makeCursor(mesh.colors, mesh.colorStride,
                                           mesh.colorSize * (mesh.colorFloat ? static_cast<int>(sizeof(float)) : 1));

    const float texW = state.texture ? static_cast<float>(state.texture->Width) : 1.0f;
    const float texH = state.texture ? static_cast<float>(state.texture->Height) : 1.0f;

    auto fetchColor = [&](int index,
                          unsigned char& r, unsigned char& g,
                          unsigned char& b, unsigned char& a) {
        if (!mesh.colorEnabled || !mesh.colors) {
            r = state.render.flatR;
            g = state.render.flatG;
            b = state.render.flatB;
            a = state.render.flatA;
        } else if (mesh.colorFloat) {
            const float* color = floatAt(colors, index);
            r = clampColor(color[0]);
            g = clampColor(color[1]);
            b = clampColor(color[2]);
            a = mesh.colorSize >= 4 ? clampColor(color[3]) : 255;
        } else {
            const unsigned char* color = reinterpret_cast<const unsigned char*>(colors.base + index * colors.stride);
            r = color[0];
            g = color[1];
            b = color[2];
            a = mesh.colorSize >= 4 ? color[3] : 255;
        }

        if (state.render.lightVertex)
            state.render.lightVertex(index, r, g, b);
    };

    auto project = [&](int index, float& screenX, float& screenY, int& screenZ) {
        const float* vertex = floatAt(vertices, index);
        const float z = mesh.vertexSize >= 3 ? vertex[2] : 0.0f;
        float x, y, eyeZ, w;
        transformPoint(state.modelView, vertex[0], vertex[1], z, x, y, eyeZ, w);
        if (fabsf(w) > 1e-6f) {
            x /= w;
            y /= w;
            eyeZ /= w;
        }

        screenX = (x - state.left) / (state.right - state.left) * state.viewW;
        screenY = (1.0f - (y - state.bottom) / (state.top - state.bottom)) * state.viewH;
        screenZ = mapDepth(eyeZ, state);
    };

    // Staging carries over between calls, so a batch already holding sprites
    // built against another texture or GS context has to leave first.
    if (s_pending.triangles > 0 || s_pending.sprites > 0) {
        if (s_pending.texture != state.texture || s_pending.gsGlobal != state.gsGlobal)
            ps2_draw_2d_flush_pending();
    }
    s_pending.gsGlobal = state.gsGlobal;
    s_pending.texture = state.texture;
    s_pending.queueGuard = state.queueGuard;

    int& batchTriangles = s_pending.triangles;
    int& batchSprites = s_pending.sprites;
    bool& clampValid = s_pending.clampValid;
    Ps2ClampSel& lastClamp = s_pending.clamp;

    auto flushBatch = []() { flushPendingTriangles(); };
    auto flushSprites = []() { flushPendingSprites(); };

    // A sprite and a triangle carry different PRIM values, so they can never
    // share a packet. Each staging point flushes the other kind first, which
    // keeps at most one batch non-empty and -- more importantly -- preserves
    // submission order. The GUI draws back to front with no depth test, so
    // reordering two overlapping quads is a visible bug, not a detail.
    auto flushPending = []() { ps2_draw_2d_flush_pending(); };

    // Clamp selection is shared: it decides CLAMP vs REGION_REPEAT from the UV
    // bounds of the primitive, and gsKit_set_clamp goes straight into the DMA
    // stream, so anything already staged must go out under the clamp it was
    // built with.
    auto ensureClamp = [&](float minU, float minV, float maxU, float maxV) {
        const Ps2ClampSel clamp = ps2_select_clamp(texW, texH, true, false,
                                                    minU, minV, maxU, maxV);
        if (clampValid && clamp == lastClamp)
            return;
        flushPending();
        if (state.applyClampSel)
            state.applyClampSel(clamp.mode, clamp.ufix, clamp.vfix);
        lastClamp = clamp;
        clampValid = true;
    };

    auto emitTriangle = [&](int i0, int i1, int i2) {
        float x0, y0, x1, y1, x2, y2;
        int z0, z1, z2;
        project(i0, x0, y0, z0);
        project(i1, x1, y1, z1);
        project(i2, x2, y2, z2);

        unsigned char r0, g0, b0, a0;
        unsigned char r1, g1, b1, a1;
        unsigned char r2, g2, b2, a2;
        fetchColor(i0, r0, g0, b0, a0);
        fetchColor(i1, r1, g1, b1, a1);
        fetchColor(i2, r2, g2, b2, a2);
        if (!state.render.smoothShading) {
            r0 = r1 = r2; g0 = g1 = g2; b0 = b1 = b2; a0 = a1 = a2;
        }

        if (!state.texture || !mesh.texCoordEnabled) {
            flushSprites();
            if (state.queueGuard)
                state.queueGuard(3);
            gsKit_prim_triangle_gouraud_3d(state.gsGlobal,
                x0, y0, z0, x1, y1, z1, x2, y2, z2,
                makeColor(r0, g0, b0, a0),
                makeColor(r1, g1, b1, a1),
                makeColor(r2, g2, b2, a2));
            return;
        }

        const float* t0 = floatAt(texCoords, i0);
        const float* t1 = floatAt(texCoords, i1);
        const float* t2 = floatAt(texCoords, i2);

        float minU, minV, maxU, maxV;
        ps2_uv_bounds3(t0[0] * texW, t0[1] * texH,
                       t1[0] * texW, t1[1] * texH,
                       t2[0] * texW, t2[1] * texH,
                       minU, minV, maxU, maxV);
        ensureClamp(minU, minV, maxU, maxV);

        flushSprites();
        if (batchTriangles == PS2_DRAW2D_BATCH_TRIS)
            flushBatch();

        GSPRIMSTQPOINT* point = &s_batch[batchTriangles * 3];
        point[0].rgbaq = color_to_RGBAQ(PS2_TEXCOL_GUI(r0), PS2_TEXCOL_GUI(g0), PS2_TEXCOL_GUI(b0), static_cast<u8>(a0 >> 1), 1.0f);
        point[0].stq = vertex_to_STQ(t0[0], t0[1]);
        point[0].xyz2 = vertex_to_XYZ2(state.gsGlobal, x0, y0, z0);
        point[1].rgbaq = color_to_RGBAQ(PS2_TEXCOL_GUI(r1), PS2_TEXCOL_GUI(g1), PS2_TEXCOL_GUI(b1), static_cast<u8>(a1 >> 1), 1.0f);
        point[1].stq = vertex_to_STQ(t1[0], t1[1]);
        point[1].xyz2 = vertex_to_XYZ2(state.gsGlobal, x1, y1, z1);
        point[2].rgbaq = color_to_RGBAQ(PS2_TEXCOL_GUI(r2), PS2_TEXCOL_GUI(g2), PS2_TEXCOL_GUI(b2), static_cast<u8>(a2 >> 1), 1.0f);
        point[2].stq = vertex_to_STQ(t2[0], t2[1]);
        point[2].xyz2 = vertex_to_XYZ2(state.gsGlobal, x2, y2, z2);
        batchTriangles++;
    };

    // Emit one quad, projecting and lighting its 4 corners once instead of
    // once in emitQuadSprite and again across two emitTriangle calls (10 -> 4
    // projections/light evals per 3D block face in inventory/creative GUIs).
    // Axis-aligned, flat-coloured, textured, unlit quads emit as a GS sprite;
    // everything else (rotated 3D GUI blocks, gradients, tiled backgrounds)
    // falls straight through to two triangles sharing corners 0 and 2.
    const bool allowSprite = state.texture != nullptr && mesh.texCoordEnabled &&
                             state.render.lightVertex == nullptr;
    auto emitQuad = [&](int i0, int i1, int i2, int i3) {
        const int index[4] = { i0, i1, i2, i3 };
        float px[4], py[4];
        int pz[4];
        unsigned char cr[4], cg[4], cb[4], ca[4];
        for (int k = 0; k < 4; k++) {
            project(index[k], px[k], py[k], pz[k]);
            fetchColor(index[k], cr[k], cg[k], cb[k], ca[k]);
        }

        if (!state.texture || !mesh.texCoordEnabled) {
#ifdef PS2_RENDER_STATS
            if (state.debugSpriteFallbacks) (*state.debugSpriteFallbacks)++;
#endif
            flushSprites();
            if (state.queueGuard)
                state.queueGuard(6);
            if (!state.render.smoothShading) {
                const u64 cTri0 = makeColor(cr[2], cg[2], cb[2], ca[2]);
                const u64 cTri1 = makeColor(cr[3], cg[3], cb[3], ca[3]);
                gsKit_prim_triangle_gouraud_3d(state.gsGlobal,
                    px[0], py[0], pz[0], px[1], py[1], pz[1], px[2], py[2], pz[2],
                    cTri0, cTri0, cTri0);
                gsKit_prim_triangle_gouraud_3d(state.gsGlobal,
                    px[0], py[0], pz[0], px[2], py[2], pz[2], px[3], py[3], pz[3],
                    cTri1, cTri1, cTri1);
            } else {
                const u64 c0 = makeColor(cr[0], cg[0], cb[0], ca[0]);
                const u64 c1 = makeColor(cr[1], cg[1], cb[1], ca[1]);
                const u64 c2 = makeColor(cr[2], cg[2], cb[2], ca[2]);
                const u64 c3 = makeColor(cr[3], cg[3], cb[3], ca[3]);
                gsKit_prim_triangle_gouraud_3d(state.gsGlobal,
                    px[0], py[0], pz[0], px[1], py[1], pz[1], px[2], py[2], pz[2],
                    c0, c1, c2);
                gsKit_prim_triangle_gouraud_3d(state.gsGlobal,
                    px[0], py[0], pz[0], px[2], py[2], pz[2], px[3], py[3], pz[3],
                    c0, c2, c3);
            }
            return;
        }

        const float* uv[4] = {
            floatAt(texCoords, i0),
            floatAt(texCoords, i1),
            floatAt(texCoords, i2),
            floatAt(texCoords, i3)
        };

        if (allowSprite) {
            bool flatColorAndDepth = (pz[1] == pz[0] && pz[2] == pz[0] && pz[3] == pz[0]);
            unsigned char sr = cr[0], sg = cg[0], sb = cb[0], sa = ca[0];
            if (!state.render.smoothShading) {
                sr = cr[3]; sg = cg[3]; sb = cb[3]; sa = ca[3];
            } else if (flatColorAndDepth) {
                for (int k = 1; k < 4; k++) {
                    if (cr[k] != cr[0] || cg[k] != cg[0] || cb[k] != cb[0] || ca[k] != ca[0]) {
                        flatColorAndDepth = false;
                        break;
                    }
                }
            }

            if (flatColorAndDepth) {
                const bool orderA = px[0] == px[3] && px[1] == px[2] &&
                                    py[0] == py[1] && py[2] == py[3] &&
                                    uv[0][0] == uv[3][0] && uv[1][0] == uv[2][0] &&
                                    uv[0][1] == uv[1][1] && uv[2][1] == uv[3][1];
                const bool orderB = px[0] == px[1] && px[2] == px[3] &&
                                    py[0] == py[3] && py[1] == py[2] &&
                                    uv[0][0] == uv[1][0] && uv[2][0] == uv[3][0] &&
                                    uv[0][1] == uv[3][1] && uv[1][1] == uv[2][1];
                if (orderA || orderB) {
                    const float u0 = uv[0][0] * texW, v0 = uv[0][1] * texH;
                    const float u2 = uv[2][0] * texW, v2 = uv[2][1] * texH;
                    const float minU = u0 < u2 ? u0 : u2;
                    const float maxU = u0 < u2 ? u2 : u0;
                    const float minV = v0 < v2 ? v0 : v2;
                    const float maxV = v0 < v2 ? v2 : v0;
                    if (minU >= 0.0f && minV >= 0.0f && maxU <= texW && maxV <= texH) {
                        ensureClamp(minU, minV, maxU, maxV);
                        flushBatch();
                        if (batchSprites == PS2_DRAW2D_BATCH_SPRITES)
                            flushSprites();

                        const bool swapX = px[0] > px[2];
                        const bool swapY = py[0] > py[2];
                        const float loX = swapX ? px[2] : px[0], hiX = swapX ? px[0] : px[2];
                        const float loY = swapY ? py[2] : py[0], hiY = swapY ? py[0] : py[2];
                        const float loU = swapX ? u2 : u0,       hiU = swapX ? u0 : u2;
                        const float loV = swapY ? v2 : v0,       hiV = swapY ? v0 : v2;

                        GSPRIMUVPOINT* point = &s_spriteBatch[batchSprites * 2];
                        point[0].rgbaq = color_to_RGBAQ(PS2_TEXCOL_GUI(sr), PS2_TEXCOL_GUI(sg),
                                                        PS2_TEXCOL_GUI(sb), static_cast<u8>(sa >> 1), 1.0f);
                        point[0].uv = vertex_to_UV(state.texture, loU, loV);
                        point[0].xyz2 = vertex_to_XYZ2(state.gsGlobal, loX, loY, pz[0]);
                        point[1].rgbaq = point[0].rgbaq;
                        point[1].uv = vertex_to_UV(state.texture, hiU, hiV);
                        point[1].xyz2 = vertex_to_XYZ2(state.gsGlobal, hiX, hiY, pz[0]);
                        batchSprites++;
#ifdef PS2_RENDER_STATS
                        if (state.debugSprites) (*state.debugSprites)++;
#endif
                        return;
                    }
                }
            }
        }

#ifdef PS2_RENDER_STATS
        if (state.debugSpriteFallbacks) (*state.debugSpriteFallbacks)++;
#endif
        const float u0p = uv[0][0] * texW, v0p = uv[0][1] * texH;
        const float u1p = uv[1][0] * texW, v1p = uv[1][1] * texH;
        const float u2p = uv[2][0] * texW, v2p = uv[2][1] * texH;
        const float u3p = uv[3][0] * texW, v3p = uv[3][1] * texH;
        float minU = u0p, maxU = u0p, minV = v0p, maxV = v0p;
        if (u1p < minU) minU = u1p; else if (u1p > maxU) maxU = u1p;
        if (u2p < minU) minU = u2p; else if (u2p > maxU) maxU = u2p;
        if (u3p < minU) minU = u3p; else if (u3p > maxU) maxU = u3p;
        if (v1p < minV) minV = v1p; else if (v1p > maxV) maxV = v1p;
        if (v2p < minV) minV = v2p; else if (v2p > maxV) maxV = v2p;
        if (v3p < minV) minV = v3p; else if (v3p > maxV) maxV = v3p;
        ensureClamp(minU, minV, maxU, maxV);

        flushSprites();
        if (batchTriangles + 2 > PS2_DRAW2D_BATCH_TRIS)
            flushBatch();

        const auto stq0 = vertex_to_STQ(uv[0][0], uv[0][1]);
        const auto stq1 = vertex_to_STQ(uv[1][0], uv[1][1]);
        const auto stq2 = vertex_to_STQ(uv[2][0], uv[2][1]);
        const auto stq3 = vertex_to_STQ(uv[3][0], uv[3][1]);
        const auto xyz0 = vertex_to_XYZ2(state.gsGlobal, px[0], py[0], pz[0]);
        const auto xyz1 = vertex_to_XYZ2(state.gsGlobal, px[1], py[1], pz[1]);
        const auto xyz2 = vertex_to_XYZ2(state.gsGlobal, px[2], py[2], pz[2]);
        const auto xyz3 = vertex_to_XYZ2(state.gsGlobal, px[3], py[3], pz[3]);

        GSPRIMSTQPOINT* point = &s_batch[batchTriangles * 3];
        if (!state.render.smoothShading) {
            const auto colTri0 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[2]), PS2_TEXCOL_GUI(cg[2]), PS2_TEXCOL_GUI(cb[2]), static_cast<u8>(ca[2] >> 1), 1.0f);
            const auto colTri1 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[3]), PS2_TEXCOL_GUI(cg[3]), PS2_TEXCOL_GUI(cb[3]), static_cast<u8>(ca[3] >> 1), 1.0f);
            point[0].rgbaq = colTri0; point[0].stq = stq0; point[0].xyz2 = xyz0;
            point[1].rgbaq = colTri0; point[1].stq = stq1; point[1].xyz2 = xyz1;
            point[2].rgbaq = colTri0; point[2].stq = stq2; point[2].xyz2 = xyz2;
            point[3].rgbaq = colTri1; point[3].stq = stq0; point[3].xyz2 = xyz0;
            point[4].rgbaq = colTri1; point[4].stq = stq2; point[4].xyz2 = xyz2;
            point[5].rgbaq = colTri1; point[5].stq = stq3; point[5].xyz2 = xyz3;
        } else {
            const auto col0 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[0]), PS2_TEXCOL_GUI(cg[0]), PS2_TEXCOL_GUI(cb[0]), static_cast<u8>(ca[0] >> 1), 1.0f);
            const auto col1 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[1]), PS2_TEXCOL_GUI(cg[1]), PS2_TEXCOL_GUI(cb[1]), static_cast<u8>(ca[1] >> 1), 1.0f);
            const auto col2 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[2]), PS2_TEXCOL_GUI(cg[2]), PS2_TEXCOL_GUI(cb[2]), static_cast<u8>(ca[2] >> 1), 1.0f);
            const auto col3 = color_to_RGBAQ(PS2_TEXCOL_GUI(cr[3]), PS2_TEXCOL_GUI(cg[3]), PS2_TEXCOL_GUI(cb[3]), static_cast<u8>(ca[3] >> 1), 1.0f);
            point[0].rgbaq = col0; point[0].stq = stq0; point[0].xyz2 = xyz0;
            point[1].rgbaq = col1; point[1].stq = stq1; point[1].xyz2 = xyz1;
            point[2].rgbaq = col2; point[2].stq = stq2; point[2].xyz2 = xyz2;
            point[3].rgbaq = col0; point[3].stq = stq0; point[3].xyz2 = xyz0;
            point[4].rgbaq = col2; point[4].stq = stq2; point[4].xyz2 = xyz2;
            point[5].rgbaq = col3; point[5].stq = stq3; point[5].xyz2 = xyz3;
        }
        batchTriangles += 2;
    };

    if (mesh.drawMode == PS2_NATIVE_PRIM_QUADS) {
        const int quadCount = mesh.count / 4;
        for (int q = 0; q < quadCount; q++) {
            const int base = mesh.first + q * 4;
            emitQuad(base + 0, base + 1, base + 2, base + 3);
        }
    } else if (mesh.drawMode == PS2_NATIVE_PRIM_TRIANGLES) {
        const int triangleCount = mesh.count / 3;
        for (int t = 0; t < triangleCount; t++) {
            const int base = mesh.first + t * 3;
            emitTriangle(base + 0, base + 1, base + 2);
        }
    } else {
        for (int i = 0; i + 2 < mesh.count; i++) {
            const int i0 = mesh.first + ((i & 1) ? i + 1 : i);
            const int i1 = mesh.first + ((i & 1) ? i : i + 1);
            emitTriangle(i0, i1, mesh.first + i + 2);
        }
    }

#if !PS2_BATCH_2D_SPRITES
    flushPending();
#else
    (void)flushPending;
#endif
    return true;
}

#endif // PS2_PLATFORM
