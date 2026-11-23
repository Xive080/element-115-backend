// texcache_build.cpp [T04] -- transcodifica OFFLINE (Mac) los niveles DXT grabados con V9_TEXREC a ETC2 / EAC / ASTC y escribe
// el paquete que lee vk_texcache.cpp. Formato en ../../vk_texcache_fmt.h. Sin archivos de juego dentro del repo: lee un directorio
// de volcado ajeno (<dir>/*.lvl + order.log) y escribe un .pkg donde se le diga.
//
//   texcache_build build <recdir> <out.pkg> [--report r.txt] [--dxt5 astc|etc2] [--preset fast|medium|thorough (defecto thorough)] [--dxt1 astc|etc2] [--normals none|eac]
//                        [--compare] [--threads N] [--limit N] [--min-psnr dB (defecto 30; 0 = desactivar)]
//   texcache_build dump <recdir> <texId> <out.png>   (paneles RGB|R|G|B|A del nivel 0)
//
// Decisiones por textura (cadena de mips, para que todos los niveles lleven el MISMO formato Vulkan):
// Por defecto el destino depende SOLO del formato origen (asi todos los mips de una textura llevan el mismo formato Vulkan y no
// hay conflictos entre texturas que comparten un nivel identico):  DXT1 -> ASTC 4x4,  DXT3/DXT5 -> ASTC 4x4.
//   --dxt1 etc2   : DXT1 sin alfa de 1 bit -> ETC2_R8G8B8 (4 bpp; etcpak no hace R8G8B8A1, esos van a ASTC). Mide peor PSNR (ver informe).
//   --dxt5 etc2   : DXT3/5 -> ETC2_RGBA8.
//   --normals eac : DXT5 con semantica TS_NORMAL_MAP (sidecar semantics.tsv) y R/B constantes -> EAC_R11G11 (A->R, G->G; el
//                   sombreador lee x=.r y=.g con view swizzle). Puede dejar texturas con formato mezclado: el informe las cuenta.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <atomic>
#include <thread>
#include <chrono>
#include <dirent.h>
#include <zlib.h>
#include "../../vk_texcache_fmt.h"
#include "astcenc.h"
#define BCDEC_IMPLEMENTATION
#include "bcdec.h"
#include "ProcessRGB.hpp"
#include "Decode.hpp"
using namespace v9tc;

enum Enc { E_ETC2_RGB, E_ETC2_RGBA, E_EAC_RG, E_ASTC, E_RGBA8, E_COUNT };   // E_RGBA8 = sin perdida (R8G8B8A8_UNORM), solo para cadenas con algun nivel < --min-psnr dB
static const char *kEncName[] = {"ETC2_RGB", "ETC2_RGBA", "EAC_RG11", "ASTC_4x4", "RGBA8"};
static uint32_t EncVk(int e) { return e == E_RGBA8 ? VKF_R8G8B8A8_UNORM : e == E_ETC2_RGB ? VKF_ETC2_RGB : e == E_ETC2_RGBA ? VKF_ETC2_RGBA : e == E_EAC_RG ? VKF_EAC_RG11 : VKF_ASTC_4x4; }
static int EncPrio(int e) { return e == E_RGBA8 ? 4 : e == E_ASTC ? 3 : e == E_ETC2_RGBA ? 2 : e == E_ETC2_RGB ? 1 : 0; }   // gana el mas general

struct Lvl {
    uint64_t hash; uint32_t fmt, w, h, pw, ph;
    std::vector<uint8_t> dxt; std::vector<uint32_t> px;     // px: RGBA8 (byte0=R) decodificado, pw x ph (bloques completos)
    bool alpha1 = false;
    int enc = -1; std::vector<uint8_t> out; double psnr = 0, psnrAlt = -1; int encAlt = -1;
};
struct Key { uint64_t h; uint32_t f, w, hh; bool operator<(const Key &o) const { return h != o.h ? h < o.h : f != o.f ? f < o.f : w != o.w ? w < o.w : hh < o.hh; } };
struct Ref { uint32_t tex, level; Key k; };

