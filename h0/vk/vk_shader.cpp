// vk_shader.cpp [T05] -- MojoShader (perfil "spirv", parche local) -> enlace VS/PS -> VkShaderModule, con cache en disco por hash.
//   - ShaderCreate guarda el bytecode SM3 y su xxh64 (la traduccion es perezosa: solo si falla la cache).
//   - ShaderGetProgram(vs, ps, decl): clave = xxh64(vs) ^ rot(xxh64(ps)) ^ firma de tipos de la decl ^ version del traductor.
//     Orden: cache en memoria -> cache en disco (SPIR-V ya enlazado + metadatos) -> MojoShader parse + linkSPIRVShaders (+ se guarda).
//   - Layout (DISENO 2.6, lo fija el parche): set 0; b0 UBO VS, b1 UBO PS, b2..b17 samplers PS, b18..b21 samplers VS; push constants
//     V9PushConsts (halfPx en el VS, alphaFunc/alphaRef en el PS). UBO indexado por registro D3D (F[256|224], I[16], B[16], 16 B cada uno).
//   - Hilo: solo el hilo de render (como todo el backend).
#include "vk_internal.h"
#include "vk_shader.h"
#include "vk_budget.h"
#define MOJOSHADER_NO_VERSION_INCLUDE 1
#include "../../third_party/mojoshader/mojoshader.h"
#include <unordered_map>
#include <string>
#include <string.h>
#include <chrono>

