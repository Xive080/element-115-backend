// t_draw.cpp [T11] -- prueba offscreen (Mac, MoltenVK) de vk_draw.cpp con shaders SM3 REALES (bytecode ensamblado a mano) y la cadena
//   completa ShaderGetProgram -> pipeline -> descriptores -> draw.  Comparacion EXACTA contra una referencia CPU (rellenado de rectangulos:
//   todos los quads llevan color plano o textura muestreada por punto, asi que el reparto de la diagonal no cambia ningun pixel).
//   Geometria en pixeles; VS: pos = v0*c0 + c1 con c0=(2/W,-2/H,1,1), c1=(-1-1/W, 1+1/H,0,0): el motor hornea -0.5 px y halfPx de T11 lo repone
//   (si el signo de halfPx fuese malo, los bordes saldrian desplazados 1 px: la comparacion exacta lo detecta).
//   Escena 1 (256x256): Draw con startVertex, DrawIndexed con baseVertex+start, tira de 16 bits con indice 0xFFFF (VB de 65536), abanico, DrawUP,
//     DrawIndexedUP con minv>0, 3 decl (D3DCOLOR; SHORT2N+D3DCOLOR en 2 streams; FLOAT16_2+FLOAT16_4 en 2 streams), textura 4x4 por punto,
//     mip-drop (V9_MAXTEX=4 + MAXMIPLEVEL=1), alpha test, textura-RT muestreada, bucle de feedback, viewport no por defecto, persistencia del estado tras DrawUP.
//   Escena 2: 2000 draws/frame con constantes VS y PS distintas en cada draw: coste CPU de grabacion (criterio < 2 ms a -O2).
//   uso: t_draw [directorio_de_salida]   (escribe scene_ref.png/scene_got.png y grid_ref.png/grid_got.png)
#include "../vk_internal.h"
#include "../vk_shader.h"
#include <string.h>
#include <math.h>
#include <chrono>
#include <string>
#include <zlib.h>

namespace v9 { void PassSetBackbufferSize(uint32_t w, uint32_t h); void PassShutdown(); uint32_t DrawFeedbackSubstitutions(); }
using namespace v9;
using g9::Tex; using g9::Buf; using g9::Surf;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

// ------------------------------------------------------------------------------------------------ ensamblador SM3 minimo
static DWORD Dst(int type, int num) { return 0x80000000u | ((type & 7) << 28) | (((type >> 3) & 3) << 11) | num | (0xFu << 16); }
static DWORD Src(int type, int num) { return 0x80000000u | ((type & 7) << 28) | (((type >> 3) & 3) << 11) | num | (0xE4u << 16); }
enum { R_TEMP = 0, R_IN = 1, R_CONST = 2, R_OUT = 6, R_COLOUT = 8, R_SAMP = 10 };
enum { U_POS = 0, U_TEX = 5, U_COL = 10 };
static DWORD Op(int op, int len) { return (DWORD)op | ((DWORD)len << 24); }
static void Dcl(std::vector<DWORD> &c, int usage, int idx, DWORD dst) { c.push_back(0x0200001F); c.push_back(0x80000000u | usage | (idx << 16)); c.push_back(dst); }
static std::vector<DWORD> MkVS(bool tex) {
    std::vector<DWORD> c = {0xFFFE0300}; Dcl(c, U_POS, 0, Dst(R_IN, 0)); Dcl(c, U_COL, 0, Dst(R_IN, 1)); if (tex) Dcl(c, U_TEX, 0, Dst(R_IN, 2));
    Dcl(c, U_POS, 0, Dst(R_OUT, 0)); Dcl(c, U_COL, 0, Dst(R_OUT, 1)); if (tex) Dcl(c, U_TEX, 0, Dst(R_OUT, 2));
    c.insert(c.end(), {Op(4, 4), Dst(R_OUT, 0), Src(R_IN, 0), Src(R_CONST, 0), Src(R_CONST, 1)});       // mad o0, v0, c0, c1
    c.insert(c.end(), {Op(1, 2), Dst(R_OUT, 1), Src(R_IN, 1)});                                         // mov o1, v1
    if (tex) c.insert(c.end(), {Op(1, 2), Dst(R_OUT, 2), Src(R_IN, 2)});                                // mov o2, v2
    c.push_back(0x0000FFFF); return c;
}
static std::vector<DWORD> MkPS(int kind) {     // 0 color, 1 textura*color, 2 color*c0
    std::vector<DWORD> c = {0xFFFF0300}; Dcl(c, U_COL, 0, Dst(R_IN, 0));
    if (kind == 1) { Dcl(c, U_TEX, 0, Dst(R_IN, 1)); c.insert(c.end(), {0x0200001F, 0x90000000u, Dst(R_SAMP, 0)});
        c.insert(c.end(), {Op(66, 3), Dst(R_TEMP, 0), Src(R_IN, 1), Src(R_SAMP, 0)}); c.insert(c.end(), {Op(5, 3), Dst(R_COLOUT, 0), Src(R_TEMP, 0), Src(R_IN, 0)}); }
    else if (kind == 2) c.insert(c.end(), {Op(5, 3), Dst(R_COLOUT, 0), Src(R_IN, 0), Src(R_CONST, 0)});
    else c.insert(c.end(), {Op(1, 2), Dst(R_COLOUT, 0), Src(R_IN, 0)});
    c.push_back(0x0000FFFF); return c;
}

