// t_state.cpp [T06] -- matriz de estado D3D9 -> Vulkan contra un rasterizador de referencia en CPU (offscreen, Mac, MoltenVK).
// Cada escenario dibuja quads alineados a pixel (6 vertices cada uno) con v9::StateApply + v9::PipelineGet y compara la IMAGEN COMPLETA
// (256x256) EXACTA con la referencia, en dos targets: "backbuffer" (B8G8R8A8) y "RT de textura" (R8G8B8A8), mismo depth/stencil del dispositivo.
// Colores en {0,1} por canal => la mezcla es exacta en UNORM8 (sin ambiguedad de redondeo del hardware).
// NOTA: el "backbuffer" es una imagen offscreen con g.colorFmt (WSI=none), NO la swapchain real, y los targets no pasan por vk_pass (T07): sustituto
//   aceptable para el estado, pero no prueba la cadena real backbuffer->presentacion.
// Uso: t_state [--keys N] [--xdev]   (V9_CACHE_DIR = directorio de cache; ejecutarlo DOS veces para el criterio 3/4)
//   --keys N : segunda ejecucion. EXIGE: loadedKeys==N; tras precalentar con ellas, 0 pipelines creados por las escenas (created==pre); y el criterio 3:
//              - driver que informa de hits (no MoltenVK): cacheHits==created;
//              - MoltenVK (no informa APPLICATION_PIPELINE_CACHE_HIT, medido): contadores internos de MoltenVK (vkGetPerformanceStatisticsMVK):
//                0 conversiones SPIR-V->MSL y readPipelineCache>0 en la 2a ejecucion, y spirvToMSL>0 en la 1a (si no, el contador no vale). Las compilaciones
//                MSL (mslCompile) y la creacion de MTLRenderPipelineState (pipelineCompile) NO se evitan con la cache de MoltenVK: se informan, no se exigen.
//   --xdev   : escribe pipelines.keys sinteticas de "otro dispositivo" (tokens bb/dsg, formatos crudos no soportados) y exige resolucion y descarte correctos.
//   La magnitud del depth bias se exige en z=0.75 (exacta) y solo se informa en z=0.375 (r de float depende del exponente).
#include "../vk_state_ext.h"
#include "t_state_spv.h"
#include <string.h>
#include <math.h>
#include <algorithm>
#include <sys/stat.h>
#include <dlfcn.h>

#include "MoltenVK/mvk_private_api.h"
using namespace v9;
static int fails = 0;
struct MvkStat { bool ok = false; uint32_t spirvToMSL = 0, mslCompile = 0, mslLoad = 0, libFromCache = 0, pipelineCompile = 0, readCache = 0; };
static MvkStat GetMvk() {
    MvkStat r; // Se resuelve con dlsym en libMoltenVK (no con vkGetInstanceProcAddr: la capa de validacion no conoce esta funcion privada y aborta).
    void *h = dlopen("libMoltenVK.dylib", RTLD_NOLOAD | RTLD_LAZY); if (!h) h = dlopen("libMoltenVK.dylib", RTLD_LAZY); if (!h) return r;
    auto fn = (PFN_vkGetPerformanceStatisticsMVK)dlsym(h, "vkGetPerformanceStatisticsMVK"); if (!fn) return r;
    MVKPerformanceStatistics ps; memset(&ps, 0, sizeof ps); size_t sz = sizeof ps; if (fn(g.dev, &ps, &sz) != VK_SUCCESS) return r;
    r.ok = true; r.spirvToMSL = ps.shaderCompilation.spirvToMSL.count; r.mslCompile = ps.shaderCompilation.mslCompile.count; r.mslLoad = ps.shaderCompilation.mslLoad.count;
    r.libFromCache = ps.shaderCompilation.shaderLibraryFromCache.count; r.pipelineCompile = ps.shaderCompilation.pipelineCompile.count; r.readCache = ps.pipelineCache.readPipelineCache.count; return r;
}
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)
static const int W = 256, H = 256, CELL = 16;