static bool ReadFile(const std::string &p, std::vector<uint8_t> &v) {
    FILE *f = fopen(p.c_str(), "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); v.resize(n);
    bool ok = fread(v.data(), 1, n, f) == (size_t)n; fclose(f); return ok;
}
static void DecodeDxt(Lvl &L) {
    L.pw = (L.w + 3) & ~3u; L.ph = (L.h + 3) & ~3u; L.px.assign((size_t)L.pw * L.ph, 0);
    uint32_t bs = DxtBlockBytes(L.fmt), bw = L.pw / 4, bh = L.ph / 4;
    for (uint32_t by = 0; by < bh; ++by) for (uint32_t bx = 0; bx < bw; ++bx) {
        const uint8_t *src = L.dxt.data() + (size_t)(by * bw + bx) * bs; uint32_t *dst = &L.px[(size_t)by * 4 * L.pw + bx * 4];
        if (L.fmt == FCC_DXT1) {
            bcdec_bc1(src, dst, L.pw * 4);
            uint16_t c0 = src[0] | src[1] << 8, c1 = src[2] | src[3] << 8; uint32_t idx = src[4] | src[5] << 8 | src[6] << 16 | (uint32_t)src[7] << 24;
            if (c0 <= c1) for (int i = 0; i < 16; ++i) if (((idx >> (2 * i)) & 3) == 3) L.alpha1 = true;
        } else if (L.fmt == FCC_DXT3) bcdec_bc2(src, dst, L.pw * 4);
        else bcdec_bc3(src, dst, L.pw * 4);
    }
}
// Semantica (GfxImage::semantic) por texId, del sidecar <recdir>/semantics.tsv ("texId\tsemantic\tname"). TS_NORMAL_MAP = 5.
// El contenido NO sirve para detectar normales (medido: hay mapas con R~0, R~128 y R~255 que no son normales).
static std::map<uint32_t, int> gSem;
// Normal "pura" (DXT5nm: x=A, y=G, R y B constantes): semantica 5 + desviacion tipica de R y B del nivel 0 < 6. Si no, se queda en ASTC (RGBA completo).
static double ChanStd(const Lvl &L, int sh) { double s = 0, s2 = 0; size_t n = 0; for (uint32_t y = 0; y < L.h; ++y) for (uint32_t x = 0; x < L.w; ++x) { double v = (L.px[(size_t)y * L.pw + x] >> sh) & 255; s += v; s2 += v * v; ++n; } double m = s / n; return sqrt(std::max(0.0, s2 / n - m * m)); }
static size_t gNormalSemButMixed = 0;
static bool IsNormal(uint32_t tex, const Lvl &L0) {
    auto it = gSem.find(tex); if (L0.fmt != FCC_DXT5 || L0.w < 4 || L0.h < 4 || it == gSem.end() || it->second != 5) return false;
    bool pure = ChanStd(L0, 0) < 6 && ChanStd(L0, 16) < 6; if (!pure) ++gNormalSemButMixed; return pure;
}

// ---- codecs
struct AstcCtx { astcenc_context *c = nullptr; astcenc_config cfg; };
static float gPreset = ASTCENC_PRE_THOROUGH;
static void AstcInit(AstcCtx &a) {
    astcenc_error er = astcenc_config_init(ASTCENC_PRF_LDR, 4, 4, 1, gPreset, 0, &a.cfg);
    if (er != ASTCENC_SUCCESS) { fprintf(stderr, "astcenc_config_init: %s\n", astcenc_get_error_string(er)); exit(1); }
    er = astcenc_context_alloc(&a.cfg, 1, &a.c, nullptr);
    if (er != ASTCENC_SUCCESS) { fprintf(stderr, "astcenc_context_alloc: %s\n", astcenc_get_error_string(er)); exit(1); }
}
static void AstcEnc(AstcCtx &a, const std::vector<uint32_t> &px, uint32_t pw, uint32_t ph, std::vector<uint8_t> &out, std::vector<uint32_t> &dec) {
    void *slice = (void *)px.data(); astcenc_image im = {pw, ph, 1, ASTCENC_TYPE_U8, &slice, 0}; astcenc_swizzle sw = {ASTCENC_SWZ_R, ASTCENC_SWZ_G, ASTCENC_SWZ_B, ASTCENC_SWZ_A};
    out.assign((size_t)(pw / 4) * (ph / 4) * 16, 0);
    astcenc_compress_reset(a.c); astcenc_compress_image(a.c, &im, &sw, out.data(), out.size(), 0);
    dec.assign((size_t)pw * ph, 0); void *ds = dec.data(); astcenc_image di = {pw, ph, 1, ASTCENC_TYPE_U8, &ds, 0};
    astcenc_decompress_reset(a.c); astcenc_decompress_image(a.c, out.data(), out.size(), &di, &sw, 0);
}
// etcpak (medido con un solo color): el codificador lee los pixeles como BGRA (R en el byte 2) y el decodificador escribe RGBA (R en el byte 0).
// Aqui todo es RGBA (byte0=R): se intercambian R y B a la entrada del codificador.
static void Etc2Enc(int e, const std::vector<uint32_t> &px0, uint32_t pw, uint32_t ph, std::vector<uint8_t> &out, std::vector<uint32_t> &dec) {
    std::vector<uint32_t> px(px0.size()); for (size_t i = 0; i < px.size(); ++i) { uint32_t p = px0[i]; px[i] = (p & 0xFF00FF00u) | ((p & 255) << 16) | ((p >> 16) & 255); }
    uint32_t blocks = (pw / 4) * (ph / 4); dec.assign((size_t)pw * ph, 0);
    if (e == E_ETC2_RGB) { out.assign(blocks * 8, 0); CompressEtc2Rgb(px.data(), (uint64_t *)out.data(), blocks, pw, true); DecodeRGB((uint64_t *)out.data(), dec.data(), pw, ph); }
    else if (e == E_ETC2_RGBA) { out.assign(blocks * 16, 0); CompressEtc2Rgba(px.data(), (uint64_t *)out.data(), blocks, pw, true); DecodeRGBA((uint64_t *)out.data(), dec.data(), pw, ph); }
    else { out.assign(blocks * 16, 0); CompressEacRg(px.data(), (uint64_t *)out.data(), blocks, pw); DecodeRG((uint64_t *)out.data(), dec.data(), pw, ph, false); }
}
// canales comparados: mask bit0=R bit1=G bit2=B bit3=A (byte i del uint32)
static double Psnr(const std::vector<uint32_t> &a, const std::vector<uint32_t> &b, uint32_t pw, uint32_t w, uint32_t h, int mask) {
    double se = 0; size_t n = 0;
    for (uint32_t y = 0; y < h; ++y) for (uint32_t x = 0; x < w; ++x) { uint32_t p = a[(size_t)y * pw + x], q = b[(size_t)y * pw + x];
        for (int c = 0; c < 4; ++c) if (mask >> c & 1) { int d = (int)((p >> (8 * c)) & 255) - (int)((q >> (8 * c)) & 255); se += d * d; ++n; } }
    if (se == 0) return 99.0; return std::min(99.0, 10.0 * log10(255.0 * 255.0 * n / se));
}
// DXT5nm -> pixeles x=byte0, y=byte1 (lo que codifica EAC_RG11)
static std::vector<uint32_t> ToXY(const std::vector<uint32_t> &px) { std::vector<uint32_t> o(px.size()); for (size_t i = 0; i < px.size(); ++i) o[i] = (px[i] >> 24) | (((px[i] >> 8) & 255) << 8); return o; }

static void EncodeLevel(Lvl &L, int e, AstcCtx &ac, std::vector<uint8_t> &out, double &psnr) {
    std::vector<uint32_t> dec;
    if (e == E_RGBA8) { out.resize((size_t)L.w * L.h * 4); for (uint32_t y = 0; y < L.h; ++y) memcpy(&out[(size_t)y * L.w * 4], &L.px[(size_t)y * L.pw], (size_t)L.w * 4); psnr = 99.0; }
    else if (e == E_ASTC) { AstcEnc(ac, L.px, L.pw, L.ph, out, dec); psnr = Psnr(L.px, dec, L.pw, L.w, L.h, L.fmt == FCC_DXT1 && !L.alpha1 ? 7 : 15); }
    else if (e == E_ETC2_RGB) { Etc2Enc(e, L.px, L.pw, L.ph, out, dec); psnr = Psnr(L.px, dec, L.pw, L.w, L.h, 7); }
    else if (e == E_ETC2_RGBA) { Etc2Enc(e, L.px, L.pw, L.ph, out, dec); psnr = Psnr(L.px, dec, L.pw, L.w, L.h, 15); }
    else { std::vector<uint32_t> xy = ToXY(L.px); Etc2Enc(e, xy, L.pw, L.ph, out, dec); psnr = Psnr(xy, dec, L.pw, L.w, L.h, 3); }
}
// alternativa de comparacion para normales: ASTC sobre el RGBA tal cual, medido solo en x(A) e y(G)
static double AstcOnNormalXY(Lvl &L, AstcCtx &ac) {
    std::vector<uint8_t> o; std::vector<uint32_t> d; AstcEnc(ac, L.px, L.pw, L.ph, o, d); return Psnr(ToXY(L.px), ToXY(d), L.pw, L.w, L.h, 3);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s build <recdir> <out.pkg> [opciones] \n", argv[0]); return 2; }
    std::string cmd = argv[1], dir = argv[2], outPkg, reportPath; bool dxt5Etc2 = false, dxt1Etc2 = false, normalsEac = false, compare = false; int threads = (int)std::thread::hardware_concurrency(); long limit = -1; double minPsnr = 30.0;
    if (cmd == "build") { if (argc < 4) return 2; outPkg = argv[3]; }
    for (int i = cmd == "build" ? 4 : 3; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--report" && i + 1 < argc) reportPath = argv[++i];
        else if (a == "--dxt5" && i + 1 < argc) dxt5Etc2 = std::string(argv[++i]) == "etc2";
        else if (a == "--dxt1" && i + 1 < argc) dxt1Etc2 = std::string(argv[++i]) == "etc2";
        else if (a == "--normals" && i + 1 < argc) normalsEac = std::string(argv[++i]) == "eac";
        else if (a == "--preset" && i + 1 < argc) { std::string p = argv[++i]; gPreset = p == "medium" ? ASTCENC_PRE_MEDIUM : p == "fast" ? ASTCENC_PRE_FAST : ASTCENC_PRE_THOROUGH; }
        else if (a == "--min-psnr" && i + 1 < argc) minPsnr = atof(argv[++i]);
        else if (a == "--compare") compare = true;
        else if (a == "--threads" && i + 1 < argc) threads = atoi(argv[++i]);
        else if (a == "--limit" && i + 1 < argc) limit = atol(argv[++i]);
    }
    auto t0 = std::chrono::steady_clock::now();
    // ---- 1. cargar niveles y order.log
    std::map<Key, size_t> idx; std::vector<Lvl> lv;
    DIR *d = opendir(dir.c_str()); if (!d) { fprintf(stderr, "no existe %s\n", dir.c_str()); return 1; }
    std::vector<std::string> names; while (dirent *e = readdir(d)) { std::string n = e->d_name; if (n.size() > 4 && n.substr(n.size() - 4) == ".lvl") names.push_back(n); } closedir(d);
    std::sort(names.begin(), names.end());
    for (auto &n : names) {
        unsigned long long h; unsigned f, w, hh; if (sscanf(n.c_str(), "%llx_%x_%ux%u.lvl", &h, &f, &w, &hh) != 4) continue;
        Lvl L; L.hash = h; L.fmt = f; L.w = w; L.h = hh; if (!ReadFile(dir + "/" + n, L.dxt)) continue;
        if (L.dxt.size() != DxtLevelBytes(f, w, hh) || HashLevel(L.dxt.data(), L.dxt.size()) != h) { fprintf(stderr, "nivel corrupto o de tamano inesperado: %s\n", n.c_str()); return 1; }
        idx[{h, f, w, hh}] = lv.size(); lv.push_back(std::move(L));
        if (limit > 0 && (long)lv.size() >= limit) break;
    }
    std::map<uint32_t, std::vector<Ref>> chains; size_t calls = 0;
    { FILE *f = fopen((dir + "/order.log").c_str(), "r"); char line[256];
      while (f && fgets(line, sizeof line, f)) { unsigned t, l, fm, w, h; unsigned long long hv; if (sscanf(line, "%u %u %llx %x %u %u", &t, &l, &hv, &fm, &w, &h) != 6) continue;
          ++calls; Key k = {hv, fm, w, h}; if (!idx.count(k)) continue; if (t) { auto &c = chains[t]; bool dup = false; for (auto &r : c) dup |= r.level == l; if (!dup) c.push_back({t, l, k}); } }
      if (f) fclose(f); }
    { FILE *f = fopen((dir + "/semantics.tsv").c_str(), "r"); char line[512]; while (f && fgets(line, sizeof line, f)) { unsigned t; int sm; if (sscanf(line, "%u\t%d", &t, &sm) == 2) gSem[t] = sm; } if (f) fclose(f); else fprintf(stderr, "AVISO: sin semantics.tsv => ningun DXT5 se trata como normal\n"); }
    for (auto &L : lv) DecodeDxt(L);
    fprintf(stderr, "niveles unicos=%zu llamadas=%zu texturas(con cadena)=%zu\n", lv.size(), calls, chains.size());

    if (cmd == "dump" && argc >= 5) {       // dump <recdir> <texId> <out.png> : paneles RGB | R | G | B | A del nivel 0 (para mirar la semantica a ojo)
        unsigned id = (unsigned)atoi(argv[3]); auto it = chains.find(id); if (it == chains.end()) return 1; Lvl *L = nullptr; for (auto &r : it->second) if (r.level == 0) L = &lv[idx[r.k]]; if (!L) return 1;
        uint32_t W = L->w * 5, H = L->h; std::vector<uint8_t> img((size_t)W * H * 3);
        for (uint32_t y = 0; y < H; ++y) for (uint32_t x = 0; x < L->w; ++x) { uint32_t p = L->px[(size_t)y * L->pw + x]; uint8_t c[5][3] = {{(uint8_t)p, (uint8_t)(p >> 8), (uint8_t)(p >> 16)}, {(uint8_t)p, (uint8_t)p, (uint8_t)p}, {(uint8_t)(p >> 8), (uint8_t)(p >> 8), (uint8_t)(p >> 8)}, {(uint8_t)(p >> 16), (uint8_t)(p >> 16), (uint8_t)(p >> 16)}, {(uint8_t)(p >> 24), (uint8_t)(p >> 24), (uint8_t)(p >> 24)}};
            for (int k = 0; k < 5; ++k) memcpy(&img[((size_t)y * W + k * L->w + x) * 3], c[k], 3); }
        std::vector<uint8_t> raw; for (uint32_t y = 0; y < H; ++y) { raw.push_back(0); raw.insert(raw.end(), &img[(size_t)y * W * 3], &img[(size_t)y * W * 3] + W * 3); }
        uLongf zl = compressBound(raw.size()); std::vector<uint8_t> z(zl); compress2(z.data(), &zl, raw.data(), raw.size(), 6); z.resize(zl);
        FILE *f = fopen(argv[4], "wb"); auto be = [&](uint32_t v) { uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; fwrite(b, 1, 4, f); };
        auto chunk = [&](const char *t, const std::vector<uint8_t> &d) { be((uint32_t)d.size()); std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end()); fwrite(td.data(), 1, td.size(), f); be((uint32_t)crc32(0, td.data(), td.size())); };
        fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); std::vector<uint8_t> ih = {(uint8_t)(W >> 24), (uint8_t)(W >> 16), (uint8_t)(W >> 8), (uint8_t)W, (uint8_t)(H >> 24), (uint8_t)(H >> 16), (uint8_t)(H >> 8), (uint8_t)H, 8, 2, 0, 0, 0};
        chunk("IHDR", ih); chunk("IDAT", z); chunk("IEND", {}); fclose(f); return 0; }
    if (cmd != "build") return 2;

    // ---- 2. decision por cadena (mismo formato en todos los mips) y por nivel (conflictos entre cadenas: gana el mas general)
    std::map<Key, int> dec; std::map<uint32_t, int> chainEnc; size_t chainsNormal = 0, chainsAlpha1 = 0;
    for (auto &kv : chains) {
        auto &c = kv.second; Lvl *l0 = nullptr; bool a1 = false;
        for (auto &r : c) { Lvl &L = lv[idx[r.k]]; if (r.level == 0 || !l0) l0 = &L; a1 |= L.alpha1; }
        int e; if (l0->fmt == FCC_DXT1) { e = (a1 || !dxt1Etc2) ? E_ASTC : E_ETC2_RGB; chainsAlpha1 += a1; }
        else if (normalsEac && IsNormal(kv.first, *l0)) { e = E_EAC_RG; ++chainsNormal; } else e = dxt5Etc2 ? E_ETC2_RGBA : E_ASTC;
        chainEnc[kv.first] = e;
        for (auto &r : c) { auto it = dec.find(r.k); if (it == dec.end() || EncPrio(e) > EncPrio(it->second)) dec[r.k] = e; }
    }
    size_t conflicts = 0, inconsistent = 0;
    for (auto &kv : chains) { bool bad = false; for (auto &r : kv.second) if (dec[r.k] != chainEnc[kv.first]) bad = true; inconsistent += bad; }
    for (auto &kv : chains) for (auto &r : kv.second) if (dec[r.k] != chainEnc[kv.first]) ++conflicts;
    for (auto &kv : idx) if (!dec.count(kv.first)) { Lvl &L = lv[kv.second]; dec[kv.first] = L.fmt == FCC_DXT1 ? ((L.alpha1 || !dxt1Etc2) ? E_ASTC : E_ETC2_RGB) : (dxt5Etc2 ? E_ETC2_RGBA : E_ASTC); }

    // ---- 3. codificar en paralelo
    std::atomic<size_t> next(0), done(0); std::vector<std::thread> th;
    for (int t = 0; t < std::max(1, threads); ++t) th.emplace_back([&]() {
        AstcCtx ac; AstcInit(ac);
        for (;;) { size_t i = next++; if (i >= lv.size()) break; Lvl &L = lv[i]; L.enc = dec[{L.hash, L.fmt, L.w, L.h}];
            EncodeLevel(L, L.enc, ac, L.out, L.psnr);
            if (compare) {                      // alternativa para la decision de datos
                if (L.enc == E_EAC_RG) L.psnrAlt = AstcOnNormalXY(L, ac), L.encAlt = E_ASTC;
                else if (L.fmt == FCC_DXT1) { int alt = L.enc == E_ETC2_RGB ? E_ASTC : (L.alpha1 ? E_ETC2_RGBA : E_ETC2_RGB); std::vector<uint8_t> o; EncodeLevel(L, alt, ac, o, L.psnrAlt); L.encAlt = alt; }
                else { int alt = L.enc == E_ASTC ? E_ETC2_RGBA : E_ASTC; std::vector<uint8_t> o; EncodeLevel(L, alt, ac, o, L.psnrAlt); L.encAlt = alt; } }
            size_t dn = ++done; if (dn % 2000 == 0) fprintf(stderr, "  %zu/%zu\n", dn, lv.size()); }
        astcenc_context_free(ac.c); });
    for (auto &t : th) t.join();
    // ---- 3b. suelo de calidad: toda cadena con algun nivel < minPsnr dB (los mips minimos 4x4/4x8 DXT3/5 no caben en un bloque ASTC) pasa ENTERA a RGBA8
    //          sin perdida; como los niveles se comparten por hash, se propaga a las cadenas que comparten un nivel (punto fijo) para no mezclar formatos.
    size_t losslessChains = 0, losslessLevels = 0, losslessBytes = 0, lossPropagated = 0;
    if (minPsnr > 0) {
        std::map<uint32_t, bool> forced; std::map<Key, bool> forcedLvl;
        for (auto &kv : chains) for (auto &r : kv.second) if (lv[idx[r.k]].psnr < minPsnr) { forced[kv.first] = true; break; }
        size_t initial = forced.size();
        for (bool ch = true; ch;) { ch = false;
            for (auto &kv : forced) for (auto &r : chains[kv.first]) forcedLvl[r.k] = true;
            for (auto &kv : chains) if (!forced.count(kv.first)) for (auto &r : kv.second) if (forcedLvl.count(r.k)) { forced[kv.first] = true; ch = true; break; } }
        losslessChains = forced.size(); lossPropagated = forced.size() - initial;
        for (auto &kv : forcedLvl) { Lvl &L = lv[idx[kv.first]]; L.enc = E_RGBA8; AstcCtx none; EncodeLevel(L, E_RGBA8, none, L.out, L.psnr); ++losslessLevels; losslessBytes += L.out.size(); }
        for (auto &kv : forced) chainEnc[kv.first] = E_RGBA8;
        inconsistent = 0; conflicts = 0;       // recontado con el formato final por nivel
        for (auto &kv : chains) { bool bad = false; for (auto &r : kv.second) if (lv[idx[r.k]].enc != chainEnc[kv.first]) bad = true, ++conflicts; inconsistent += bad; }
    }
    double tEnc = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    // ---- 4. paquete
    std::vector<Entry> ents; std::vector<Lvl *> order;
    for (auto &L : lv) order.push_back(&L);
    std::sort(order.begin(), order.end(), [](Lvl *a, Lvl *b) { Entry x = {a->hash, 0, 0, a->fmt, 0, (uint16_t)a->w, (uint16_t)a->h}, y = {b->hash, 0, 0, b->fmt, 0, (uint16_t)b->w, (uint16_t)b->h}; return EntryLess(x, y); });
    uint64_t dataOff = sizeof(PkgHeader) + (uint64_t)order.size() * sizeof(Entry); dataOff = (dataOff + 15) & ~15ull; uint64_t off = dataOff;
    for (Lvl *L : order) { Entry e = {L->hash, off, (uint32_t)L->out.size(), L->fmt, EncVk(L->enc), (uint16_t)L->w, (uint16_t)L->h}; ents.push_back(e); off += (L->out.size() + 15) & ~15ull; }
    FILE *fo = fopen(outPkg.c_str(), "wb"); if (!fo) { fprintf(stderr, "no puedo escribir %s\n", outPkg.c_str()); return 1; }
    PkgHeader hd; memcpy(hd.magic, kMagic, 8); hd.version = kVersion; hd.count = (uint32_t)ents.size(); hd.indexOff = sizeof(PkgHeader); hd.dataOff = dataOff;
    fwrite(&hd, sizeof hd, 1, fo); fwrite(ents.data(), sizeof(Entry), ents.size(), fo);
    static const uint8_t zero[16] = {0}; uint64_t pos = sizeof hd + ents.size() * sizeof(Entry); fwrite(zero, 1, dataOff - pos, fo);
    for (Lvl *L : order) { fwrite(L->out.data(), 1, L->out.size(), fo); fwrite(zero, 1, ((L->out.size() + 15) & ~15ull) - L->out.size(), fo); }
    fclose(fo);

    // ---- 5. informe
    FILE *rp = reportPath.empty() ? stdout : fopen(reportPath.c_str(), "w"); if (!rp) rp = stdout;
    fprintf(rp, "== texcache_build informe ==\nniveles unicos: %zu  texturas con cadena: %zu  preset ASTC: %s  DXT3/5: %s  DXT1: %s  normales: %s  tiempo de codificacion: %.1f s (%d hilos)\n",
            lv.size(), chains.size(), gPreset == ASTCENC_PRE_FAST ? "fast" : gPreset == ASTCENC_PRE_MEDIUM ? "medium" : "thorough", dxt5Etc2 ? "ETC2_RGBA" : "ASTC_4x4", dxt1Etc2 ? "ETC2_RGB(+ASTC si alfa)" : "ASTC_4x4", normalsEac ? "EAC_RG11" : "como DXT5", tEnc, threads);
    fprintf(rp, "texturas normales (DXT5nm->EAC_RG11): %zu (semantica 5 con R/B no constantes, dejadas en ASTC: %zu)  DXT1 con alfa 1 bit (->ASTC): %zu  cadenas con formato mezclado por conflicto de hash: %zu (niveles afectados %zu)\n\n", chainsNormal, gNormalSemButMixed, chainsAlpha1, inconsistent, conflicts);
    fprintf(rp, "suelo de calidad --min-psnr %.1f dB: %zu cadenas (%zu por propagacion de niveles compartidos) pasan a RGBA8 sin perdida: %zu niveles, %zu bytes\n\n", minPsnr, losslessChains, lossPropagated, losslessLevels, losslessBytes);
    fprintf(rp, "%-9s %-9s %7s %9s %9s %9s %9s %10s\n", "origen", "destino", "niveles", "PSNR_med", "PSNR_min", "PSNR_p5", "<30dB", "bytes_out");
    int below30 = 0; size_t totOut = 0, totRgba = 0; double worstAll = 99;
    for (uint32_t sf : {FCC_DXT1, FCC_DXT3, FCC_DXT5}) for (int e = 0; e < E_COUNT; ++e) {
        std::vector<double> v; size_t bytes = 0; int b30 = 0; for (auto &L : lv) if (L.fmt == sf && L.enc == e) { v.push_back(L.psnr); bytes += L.out.size(); b30 += L.psnr < 30; }
        if (v.empty()) continue; std::sort(v.begin(), v.end()); double m = 0; for (double x : v) m += x; m /= v.size();
        fprintf(rp, "%-9s %-9s %7zu %9.2f %9.2f %9.2f %9d %10zu\n", sf == FCC_DXT1 ? "DXT1" : sf == FCC_DXT3 ? "DXT3" : "DXT5", kEncName[e], v.size(), m, v[0], v[v.size() / 20], b30, bytes); below30 += b30; worstAll = std::min(worstAll, v[0]); }
    for (auto &L : lv) { totOut += L.out.size(); totRgba += (size_t)L.w * L.h * 4; }
    // media global y por pixel
    { double m = 0; for (auto &L : lv) m += L.psnr; fprintf(rp, "\nPSNR medio global (por nivel unico): %.2f dB  minimo: %.2f dB  niveles < 30 dB: %d\n", m / lv.size(), worstAll, below30); }
    for (auto &L : lv) if (L.psnr < 30) fprintf(rp, "  <30dB: %016llx %s %ux%u -> %s %.2f dB\n", (unsigned long long)L.hash, L.fmt == FCC_DXT1 ? "DXT1" : L.fmt == FCC_DXT3 ? "DXT3" : "DXT5", L.w, L.h, kEncName[L.enc], L.psnr);
    // PSNR por textura: nivel 0
    { std::vector<double> v; for (auto &kv : chains) for (auto &r : kv.second) if (r.level == 0) v.push_back(lv[idx[r.k]].psnr); std::sort(v.begin(), v.end()); double m = 0; for (double x : v) m += x;
      if (!v.empty()) fprintf(rp, "PSNR del nivel 0 por textura: media %.2f dB, minimo %.2f dB, p5 %.2f dB (n=%zu)\n", m / v.size(), v[0], v[v.size() / 20], v.size()); }
    // PSNR por textura sobre todos sus mips: peor nivel y media de niveles
    { double wmin = 99, mmin = 99; int tex30 = 0, texmean30 = 0; for (auto &kv : chains) { double mn = 99, sm = 0; for (auto &r : kv.second) { double p = lv[idx[r.k]].psnr; mn = std::min(mn, p); sm += p; } sm /= kv.second.size(); wmin = std::min(wmin, mn); mmin = std::min(mmin, sm); tex30 += mn < 30; texmean30 += sm < 30; }
      fprintf(rp, "Por textura (todos sus mips): peor nivel de cualquier textura %.2f dB (%d texturas con algun nivel < 30 dB); media de niveles minima %.2f dB (%d texturas con media < 30 dB)\n", wmin, tex30, mmin, texmean30); }
    // tamanos
    size_t inst = 0, instRgba = 0, instDxt = 0; for (auto &kv : chains) for (auto &r : kv.second) { Lvl &L = lv[idx[r.k]]; inst += L.out.size(); instRgba += (size_t)L.w * L.h * 4; instDxt += L.dxt.size(); }
    fprintf(rp, "\nTAMANO (unicos): salida %.1f MB / RGBA8 %.1f MB = %.3f   [criterio <= 0.35]\n", totOut / 1048576.0, totRgba / 1048576.0, (double)totOut / totRgba);
    fprintf(rp, "TAMANO (por instancia de textura, todos los mips): GPU %.1f MB / RGBA8 %.1f MB = %.3f   (DXT original %.1f MB)\n", inst / 1048576.0, instRgba / 1048576.0, instRgba ? (double)inst / instRgba : 0.0, instDxt / 1048576.0);
    { size_t bpk = 0; for (auto &e : ents) bpk += e.size; fprintf(rp, "paquete: %s, %zu entradas, %.1f MB de datos, indice %zu B\n", outPkg.c_str(), ents.size(), bpk / 1048576.0, ents.size() * sizeof(Entry)); }
    if (compare) {
        fprintf(rp, "\n== COMPARACION de codecs (misma entrada, cada nivel codificado con ambos) ==\n%-28s %7s %10s %10s %10s %10s\n", "grupo", "niveles", "elegido_med", "alt_med", "elegido_min", "alt_min");
        struct G { const char *n; uint32_t f; int e; } gs[] = {{"DXT5/3 ->ASTC vs ETC2_RGBA", 0, E_ASTC}, {"DXT5/3 ->ETC2_RGBA vs ASTC", 0, E_ETC2_RGBA}, {"DXT1 ->ETC2_RGB vs ASTC", FCC_DXT1, E_ETC2_RGB}, {"DXT1 ->ASTC vs ETC2_RGB(/RGBA)", FCC_DXT1, E_ASTC}, {"normal EAC_RG11 vs ASTC(xy)", 0, E_EAC_RG}};
        for (auto &g : gs) { double m1 = 0, m2 = 0, n1 = 99, n2 = 99; size_t n = 0; for (auto &L : lv) { if (L.encAlt < 0 || L.enc != g.e) continue; if (g.f ? L.fmt != g.f : L.fmt == FCC_DXT1) continue; m1 += L.psnr; m2 += L.psnrAlt; n1 = std::min(n1, L.psnr); n2 = std::min(n2, L.psnrAlt); ++n; }
            if (n) fprintf(rp, "%-28s %7zu %10.2f %10.2f %10.2f %10.2f\n", g.n, n, m1 / n, m2 / n, n1, n2); }
    }
    if (rp != stdout) fclose(rp);
    return 0;
}