// ------------------------------------------------------------------------------------------------ utilidades
static uint32_t C(int r, int g_, int b, int a = 255) { return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g_ << 8) | (uint32_t)b; }
struct Img { int w, h; std::vector<uint8_t> p; Img(int w_, int h_) : w(w_), h(h_), p((size_t)w_ * h_ * 4) { fill(0, 0, w, h, 0, 0, 0, 255); }
    void fill(int x0, int y0, int x1, int y1, int r, int g_, int b, int a) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { uint8_t *q = &p[((size_t)y * w + x) * 4]; q[0] = b; q[1] = g_; q[2] = r; q[3] = a; } } };   // BGRA
static std::vector<uint8_t> Rd(Surf *s) { std::vector<uint8_t> o((size_t)s->w * s->h * 4, 0xEE); CHECK(g9::GetRenderTargetData(s, o.data(), s->w * 4), "GetRenderTargetData"); return o; }
static int Cmp(const char *what, const std::vector<uint8_t> &got, const std::vector<uint8_t> &exp, int w) {
    int bad = 0, first = -1, worst = 0; if (got.size() != exp.size()) { CHECK(false, "%s: tamanos distintos", what); return -1; }
    for (size_t i = 0; i < got.size() / 4; i++) { int d = 0; for (int k = 0; k < 4; k++) d = std::max(d, abs((int)got[i * 4 + k] - (int)exp[i * 4 + k])); if (d) { bad++; if (first < 0) first = (int)i; } worst = std::max(worst, d); }
    printf("  [%s] pixeles distintos: %d de %zu ; max |d|=%d", what, bad, got.size() / 4, worst);
    if (bad) printf(" ; primero en (%d,%d): got BGRA=%d,%d,%d,%d exp=%d,%d,%d,%d", first % w, first / w, got[first * 4], got[first * 4 + 1], got[first * 4 + 2], got[first * 4 + 3], exp[first * 4], exp[first * 4 + 1], exp[first * 4 + 2], exp[first * 4 + 3]);
    printf("\n"); CHECK(bad == 0, "%s: %d pixeles distintos", what, bad); return bad;
}
static void WritePNG(const std::string &path, const std::vector<uint8_t> &bgra, int w, int h) {     // RGBA8, zlib; para pngdiff.py
    std::vector<uint8_t> raw; for (int y = 0; y < h; y++) { raw.push_back(0); for (int x = 0; x < w; x++) { const uint8_t *q = &bgra[((size_t)y * w + x) * 4]; raw.push_back(q[2]); raw.push_back(q[1]); raw.push_back(q[0]); raw.push_back(q[3]); } }
    uLongf cl = compressBound(raw.size()); std::vector<uint8_t> z(cl); compress2(z.data(), &cl, raw.data(), raw.size(), 6); z.resize(cl);
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return; auto be = [&](uint32_t v) { uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; fwrite(b, 1, 4, f); };
    auto chunk = [&](const char *t, const uint8_t *d, uint32_t n) { be(n); fwrite(t, 1, 4, f); if (n) fwrite(d, 1, n, f); uLong c = crc32(0, (const Bytef *)t, 4); if (n) c = crc32(c, d, n); be((uint32_t)c); };
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); uint8_t ih[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w, (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 6, 0, 0, 0};
    chunk("IHDR", ih, 13); chunk("IDAT", z.data(), (uint32_t)z.size()); chunk("IEND", nullptr, 0); fclose(f);
}
static void SetXform(float W, float H) { float c0[4] = {2.f / W, -2.f / H, 1.f, 1.f}, c1[4] = {-1.f - 1.f / W, 1.f + 1.f / H, 0.f, 0.f}; g9::SetVSConstF(0, c0, 1); g9::SetVSConstF(1, c1, 1); }
struct V0 { float x, y, z; uint32_t c; };                 // decl A: FLOAT3 + D3DCOLOR (stream 0, stride 16)
static void Quad(V0 *o, float x0, float y0, float x1, float y1, uint32_t col) {   // lista: TL,TR,BR, TL,BR,BL
    V0 tl{x0, y0, 0, col}, tr{x1, y0, 0, col}, br{x1, y1, 0, col}, bl{x0, y1, 0, col}; o[0] = tl; o[1] = tr; o[2] = br; o[3] = tl; o[4] = br; o[5] = bl;
}
static std::vector<Buf *> s_bufs; static std::vector<Tex *> s_texs; static std::vector<Surf *> s_surfs;
static Buf *MkBuf(bool index, const void *data, UINT len, D3DFORMAT ifmt = D3DFMT_UNKNOWN) {
    Buf *b = g9::BufCreate(index, len, 0, nullptr, ifmt); s_bufs.push_back(b); void *p = g9::BufLock(b, 0, len, 0); memcpy(p, data, len); g9::BufUnlock(b); return b;
}
static const D3DVERTEXELEMENT9 END_EL = {0xFF, 0, D3DDECLTYPE_UNUSED, 0, 0, 0};
static const uint16_t H_1 = 0x3C00, H_025 = 0x3400, H_0 = 0;

