// XboxPostFx.cpp — Java 1.7.10 "Super Secret Settings" post effects on the NV2A.
//
// Java runs shaders/post/<name>.json: GLSL passes between framebuffers. The Xbox has no GLSL; its
// pixel pipeline is 4 texture stages + 8 register-combiner stages (D3D8 "xps.1.1"). So each effect
// is redone by hand (src/platform/xbox_postfx/*.psh, assembled by scripts/port1710/
// build_postfx_shaders.py into XboxPostFxShaders.inc):
//
//  * The world is drawn to the back buffer as always. Then the back buffer is read as a texture
//    (a texture header aliasing its memory: no copy) into a work texture, and the effect pass draws
//    that work texture back over the back buffer. The HUD and screens are drawn after, untouched,
//    like Java (the shader group runs before renderGameOverlay).
//  * Texture coordinates do what the GLSL does with offsets: several stages read the same picture
//    shifted (deconverge, edges, erosion), a grid of vertices bends it (scan_pincushion, ntsc,
//    green), a du/dv texture waves it (wobble, texbem). Pixelation reads at low resolution into a
//    small target; posterizing goes through look-up textures (texreg2ar / texreg2gb).
//  * Effects that need tens of reads per pixel or a second full-size frame (fxaa, art, bumpy,
//    blobs2, pencil, phosphor) are not offered: they cannot run at 60 fps on the NV2A or would cost
//    3.5 MB more at 720p. buzon-xbox/232-INFORME-1710-juego.md lists exact / approximate ones.
//  * Off (the default) costs nothing: no target exists and apply() returns at once.
//
// All D3D state set here bypasses RenderAPI_D3D8_XBOX's redundant-state cache, so the cached state
// is pushed back at the end (xboxRenderReapplyCachedState).

#include "platform/XboxPostFx.h"

#ifdef XBOX_PLATFORM

#include "xbox/render/XboxD3D.h"
#include "platform/Log.h"
#include "java/Math.h"

#include <xgraphics.h>

#include <cstring>
#include <vector>

void xboxRenderReapplyCachedState();