// ------------------------------------------------------------------------------------------------ descripcion de un draw
struct Cfg { DWORD rs[256]; D3DVIEWPORT9 vp; RECT sc; };
static Cfg Base() {
    Cfg c; memset(&c, 0, sizeof c);
    c.rs[D3DRS_ZENABLE] = 0; c.rs[D3DRS_ZWRITEENABLE] = 1; c.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; c.rs[D3DRS_CULLMODE] = D3DCULL_NONE;
    c.rs[D3DRS_SRCBLEND] = D3DBLEND_ONE; c.rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO; c.rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD; c.rs[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE; c.rs[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO; c.rs[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;
    c.rs[D3DRS_COLORWRITEENABLE] = 0xF; c.rs[D3DRS_BLENDFACTOR] = 0xFFFFFFFFu; c.rs[D3DRS_STENCILFUNC] = c.rs[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS;
    c.rs[D3DRS_STENCILFAIL] = c.rs[D3DRS_STENCILZFAIL] = c.rs[D3DRS_STENCILPASS] = c.rs[D3DRS_CCW_STENCILFAIL] = c.rs[D3DRS_CCW_STENCILZFAIL] = c.rs[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
    c.rs[D3DRS_STENCILMASK] = c.rs[D3DRS_STENCILWRITEMASK] = 0xFFFFFFFFu;
    c.vp = {0, 0, W, H, 0.f, 1.f}; c.sc = {0, 0, W, H}; return c;
}
struct Draw { Cfg c; int x0, y0, x1, y1; float z; bool cw; float col[4]; D3DPRIMITIVETYPE topo = D3DPT_TRIANGLELIST; };
typedef std::vector<Draw> Scene;
static float F(DWORD v) { float f; memcpy(&f, &v, 4); return f; }
static DWORD D(float f) { DWORD v; memcpy(&v, &f, 4); return v; }
static uint32_t rng_s = 12345; static uint32_t Rnd() { rng_s = rng_s * 1664525u + 1013904223u; return rng_s >> 8; }
static void Cell(int i, int *x0, int *y0, int *x1, int *y1) { *x0 = (i % 16) * CELL + 1; *y0 = (i / 16) * CELL + 1; *x1 = *x0 + CELL - 2; *y1 = *y0 + CELL - 2; }
static Draw MkDraw(const Cfg &c, int i, float z, bool cw, float r, float g_, float b, float a) { Draw d; d.c = c; Cell(i, &d.x0, &d.y0, &d.x1, &d.y1); d.z = z; d.cw = cw; d.col[0] = r; d.col[1] = g_; d.col[2] = b; d.col[3] = a; return d; }
static Draw MkRect(const Cfg &c, int x0, int y0, int x1, int y1, float z, bool cw, float r, float g_, float b, float a) { Draw d; d.c = c; d.x0 = x0; d.y0 = y0; d.x1 = x1; d.y1 = y1; d.z = z; d.cw = cw; d.col[0] = r; d.col[1] = g_; d.col[2] = b; d.col[3] = a; return d; }

// ------------------------------------------------------------------------------------------------ rasterizador de referencia (CPU)
struct Ref { std::vector<float> c; std::vector<float> d; std::vector<uint8_t> s; Ref() : c(W * H * 4, 0.f), d(W * H, 1.f), s(W * H, 0) {} };
static float BFac(DWORD f, const float *s, const float *d, const float *k, int ch) {         // k = blend factor RGBA; ch 0..3 (3 = alfa)
    switch (f) { case D3DBLEND_ZERO: return 0; case D3DBLEND_ONE: return 1; case D3DBLEND_SRCCOLOR: return s[ch]; case D3DBLEND_INVSRCCOLOR: return 1 - s[ch]; case D3DBLEND_SRCALPHA: return s[3]; case D3DBLEND_INVSRCALPHA: return 1 - s[3];
        case D3DBLEND_DESTALPHA: return d[3]; case D3DBLEND_INVDESTALPHA: return 1 - d[3]; case D3DBLEND_DESTCOLOR: return d[ch]; case D3DBLEND_INVDESTCOLOR: return 1 - d[ch];
        case D3DBLEND_SRCALPHASAT: return ch == 3 ? 1.f : std::min(s[3], 1 - d[3]); case D3DBLEND_BLENDFACTOR: return k[ch]; case D3DBLEND_INVBLENDFACTOR: return 1 - k[ch]; }
    return 1;
}
static void BothResolve(DWORD s, DWORD d, DWORD *os, DWORD *od) { *os = s; *od = d; if (s == D3DBLEND_BOTHSRCALPHA) { *os = D3DBLEND_SRCALPHA; *od = D3DBLEND_INVSRCALPHA; } else if (s == D3DBLEND_BOTHINVSRCALPHA) { *os = D3DBLEND_INVSRCALPHA; *od = D3DBLEND_SRCALPHA; } }
static bool CmpF(DWORD f, float a, float b) {      // a (nuevo/ref) FUNC b (buffer)
    switch (f) { case D3DCMP_NEVER: return false; case D3DCMP_LESS: return a < b; case D3DCMP_EQUAL: return a == b; case D3DCMP_LESSEQUAL: return a <= b; case D3DCMP_GREATER: return a > b; case D3DCMP_NOTEQUAL: return a != b; case D3DCMP_GREATEREQUAL: return a >= b; default: return true; }
}
static uint8_t StOpRef(DWORD op, uint8_t old, uint8_t ref) {
    switch (op) { case D3DSTENCILOP_ZERO: return 0; case D3DSTENCILOP_REPLACE: return ref; case D3DSTENCILOP_INCRSAT: return old == 255 ? 255 : old + 1; case D3DSTENCILOP_DECRSAT: return old == 0 ? 0 : old - 1;
        case D3DSTENCILOP_INVERT: return ~old; case D3DSTENCILOP_INCR: return old + 1; case D3DSTENCILOP_DECR: return old - 1; default: return old; }
}
static void RefDraw(Ref &R, const Draw &dr) {
    const DWORD *rs = dr.c.rs; const D3DVIEWPORT9 &vp = dr.c.vp;
    if (rs[D3DRS_CULLMODE] == D3DCULL_CW && dr.cw) return; if (rs[D3DRS_CULLMODE] == D3DCULL_CCW && !dr.cw) return;
    int x0 = std::max({dr.x0, (int)vp.X, 0}), y0 = std::max({dr.y0, (int)vp.Y, 0}), x1 = std::min({dr.x1, (int)(vp.X + vp.Width), W}), y1 = std::min({dr.y1, (int)(vp.Y + vp.Height), H});
    if (rs[D3DRS_SCISSORTESTENABLE]) { x0 = std::max(x0, (int)dr.c.sc.left); y0 = std::max(y0, (int)dr.c.sc.top); x1 = std::min(x1, (int)dr.c.sc.right); y1 = std::min(y1, (int)dr.c.sc.bottom); }
    float zf = vp.MinZ + dr.z * (vp.MaxZ - vp.MinZ) + F(rs[D3DRS_DEPTHBIAS]);          // bias: solo se prueba el SIGNO frente a un z identico (ver README del test)
    DWORD kc = rs[D3DRS_BLENDFACTOR]; float k[4] = {((kc >> 16) & 255) / 255.f, ((kc >> 8) & 255) / 255.f, (kc & 255) / 255.f, ((kc >> 24) & 255) / 255.f};
    bool two = rs[D3DRS_TWOSIDEDSTENCILMODE] != 0; bool front = dr.cw;
    DWORD sFail, sZFail, sPass, sFunc; if (front || !two) { sFail = rs[D3DRS_STENCILFAIL]; sZFail = rs[D3DRS_STENCILZFAIL]; sPass = rs[D3DRS_STENCILPASS]; sFunc = rs[D3DRS_STENCILFUNC]; }
    else { sFail = rs[D3DRS_CCW_STENCILFAIL]; sZFail = rs[D3DRS_CCW_STENCILZFAIL]; sPass = rs[D3DRS_CCW_STENCILPASS]; sFunc = rs[D3DRS_CCW_STENCILFUNC]; }
    uint8_t ref = rs[D3DRS_STENCILREF] & 255, cmask = rs[D3DRS_STENCILMASK] & 255, wmask = rs[D3DRS_STENCILWRITEMASK] & 255;
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        size_t i = (size_t)y * W + x; uint8_t &st = R.s[i]; float &zb = R.d[i]; bool stPass = true;
        if (rs[D3DRS_STENCILENABLE]) {
            stPass = CmpF(sFunc, (float)(ref & cmask), (float)(st & cmask));
            if (!stPass) { st = (st & ~wmask) | (StOpRef(sFail, st, ref) & wmask); continue; }
        }
        bool zPass = true; if (rs[D3DRS_ZENABLE]) zPass = CmpF(rs[D3DRS_ZFUNC], zf, zb);
        if (rs[D3DRS_STENCILENABLE]) st = (st & ~wmask) | (StOpRef(zPass ? sPass : sZFail, st, ref) & wmask);
        if (!zPass) continue;
        if (rs[D3DRS_ZENABLE] && rs[D3DRS_ZWRITEENABLE]) zb = zf;
        float *dst = &R.c[i * 4]; float out[4];
        if (rs[D3DRS_ALPHABLENDENABLE]) {
            DWORD s, d, sa, da; BothResolve(rs[D3DRS_SRCBLEND], rs[D3DRS_DESTBLEND], &s, &d);
            if (rs[D3DRS_SEPARATEALPHABLENDENABLE]) BothResolve(rs[D3DRS_SRCBLENDALPHA], rs[D3DRS_DESTBLENDALPHA], &sa, &da); else { sa = s; da = d; }
            for (int ch = 0; ch < 4; ch++) {
                DWORD fs = ch < 3 ? s : sa, fd = ch < 3 ? d : da, op = ch < 3 ? rs[D3DRS_BLENDOP] : (rs[D3DRS_SEPARATEALPHABLENDENABLE] ? rs[D3DRS_BLENDOPALPHA] : rs[D3DRS_BLENDOP]);
                float a = dr.col[ch] * BFac(fs, dr.col, dst, k, ch), b = dst[ch] * BFac(fd, dr.col, dst, k, ch), v;
                switch (op) { case D3DBLENDOP_SUBTRACT: v = a - b; break; case D3DBLENDOP_REVSUBTRACT: v = b - a; break; case D3DBLENDOP_MIN: v = std::min(dr.col[ch], dst[ch]); break; case D3DBLENDOP_MAX: v = std::max(dr.col[ch], dst[ch]); break; default: v = a + b; }
                out[ch] = std::min(1.f, std::max(0.f, v));
            }
        } else memcpy(out, dr.col, sizeof out);
        for (int ch = 0; ch < 4; ch++) if (rs[D3DRS_COLORWRITEENABLE] & (1u << ch)) dst[ch] = out[ch];      // bits D3D: R=1 G=2 B=4 A=8
    }
}

// ------------------------------------------------------------------------------------------------ escenarios
static Scene SceneBlend() {
    Scene s; Cfg b = Base(); static const DWORD DL[13] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 15}; int cell = 0; rng_s = 777;
    auto add = [&](DWORD op, DWORD src, DWORD dst, bool sep, DWORD sa, DWORD da, DWORD oa) {
        if (cell >= 256) return; Cfg c = b; uint32_t r = Rnd();
        float dcol[4] = {(float)(r & 1), (float)((r >> 1) & 1), (float)((r >> 2) & 1), (float)((r >> 3) & 1)}, scol[4] = {(float)((r >> 4) & 1), (float)((r >> 5) & 1), (float)((r >> 6) & 1), (float)((r >> 7) & 1)};
        Draw d1 = MkDraw(c, cell, 0.5f, true, dcol[0], dcol[1], dcol[2], dcol[3]); s.push_back(d1);   // dst opaco (blend apagado)
        c.rs[D3DRS_ALPHABLENDENABLE] = 1; c.rs[D3DRS_SRCBLEND] = src; c.rs[D3DRS_DESTBLEND] = dst; c.rs[D3DRS_BLENDOP] = op; c.rs[D3DRS_SEPARATEALPHABLENDENABLE] = sep;
        c.rs[D3DRS_SRCBLENDALPHA] = sa; c.rs[D3DRS_DESTBLENDALPHA] = da; c.rs[D3DRS_BLENDOPALPHA] = oa;
        uint32_t kc = Rnd(); c.rs[D3DRS_BLENDFACTOR] = ((kc & 1) ? 0xFF000000u : 0) | ((kc & 2) ? 0xFF0000u : 0) | ((kc & 4) ? 0xFF00u : 0) | ((kc & 8) ? 0xFFu : 0);
        s.push_back(MkDraw(c, cell, 0.5f, true, scol[0], scol[1], scol[2], scol[3])); cell++;
    };
    for (DWORD op = 1; op <= 5; op++) for (DWORD src = 1; src <= 15; src++) add(op, src, DL[(src * 3 + op) % 13], false, 1, 0, 1);       // 75: todas las D3DBLEND como SRC x todas las ops
    for (int i = 0; i < 13; i++) add(1 + (i % 5), 1 + (i * 7) % 15, DL[i], false, 1, 0, 1);                                              // 13: todas las DST
    for (int i = 0; i < 40; i++) add(1 + (i % 5), 1 + (i * 5) % 15, DL[(i * 3) % 13], true, DL[(i * 5) % 13], DL[(i * 7) % 13], 1 + ((i / 5) % 5));  // 40: alfa separado
    return s;
}
static Scene SceneCull() {
    Scene s; Cfg b = Base(); int cell = 0;
    for (DWORD m = 1; m <= 3; m++) for (int cw = 0; cw < 2; cw++) { Cfg c = b; c.rs[D3DRS_CULLMODE] = m; s.push_back(MkDraw(c, cell++, 0.5f, cw != 0, 1, 1, 0, 1)); }
    return s;
}
static Scene SceneDepth() {
    Scene s; Cfg b = Base(); b.rs[D3DRS_ZENABLE] = 1; int cell = 0; const float ZV[3] = {0.25f, 0.5f, 0.75f};
    for (DWORD f = 1; f <= 8; f++) for (int zi = 0; zi < 3; zi++) for (int zw = 0; zw < 2; zw++) {
        Cfg c = b; c.rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS; s.push_back(MkDraw(c, cell, 0.5f, true, 1, 0, 0, 1));
        c.rs[D3DRS_ZFUNC] = f; c.rs[D3DRS_ZWRITEENABLE] = zw; s.push_back(MkDraw(c, cell, ZV[zi], true, 0, 1, 0, 1));
        c.rs[D3DRS_ZFUNC] = D3DCMP_LESS; c.rs[D3DRS_ZWRITEENABLE] = 0; Draw d = MkDraw(c, cell, 0.375f, true, 0, 0, 1, 1); d.x0 += 4; d.y0 += 4; d.x1 -= 4; d.y1 -= 4; s.push_back(d); cell++;
    }
    return s;
}
static Scene SceneMask() {
    Scene s; Cfg b = Base(); int cell = 0; rng_s = 4242;
    for (int blend = 0; blend < 2; blend++) for (int m = 0; m < 16; m++) {
        uint32_t r = Rnd(); Cfg c = b; s.push_back(MkDraw(c, cell, 0.5f, true, (float)(r & 1), (float)((r >> 1) & 1), (float)((r >> 2) & 1), (float)((r >> 3) & 1)));
        c.rs[D3DRS_COLORWRITEENABLE] = m; if (blend) { c.rs[D3DRS_ALPHABLENDENABLE] = 1; c.rs[D3DRS_SRCBLEND] = D3DBLEND_SRCALPHA; c.rs[D3DRS_DESTBLEND] = D3DBLEND_INVSRCALPHA; }
        s.push_back(MkDraw(c, cell, 0.5f, true, (float)((r >> 4) & 1), (float)((r >> 5) & 1), (float)((r >> 6) & 1), (float)((r >> 7) & 1))); cell++;
    }
    return s;
}
static void Strips(Scene &s, const Cfg &b, int cell, const int *refs, int n) {      // tiras de 2 px con func EQUAL: revelan el valor del stencil
    int x0, y0, x1, y1; Cell(cell, &x0, &y0, &x1, &y1);
    for (int i = 0; i < n; i++) { Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_TWOSIDEDSTENCILMODE] = 0; c.rs[D3DRS_STENCILFUNC] = D3DCMP_EQUAL; c.rs[D3DRS_STENCILREF] = refs[i]; c.rs[D3DRS_ZENABLE] = 0;
        s.push_back(MkRect(c, x0 + 1 + i * 2, y0, x0 + 3 + i * 2, y1, 0.5f, true, 0, 1, 0, 1)); }
}
static Scene SceneStencil() {
    Scene s; Cfg b = Base(); int cell = 0; const int R5[5] = {0, 1, 6, 254, 255};
    auto setInit = [&](int cl, int v) { Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS; c.rs[D3DRS_STENCILPASS] = D3DSTENCILOP_REPLACE; c.rs[D3DRS_STENCILREF] = v; c.rs[D3DRS_COLORWRITEENABLE] = 0; s.push_back(MkDraw(c, cl, 0.5f, true, 1, 1, 1, 1)); };
    for (int init = 0; init < 2; init++) for (DWORD fop = 1; fop <= 8; fop++) for (DWORD bop = 1; bop <= 8; bop++) {        // 128: dos caras
        setInit(cell, init ? 255 : 0); Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_TWOSIDEDSTENCILMODE] = 1; c.rs[D3DRS_STENCILPASS] = fop; c.rs[D3DRS_CCW_STENCILPASS] = bop; c.rs[D3DRS_STENCILREF] = 6; c.rs[D3DRS_COLORWRITEENABLE] = 0;
        s.push_back(MkDraw(c, cell, 0.5f, true, 1, 1, 1, 1)); s.push_back(MkDraw(c, cell, 0.5f, false, 1, 1, 1, 1)); Strips(s, b, cell, R5, 5); cell++;
    }
    for (DWORD f = 1; f <= 8; f++) for (int r = 4; r <= 6; r++) {                                                      // 24: funciones de comparacion
        setInit(cell, 5); Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_STENCILFUNC] = f; c.rs[D3DRS_STENCILREF] = r; s.push_back(MkDraw(c, cell, 0.5f, true, 0, 1, 0, 1)); cell++;
    }
    const struct { int mask, ref, func; } MK[4] = {{0x0F, 0x15, D3DCMP_EQUAL}, {0xF0, 0x15, D3DCMP_EQUAL}, {0xFF, 0x15, D3DCMP_NOTEQUAL}, {0x04, 0x01, D3DCMP_GREATER}};
    for (int i = 0; i < 4; i++) { setInit(cell, 5); Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_STENCILFUNC] = MK[i].func; c.rs[D3DRS_STENCILREF] = MK[i].ref; c.rs[D3DRS_STENCILMASK] = MK[i].mask; s.push_back(MkDraw(c, cell, 0.5f, true, 0, 1, 0, 1)); cell++; }   // 4: mascara de comparacion
    for (int wm : {0x0F, 0xF0}) {                                                                                      // 2: mascara de escritura
        setInit(cell, 5); Cfg c = b; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_STENCILPASS] = D3DSTENCILOP_REPLACE; c.rs[D3DRS_STENCILREF] = 0xFF; c.rs[D3DRS_STENCILWRITEMASK] = wm; c.rs[D3DRS_COLORWRITEENABLE] = 0; s.push_back(MkDraw(c, cell, 0.5f, true, 1, 1, 1, 1));
        const int RW[5] = {5, 0x0F, 0xF5, 0xFF, 0}; Strips(s, b, cell, RW, 5); cell++;
    }
    for (int init = 0; init < 2; init++) for (int kind = 0; kind < 2; kind++) for (DWORD op = 1; op <= 8; op++) {      // 32: ZFAIL y FAIL
        setInit(cell, init ? 255 : 0); Cfg c = b; c.rs[D3DRS_ZENABLE] = 1; c.rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS; c.rs[D3DRS_STENCILENABLE] = 1; c.rs[D3DRS_COLORWRITEENABLE] = 0; c.rs[D3DRS_STENCILREF] = 6;   // pone depth=0.5 sin tocar stencil (KEEP)
        s.push_back(MkDraw(c, cell, 0.5f, true, 1, 1, 1, 1));
        c.rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS; if (kind == 0) { c.rs[D3DRS_ZFUNC] = D3DCMP_LESS; c.rs[D3DRS_STENCILZFAIL] = op; s.push_back(MkDraw(c, cell, 0.75f, true, 1, 1, 1, 1)); }
        else { c.rs[D3DRS_STENCILFUNC] = D3DCMP_NEVER; c.rs[D3DRS_STENCILFAIL] = op; s.push_back(MkDraw(c, cell, 0.25f, true, 1, 1, 1, 1)); }
        Strips(s, b, cell, R5, 5); cell++;
    }
    return s;
}
static Scene SceneTopo() {
    Scene s; Cfg b = Base(); int cell = 0;
    for (D3DPRIMITIVETYPE t : {D3DPT_TRIANGLESTRIP, D3DPT_TRIANGLEFAN}) for (int bl = 0; bl < 2; bl++) {
        Cfg c = b; s.push_back(MkDraw(c, cell, 0.5f, true, 1, 0, 1, 1)); if (bl) { c.rs[D3DRS_ALPHABLENDENABLE] = 1; c.rs[D3DRS_SRCBLEND] = D3DBLEND_ONE; c.rs[D3DRS_DESTBLEND] = D3DBLEND_ONE; }
        Draw d = MkDraw(c, cell++, 0.5f, true, 0, 1, 0, 1); d.topo = t; d.x0 += 3; d.y0 += 3; d.x1 -= 3; d.y1 -= 3; s.push_back(d);
    }
    return s;
}
static Scene SceneBias() {
    Scene s; Cfg b = Base(); b.rs[D3DRS_ZENABLE] = 1; int cell = 0; const float BV[5] = {0.f, -1.f / 512, 1.f / 512, -1.f / 16, 1.f / 16}; const DWORD FN[4] = {D3DCMP_LESS, D3DCMP_LESSEQUAL, D3DCMP_GREATER, D3DCMP_EQUAL};
    for (int bi = 0; bi < 5; bi++) for (int fi = 0; fi < 4; fi++) for (int sl = 0; sl < 2; sl++) {
        Cfg c = b; c.rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS; s.push_back(MkDraw(c, cell, 0.5f, true, 1, 0, 0, 1));
        c.rs[D3DRS_ZFUNC] = FN[fi]; c.rs[D3DRS_ZWRITEENABLE] = 0; c.rs[D3DRS_DEPTHBIAS] = D(BV[bi]); c.rs[D3DRS_SLOPESCALEDEPTHBIAS] = D(sl ? 100.f : 0.f); s.push_back(MkDraw(c, cell, 0.5f, true, 0, 1, 0, 1)); cell++;
    }
    return s;
}
// Magnitud del depth bias: u = 1 ulp de z en [z0 .. ] (2^-24 en z=0.75, 2^-25 en 0.375). d1 escribe z0+n*u; d2 (z0, bias=sgn*k*u, ZWRITE off) con LESS / LESSEQUAL:
// prof efectiva z0+sgn*k*u => LESS pasa si sgn*k < n ; LESSEQUAL si sgn*k <= n. Con la escala mal (p.ej. la mitad) el resultado cambia para n=+-k.
static Scene SceneBiasMag(float z0, float u) {
    Scene s; Cfg b = Base(); b.rs[D3DRS_ZENABLE] = 1; int cell = 0;
    for (int sg = -1; sg <= 1; sg += 2) for (int k : {1, 4, 16}) for (DWORD fn : {D3DCMP_LESS, D3DCMP_LESSEQUAL}) for (int dn = -1; dn <= 1; dn++) {
        Cfg c = b; c.rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS; s.push_back(MkDraw(c, cell, z0 + (float)(sg * k + dn) * u, true, 1, 0, 0, 1));
        c.rs[D3DRS_ZFUNC] = fn; c.rs[D3DRS_ZWRITEENABLE] = 0; c.rs[D3DRS_DEPTHBIAS] = D((float)(sg * k) * u); c.rs[D3DRS_SLOPESCALEDEPTHBIAS] = 0; s.push_back(MkDraw(c, cell, z0, true, 0, 1, 0, 1)); cell++;
    }
    return s;
}
static Scene SceneScissorViewport() {
    Scene s; Cfg b = Base(); int cell = 0;
    for (int i = 0; i < 12; i++) {           // scissor: rect parcial dentro de la celda (y uno que sobresale y uno vacio)
        Cfg c = b; int x0, y0, x1, y1; Cell(cell, &x0, &y0, &x1, &y1); c.rs[D3DRS_SCISSORTESTENABLE] = 1;
        int sx = (i % 3) * 3, sy = (i / 3) * 2; c.sc = {x0 + sx - 2, y0 + sy, x0 + 8 + sx, y0 + 7 + sy + (i == 11 ? -20 : 0)};
        s.push_back(MkDraw(c, cell++, 0.5f, true, 1, 0, 1, 1));
    }
    // viewport 16x16 = la celda; el quad (ampliado) se recorta. MinZ/MaxZ DISCRIMINANTES: cada comprobacion fallaria si MinZ/MaxZ se ignorasen (0..1).
    //  d1: vp 0..1, z=0.5 -> prof 0.5 (rojo, ZFUNC=ALWAYS). d2: vp [0,m1], z=1.0 -> prof m1<=0.375 < 0.5 => LESS pasa (verde; sin mapeo z=1.0 fallaria).
    //  d3: vp [m2,1], z=0.0 -> prof m2>=0.625 > 0.5 => LESS falla (queda rojo; sin mapeo z=0.0 pasaria). d4: vp [0.25,0.75], z=0.5 -> 0.5 exacto: LESSEQUAL pasa (azul).
    for (int i = 0; i < 12; i++) {
        Cfg c = b; c.rs[D3DRS_ZENABLE] = 1; int cx = ((cell % 16) * CELL), cy = (cell / 16) * CELL; float m1 = 0.25f + (i % 3) * 0.0625f, m2 = 0.625f + (i % 3) * 0.0625f;
        c.vp = {(DWORD)cx, (DWORD)cy, 16, 16, 0.f, 1.f}; c.rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS;
        Draw d1 = MkDraw(c, cell, 0.5f, true, 1, 0, 0, 1); d1.x0 = cx - 8; d1.y0 = cy - 8; d1.x1 = cx + 24; d1.y1 = cy + 24; s.push_back(d1);
        c.rs[D3DRS_ZFUNC] = D3DCMP_LESS; c.vp.MinZ = 0.f; c.vp.MaxZ = m1; Draw d2 = MkDraw(c, cell, 1.0f, true, 0, 1, 0, 1); d2.x0 = cx + 1; d2.y0 = cy + 1; d2.x1 = cx + 7; d2.y1 = cy + 15; s.push_back(d2);
        c.vp.MinZ = m2; c.vp.MaxZ = 1.f; Draw d3 = MkDraw(c, cell, 0.0f, true, 0, 1, 1, 1); d3.x0 = cx + 9; d3.y0 = cy + 1; d3.x1 = cx + 15; d3.y1 = cy + 8; s.push_back(d3);
        c.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; c.vp.MinZ = 0.25f; c.vp.MaxZ = 0.75f; Draw d4 = MkDraw(c, cell, 0.5f, true, 0, 0, 1, 1); d4.x0 = cx + 9; d4.y0 = cy + 9; d4.x1 = cx + 15; d4.y1 = cy + 15; s.push_back(d4);
        cell++;
    }
    return s;
}