int main(int argc, char **argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    setenv("V9_MAXTEX", "4", 1);                              // para el mip-drop (la textura de 8x8 pierde el nivel 0)
    g9::InitDesc d; d.w = 256; d.h = 256; d.wsi = g9::WSI_NONE;
    ShaderCacheSetPath("off");
    if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_draw] Info: %s\n", g9::Info());
    PassSetBackbufferSize(256, 256);
    Surf *bbc = g9::SurfBackbuffer(false); g9::SetRenderTarget(0, bbc); g9::SetDepthStencil(nullptr);
    g9::SetRS(D3DRS_ZENABLE, 0); g9::SetRS(D3DRS_ZWRITEENABLE, 0); g9::SetRS(D3DRS_CULLMODE, D3DCULL_NONE); g9::SetRS(D3DRS_ALPHABLENDENABLE, 0); g9::SetRS(D3DRS_ALPHATESTENABLE, 0);
    for (int s = 0; s < 1; s++) { g9::SetSampler(s, D3DSAMP_MINFILTER, D3DTEXF_POINT); g9::SetSampler(s, D3DSAMP_MAGFILTER, D3DTEXF_POINT); g9::SetSampler(s, D3DSAMP_MIPFILTER, D3DTEXF_POINT);
        g9::SetSampler(s, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); g9::SetSampler(s, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP); }

    // ---- shaders y decls
    auto vsC = MkVS(false), vsT = MkVS(true), psC = MkPS(0), psT = MkPS(1), psK = MkPS(2);
    g9::Shader *VSC = g9::ShaderCreate(true, vsC.data(), (unsigned)vsC.size()), *VST = g9::ShaderCreate(true, vsT.data(), (unsigned)vsT.size());
    g9::Shader *PSC = g9::ShaderCreate(false, psC.data(), (unsigned)psC.size()), *PST = g9::ShaderCreate(false, psT.data(), (unsigned)psT.size()), *PSK = g9::ShaderCreate(false, psK.data(), (unsigned)psK.size());
    CHECK(VSC && VST && PSC && PST && PSK, "ShaderCreate");
    D3DVERTEXELEMENT9 eA[] = {{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0}, {0, 12, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0}, END_EL};
    D3DVERTEXELEMENT9 eB[] = {{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0}, {1, 0, D3DDECLTYPE_SHORT2N, 0, D3DDECLUSAGE_TEXCOORD, 0}, {1, 4, D3DDECLTYPE_D3DCOLOR, 0, D3DDECLUSAGE_COLOR, 0}, END_EL};
    D3DVERTEXELEMENT9 eC[] = {{0, 0, D3DDECLTYPE_FLOAT3, 0, D3DDECLUSAGE_POSITION, 0}, {1, 0, D3DDECLTYPE_FLOAT16_2, 0, D3DDECLUSAGE_TEXCOORD, 0}, {1, 4, D3DDECLTYPE_FLOAT16_4, 0, D3DDECLUSAGE_COLOR, 0}, END_EL};
    g9::Decl *DA = g9::DeclCreate(eA, 3), *DB = g9::DeclCreate(eB, 4), *DC = g9::DeclCreate(eC, 4);

    Img ex(256, 256);                                         // imagen de referencia de la escena 1
    g9::Clear(0, nullptr, D3DCLEAR_TARGET, C(0, 0, 0), 0, 0); SetXform(256, 256);
    auto UseCol = [&]() { g9::SetVS(VSC); g9::SetPS(PSC); g9::SetDecl(DA); };
    auto UseTex = [&](g9::Decl *dd) { g9::SetVS(VST); g9::SetPS(PST); g9::SetDecl(dd); };

    // ===== S1: Draw lista con startVertex=3 (3 vertices basura delante)
    {
        V0 v[9]; memset(v, 0, sizeof v); Quad(v + 3, 8, 8, 40, 25, C(255, 0, 0)); Buf *vb = MkBuf(false, v, sizeof v); UseCol(); g9::SetStream(0, vb, 0, 16); g9::Draw(D3DPT_TRIANGLELIST, 3, 2); ex.fill(8, 8, 40, 25, 255, 0, 0, 255);
    }
    // ===== S2: DrawIndexed, baseVertex=5, start=3
    {
        V0 v[9]; memset(v, 0, sizeof v); V0 q[6]; Quad(q, 48, 8, 80, 25, C(0, 255, 0)); v[5] = q[0]; v[6] = q[1]; v[7] = q[2]; v[8] = q[5];
        uint16_t ix[9] = {0, 0, 0, 0, 1, 2, 0, 2, 3}; Buf *vb = MkBuf(false, v, sizeof v), *ib = MkBuf(true, ix, sizeof ix, D3DFMT_INDEX16);
        UseCol(); g9::SetStream(0, vb, 0, 16); g9::SetIndices(ib); g9::DrawIndexed(D3DPT_TRIANGLELIST, 5, 0, 4, 3, 2); ex.fill(48, 8, 80, 25, 0, 255, 0, 255);
    }
    // ===== S3: tira de 16 bits con el indice 0xFFFF (VB de 65536 vertices)
    {
        std::vector<V0> v(65536); memset(v.data(), 0, v.size() * 16); uint32_t col = C(0, 0, 255);
        v[65535] = {88, 8, 0, col}; v[65534] = {120, 8, 0, col}; v[65533] = {88, 25, 0, col}; v[65532] = {120, 25, 0, col};
        uint16_t ix[4] = {65535, 65534, 65533, 65532}; Buf *vb = MkBuf(false, v.data(), (UINT)(v.size() * 16)), *ib = MkBuf(true, ix, sizeof ix, D3DFMT_INDEX16);
        UseCol(); g9::SetStream(0, vb, 0, 16); g9::SetIndices(ib); g9::DrawIndexed(D3DPT_TRIANGLESTRIP, 0, 0, 65536, 0, 2); ex.fill(88, 8, 120, 25, 0, 0, 255, 255);
    }
    // ===== S4: abanico (Draw)
    {
        uint32_t col = C(255, 255, 0); V0 v[4] = {{128, 8, 0, col}, {160, 8, 0, col}, {160, 25, 0, col}, {128, 25, 0, col}}; Buf *vb = MkBuf(false, v, sizeof v);
        UseCol(); g9::SetStream(0, vb, 0, 16); g9::Draw(D3DPT_TRIANGLEFAN, 0, 2); ex.fill(128, 8, 160, 25, 255, 255, 0, 255);
    }
    // ===== S15 (persistencia): stream 0 queda ligado a S4/vb15; DrawUP y DrawIndexedUP no lo alteran
    {
        uint32_t col = C(255, 128, 0); V0 v[4] = {{8, 150, 0, col}, {40, 150, 0, col}, {40, 167, 0, col}, {8, 167, 0, col}}; Buf *vb15 = MkBuf(false, v, sizeof v);
        UseCol(); g9::SetStream(0, vb15, 0, 16);
        V0 q[6]; Quad(q, 168, 8, 200, 25, C(0, 255, 255)); g9::DrawUP(D3DPT_TRIANGLELIST, 2, q, 16); ex.fill(168, 8, 200, 25, 0, 255, 255, 255);                // S5 DrawUP
        V0 u[7]; memset(u, 0, sizeof u); V0 q2[6]; Quad(q2, 208, 8, 240, 25, C(255, 0, 255)); u[3] = q2[0]; u[4] = q2[1]; u[5] = q2[2]; u[6] = q2[5];
        uint16_t iu[6] = {3, 4, 5, 3, 5, 6}; g9::DrawIndexedUP(D3DPT_TRIANGLELIST, 3, 4, 2, iu, D3DFMT_INDEX16, u, 16); ex.fill(208, 8, 240, 25, 255, 0, 255, 255);   // S6
        uint16_t i4[4] = {0, 1, 3, 2}; Buf *ib = MkBuf(true, i4, sizeof i4, D3DFMT_INDEX16); g9::SetIndices(ib);
        g9::DrawIndexed(D3DPT_TRIANGLESTRIP, 0, 0, 4, 0, 2); ex.fill(8, 150, 40, 167, 255, 128, 0, 255);                                                          // stream 0 persistente
    }
    // ===== textura 4x4 (8 colores no negros) y 3 decls
    uint8_t texel[4][4][3];
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int k = (j * 4 + i) % 7 + 1; texel[j][i][0] = (k & 1) ? 255 : 0; texel[j][i][1] = (k & 2) ? 255 : 0; texel[j][i][2] = (k & 4) ? 255 : 0; }
    Tex *T4 = g9::TexCreate(0, 4, 4, 1, 1, 0, D3DFMT_A8R8G8B8, nullptr); s_texs.push_back(T4);
    {
        UINT rp = 0, sp = 0; uint8_t *p = (uint8_t *)g9::TexLock(T4, 0, 0, &rp, &sp, 0); CHECK(p != nullptr, "TexLock");
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { uint8_t *q = p + (size_t)j * rp + i * 4; q[0] = texel[j][i][2]; q[1] = texel[j][i][1]; q[2] = texel[j][i][0]; q[3] = 255; }
        g9::TexUnlock(T4, 0, 0);
    }
    auto ExpTex = [&](int x0, int y0, int x1, int y1, float cr, float cg, float cb) {      // rect con la textura 4x4 por punto, modulada por (cr,cg,cb)
        for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int i = (int)floorf((x + 0.5f - x0) * 4 / (x1 - x0)), j = (int)floorf((y + 0.5f - y0) * 4 / (y1 - y0));
            ex.fill(x, y, x + 1, y + 1, (int)lroundf(texel[j][i][0] * cr), (int)lroundf(texel[j][i][1] * cg), (int)lroundf(texel[j][i][2] * cb), 255); }
    };
    struct VB0 { float x, y, z; }; struct VB1 { int16_t u, v; uint32_t c; };
    auto TexQuadB = [&](float x0, float y0, float x1, float y1, bool indexed, INT base) {     // decl B: stream 0 pos, stream 1 SHORT2N + D3DCOLOR; baseVertex=base si indexed
        int n = indexed ? 4 : 6; std::vector<VB0> p0(base + n, VB0{0, 0, 0}); std::vector<VB1> p1(base + n, VB1{0, 0, 0}); const int16_t M = 32767;
        VB0 P[4] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}}; VB1 U[4] = {{0, 0, 0xFFFFFFFFu}, {M, 0, 0xFFFFFFFFu}, {M, M, 0xFFFFFFFFu}, {0, M, 0xFFFFFFFFu}};
        int ord6[6] = {0, 1, 2, 0, 2, 3}; for (int k = 0; k < n; k++) { int s = indexed ? k : ord6[k]; p0[base + k] = P[s]; p1[base + k] = U[s]; }
        Buf *b0 = MkBuf(false, p0.data(), (UINT)(p0.size() * sizeof(VB0))), *b1 = MkBuf(false, p1.data(), (UINT)(p1.size() * sizeof(VB1)));
        UseTex(DB); g9::SetStream(0, b0, 0, sizeof(VB0)); g9::SetStream(1, b1, 0, sizeof(VB1));
        if (indexed) { uint16_t ix[6] = {0, 1, 2, 0, 2, 3}; Buf *ib = MkBuf(true, ix, sizeof ix, D3DFMT_INDEX16); g9::SetIndices(ib); g9::DrawIndexed(D3DPT_TRIANGLELIST, base, 0, 4, 0, 2); }
        else g9::Draw(D3DPT_TRIANGLELIST, base, 2);
    };
    // ===== S7: decl B (SHORT2N + D3DCOLOR, 2 streams), DrawIndexed con baseVertex=4
    g9::SetTexture(0, T4); TexQuadB(8, 40, 40, 56, true, 4); ExpTex(8, 40, 40, 56, 1, 1, 1);
    // ===== S8: decl C (FLOAT16_2 + FLOAT16_4, 2 streams), Draw lista: color (1,0.25,0,1)
    {
        struct VC1 { uint16_t u, v, r, g, b, a; }; VB0 P[4] = {{48, 40, 0}, {80, 40, 0}, {80, 56, 0}, {48, 56, 0}}; VC1 U[4];
        U[0] = {H_0, H_0, H_1, H_025, H_0, H_1}; U[1] = {H_1, H_0, H_1, H_025, H_0, H_1}; U[2] = {H_1, H_1, H_1, H_025, H_0, H_1}; U[3] = {H_0, H_1, H_1, H_025, H_0, H_1};
        int o[6] = {0, 1, 2, 0, 2, 3}; VB0 p0[6]; VC1 p1[6]; for (int k = 0; k < 6; k++) { p0[k] = P[o[k]]; p1[k] = U[o[k]]; }
        Buf *b0 = MkBuf(false, p0, sizeof p0), *b1 = MkBuf(false, p1, sizeof p1); UseTex(DC); g9::SetStream(0, b0, 0, sizeof(VB0)); g9::SetStream(1, b1, 0, sizeof(VC1)); g9::Draw(D3DPT_TRIANGLELIST, 0, 2);
        ExpTex(48, 40, 80, 56, 1, 0.25f, 0);
    }
    // ===== S9: mip-drop: 8x8 con 4 niveles, V9_MAXTEX=4 (firstLevel=1), MAXMIPLEVEL=1 => el sampler usa el nivel D3D 1 (verde)
    {
        Tex *TM = g9::TexCreate(0, 8, 8, 1, 4, 0, D3DFMT_A8R8G8B8, nullptr); s_texs.push_back(TM); const uint8_t lc[4][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}};
        for (int l = 0; l < 4; l++) { UINT rp = 0, sp = 0; uint8_t *p = (uint8_t *)g9::TexLock(TM, 0, l, &rp, &sp, 0); int n = 8 >> l; if (!p) { CHECK(false, "TexLock nivel %d", l); continue; }
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { uint8_t *q = p + (size_t)y * rp + x * 4; q[0] = lc[l][2]; q[1] = lc[l][1]; q[2] = lc[l][0]; q[3] = 255; } g9::TexUnlock(TM, 0, l); }
        printf("  [mip] firstLevel de la textura 8x8 con V9_MAXTEX=4: %u\n", (unsigned)TM->firstLevel); CHECK(TM->firstLevel == 1, "firstLevel esperado 1, es %u", (unsigned)TM->firstLevel);
        g9::SetTexture(0, TM); g9::SetSampler(0, D3DSAMP_MAXMIPLEVEL, 1); TexQuadB(88, 40, 96, 47, false, 0); g9::SetSampler(0, D3DSAMP_MAXMIPLEVEL, 0); g9::SetTexture(0, T4);
        ex.fill(88, 40, 96, 47, 0, 255, 0, 255);
    }
    // ===== S10: alpha test (GREATER 128): a=64 se descarta, a=200 se pinta
    {
        g9::SetRS(D3DRS_ALPHATESTENABLE, 1); g9::SetRS(D3DRS_ALPHAFUNC, D3DCMP_GREATER); g9::SetRS(D3DRS_ALPHAREF, 128);
        V0 q[6]; UseCol(); Quad(q, 128, 40, 160, 57, C(255, 255, 255, 64)); g9::DrawUP(D3DPT_TRIANGLELIST, 2, q, 16);
        Quad(q, 168, 40, 200, 57, C(200, 100, 50, 200)); g9::DrawUP(D3DPT_TRIANGLELIST, 2, q, 16); ex.fill(168, 40, 200, 57, 200, 100, 50, 200);
        g9::SetRS(D3DRS_ALPHATESTENABLE, 0);
    }
    // ===== S11-S13: textura-RT muestreada y bucle de feedback
    {
        Tex *RT = g9::TexCreate(0, 64, 64, 1, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, nullptr); Surf *sRT = g9::SurfFromTex(RT, 0, 0, 64, 64); s_texs.push_back(RT); s_surfs.push_back(sRT); CHECK(RT && sRT, "RT textura");
        g9::SetRenderTarget(0, sRT); g9::Clear(0, nullptr, D3DCLEAR_TARGET, C(0, 255, 0), 0, 0); SetXform(64, 64); UseCol(); V0 q[6]; Quad(q, 8, 8, 40, 57, C(255, 0, 0)); g9::DrawUP(D3DPT_TRIANGLELIST, 2, q, 16);
        g9::SetRenderTarget(0, bbc); SetXform(256, 256); g9::SetTexture(0, RT); TexQuadB(8, 70, 72, 134, false, 0);                       // S11
        Img e2(256, 256); (void)e2; ex.fill(8, 70, 72, 134, 0, 255, 0, 255); ex.fill(8 + 8, 70 + 8, 8 + 40, 70 + 57, 255, 0, 0, 255);
        uint32_t fb0 = DrawFeedbackSubstitutions();
        g9::SetRenderTarget(0, sRT); SetXform(64, 64); g9::SetTexture(0, RT); TexQuadB(16, 16, 48, 48, false, 0);                           // S12: lee y escribe el mismo RT => textura nula (negro, a=1)
        uint32_t fb1 = DrawFeedbackSubstitutions(); printf("  [feedback] sustituciones por textura nula: %u\n", fb1 - fb0); CHECK(fb1 > fb0, "no se detecto el bucle de feedback");
        g9::SetRenderTarget(0, bbc); SetXform(256, 256); TexQuadB(80, 70, 144, 134, false, 0);                                              // S13: el RT final
        ex.fill(80, 70, 144, 134, 0, 255, 0, 255); ex.fill(80 + 8, 70 + 8, 80 + 40, 70 + 57, 255, 0, 0, 255); ex.fill(80 + 16, 70 + 16, 80 + 48, 70 + 48, 0, 0, 0, 255);
        g9::SetTexture(0, nullptr);
    }
    // ===== S14: viewport no por defecto (160,80,64,64): halfPx = (1/64,-1/64); el rect local (8,8)-(40,25) cae en (168,88)-(200,105)
    {
        D3DVIEWPORT9 vp{160, 80, 64, 64, 0.f, 1.f}; g9::SetViewport(&vp); SetXform(64, 64); UseCol(); V0 q[6]; Quad(q, 8, 8, 40, 25, C(255, 160, 32)); g9::DrawUP(D3DPT_TRIANGLELIST, 2, q, 16);
        D3DVIEWPORT9 v0{0, 0, 0, 0, 0.f, 1.f}; g9::SetViewport(&v0); SetXform(256, 256); ex.fill(168, 88, 200, 105, 255, 160, 32, 255);
    }
    std::vector<uint8_t> got = Rd(bbc); printf("[1] escena 1\n"); Cmp("escena 1", got, ex.p, 256);
    WritePNG(out + "/scene_ref.png", ex.p, 256, 256); { int w = 0, h = 0; std::string p = out + "/scene_got.png"; CHECK(g9::ReadbackPNG(p.c_str(), &w, &h), "ReadbackPNG"); }

    // ===== Escena 2: 2000 draws/frame, constantes VS (translacion) y PS (tinte) distintas en cada draw
    printf("[2] 2000 draws con constantes distintas\n");
    {
        uint32_t col = 0xFFFFFFFFu; V0 v[4] = {{0, 0, 0, col}, {4, 0, 0, col}, {4, 3, 0, col}, {0, 3, 0, col}}; uint16_t ix[6] = {0, 1, 2, 0, 2, 3};
        Buf *vb = MkBuf(false, v, sizeof v), *ib = MkBuf(true, ix, sizeof ix, D3DFMT_INDEX16);
        g9::SetVS(VSC); g9::SetPS(PSK); g9::SetDecl(DA); g9::SetStream(0, vb, 0, 16); g9::SetIndices(ib); SetXform(256, 256);
        Img eg(256, 256); const int N = 2000; double ms[3] = {0, 0, 0};
        for (int pass = 0; pass < 3; pass++) {
            g9::Clear(0, nullptr, D3DCLEAR_TARGET, C(0, 0, 0), 0, 0); const g9::Stats s0 = g9::GetStats();
            auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < N; i++) {
                float c1[4] = {-1.f - 1.f / 256 + (float)(6 * (i % 40)) * (2.f / 256), 1.f + 1.f / 256 - (float)(5 * (i / 40)) * (2.f / 256), 0.f, 0.f};
                float tint[4] = {(float)(((i % 7) + 1) & 1), (float)((((i % 7) + 1) >> 1) & 1), (float)((((i % 7) + 1) >> 2) & 1), 1.f};
                g9::SetVSConstF(1, c1, 1); g9::SetPSConstF(0, tint, 1); g9::DrawIndexed(D3DPT_TRIANGLELIST, 0, 0, 4, 0, 2);
            }
            auto t1 = std::chrono::steady_clock::now(); ms[pass] = std::chrono::duration<double, std::milli>(t1 - t0).count(); const g9::Stats s1 = g9::GetStats();
            printf("  pasada %d: %d draws en %.3f ms de CPU (%.3f us/draw) ; draws=%u ring_stalls=%u pipelines_creados=%u\n", pass, N, ms[pass], ms[pass] * 1000.0 / N, s1.draws - s0.draws, s1.ring_stalls - s0.ring_stalls, s1.pipelines_created - s0.pipelines_created);
            if (pass < 2) g9::Present();
        }
        for (int i = 0; i < N; i++) { int k = (i % 7) + 1; eg.fill(6 * (i % 40), 5 * (i / 40), 6 * (i % 40) + 4, 5 * (i / 40) + 3, (k & 1) ? 255 : 0, (k & 2) ? 255 : 0, (k & 4) ? 255 : 0, 255); }
        std::vector<uint8_t> gg = Rd(bbc); Cmp("rejilla 2000 draws", gg, eg.p, 256); WritePNG(out + "/grid_ref.png", eg.p, 256, 256);
        { int w = 0, h = 0; std::string p = out + "/grid_got.png"; CHECK(g9::ReadbackPNG(p.c_str(), &w, &h), "ReadbackPNG grid"); }
        double best = std::min(ms[1], ms[2]); printf("  CPU de grabacion de 2000 draws (mejor de las pasadas calientes): %.3f ms  (criterio < 2 ms) -> %s\n", best, best < 2.0 ? "OK" : "NO CUMPLE");
        if (!g.validation) CHECK(best < 2.0, "coste CPU %.3f ms >= 2 ms", best);
        else printf("  (con validacion activa el coste CPU no es representativo: el criterio se evalua con V9_VALIDATE=0)\n");
    }
    g9::Present(); uint32_t verr = DevValidationErrors(); printf("[t_draw] errores de validacion: %u ; checks=%d fallos=%d\n", verr, checks, fails); CHECK(verr == 0, "errores de validacion: %u", verr);
    for (Buf *b : s_bufs) g9::Release(b); for (Surf *x : s_surfs) g9::Release(x); for (Tex *t : s_texs) g9::Release(t);
    g9::Release(VSC); g9::Release(VST); g9::Release(PSC); g9::Release(PST); g9::Release(PSK); g9::Release(DA); g9::Release(DB); g9::Release(DC);
    g9::Shutdown(); printf(fails ? "[t_draw] FALLA\n" : "[t_draw] OK\n"); return fails ? 1 : 0;
}