namespace postfx
{
namespace
{

#include "platform/XboxPostFxShaders.inc"

enum Ps
{
    PS_COPY,
    PS_INVERT,
    PS_DESATURATE,
    PS_SATURATE,
    PS_DECONVERGE,
    PS_SCANLINES,
    PS_NTSC,
    PS_SOBEL,
    PS_OUTLINE,
    PS_BLOBS,
    PS_AVERAGE4,
    PS_DITHER,
    PS_POSTERIZE,
    PS_BITS,
    PS_GREENLUMA,
    PS_GREEN,
    PS_WOBBLE,
    PS_COUNT
};

const DWORD *const kPsDefs[PS_COUNT] = {
    kPostFxPs_copy, kPostFxPs_invert, kPostFxPs_desaturate, kPostFxPs_saturate,
    kPostFxPs_deconverge, kPostFxPs_scanlines, kPostFxPs_ntsc, kPostFxPs_sobel,
    kPostFxPs_outline, kPostFxPs_blobs, kPostFxPs_average4, kPostFxPs_dither,
    kPostFxPs_posterize, kPostFxPs_bits, kPostFxPs_greenluma, kPostFxPs_green,
    kPostFxPs_wobble,
};

DWORD s_ps[PS_COUNT] = {};

const char *const kNames[EFFECT_COUNT] = {
    "notch", "fxaa", "art", "bumpy", "blobs2", "pencil", "color_convolve", "deconverge", "flip",
    "invert", "ntsc", "outline", "phosphor", "scan_pincushion", "sobel", "bits", "desaturate",
    "green", "blur", "wobble", "blobs", "antialias",
};

// A render target the effect reads back: a linear texture (texel coordinates, clamp/border only).
struct Target
{
    IDirect3DTexture8 *tex = nullptr;
    IDirect3DSurface8 *surf = nullptr;
    int w = 0;
    int h = 0;
};

Target s_full;   // viewport size: single-pass effects read the frame from here
Target s_small;  // pixelate / blur first level
Target s_small2; // blur second level

IDirect3DTexture8 *s_lutRed = nullptr;   // texreg2ar: (alpha, red) -> red
IDirect3DTexture8 *s_lutGb = nullptr;    // texreg2gb: (green, blue) -> green, blue
int s_lutLevels[3] = {0, 0, 0};
IDirect3DTexture8 *s_dither = nullptr;   // effect/dither.png, 4x4
IDirect3DTexture8 *s_scan = nullptr;     // scanline brightness, 4 texels tall
IDirect3DTexture8 *s_wave = nullptr;     // V8U8 du/dv for wobble

D3DTexture s_backAlias; // header over the back buffer's memory

int s_activeEffect = OFF;
bool s_logMemory = false; // log free memory once the new effect's targets exist

struct Vertex
{
    float x, y, z, rhw;
    float uv[4][2];
};
const DWORD kFvf = D3DFVF_XYZRHW | D3DFVF_TEX4;

template <typename T>
void releaseCom(T *&p)
{
    if (p != nullptr)
    {
        p->Release();
        p = nullptr;
    }
}

void releaseTarget(Target &t)
{
    releaseCom(t.surf);
    releaseCom(t.tex);
    t.w = t.h = 0;
}

void logFreeMemory(const char *what)
{
    MEMORYSTATUS status;
    GlobalMemoryStatus(&status);
    MC_LOG_INFO("postfx", "%s: free %lu KB\n", what, static_cast<unsigned long>(status.dwAvailPhys / 1024));
}

bool ensureTarget(IDirect3DDevice8 *d, Target &t, int w, int h)
{
    if (w < 1)
        w = 1;
    if (h < 1)
        h = 1;
    if (t.tex != nullptr && t.w == w && t.h == h)
        return true;
    releaseTarget(t);
    if (FAILED(d->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_LIN_X8R8G8B8, 0, &t.tex)) || t.tex == nullptr)
    {
        MC_LOG_WARN("postfx", "CreateTexture %dx%d failed\n", w, h);
        t.tex = nullptr;
        return false;
    }
    t.tex->GetSurfaceLevel(0, &t.surf);
    t.w = w;
    t.h = h;
    return t.surf != nullptr;
}

DWORD pixelShader(IDirect3DDevice8 *d, Ps ps)
{
    if (s_ps[ps] == 0)
        d->CreatePixelShader(reinterpret_cast<const D3DPIXELSHADERDEF *>(kPsDefs[ps]), &s_ps[ps]);
    return s_ps[ps];
}

// Small swizzled texture from 32-bit pixels (A8R8G8B8 or V8U8 packed in the low 16 bits).
IDirect3DTexture8 *makeSwizzled(IDirect3DDevice8 *d, int w, int h, D3DFORMAT format, int bytesPerPixel,
                                const void *linear)
{
    IDirect3DTexture8 *tex = nullptr;
    if (FAILED(d->CreateTexture(w, h, 1, 0, format, 0, &tex)) || tex == nullptr)
        return nullptr;
    D3DLOCKED_RECT locked;
    if (SUCCEEDED(tex->LockRect(0, &locked, nullptr, 0)))
    {
        XGSwizzleRect(linear, w * bytesPerPixel, nullptr, locked.pBits, w, h, nullptr, bytesPerPixel);
        tex->UnlockRect(0);
    }
    return tex;
}

int posterizeValue(int index, int size, int levels)
{
    // Java: v - fract(v * levels) / levels == floor(v * levels) / levels.
    const int step = (index * levels) / size;
    int value = (step * 255) / levels;
    return value > 255 ? 255 : value;
}

void ensureLuts(IDirect3DDevice8 *d, int redLevels, int greenLevels, int blueLevels)
{
    if (s_lutRed != nullptr && s_lutLevels[0] == redLevels && s_lutLevels[1] == greenLevels &&
        s_lutLevels[2] == blueLevels)
        return;
    releaseCom(s_lutRed);
    releaseCom(s_lutGb);
    // 64 entries: an 8-bit channel lands within 1/64 of the Java step edge.
    const int n = 64;
    std::vector<DWORD> red(n * n), gb(n * n);
    for (int v = 0; v < n; ++v)
        for (int u = 0; u < n; ++u)
        {
            red[v * n + u] = 0xFF000000u | (static_cast<DWORD>(posterizeValue(v, n, redLevels)) << 16);
            gb[v * n + u] = 0xFF000000u | (static_cast<DWORD>(posterizeValue(u, n, greenLevels)) << 8) |
                            static_cast<DWORD>(posterizeValue(v, n, blueLevels));
        }
    s_lutRed = makeSwizzled(d, n, n, D3DFMT_A8R8G8B8, 4, red.data());
    s_lutGb = makeSwizzled(d, n, n, D3DFMT_A8R8G8B8, 4, gb.data());
    s_lutLevels[0] = redLevels;
    s_lutLevels[1] = greenLevels;
    s_lutLevels[2] = blueLevels;
}

void ensurePatterns(IDirect3DDevice8 *d)
{
    if (s_dither == nullptr)
    {
        // textures/effect/dither.png of the 1.7.10 jar (4x4 grey Bayer matrix).
        static const int kDither[16] = {0, 136, 34, 170, 204, 68, 238, 102, 51, 187, 17, 153, 255, 119, 221, 85};
        DWORD px[16];
        for (int i = 0; i < 16; ++i)
            px[i] = 0xFF000000u | (static_cast<DWORD>(kDither[i]) * 0x010101u);
        s_dither = makeSwizzled(d, 4, 4, D3DFMT_A8R8G8B8, 4, px);
    }
    if (s_scan == nullptr)
    {
        // scan_pincushion.fsh: mix(1, (sin(pi * y / 4)^2 + 1) / 2, 0.8) per screen row.
        static const int kRow[4] = {153, 204, 255, 204};
        DWORD px[16];
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                px[y * 4 + x] = 0xFF000000u | (static_cast<DWORD>(kRow[y]) * 0x010101u);
        s_scan = makeSwizzled(d, 4, 4, D3DFMT_A8R8G8B8, 4, px);
    }
}

void ensureWave(IDirect3DDevice8 *d)
{
    if (s_wave != nullptr)
        return;
    // wobble.fsh: x offset = sin(y * f + t), y offset = cos(x * f + t). One period per texture
    // side; du follows texture v, dv follows texture u. V8U8 holds signed bytes (U low, V high).
    const int n = 64;
    std::vector<WORD> px(n * n);
    for (int v = 0; v < n; ++v)
        for (int u = 0; u < n; ++u)
        {
            const double a = 2.0 * 3.141592653589793 * static_cast<double>(v) / n;
            const double b = 2.0 * 3.141592653589793 * static_cast<double>(u) / n;
            const int du = static_cast<int>(JavaMath::sin(a) * 127.0);
            const int dv = static_cast<int>(JavaMath::cos(b) * 127.0);
            px[v * n + u] = static_cast<WORD>((static_cast<unsigned>(dv & 0xFF) << 8) | static_cast<unsigned>(du & 0xFF));
        }
    s_wave = makeSwizzled(d, n, n, D3DFMT_V8U8, 2, px.data());
}

// One texture stage of a pass. uv = (s * su + ou, t * sv + ov) for the vertex's source position
// (s, t) in [0, 1]; linear textures take texels, swizzled ones normalized (tiled when wrap).
struct Stage
{
    IDirect3DBaseTexture8 *tex = nullptr;
    float su = 1.0f, sv = 1.0f, ou = 0.0f, ov = 0.0f;
    bool point = false;
    DWORD address = D3DTADDRESS_CLAMP;
};

Stage linearStage(const Target &t, bool point)
{
    Stage s;
    s.tex = t.tex;
    s.su = static_cast<float>(t.w);
    s.sv = static_cast<float>(t.h);
    s.point = point;
    return s;
}

// Destination rectangle in pixels of the current render target.
struct Rect
{
    float x, y, w, h;
};

// Bends the source position of a grid vertex: scan_pincushion.fsh ScanCoord.
void pincushion(float &s, float &t)
{
    const float px = s * 2.0f - 1.0f;
    const float py = t * 2.0f - 1.0f;
    const float r2 = px * px + py * py;
    const float amount = 0.02f;
    s = s * (1.0f - amount * 0.2f) + amount * 0.1f + px * amount * r2;
    t = t * (1.0f - amount * 0.2f) + amount * 0.1f + py * amount * r2;
}

void drawPass(IDirect3DDevice8 *d, const Rect &dst, Ps ps, const Stage *stages, int count, bool warp)
{
    for (int i = 0; i < 4; ++i)
    {
        if (i < count && stages[i].tex != nullptr)
        {
            d->SetTexture(i, stages[i].tex);
            const DWORD filter = stages[i].point ? D3DTEXF_POINT : D3DTEXF_LINEAR;
            d->SetTextureStageState(i, D3DTSS_MINFILTER, filter);
            d->SetTextureStageState(i, D3DTSS_MAGFILTER, filter);
            d->SetTextureStageState(i, D3DTSS_MIPFILTER, D3DTEXF_NONE);
            d->SetTextureStageState(i, D3DTSS_ADDRESSU, stages[i].address);
            d->SetTextureStageState(i, D3DTSS_ADDRESSV, stages[i].address);
            d->SetTextureStageState(i, D3DTSS_BORDERCOLOR, 0xFF000000);
        }
        else
        {
            d->SetTexture(i, nullptr);
        }
        d->SetTextureStageState(i, D3DTSS_TEXCOORDINDEX, i);
        d->SetTextureStageState(i, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
    }
    d->SetPixelShader(pixelShader(d, ps));

    // A 32x24 grid is fine enough for the pincushion curve (2 % at the corners); flat passes are
    // one quad.
    const int cols = warp ? 32 : 1;
    const int rows = warp ? 24 : 1;
    static std::vector<Vertex> verts;
    static std::vector<WORD> indices;
    verts.resize(static_cast<size_t>((cols + 1) * (rows + 1)));
    for (int r = 0; r <= rows; ++r)
        for (int c = 0; c <= cols; ++c)
        {
            Vertex &v = verts[static_cast<size_t>(r * (cols + 1) + c)];
            const float sx = static_cast<float>(c) / static_cast<float>(cols);
            const float sy = static_cast<float>(r) / static_cast<float>(rows);
            // Pixel centres at integers (D3D8): -0.5 puts texel centres on pixel centres.
            v.x = dst.x + sx * dst.w - 0.5f;
            v.y = dst.y + sy * dst.h - 0.5f;
            v.z = 0.0f;
            v.rhw = 1.0f;
            float s = sx, t = sy;
            if (warp)
                pincushion(s, t);
            for (int i = 0; i < 4; ++i)
            {
                const Stage &st = i < count ? stages[i] : stages[0];
                v.uv[i][0] = s * st.su + st.ou;
                v.uv[i][1] = t * st.sv + st.ov;
            }
        }
    indices.clear();
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
        {
            const WORD a = static_cast<WORD>(r * (cols + 1) + c);
            const WORD b = static_cast<WORD>(a + 1);
            const WORD e = static_cast<WORD>(a + cols + 1);
            const WORD f = static_cast<WORD>(e + 1);
            indices.push_back(a);
            indices.push_back(b);
            indices.push_back(e);
            indices.push_back(b);
            indices.push_back(f);
            indices.push_back(e);
        }
    d->DrawIndexedVerticesUP(D3DPT_TRIANGLELIST, static_cast<UINT>(indices.size()), indices.data(), verts.data(),
                             sizeof(Vertex));
}

void setTarget(IDirect3DDevice8 *d, IDirect3DSurface8 *surface, IDirect3DSurface8 *depth, int w, int h)
{
    d->SetRenderTarget(surface, depth);
    D3DVIEWPORT8 vp = {0, 0, static_cast<DWORD>(w), static_cast<DWORD>(h), 0.0f, 1.0f};
    d->SetViewport(&vp);
}

// Hue rotation about the grey axis (wobble.fsh shifts HSV hue by Time; this is the RGB-space
// equivalent the combiners can do, three dot products).
void setHueRotation(IDirect3DDevice8 *d, float turns)
{
    const double angle = 2.0 * 3.141592653589793 * static_cast<double>(turns);
    const double cosA = JavaMath::cos(angle);
    const double sinA = JavaMath::sin(angle);
    const double k = (1.0 - cosA) / 3.0;
    const double s3 = sinA / 1.7320508075688772;
    const double a = cosA + k, b = k - s3, c = k + s3;
    const double m[3][3] = {{a, b, c}, {c, a, b}, {b, c, a}};
    float packed[12];
    for (int row = 0; row < 3; ++row)
    {
        for (int col = 0; col < 3; ++col)
            packed[row * 4 + col] = static_cast<float>((m[row][col] + 1.0) * 0.5); // read back with _bx2
        packed[row * 4 + 3] = 0.5f;
    }
    d->SetPixelShaderConstant(0, packed, 3);
}

} // namespace

bool isAvailable(int effect)
{
    switch (effect)
    {
    case FXAA:
    case ART:
    case BUMPY:
    case BLOBS2:
    case PENCIL:
    case PHOSPHOR:
        return false;
    default:
        return effect >= 0 && effect < EFFECT_COUNT;
    }
}

const char *effectName(int effect)
{
    return effect >= 0 && effect < EFFECT_COUNT ? kNames[effect] : "off";
}

void release()
{
    releaseTarget(s_full);
    releaseTarget(s_small);
    releaseTarget(s_small2);
    releaseCom(s_lutRed);
    releaseCom(s_lutGb);
    s_lutLevels[0] = s_lutLevels[1] = s_lutLevels[2] = 0;
    releaseCom(s_dither);
    releaseCom(s_scan);
    releaseCom(s_wave);
    for (int i = 0; i < PS_COUNT; ++i)
    {
        if (s_ps[i] != 0 && g_pD3DDevice != nullptr)
            g_pD3DDevice->DeletePixelShader(s_ps[i]);
        s_ps[i] = 0;
    }
    if (s_activeEffect != OFF)
        logFreeMemory("effect off");
    s_activeEffect = OFF;
}

void apply(int effect, float timeSeconds)
{
    if (effect == OFF || !isAvailable(effect))
    {
        if (s_activeEffect != OFF)
            release();
        return;
    }
    IDirect3DDevice8 *d = g_pD3DDevice;
    if (d == nullptr)
        return;

    IDirect3DSurface8 *back = nullptr;
    IDirect3DSurface8 *depth = nullptr;
    d->GetBackBuffer(0, D3DBACKBUFFER_TYPE_MONO, &back);
    d->GetDepthStencilSurface(&depth);
    if (back == nullptr)
    {
        releaseCom(depth);
        return;
    }

    // The game viewport (4:3 picture inside a 16:9 buffer when pillarboxed).
    D3DVIEWPORT8 gameVp;
    d->GetViewport(&gameVp);
    const int vw = static_cast<int>(gameVp.Width);
    const int vh = static_cast<int>(gameVp.Height);
    const Rect backRect = {static_cast<float>(gameVp.X), static_cast<float>(gameVp.Y), static_cast<float>(vw),
                           static_cast<float>(vh)};

    // The back buffer as a texture: same memory, linear X8R8G8B8, its own pitch.
    const DWORD backW = (back->Size & D3DSIZE_WIDTH_MASK) + 1;
    const DWORD backH = ((back->Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1;
    const DWORD backPitch = (((back->Size & D3DSIZE_PITCH_MASK) >> D3DSIZE_PITCH_SHIFT) + 1) * D3DTEXTURE_PITCH_ALIGNMENT;
    XGSetTextureHeader(backW, backH, 1, 0, D3DFMT_LIN_X8R8G8B8, 0, &s_backAlias, 0, backPitch);
    s_backAlias.Data = back->Data;
    Stage backStage;
    backStage.tex = &s_backAlias;
    backStage.su = static_cast<float>(vw);
    backStage.sv = static_cast<float>(vh);
    backStage.ou = static_cast<float>(gameVp.X);
    backStage.ov = static_cast<float>(gameVp.Y);

    if (s_activeEffect != effect)
    {
        MC_LOG_INFO("postfx", "effect %s (%dx%d)\n", effectName(effect), vw, vh);
        s_activeEffect = effect;
        s_logMemory = true;
    }

    // Pass state: no depth, blend, alpha test, fog or culling; pre-transformed vertices.
    d->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
    d->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
    d->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    d->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    d->SetRenderState(D3DRS_FOGENABLE, FALSE);
    d->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    d->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    d->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
    d->SetVertexShader(kFvf);

    const float W = static_cast<float>(vw);
    const float H = static_cast<float>(vh);
    bool ok = true;

    // Full-size copy for the single-pass effects (the final pass cannot read the buffer it writes).
    auto copyToFull = [&]() -> bool {
        if (!ensureTarget(d, s_full, vw, vh))
            return false;
        setTarget(d, s_full.surf, nullptr, vw, vh);
        Stage st = backStage;
        st.point = true;
        drawPass(d, Rect{0.0f, 0.0f, W, H}, PS_COPY, &st, 1, false);
        setTarget(d, back, depth, static_cast<int>(backW), static_cast<int>(backH));
        d->SetViewport(&gameVp);
        return true;
    };
    // Pixelate: small target of (w / block) whose texel i is the back buffer texel at the block's
    // corner (bits.fsh texCoord - fractPix, notch.fsh steppedCoord).
    auto mosaicToSmall = [&](int block, Ps ps, const Stage *extra) -> bool {
        if (!ensureTarget(d, s_small, vw / block, vh / block))
            return false;
        setTarget(d, s_small.surf, nullptr, s_small.w, s_small.h);
        Stage st[2];
        st[0] = backStage;
        st[0].point = true;
        st[0].ou -= static_cast<float>(block) * 0.5f - 0.5f;
        st[0].ov -= static_cast<float>(block) * 0.5f - 0.5f;
        int n = 1;
        if (extra != nullptr)
            st[n++] = *extra;
        drawPass(d, Rect{0.0f, 0.0f, static_cast<float>(s_small.w), static_cast<float>(s_small.h)}, ps, st, n, false);
        setTarget(d, back, depth, static_cast<int>(backW), static_cast<int>(backH));
        d->SetViewport(&gameVp);
        return true;
    };

    switch (effect)
    {
    case INVERT:
    case DESATURATE:
    case COLOR_CONVOLVE:
    case FLIP:
    {
        if (!(ok = copyToFull()))
            break;
        Stage st = linearStage(s_full, true);
        if (effect == FLIP)
        {
            // flip.vsh: the picture upside down.
            st.sv = -H;
            st.ov = H;
        }
        const Ps ps = effect == INVERT ? PS_INVERT : effect == DESATURATE ? PS_DESATURATE
                    : effect == COLOR_CONVOLVE ? PS_SATURATE : PS_COPY;
        drawPass(d, backRect, ps, &st, 1, false);
        break;
    }
    case DECONVERGE:
    {
        if (!(ok = copyToFull()))
            break;
        // deconverge.json: ConvergeX (-4, 0, 2), ConvergeY (0, -4, 2) texels (GL y points up).
        Stage st[3] = {linearStage(s_full, false), linearStage(s_full, false), linearStage(s_full, false)};
        st[0].ou = -4.0f;
        st[1].ov = 4.0f;
        st[2].ou = 2.0f;
        st[2].ov = -2.0f;
        drawPass(d, backRect, PS_DECONVERGE, st, 3, false);
        break;
    }
    case SOBEL:
    case OUTLINE:
    {
        if (!(ok = copyToFull()))
            break;
        Stage st[3] = {linearStage(s_full, true), linearStage(s_full, false), linearStage(s_full, false)};
        st[1].ou = st[1].ov = -0.5f;
        st[2].ou = st[2].ov = 0.5f;
        drawPass(d, backRect, effect == SOBEL ? PS_SOBEL : PS_OUTLINE, st, 3, false);
        break;
    }
    case BLOBS:
    case ANTIALIAS:
    {
        if (!(ok = copyToFull()))
            break;
        // blobs.fsh reaches 2 texels; antialias.fsh mixes the 1- and 2-texel neighbours.
        const float r = effect == BLOBS ? 1.5f : 1.25f;
        Stage st[4] = {linearStage(s_full, false), linearStage(s_full, false), linearStage(s_full, false),
                       linearStage(s_full, false)};
        st[0].ou = -r;
        st[1].ou = r;
        st[2].ov = -r;
        st[3].ov = r;
        drawPass(d, backRect, effect == BLOBS ? PS_BLOBS : PS_AVERAGE4, st, 4, false);
        break;
    }
    case SCAN_PINCUSHION:
    case NTSC:
    {
        if (!(ok = copyToFull()))
            break;
        ensurePatterns(d);
        // Outside the bent picture is black (Java discards those pixels).
        d->Clear(0, nullptr, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
        Stage scan;
        scan.tex = s_scan;
        scan.su = 1.0f;
        scan.sv = H / 4.0f; // one texel per screen row, 4-row period
        scan.point = true;
        scan.address = D3DTADDRESS_WRAP;
        if (effect == SCAN_PINCUSHION)
        {
            Stage st[2] = {linearStage(s_full, false), scan};
            st[0].address = D3DTADDRESS_BORDER;
            drawPass(d, backRect, PS_SCANLINES, st, 2, true);
        }
        else
        {
            // ntsc.json without the NTSC encode/decode and phosphor passes: deconverge, scanlines and
            // the CRT curve.
            Stage st[4] = {linearStage(s_full, false), linearStage(s_full, false), linearStage(s_full, false), scan};
            for (int i = 0; i < 3; ++i)
                st[i].address = D3DTADDRESS_BORDER;
            st[0].ou = -2.0f;
            st[1].ov = 2.0f;
            st[2].ou = 1.0f;
            st[2].ov = -1.0f;
            drawPass(d, backRect, PS_NTSC, st, 4, true);
        }
        break;
    }
    case NOTCH:
    {
        ensurePatterns(d);
        ensureLuts(d, 8, 8, 4);
        // Half resolution + dither (one dither texel per half-res pixel), then 8/8/4 levels.
        Stage dither;
        dither.tex = s_dither;
        dither.su = static_cast<float>(vw / 2) / 4.0f;
        dither.sv = static_cast<float>(vh / 2) / 4.0f;
        dither.point = true;
        dither.address = D3DTADDRESS_WRAP;
        if (!(ok = mosaicToSmall(2, PS_DITHER, &dither)))
            break;
        Stage st[3] = {linearStage(s_small, true), Stage(), Stage()};
        st[1].tex = s_lutRed;
        st[2].tex = s_lutGb;
        st[1].point = st[2].point = true;
        drawPass(d, backRect, PS_POSTERIZE, st, 3, false);
        break;
    }
    case BITS:
    {
        ensureLuts(d, 4, 4, 4);
        if (!(ok = mosaicToSmall(8, PS_COPY, nullptr)))
            break;
        Stage st[3] = {linearStage(s_small, true), Stage(), Stage()};
        st[1].tex = s_lutRed;
        st[2].tex = s_lutGb;
        st[1].point = st[2].point = true;
        drawPass(d, backRect, PS_BITS, st, 3, false);
        break;
    }
    case GREEN:
    {
        ensurePatterns(d);
        ensureLuts(d, 4, 4, 4);
        if (!(ok = mosaicToSmall(8, PS_GREENLUMA, nullptr)))
            break;
        d->Clear(0, nullptr, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
        Stage st[3] = {linearStage(s_small, true), Stage(), Stage()};
        st[0].address = D3DTADDRESS_BORDER;
        st[1].tex = s_lutGb;
        st[1].point = true;
        st[2].tex = s_scan;
        st[2].sv = H / 4.0f;
        st[2].point = true;
        st[2].address = D3DTADDRESS_WRAP;
        drawPass(d, backRect, PS_GREEN, st, 3, true);
        break;
    }
    case BLUR:
    {
        // blur.json: two 41-tap passes (sigma ~6 px). Here: 4x4 box down, 4x4 box down again,
        // then a bilinear tent back up.
        if (!(ok = ensureTarget(d, s_small, vw / 4, vh / 4) && ensureTarget(d, s_small2, vw / 16, vh / 16)))
            break;
        setTarget(d, s_small.surf, nullptr, s_small.w, s_small.h);
        {
            Stage st[4] = {backStage, backStage, backStage, backStage};
            st[0].ou -= 1.0f; st[0].ov -= 1.0f;
            st[1].ou += 1.0f; st[1].ov -= 1.0f;
            st[2].ou -= 1.0f; st[2].ov += 1.0f;
            st[3].ou += 1.0f; st[3].ov += 1.0f;
            drawPass(d, Rect{0.0f, 0.0f, static_cast<float>(s_small.w), static_cast<float>(s_small.h)}, PS_AVERAGE4, st, 4, false);
        }
        setTarget(d, s_small2.surf, nullptr, s_small2.w, s_small2.h);
        {
            Stage st[4] = {linearStage(s_small, false), linearStage(s_small, false), linearStage(s_small, false),
                           linearStage(s_small, false)};
            st[0].ou = -1.0f; st[0].ov = -1.0f;
            st[1].ou = 1.0f;  st[1].ov = -1.0f;
            st[2].ou = -1.0f; st[2].ov = 1.0f;
            st[3].ou = 1.0f;  st[3].ov = 1.0f;
            drawPass(d, Rect{0.0f, 0.0f, static_cast<float>(s_small2.w), static_cast<float>(s_small2.h)}, PS_AVERAGE4, st, 4, false);
        }
        setTarget(d, back, depth, static_cast<int>(backW), static_cast<int>(backH));
        d->SetViewport(&gameVp);
        {
            Stage st[4] = {linearStage(s_small2, false), linearStage(s_small2, false), linearStage(s_small2, false),
                           linearStage(s_small2, false)};
            st[0].ou = -0.5f; st[0].ov = -0.5f;
            st[1].ou = 0.5f;  st[1].ov = -0.5f;
            st[2].ou = -0.5f; st[2].ov = 0.5f;
            st[3].ou = 0.5f;  st[3].ov = 0.5f;
            drawPass(d, backRect, PS_AVERAGE4, st, 4, false);
        }
        break;
    }
    case WOBBLE:
    {
        if (!(ok = copyToFull()))
            break;
        ensureWave(d);
        // ShaderGroup.loadShaderGroup: Time = (ticks mod 20) / 20, one cycle per second.
        float turns = timeSeconds - static_cast<float>(static_cast<int>(timeSeconds));
        Stage st[2];
        st[0].tex = s_wave;
        st[0].address = D3DTADDRESS_WRAP;
        // Frequency (512, 288) rad over the screen: 512 / 2pi periods down, 288 / 2pi across.
        st[0].su = 288.0f / 6.2831853f;
        st[0].sv = 512.0f / 6.2831853f;
        st[0].ou = turns;
        st[0].ov = turns;
        st[1] = linearStage(s_full, false);
        // WobbleAmount 0.002 of the screen, in texels of the linear texture.
        const float mx = 0.002f * W, my = 0.002f * H, zero = 0.0f;
        for (int stage = 0; stage < 2; ++stage)
        {
            d->SetTextureStageState(stage, D3DTSS_BUMPENVMAT00, *reinterpret_cast<const DWORD *>(&mx));
            d->SetTextureStageState(stage, D3DTSS_BUMPENVMAT01, *reinterpret_cast<const DWORD *>(&zero));
            d->SetTextureStageState(stage, D3DTSS_BUMPENVMAT10, *reinterpret_cast<const DWORD *>(&zero));
            d->SetTextureStageState(stage, D3DTSS_BUMPENVMAT11, *reinterpret_cast<const DWORD *>(&my));
        }
        setHueRotation(d, turns);
        drawPass(d, backRect, PS_WOBBLE, st, 2, false);
        break;
    }
    default:
        break;
    }

    d->SetPixelShader(0);
    for (int i = 0; i < 4; ++i)
        d->SetTexture(i, nullptr);
    releaseCom(depth);
    releaseCom(back);
    xboxRenderReapplyCachedState();
    d->SetViewport(&gameVp);

    if (!ok)
    {
        MC_LOG_WARN("postfx", "effect %s: no memory for its targets, off\n", effectName(effect));
        release();
    }
    else if (s_logMemory)
    {
        s_logMemory = false;
        logFreeMemory(effectName(effect));
    }
}

} // namespace postfx

#else

namespace postfx
{
// Other platforms: the effects are Xbox pixel shaders; the button is not shown.
bool isAvailable(int) { return false; }
const char *effectName(int) { return "off"; }
void apply(int, float) {}
void release() {}
} // namespace postfx

#endif