namespace {

// ---------------------------------------------------------------------------------------------------- xxh64 (implementacion propia, algoritmo estandar)
constexpr uint64_t P1 = 11400714785074694791ULL, P2 = 14029467366897019727ULL, P3 = 1609587929392839161ULL, P4 = 9650029242287828579ULL, P5 = 2870177450012600261ULL;
inline uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
inline uint64_t rd64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
inline uint32_t rd32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
inline uint64_t xround(uint64_t acc, uint64_t in) { acc += in * P2; acc = rotl(acc, 31); return acc * P1; }
inline uint64_t xmerge(uint64_t acc, uint64_t v) { acc ^= xround(0, v); return acc * P1 + P4; }
uint64_t xxh64(const void *data, size_t len, uint64_t seed = 0) {
    const uint8_t *p = (const uint8_t *)data, *end = p + len; uint64_t h;
    if (len >= 32) {
        const uint8_t *lim = end - 32; uint64_t v1 = seed + P1 + P2, v2 = seed + P2, v3 = seed, v4 = seed - P1;
        do { v1 = xround(v1, rd64(p)); v2 = xround(v2, rd64(p + 8)); v3 = xround(v3, rd64(p + 16)); v4 = xround(v4, rd64(p + 24)); p += 32; } while (p <= lim);
        h = rotl(v1, 1) + rotl(v2, 7) + rotl(v3, 12) + rotl(v4, 18); h = xmerge(h, v1); h = xmerge(h, v2); h = xmerge(h, v3); h = xmerge(h, v4);
    } else h = seed + P5;
    h += (uint64_t)len;
    while (p + 8 <= end) { h ^= xround(0, rd64(p)); h = rotl(h, 27) * P1 + P4; p += 8; }
    if (p + 4 <= end) { h ^= (uint64_t)rd32(p) * P1; h = rotl(h, 23) * P2 + P3; p += 4; }
    while (p < end) { h ^= (*p++) * P5; h = rotl(h, 11) * P1; }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32; return h;
}

// Version del traductor (parche + logica de enlace). Subirla invalida las caches de disco existentes.
constexpr uint32_t kTranslatorVersion = 2;
constexpr char kMagic[8] = {'V', '9', 'S', 'P', 'V', 'C', '0', '1'};

// ---------------------------------------------------------------------------------------------------- tipos
struct ShImpl { MOJOSHADER_parseData *pd = nullptr; bool failed = false; };
struct ProgMeta {                                       // lo que se guarda en disco junto al SPIR-V
    uint32_t vsConst[3], psConst[3], vsMask, psMask; uint8_t psDim[16]; uint32_t nIn; uint8_t in[16][3];   // in[i] = {d3dUsage, usageIndex, location}
};
struct RecHdr { uint64_t key; uint32_t vsBytes, psBytes; ProgMeta meta; };
struct ProgImpl { ProgMeta meta; };
struct DiskRec { RecHdr h; const uint8_t *vs, *ps; };

struct Cache {
    std::unordered_map<uint64_t, v9::LinkedProgram *> mem;
    std::unordered_map<uint64_t, DiskRec> disk;         // indice del fichero (datos en `file`)
    std::vector<uint8_t> file;                          // contenido del fichero de cache leido al abrir
    std::string path; bool opened = false, enabled = true; FILE *app = nullptr;
    v9::ShaderCacheStats st;
} C;

uint64_t NowUs() { return (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

void CacheOpen() {
    if (C.opened) return;
    C.opened = true;
    const char *e = getenv("V9_SHADERCACHE");
    if (C.path.empty()) C.path = e ? e : "v9_shaders.spvc";
    if (C.path == "off") { C.enabled = false; return; }
    FILE *f = fopen(C.path.c_str(), "rb");
    if (f) {
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        if (n >= 12) { C.file.resize(n); if (fread(C.file.data(), 1, n, f) != (size_t)n) C.file.clear(); }
        fclose(f);
    }
    size_t off = 0; bool ok = false;
    if (C.file.size() >= 12 && memcmp(C.file.data(), kMagic, 8) == 0 && rd32(C.file.data() + 8) == kTranslatorVersion) { off = 12; ok = true; }
    if (ok) {
        while (off + sizeof(RecHdr) <= C.file.size()) {
            RecHdr h; memcpy(&h, C.file.data() + off, sizeof h);
            size_t need = sizeof h + (size_t)h.vsBytes + h.psBytes;
            if (off + need > C.file.size()) break;                      // registro truncado: se descarta
            DiskRec r; r.h = h; r.vs = C.file.data() + off + sizeof h; r.ps = r.vs + h.vsBytes;
            C.disk[h.key] = r; off += need;
        }
        C.file.resize(off);
    } else { C.file.clear(); }
    C.st.cacheRecords = (uint32_t)C.disk.size();
    C.app = fopen(C.path.c_str(), ok ? "r+b" : "wb");
    if (!C.app) { V9_LOG("shader: no puedo abrir la cache '%s' para escribir (se sigue sin cache de disco)", C.path.c_str()); return; }
    if (!ok) { fwrite(kMagic, 1, 8, C.app); uint32_t v = kTranslatorVersion; fwrite(&v, 4, 1, C.app); C.file.assign((const uint8_t *)kMagic, (const uint8_t *)kMagic + 8); C.file.insert(C.file.end(), (uint8_t *)&v, (uint8_t *)&v + 4); }
    fseek(C.app, (long)C.file.size(), SEEK_SET);                       // r+b: sobrescribe una cola truncada
}
void CacheAppend(uint64_t key, const RecHdr &h, const std::vector<uint32_t> &vs, const std::vector<uint32_t> &ps) {
    if (!C.app) return;
    fwrite(&h, sizeof h, 1, C.app); fwrite(vs.data(), 4, vs.size(), C.app); fwrite(ps.data(), 4, ps.size(), C.app); fflush(C.app);
    C.st.cacheRecords++;
    (void)key;   // las entradas nuevas no se anaden a `disk` (los datos viven ya en LinkedProgram); en la siguiente ejecucion se leen del fichero
}

v9::ShaderSpirvHook g_hook = nullptr; void *g_hookUser = nullptr;
ShImpl *Impl(g9::Shader *s) { if (!s->impl) s->impl = new ShImpl; return (ShImpl *)s->impl; }

MOJOSHADER_parseData *Parse(g9::Shader *s, std::string *err) {
    ShImpl *im = Impl(s);
    if (im->pd) return im->pd;
    if (im->failed) { if (err) *err = "ya fallo antes"; return nullptr; }
    const MOJOSHADER_parseData *pd = MOJOSHADER_parse("spirv", "main", (const unsigned char *)s->code.data(), (unsigned)(s->code.size() * 4), nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr);
    if (!pd || pd->error_count > 0 || !pd->output || pd->output_len <= 0) {
        if (err) *err = (pd && pd->error_count > 0) ? pd->errors[0].error : "sin salida";
        if (pd) MOJOSHADER_freeParseData(pd);
        im->failed = true; return nullptr;
    }
    im->pd = (MOJOSHADER_parseData *)pd; return im->pd;
}

MOJOSHADER_vertexElementFormat MapFormat(unsigned t) {
    switch (t) {
        case D3DDECLTYPE_FLOAT1: return MOJOSHADER_VERTEXELEMENTFORMAT_SINGLE;
        case D3DDECLTYPE_FLOAT2: return MOJOSHADER_VERTEXELEMENTFORMAT_VECTOR2;
        case D3DDECLTYPE_FLOAT3: return MOJOSHADER_VERTEXELEMENTFORMAT_VECTOR3;
        case D3DDECLTYPE_FLOAT4: return MOJOSHADER_VERTEXELEMENTFORMAT_VECTOR4;
        case D3DDECLTYPE_D3DCOLOR: return MOJOSHADER_VERTEXELEMENTFORMAT_COLOR;
        case D3DDECLTYPE_UBYTE4: return MOJOSHADER_VERTEXELEMENTFORMAT_BYTE4;     // entero sin signo -> ConvertUToF
        case D3DDECLTYPE_SHORT2: return MOJOSHADER_VERTEXELEMENTFORMAT_SHORT2;    // entero con signo -> ConvertSToF
        case D3DDECLTYPE_SHORT4: return MOJOSHADER_VERTEXELEMENTFORMAT_SHORT4;
        case D3DDECLTYPE_UBYTE4N: case D3DDECLTYPE_SHORT2N: case D3DDECLTYPE_SHORT4N: case D3DDECLTYPE_USHORT2N: case D3DDECLTYPE_USHORT4N:
        case D3DDECLTYPE_UDEC3: case D3DDECLTYPE_DEC3N: case D3DDECLTYPE_FLOAT16_2: case D3DDECLTYPE_FLOAT16_4:
        default: return MOJOSHADER_VERTEXELEMENTFORMAT_VECTOR4;                   // normalizados/half: el shader los ve ya como float
    }
}
// Solo cuenta si el tipo cambia el tipo del atributo en el SPIR-V (float / uint / sint): clave de cache estable ante FLOAT2 vs FLOAT4.
int TypeClass(unsigned t) { return t == D3DDECLTYPE_UBYTE4 ? 1 : (t == D3DDECLTYPE_SHORT2 || t == D3DDECLTYPE_SHORT4) ? 2 : 0; }

uint64_t DeclSig(const g9::Decl *d) {
    uint32_t buf[64 * 3]; unsigned n = 0;
    if (d) for (const D3DVERTEXELEMENT9 &e : d->el) {
        if (e.Stream == 0xFF || n + 3 > 64 * 3) break;
        int tc = TypeClass(e.Type); if (tc == 0) continue;               // los float son el caso por defecto: no entran en la firma
        buf[n++] = e.Usage; buf[n++] = e.UsageIndex; buf[n++] = (uint32_t)tc;
    }
    return xxh64(buf, n * 4, 0x51ED);
}

v9::LinkedProgram *Finish(uint64_t key, const ProgMeta &m, const uint32_t *vs, size_t vsB, const uint32_t *ps, size_t psB) {
    if (g_hook) { g_hook(true, vs, vsB / 4, g_hookUser); g_hook(false, ps, psB / 4, g_hookUser); }
    uint64_t t0 = NowUs();
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    VkShaderModule mv = VK_NULL_HANDLE, mp = VK_NULL_HANDLE;
    ci.codeSize = vsB; ci.pCode = vs; VkResult r1 = vkCreateShaderModule(v9::g.dev, &ci, nullptr, &mv);
    ci.codeSize = psB; ci.pCode = ps; VkResult r2 = r1 == VK_SUCCESS ? vkCreateShaderModule(v9::g.dev, &ci, nullptr, &mp) : r1;
    C.st.moduleUs += NowUs() - t0;
    if (r1 != VK_SUCCESS || r2 != VK_SUCCESS) {
        V9_LOG("shader: vkCreateShaderModule fallo (%d,%d)", (int)r1, (int)r2);
        if (mv) vkDestroyShaderModule(v9::g.dev, mv, nullptr);
        if (mp) vkDestroyShaderModule(v9::g.dev, mp, nullptr);
        return nullptr;
    }
    v9b::Add(v9b::C_SHADER_MODULE, (int64_t)(vsB + psB), 2, "shader");
    v9::LinkedProgram *lp = new v9::LinkedProgram; lp->vs = mv; lp->ps = mp;
    for (int i = 0; i < 3; i++) { lp->vsConstMax[i] = m.vsConst[i]; lp->psConstMax[i] = m.psConst[i]; }
    lp->vsSamplerMask = m.vsMask; lp->psSamplerMask = m.psMask; memcpy(lp->psSamplerDim, m.psDim, 16);
    ProgImpl *pi = new ProgImpl; pi->meta = m; lp->impl = pi; lp->key = key;
    C.mem[key] = lp; return lp;
}

void FillMeta(ProgMeta *m, const MOJOSHADER_parseData *vp, const MOJOSHADER_parseData *pp) {
    memset(m, 0, sizeof *m);
    for (int s = 0; s < 2; s++) {
        const MOJOSHADER_parseData *pd = s ? pp : vp; uint32_t *cm = s ? m->psConst : m->vsConst; uint32_t &mask = s ? m->psMask : m->vsMask;
        for (int i = 0; i < pd->uniform_count; i++) {
            const MOJOSHADER_uniform &u = pd->uniforms[i]; int k = u.type == MOJOSHADER_UNIFORM_FLOAT ? 0 : u.type == MOJOSHADER_UNIFORM_INT ? 1 : 2;
            uint32_t top = (uint32_t)u.index + (u.array_count > 0 ? (uint32_t)u.array_count : 1u); if (top > cm[k]) cm[k] = top;
        }
        for (int i = 0; i < pd->sampler_count; i++) {
            int idx = pd->samplers[i].index; if (idx < 0 || idx >= 16) continue; mask |= 1u << idx;
            if (s) m->psDim[idx] = pd->samplers[i].type == MOJOSHADER_SAMPLER_CUBE ? 1 : pd->samplers[i].type == MOJOSHADER_SAMPLER_VOLUME ? 2 : 0;
        }
    }
    for (int i = 0; i < vp->attribute_count && m->nIn < 16; i++) {
        const MOJOSHADER_attribute &a = vp->attributes[i]; if (!a.name || a.name[0] != 'v') continue;
        m->in[m->nIn][0] = (uint8_t)a.usage; m->in[m->nIn][1] = (uint8_t)a.index; m->in[m->nIn][2] = (uint8_t)atoi(a.name + 1); m->nIn++;   // "v3" -> location 3
    }
}

}  // namespace

namespace g9 {
Shader *ShaderCreate(bool vs, const DWORD *code, unsigned n) {
    Shader *s = new Shader; s->vs = vs; s->code.assign(code, code + n); s->hash = xxh64(code, (size_t)n * 4, vs ? 0x56 : 0x50); return s;
}
void Release(Shader *s) {
    if (!s) return;
    if (s->impl) { ShImpl *im = (ShImpl *)s->impl; if (im->pd) MOJOSHADER_freeParseData(im->pd); delete im; }
    delete s;   // los programas enlazados se indexan por hash, no por puntero: no dependen del Shader
}
}  // namespace g9

namespace v9 {

LinkedProgram *ShaderGetProgram(g9::Shader *vs, g9::Shader *ps, const g9::Decl *decl) {
    if (!vs || !ps || !vs->vs || ps->vs) { V9_LOG("shader: ShaderGetProgram con VS/PS invalidos"); return nullptr; }
    C.st.links++;
    uint64_t key = vs->hash ^ rotl(ps->hash, 17) ^ rotl(DeclSig(decl), 33) ^ ((uint64_t)kTranslatorVersion * P3);
    auto it = C.mem.find(key); if (it != C.mem.end()) { C.st.memHits++; return it->second; }
    CacheOpen();
    if (C.enabled) {
        auto d = C.disk.find(key);
        if (d != C.disk.end()) {
            const DiskRec &r = d->second; C.st.diskHits++;
            LinkedProgram *lp = Finish(key, r.h.meta, (const uint32_t *)r.vs, r.h.vsBytes, (const uint32_t *)r.ps, r.h.psBytes);
            if (!lp) C.st.failures++;
            return lp;
        }
    }
    // ---- fallo de cache: MojoShader
    uint64_t t0 = NowUs(); std::string e1, e2;
    MOJOSHADER_parseData *vp = Parse(vs, &e1), *pp = Parse(ps, &e2);
    if (!vp || !pp) { V9_LOG("shader: MojoShader fallo: %s", !vp ? e1.c_str() : e2.c_str()); C.st.failures++; return nullptr; }
    std::vector<MOJOSHADER_vertexAttribute> attrs;
    if (decl) for (const D3DVERTEXELEMENT9 &e : decl->el) {
        if (e.Stream == 0xFF || e.Type == D3DDECLTYPE_UNUSED) break;
        MOJOSHADER_vertexAttribute a; a.usage = (MOJOSHADER_usage)e.Usage; a.usageIndex = e.UsageIndex; a.vertexElementFormat = MapFormat(e.Type); attrs.push_back(a);
    }
    // El enlace modifica el SPIR-V en sitio: se trabaja sobre copias para poder reenlazar el mismo shader con otra pareja/decl.
    std::vector<char> vb(vp->output, vp->output + vp->output_len), pb(pp->output, pp->output + pp->output_len);
    MOJOSHADER_parseData vc = *vp, pc = *pp; vc.output = vb.data(); pc.output = pb.data();
    int tbl = MOJOSHADER_linkSPIRVShaders(&vc, &pc, attrs.data(), (int)attrs.size());
    if (tbl <= 0 || (int)vb.size() <= tbl || (int)pb.size() <= tbl) { V9_LOG("shader: linkSPIRVShaders fallo"); C.st.failures++; return nullptr; }
    size_t vB = vb.size() - tbl, pB = pb.size() - tbl;
    std::vector<uint32_t> vw(vB / 4), pw(pB / 4); memcpy(vw.data(), vb.data(), vB); memcpy(pw.data(), pb.data(), pB);
    ProgMeta m; FillMeta(&m, vp, pp);
    C.st.translations++; C.st.translateUs += NowUs() - t0;
    RecHdr h{}; h.key = key; h.vsBytes = (uint32_t)vB; h.psBytes = (uint32_t)pB; h.meta = m;
    LinkedProgram *lp = Finish(key, m, vw.data(), vB, pw.data(), pB);
    if (!lp) { C.st.failures++; return nullptr; }
    if (C.enabled) CacheAppend(key, h, vw, pw);
    return lp;
}

// Precompilado (pantalla "Loading shaders"): programa ya enlazado por su clave, de memoria o de la cache de disco; nullptr si no esta (no traduce).
LinkedProgram *ShaderProgramByKey(uint64_t key) {
    auto it = C.mem.find(key); if (it != C.mem.end()) return it->second;
    CacheOpen(); if (!C.enabled) return nullptr;
    auto d = C.disk.find(key); if (d == C.disk.end()) return nullptr;
    const DiskRec &r = d->second; C.st.diskHits++;
    LinkedProgram *lp = Finish(key, r.h.meta, (const uint32_t *)r.vs, r.h.vsBytes, (const uint32_t *)r.ps, r.h.psBytes);
    if (!lp) C.st.failures++;
    return lp;
}

int ShaderVsInputCount(const LinkedProgram *p) { return p && p->impl ? (int)((ProgImpl *)p->impl)->meta.nIn : 0; }
bool ShaderVsInput(const LinkedProgram *p, int i, int *u, int *x, int *loc) {
    if (!p || !p->impl || i < 0 || i >= (int)((ProgImpl *)p->impl)->meta.nIn) return false;
    const uint8_t *r = ((ProgImpl *)p->impl)->meta.in[i]; *u = r[0]; *x = r[1]; *loc = r[2]; return true;
}
int ShaderVsInputLocation(const LinkedProgram *p, int u, int x) {
    int a, b, l; for (int i = 0; ShaderVsInput(p, i, &a, &b, &l); i++) if (a == u && b == x) return l; return -1;
}

void ShaderShutdown() {
    for (auto &kv : C.mem) {
        LinkedProgram *lp = kv.second;
        if (lp->vs) vkDestroyShaderModule(g.dev, lp->vs, nullptr);
        if (lp->ps) vkDestroyShaderModule(g.dev, lp->ps, nullptr);
        v9b::Add(v9b::C_SHADER_MODULE, 0, -2, "shader");
        delete (ProgImpl *)lp->impl; delete lp;
    }
    C.mem.clear();
    if (C.app) { fclose(C.app); C.app = nullptr; }
    C.disk.clear(); C.file.clear(); C.opened = false; C.path.clear(); C.enabled = true;
}
void ShaderSetSpirvHook(ShaderSpirvHook h, void *user) { g_hook = h; g_hookUser = user; }
ShaderCacheStats ShaderStats() { return C.st; }
void ShaderStatsReset() { uint32_t rec = C.st.cacheRecords; C.st = ShaderCacheStats(); C.st.cacheRecords = rec; }
void ShaderCacheSetPath(const char *path) {
    if (C.app) { fclose(C.app); C.app = nullptr; }
    C.disk.clear(); C.file.clear(); C.opened = false; C.enabled = true; C.path = path ? path : ""; C.st.cacheRecords = 0;
}

// sizeof(SpirvPatchTable) (cola que MojoShader anade al SPIR-V): solo lo devuelve MOJOSHADER_linkSPIRVShaders; se mide una vez con dos
// shaders minimos embebidos (vs_2_0: dcl_position v0; mov oPos, v0   /   ps_2_0: mov oC0, c0).
static int PatchTableSize() {
    static int tbl = 0;
    if (tbl) return tbl;
    static const DWORD kVs[] = {0xFFFE0200, 0x0200001F, 0x80000000, 0x900F0000, 0x02000001, 0xC00F0000, 0x90E40000, 0x0000FFFF};
    static const DWORD kPs[] = {0xFFFF0200, 0x02000001, 0x800F0800, 0xA0E40000, 0x0000FFFF};
    g9::Shader *v = g9::ShaderCreate(true, kVs, 8), *p = g9::ShaderCreate(false, kPs, 5);
    MOJOSHADER_parseData *vp = Parse(v, nullptr), *pp = Parse(p, nullptr);
    if (vp && pp) {
        std::vector<char> a(vp->output, vp->output + vp->output_len), b(pp->output, pp->output + pp->output_len);
        MOJOSHADER_parseData x = *vp, y = *pp; x.output = a.data(); y.output = b.data();
        tbl = MOJOSHADER_linkSPIRVShaders(&x, &y, nullptr, 0);
    }
    g9::Release(v); g9::Release(p);
    return tbl;
}

bool ShaderTranslateRaw(bool vs, const DWORD *code, unsigned n, std::vector<uint32_t> *spirv, std::string *err) {
    g9::Shader *s = g9::ShaderCreate(vs, code, n);
    MOJOSHADER_parseData *pd = Parse(s, err);
    bool ok = pd != nullptr && PatchTableSize() > 0 && pd->output_len > PatchTableSize();
    if (ok) { size_t bytes = pd->output_len - PatchTableSize(); spirv->resize(bytes / 4); memcpy(spirv->data(), pd->output, bytes); }
    g9::Release(s);
    return ok;
}

}  // namespace v9