// ------------------------------------------------------------------------------------------------ GPU
static VkShaderModule Mod(const uint32_t *c, size_t bytes) { VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = bytes; ci.pCode = c; VkShaderModule m; V9_CHECK(vkCreateShaderModule(g.dev, &ci, nullptr, &m)); return m; }
struct Target { VkFormat cfmt; bool rtTex; VkImage ci = nullptr, di = nullptr; VmaAllocation ca = nullptr, da = nullptr; VkImageView cv = nullptr, dv = nullptr; };
static void MakeTarget(Target &t) {
    VkImageCreateInfo ic{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ic.imageType = VK_IMAGE_TYPE_2D; ic.extent = {W, H, 1}; ic.mipLevels = ic.arrayLayers = 1; ic.samples = VK_SAMPLE_COUNT_1_BIT; ic.tiling = VK_IMAGE_TILING_OPTIMAL;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    ic.format = t.cfmt; ic.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT; V9_CHECK(vmaCreateImage(g.vma, &ic, &ai, &t.ci, &t.ca, nullptr));
    ic.format = g.depthFmt; ic.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; V9_CHECK(vmaCreateImage(g.vma, &ic, &ai, &t.di, &t.da, nullptr));
    VkImageViewCreateInfo vc{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vc.viewType = VK_IMAGE_VIEW_TYPE_2D; vc.image = t.ci; vc.format = t.cfmt; vc.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; V9_CHECK(vkCreateImageView(g.dev, &vc, nullptr, &t.cv));
    vc.image = t.di; vc.format = g.depthFmt; vc.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT; V9_CHECK(vkCreateImageView(g.dev, &vc, nullptr, &t.dv));
}
static void Bar(VkCommandBuffer c, VkImage im, VkImageLayout a, VkImageLayout b, VkImageAspectFlags asp) {
    VkImageMemoryBarrier2 m{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; m.srcStageMask = m.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; m.srcAccessMask = m.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
    m.oldLayout = a; m.newLayout = b; m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; m.image = im; m.subresourceRange = {asp, 0, 1, 0, 1};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &m; vkCmdPipelineBarrier2(c, &di);
}
struct VtxBuf { VkBuffer b; VmaAllocation a; float *p; };
static LinkedProgram s_lp;
static int s_pipeCreated = 0;

// Dibuja la escena en el target y devuelve la imagen RGBA (float 0..255 como uint8)
static std::vector<uint8_t> RunGpu(Target &t, const Scene &sc) {
    size_t nv = sc.size() * 6; VtxBuf vb; VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = nv * 28; bi.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; VmaAllocationInfo inf; V9_CHECK(vmaCreateBuffer(g.vma, &bi, &ai, &vb.b, &vb.a, &inf)); vb.p = (float *)inf.pMappedData;
    for (size_t i = 0; i < sc.size(); i++) {
        const Draw &d = sc[i]; const D3DVIEWPORT9 &vp = d.c.vp; auto nx = [&](int x) { return ((float)x - vp.X) / (vp.Width / 2.f) - 1.f; }; auto ny = [&](int y) { return 1.f - ((float)y - vp.Y) / (vp.Height / 2.f); };
        float X0 = nx(d.x0), X1 = nx(d.x1), Y0 = ny(d.y0), Y1 = ny(d.y1);                      // TL TR BR BL (pantalla, y abajo): CW = TL,TR,BR + TL,BR,BL
        float P[4][2] = {{X0, Y0}, {X1, Y0}, {X1, Y1}, {X0, Y1}}; int o[6] = {0, 1, 2, 0, 2, 3}, o2[6] = {0, 2, 1, 0, 3, 2};
        if (d.topo == D3DPT_TRIANGLESTRIP) { int os[6] = {0, 1, 3, 2, 0, 0}; memcpy(o, os, sizeof o); memcpy(o2, os, sizeof o2); }    // TL,TR,BL,BR
        if (d.topo == D3DPT_TRIANGLEFAN) { int of[6] = {0, 1, 2, 3, 0, 0}; memcpy(o, of, sizeof o); memcpy(o2, of, sizeof o2); }       // TL,TR,BR,BL
        for (int k = 0; k < 6; k++) { float *v = vb.p + (i * 6 + k) * 7; int ix = d.cw ? o[k] : o2[k]; v[0] = P[ix][0]; v[1] = P[ix][1]; v[2] = d.z; memcpy(v + 3, d.col, 16); }
    }
    vmaFlushAllocation(g.vma, vb.a, 0, VK_WHOLE_SIZE);
    VkBuffer rb; VmaAllocation ra; VmaAllocationInfo ri; VkBufferCreateInfo rbi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; rbi.size = W * H * 4; rbi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo rai{}; rai.usage = VMA_MEMORY_USAGE_AUTO; rai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; V9_CHECK(vmaCreateBuffer(g.vma, &rbi, &rai, &rb, &ra, &ri));

    VkCommandBuffer c = FrameCmd();
    Bar(c, t.ci, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT); Bar(c, t.di, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
    VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; ca.imageView = t.cv; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ca.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE; ca.clearValue.color = {{0, 0, 0, 0}};
    VkRenderingAttachmentInfo da = ca; da.imageView = t.dv; da.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL; da.clearValue.depthStencil = {1.f, 0};
    VkRenderingInfo rinfo{VK_STRUCTURE_TYPE_RENDERING_INFO}; rinfo.renderArea = {{0, 0}, {W, H}}; rinfo.layerCount = 1; rinfo.colorAttachmentCount = 1; rinfo.pColorAttachments = &ca; rinfo.pDepthAttachment = &da; rinfo.pStencilAttachment = &da;
    vkCmdBeginRendering(c, &rinfo); StateSetTargetSize(W, H);
    VkDeviceSize off = 0; vkCmdBindVertexBuffers(c, 0, 1, &vb.b, &off);
    VkPipeline last = nullptr;
    for (size_t i = 0; i < sc.size(); i++) {
        const Draw &d = sc[i]; StateMirror &m = State();
        for (int r = 0; r < 256; r++) g9::SetRS((D3DRENDERSTATETYPE)r, d.c.rs[r]);
        g9::SetViewport(&d.c.vp); g9::SetScissor(&d.c.sc);
        PipelineKey k{}; k.vsHash = 0x11; k.psHash = 0x22; k.declHash = 0x33; k.topoClass = StateTopologyClass(d.topo); k.samples = 1; k.colorFmt = t.cfmt; k.depthFmt = g.depthFmt;
        k.nAttr = 2; k.nBind = 1; k.attr[0] = {0, 0, 0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}; k.attr[1] = {1, 0, 0, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 12}; k.stride[0] = 28;
        StateApply(c, &k, t.rtTex); VkPipeline p = PipelineGet(k, &s_lp); if (!p) { fprintf(stderr, "PipelineGet fallo\n"); abort(); }
        if (p != last) { vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, p); last = p; }
        (void)m; vkCmdDraw(c, d.topo == D3DPT_TRIANGLELIST ? 6 : 4, 1, (uint32_t)(i * 6), 0);
    }
    vkCmdEndRendering(c);
    Bar(c, t.ci, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {W, H, 1}; vkCmdCopyImageToBuffer(c, t.ci, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &bc);
    uint64_t v = FrameSubmitPartial(); WaitTimeline(v); vmaInvalidateAllocation(g.vma, ra, 0, VK_WHOLE_SIZE);
    std::vector<uint8_t> out(W * H * 4); const uint8_t *src = (const uint8_t *)ri.pMappedData; bool bgra = t.cfmt == VK_FORMAT_B8G8R8A8_UNORM;
    for (size_t i = 0; i < (size_t)W * H; i++) { out[i * 4 + 0] = src[i * 4 + (bgra ? 2 : 0)]; out[i * 4 + 1] = src[i * 4 + 1]; out[i * 4 + 2] = src[i * 4 + (bgra ? 0 : 2)]; out[i * 4 + 3] = src[i * 4 + 3]; }
    vmaDestroyBuffer(g.vma, rb, ra); vmaDestroyBuffer(g.vma, vb.b, vb.a); return out;
}

static void RunScene(const char *name, const Scene &sc, std::vector<Target> &tg, bool informative = false) {
    Ref R; for (auto &d : sc) RefDraw(R, d);
    for (auto &t : tg) {
        uint32_t created0 = PipelineGetInfo().created; std::vector<uint8_t> gpu = RunGpu(t, sc); size_t bad = 0; int fx = -1, fy = -1; float fe[4] = {}, fg[4] = {};
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { size_t i = (size_t)y * W + x; bool b = false;
            for (int ch = 0; ch < 4; ch++) { int e = (int)lrintf(R.c[i * 4 + ch] * 255.f); if (gpu[i * 4 + ch] != e) b = true; }
            if (b) { if (!bad) { fx = x; fy = y; for (int ch = 0; ch < 4; ch++) { fe[ch] = R.c[i * 4 + ch] * 255.f; fg[ch] = gpu[i * 4 + ch]; } } bad++; } }
        size_t cov = 0; for (size_t i = 0; i < (size_t)W * H; i++) if (R.c[i * 4] != 0 || R.c[i * 4 + 1] != 0 || R.c[i * 4 + 2] != 0 || R.c[i * 4 + 3] != 0) cov++;
        printf("[t_state] %-18s %-9s draws=%4zu pix_ref_no_negros=%6zu pipelines_nuevos=%3u  pixeles_distintos=%zu\n", name, t.rtTex ? "RT-textura" : "backbuffer", sc.size(), cov, PipelineGetInfo().created - created0, bad);
        if (bad) { printf("          primer fallo (%d,%d) celda=%d esperado=(%.0f,%.0f,%.0f,%.0f) gpu=(%.0f,%.0f,%.0f,%.0f)\n", fx, fy, (fy / CELL) * 16 + fx / CELL, fe[0], fe[1], fe[2], fe[3], fg[0], fg[1], fg[2], fg[3]); }
        if (informative) { if (bad) printf("          (informativo, no se exige: el bias de float depende del exponente de z)\n"); } else
        CHECK(bad == 0, "%s/%s: %zu pixeles distintos", name, t.rtTex ? "RT" : "BB", bad);
    }
}

static void SamplerTests() {
    StateMirror &m = State(); g9::Stats &st = v9b::S(); uint32_t nb0 = st.border_nonpreset, lb0 = st.lodbias_ignored;
    g9::SetSampler(0, D3DSAMP_ADDRESSU, D3DTADDRESS_BORDER); g9::SetSampler(0, D3DSAMP_BORDERCOLOR, 0xFF000000u); VkSampler a = StateGetSampler(0, false, false);
    CHECK(a && a != g.nullSampler, "sampler borde negro opaco"); CHECK(StateGetSampler(0, false, true) == a, "cache: srgb no cambia el VkSampler");
    g9::SetSampler(0, D3DSAMP_BORDERCOLOR, 0xFFFFFFFFu); VkSampler b = StateGetSampler(0, false, false); CHECK(b != a, "presets distintos => samplers distintos");
    g9::SetSampler(0, D3DSAMP_BORDERCOLOR, 0x80FF0000u); VkSampler c = StateGetSampler(0, false, false); (void)c; CHECK(st.border_nonpreset == nb0 + 1, "border_nonpreset contado (%u)", st.border_nonpreset - nb0);
    g9::SetSampler(256 + 1, D3DSAMP_MIPMAPLODBIAS, D(0.5f)); VkSampler d = StateGetSampler(1, true, false); CHECK(d && st.lodbias_ignored == lb0 + 1, "lodbias_ignored contado");
    g9::SetSampler(2, D3DSAMP_MINFILTER, D3DTEXF_ANISOTROPIC); g9::SetSampler(2, D3DSAMP_MAXANISOTROPY, 16); g9::SetSampler(2, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR); g9::SetSampler(2, D3DSAMP_MAXMIPLEVEL, 2); VkSampler e = StateGetSampler(2, false, false); CHECK(e, "sampler aniso/maxmip");
    (void)m; g9::SetSampler(0, D3DSAMP_BORDERCOLOR, 0xFF000000u); printf("[t_state] samplers: cache %s ; border_nonpreset=%u ; lodbias_ignored=%u\n", (a == StateGetSampler(0, false, false)) ? "ok" : "FALLA", st.border_nonpreset - nb0, st.lodbias_ignored - lb0);
}

int main(int argc, char **argv) {
    int expectKeys = -1; bool xdev = false; for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--keys") && i + 1 < argc) expectKeys = atoi(argv[++i]); else if (!strcmp(argv[i], "--xdev")) xdev = true; }
    setenv("MVK_CONFIG_PERFORMANCE_TRACKING", "1", 0);       // contadores de MoltenVK (se leen con vkGetPerformanceStatisticsMVK); no afecta a otros drivers
    g9::InitDesc id; id.w = W; id.h = H; if (!g9::InitEx(id)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_state] Info: %s ; depth=%d ; cache=%s\n", g9::Info(), (int)g.depthFmt, getenv("V9_CACHE_DIR") ? getenv("V9_CACHE_DIR") : "./v9cache");
    if (xdev) {   // pipelines.keys de "otro dispositivo": tokens logicos + formatos crudos. Se escribe ANTES de PipelineInit (que las lee).
        const char *dir = getenv("V9_CACHE_DIR") ? getenv("V9_CACHE_DIR") : "./v9cache"; mkdir(dir, 0755); std::string path = std::string(dir) + "/pipelines.keys"; FILE *f = fopen(path.c_str(), "wb");
        auto line = [&](const char *cf, const char *df, unsigned attr0fmt, unsigned vsh) {
            fprintf(f, "K2 vs=%x ps=22 decl=33 topo=2 blend=0,0,0,0,0,0,0 cm=15 s=1 cf=%s df=%s na=2 nb=1 a=0,0,%u,0 a=1,0,109,12 t=28,0", vsh, cf, df, attr0fmt); for (int i = 1; i < 16; i++) fprintf(f, " t=0,0"); fputc('\n', f); };
        line("bb", "dsg", 106, 0x101);        // 1: tokens del dispositivo -> se resuelven a g.colorFmt/g.depthFmt
        line("f37", "dsg", 106, 0x102);       // 2: RGBA8 explicito (RT de textura) -> valido
        line("bb", "f129", 106, 0x103);       // 3: D24S8 crudo (el Mac no lo soporta como attachment; el Fold si) -> descartada solo si !d24s8
        line("f133", "dsg", 106, 0x104);      // 4: BC1 como color attachment -> siempre descartada
        line("bb", "dsg", 133, 0x105);        // 5: BC1 como formato de vertice -> siempre descartada
        fprintf(f, "K1 vs=1 ps=2 decl=3 topo=2 blend=0,0,0,0,0,0,0 cm=15 s=1 cf=44 df=130 na=0 nb=0\n"); fclose(f);   // 6: version vieja (v1) -> ignorada
    }
    s_lp.vs = Mod(g_t_vs, sizeof g_t_vs); s_lp.ps = Mod(g_t_ps, sizeof g_t_ps);
    PipelineInit(); const PipelineInfo i0 = PipelineGetInfo();
    std::vector<Target> tg(2); tg[0].cfmt = g.colorFmt; tg[0].rtTex = false; tg[1].cfmt = VK_FORMAT_R8G8B8A8_UNORM; tg[1].rtTex = true; for (auto &t : tg) MakeTarget(t);
    printf("[t_state] pipeline cache: %llu bytes cargados ; pipelines.keys cargadas=%u descartadas=%u\n", (unsigned long long)i0.cacheBytesLoaded, i0.loadedKeys, i0.droppedKeys);
    if (xdev) {
        bool d24 = g.caps.d24s8; uint32_t wantLoaded = d24 ? 3 : 2, wantDropped = d24 ? 2 : 3;
        printf("[t_state] xdev: d24s8=%d g.colorFmt=%d g.depthFmt=%d ; esperado cargadas=%u descartadas=%u\n", (int)d24, (int)g.colorFmt, (int)g.depthFmt, wantLoaded, wantDropped);
        CHECK(i0.loadedKeys == wantLoaded && i0.droppedKeys == wantDropped, "xdev: cargadas=%u (esp %u) descartadas=%u (esp %u)", i0.loadedKeys, wantLoaded, i0.droppedKeys, wantDropped);
        const auto &lk = PipelineLoadedKeys(); CHECK(lk.size() >= 2 && lk[0].colorFmt == (uint32_t)g.colorFmt && lk[0].depthFmt == (uint32_t)g.depthFmt, "xdev: bb/dsg no se resolvieron a los formatos del dispositivo");
        CHECK(lk.size() >= 2 && lk[1].colorFmt == (uint32_t)VK_FORMAT_R8G8B8A8_UNORM && lk[1].depthFmt == (uint32_t)g.depthFmt, "xdev: f37/dsg mal resuelta");
        for (const PipelineKey &k : lk) CHECK(PipelineGet(k, &s_lp) != VK_NULL_HANDLE, "xdev: clave cargada no se pudo compilar");
        printf("[t_state] xdev: claves cargadas precompiladas sin error en este dispositivo (%u)\n", PipelineGetInfo().created);
    }
    if (expectKeys >= 0) {
        CHECK((int)i0.loadedKeys == expectKeys, "claves cargadas %u != esperadas %d", i0.loadedKeys, expectKeys);
        for (const PipelineKey &k : PipelineLoadedKeys()) PipelineGet(k, &s_lp);          // precalentado desde pipelines.keys
        PipelineInfo p = PipelineGetInfo(); printf("[t_state] precalentado: %u pipelines creados, cacheHits=%u, feedbackValid=%u, %.1f ms\n", p.created, p.cacheHits, p.feedbackValid, p.createMs);
    }
    uint32_t pre = PipelineGetInfo().created;
    RunScene("blend(118)", SceneBlend(), tg); RunScene("cull", SceneCull(), tg); RunScene("depthfunc(48)", SceneDepth(), tg); RunScene("colormask(32)", SceneMask(), tg);
    RunScene("stencil2caras(188)", SceneStencil(), tg); RunScene("depthbias(40)", SceneBias(), tg); RunScene("biasMag z=.75(36)", SceneBiasMag(0.75f, 1.f / 16777216.f), tg); RunScene("biasMag z=.375(inf)", SceneBiasMag(0.375f, 1.f / 33554432.f), tg, true); RunScene("tira+abanico", SceneTopo(), tg); RunScene("scissor+viewport", SceneScissorViewport(), tg);
    SamplerTests();
    PipelineInfo p = PipelineGetInfo(); MvkStat mvk = GetMvk();
    if (mvk.ok) printf("[t_state] MVK contadores: spirvToMSL=%u mslCompile=%u mslLoad=%u shaderLibraryFromCache=%u readPipelineCache=%u pipelineCompile(MTLRenderPipelineState)=%u\n", mvk.spirvToMSL, mvk.mslCompile, mvk.mslLoad, mvk.libFromCache, mvk.readCache, mvk.pipelineCompile);
    printf("[t_state] PIPELINES created=%u (antes de escenas %u) cacheHits=%u feedbackValid=%u createMs=%.1f ; n_pipeline=%u ; claves unicas en esta ejecucion=%u\n", p.created, pre, p.cacheHits, p.feedbackValid, p.createMs, v9b::S().n_pipeline, p.created);
    if (expectKeys >= 0) {
        CHECK(p.created == pre, "con pipelines.keys precalentado se crearon %u pipelines mas en las escenas (las claves no hacen ida y vuelta)", p.created - pre);
        printf("[t_state] CACHE 2a EJECUCION: pipelines_creados_en_escenas_tras_precalentar=%u ; compilaciones_NUEVAS segun feedback (created - cacheHits)=%u de %u\n", p.created - pre, p.created - p.cacheHits, p.created);
        if (!g.caps.isMoltenVK) CHECK(p.cacheHits == p.created, "criterio 3: cacheHits=%u != created=%u", p.cacheHits, p.created);
        else {
            printf("[t_state] MoltenVK no activa APPLICATION_PIPELINE_CACHE_HIT (cacheHits=%u con %llu B de cache cargada): criterio 3 medido con contadores MVK\n", p.cacheHits, (unsigned long long)i0.cacheBytesLoaded);
            CHECK(mvk.ok, "no se pudieron leer los contadores de MoltenVK"); CHECK(i0.cacheBytesLoaded > 0, "la cache de disco no se cargo");
            CHECK(mvk.spirvToMSL == 0 && mvk.readCache > 0, "criterio 3 (MVK): 2a ejecucion con spirvToMSL=%u (debe ser 0) readPipelineCache=%u (debe ser >0)", mvk.spirvToMSL, mvk.readCache);
            printf("[t_state] LIMITE MoltenVK (NO es 0 compilaciones): la cache evita SPIR-V->MSL (spirvToMSL=%u), pero mslCompile=%u y MTLRenderPipelineState=%u se repiten (mslLoad=%u). Criterio 3 literal (feedback) sin cumplir en MoltenVK.\n", mvk.spirvToMSL, mvk.mslCompile, mvk.pipelineCompile, mvk.mslLoad);
        }
    }
    if (expectKeys < 0 && g.caps.isMoltenVK) CHECK(mvk.ok && mvk.spirvToMSL > 0 && mvk.mslCompile > 0, "1a ejecucion: el contador MVK no cuenta (spirvToMSL=%u mslCompile=%u): la medicion de la 2a no vale", mvk.spirvToMSL, mvk.mslCompile);
    PipelineShutdown();
    printf("[t_state] pipelines.keys escritas en %s/pipelines.keys\n", getenv("V9_CACHE_DIR") ? getenv("V9_CACHE_DIR") : "./v9cache");
    vkDestroyShaderModule(g.dev, s_lp.vs, nullptr); vkDestroyShaderModule(g.dev, s_lp.ps, nullptr);
    for (auto &t : tg) { vkDestroyImageView(g.dev, t.cv, nullptr); vkDestroyImageView(g.dev, t.dv, nullptr); vmaDestroyImage(g.vma, t.ci, t.ca); vmaDestroyImage(g.vma, t.di, t.da); }
    uint32_t verr = DevValidationErrors(); printf("[t_state] errores de validacion: %u (validacion %s)\n", verr, g.validation ? "ACTIVA" : "desactivada"); CHECK(verr == 0, "errores de validacion");
    g9::Shutdown(); printf("[t_state] %s\n", fails ? "FALLO" : "OK"); return fails ? 1 : 0;
}
