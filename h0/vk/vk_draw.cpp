// vk_draw.cpp [T11] -- Prepare + Draw: estado ligado del motor (texturas, shaders, decl, streams, indices, constantes), traduccion a
// disposicion de vertices Vulkan, constantes al anillo UBO, push descriptors, push constants (medio pixel, alpha test), pipeline, y los
// cuatro Draw* de g9:: (DrawIndexed/Draw/DrawUP/DrawIndexedUP).
//
// ORDEN DE UN DRAW (importa: los anillos pueden hacer un STALL = PassFlush + FrameSubmitPartial, y un stall cierra el pass y cambia de cmd):
//   1. Resolve():  programa VS+PS+decl (ShaderGetProgram, cacheado) y TexMaterialize de las texturas que el shader lee (puede tocar el anillo de subida).
//   2. el llamador pide su memoria de anillo de subida (DrawUP / DrawIndexedUP / conversion de indices): UNA sola peticion por draw.
//   3. Setup():    constantes al anillo UBO (UNA peticion para VS+PS), PassTransitionForSample por textura, PassEnsureOpen, deteccion de bucle de
//                  feedback, clave de pipeline + StateApply, bind de pipeline / push constants / push descriptors / VB.  Ya no hay mas peticiones de anillo.
//   4. el llamador graba vkCmdDraw*.
// El estado "ya ligado en el cmd" (pipeline, VB, push constants, descriptores, offsets UBO) se asocia a LastSubmitValue(): cada submit lo invalida;
// DrawFlushState() (llamado por FrameSubmitPartial) tambien.
//
// DECISIONES (ver informe T11 / DISENO "Integracion tras la Oleada 1"):
//   - Topologia ESTATICA en la clave: v9::StateTopologyClass(D3DPRIMITIVETYPE).
//   - Metal reinicia SIEMPRE la primitiva con el indice 0xFFFF (tiras/abanicos de 16 bits); D3D9 lo trata como un vertice valido. Si el rango
//     declarado (minv+nv) puede contener 0xFFFF (o nv==0: desconocido) se escanean los indices y, si aparece, se convierten a 32 bits en el anillo.
//   - halfPx = (1/anchoViewport, -1/altoViewport): el viewport de StateApply tiene altura NEGATIVA (+Y arriba como D3D) => y con signo menos.
//     Con las coordenadas del motor (que ya hornean -0.5 px) el VS suma +0.5 px de Vulkan (centros de pixel en +0.5). Verificado en t_draw.
//   - MAXMIPLEVEL del sampler D3D se resta Tex::firstLevel (mip-drop sin minLod): se hace sobre una copia temporal del espejo de estado.
//   - Textura ligada que es TAMBIEN el target actual (bucle de feedback; comportamiento indefinido en D3D9): tras abrir el pass su layout sigue siendo
//     el de attachment => se sustituye por una textura nula 1x1 negra (feedback_substitutions) en vez de generar un error de validacion.
//   - Textura nula: una por dimension (2D, cubo, 3D), 1x1 RGBA8 (0,0,0,1), se crean perezosamente (subida por FrameUploadCmd). No hay nullDescriptor en el Mac.
//   - D3DVERTEXTEXTURESAMPLER: el contrato g9 (y vk_state) usan 256..259 => samplers VS 0..3 (la cabecera D3D9 define 257..260: el motor no usa VTF).
//   - DrawUP/DrawIndexedUP NO alteran el estado ligado (D3D9 deja el stream 0 sin ligar; aqui se conserva: superconjunto seguro).
#include "vk_internal.h"
#include "vk_shader.h"
#include "vk_state_ext.h"
#include <string.h>
#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <vector>

namespace {
using namespace v9;
using g9::Buf; using g9::Tex; using g9::Shader; using g9::Decl;

// ------------------------------------------------------------------------------------------------ estado del motor
struct StreamSrc { Buf *buf = nullptr; uint32_t off = 0, stride = 0; };
struct Dr {
    Tex *tex[20] = {};                                  // [0..15] PS, [16..19] VS
    Shader *vs = nullptr, *ps = nullptr; uint64_t vsHash = 0, psHash = 0;
    Decl *decl = nullptr; uint64_t declHash = 0;
    StreamSrc st[V9_MAX_STREAMS];
    Buf *ib = nullptr;
    float vsF[256 * 4] = {}; int32_t vsI[16 * 4] = {}; int32_t vsB[16] = {};
    float psF[224 * 4] = {}; int32_t psI[16 * 4] = {}; int32_t psB[16] = {};
    uint32_t gen[2] = {1, 1};                           // se incrementa en cada SetVS/PSConst*
};
Dr D;

// ------------------------------------------------------------------------------------------------ lo ya grabado en el cmd actual
struct DescSig {
    VkDescriptorBufferInfo ubo[2]; VkDescriptorImageInfo img[20]; uint32_t uboMask, imgMask;
};
struct Bound {
    uint64_t ctx = ~0ull;                               // LastSubmitValue() con el que se grabo
    VkPipeline pipe = VK_NULL_HANDLE;
    VkBuffer vb[V9_MAX_STREAMS]; VkDeviceSize vbOff[V9_MAX_STREAMS];
    VkBuffer ib = VK_NULL_HANDLE; VkDeviceSize ibOff = 0; VkIndexType ibType = VK_INDEX_TYPE_UINT16;
    V9PushConsts pc; bool pcValid = false;
    DescSig desc; bool descValid = false;
    void Reset() { pipe = VK_NULL_HANDLE; memset(vb, 0, sizeof vb); memset(vbOff, 0, sizeof vbOff); ib = VK_NULL_HANDLE; ibOff = 0; pcValid = false; descValid = false; }
};
Bound B;
struct ConstCache { uint64_t ctx = ~0ull; uint32_t gen = 0, need = 0; VkBuffer buf = VK_NULL_HANDLE; uint32_t off = 0; };
ConstCache CC[2];

// ------------------------------------------------------------------------------------------------ caches de busqueda
struct ProgCache { Shader *vs = nullptr, *ps = nullptr; Decl *decl = nullptr; uint64_t vh = 0, ph = 0, dh = 0; LinkedProgram *prog = nullptr; bool valid = false; };
ProgCache PCa;
struct LayoutCache { LinkedProgram *prog = nullptr; Decl *decl = nullptr; uint64_t declHash = 0; uint32_t usedMask = 0; uint32_t stride[V9_MAX_STREAMS] = {}; PipelineKey key; bool valid = false; };
LayoutCache LC;
struct PEnt { PipelineKey k; VkPipeline p; };
std::unordered_map<uint64_t, std::vector<PEnt>> PipeMap;
PipelineKey LastKey; VkPipeline LastPipe = VK_NULL_HANDLE; bool LastKeyValid = false;
struct SampCache { DWORD s[16]; uint32_t first = 0; VkSampler smp = VK_NULL_HANDLE; bool valid = false; };
SampCache SC[20];

// ------------------------------------------------------------------------------------------------ texturas nulas (1x1 negras)
struct NullTex { VkImage img = VK_NULL_HANDLE; VmaAllocation a = nullptr; VkImageView view = VK_NULL_HANDLE; };
NullTex NT[3];                                          // 0=2D 1=cubo 2=3D (misma numeracion que LinkedProgram::psSamplerDim)
bool EnsureNull(int dim) {
    NullTex &n = NT[dim]; if (n.view) return true;
    VkCommandBuffer up = FrameUploadCmd(); if (!up) return false;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ci.imageType = dim == 2 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D; ci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ci.extent = {1, 1, 1}; ci.mipLevels = 1; ci.arrayLayers = dim == 1 ? 6 : 1; ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; if (dim == 1) ci.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    if (vmaCreateImage(g.vma, &ci, &ai, &n.img, &n.a, nullptr) != VK_SUCCESS) { V9_LOG("draw: no se pudo crear la textura nula (dim %d)", dim); n = NullTex(); return false; }
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = n.img; vi.format = VK_FORMAT_R8G8B8A8_UNORM;
    vi.viewType = dim == 1 ? VK_IMAGE_VIEW_TYPE_CUBE : dim == 2 ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, ci.arrayLayers};
    if (vkCreateImageView(g.dev, &vi, nullptr, &n.view) != VK_SUCCESS) { vmaDestroyImage(g.vma, n.img, n.a); n = NullTex(); return false; }
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = n.img; b.subresourceRange = vi.subresourceRange;
    b.srcStageMask = VK_PIPELINE_STAGE_2_NONE; b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(up, &di);
    VkClearColorValue cv{}; cv.float32[3] = 1.f; vkCmdClearColorImage(up, n.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1, &vi.subresourceRange);
    b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; vkCmdPipelineBarrier2(up, &di);
    return true;
}

// ------------------------------------------------------------------------------------------------ utilidades
struct Timer {                                          // V9_CPUMS=1: acumula Stats.cpu_ms_record (dos lecturas de reloj por draw: apagado por defecto)
    static bool On() { static int v = -1; if (v < 0) { const char *e = getenv("V9_CPUMS"); v = e && *e && *e != '0'; } return v == 1; }
    double t0 = 0; bool on;
    Timer() : on(On()) { if (on) t0 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    ~Timer() { if (on) v9b::S().cpu_ms_record += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count() - t0; }
};
uint32_t VertexCount(D3DPRIMITIVETYPE t, uint32_t p) {
    switch (t) { case D3DPT_POINTLIST: return p; case D3DPT_LINELIST: return p * 2; case D3DPT_LINESTRIP: return p + 1; case D3DPT_TRIANGLELIST: return p * 3; default: return p + 2; }
}
uint64_t Fnv(const void *p, size_t n, uint64_t h = 1469598103934665603ull) { const uint8_t *b = (const uint8_t *)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } return h; }
uint64_t HashKey(const PipelineKey &k) {                // por bytes: la clave es POD con el padding a cero (se memsetea y se rellena campo a campo)
    const uint64_t *w = (const uint64_t *)&k; uint64_t h = 0x9E3779B97F4A7C15ull; size_t n = sizeof k / 8;
    for (size_t i = 0; i < n; i++) { h ^= w[i] + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2); h *= 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
    const uint8_t *t = (const uint8_t *)&k + n * 8; for (size_t i = 0; i < sizeof k % 8; i++) { h ^= t[i]; h *= 1099511628211ull; }
    return h;
}
VkFormat VtxFormat(uint8_t t) {
    switch (t) {
    case D3DDECLTYPE_FLOAT1: return VK_FORMAT_R32_SFLOAT;
    case D3DDECLTYPE_FLOAT2: return VK_FORMAT_R32G32_SFLOAT;
    case D3DDECLTYPE_FLOAT3: return VK_FORMAT_R32G32B32_SFLOAT;
    case D3DDECLTYPE_FLOAT4: return VK_FORMAT_R32G32B32A32_SFLOAT;
    case D3DDECLTYPE_D3DCOLOR: return g.caps.b8g8r8a8Vertex ? VK_FORMAT_B8G8R8A8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;   // sin soporte: colores con R/B cambiados (aviso en DevReportProfile)
    case D3DDECLTYPE_UBYTE4: return VK_FORMAT_R8G8B8A8_UINT;       // el shader enlazado lo ve como entero (T05)
    case D3DDECLTYPE_SHORT2: return VK_FORMAT_R16G16_SINT;
    case D3DDECLTYPE_SHORT4: return VK_FORMAT_R16G16B16A16_SINT;
    case D3DDECLTYPE_UBYTE4N: return VK_FORMAT_R8G8B8A8_UNORM;
    case D3DDECLTYPE_SHORT2N: return VK_FORMAT_R16G16_SNORM;
    case D3DDECLTYPE_SHORT4N: return VK_FORMAT_R16G16B16A16_SNORM;
    case D3DDECLTYPE_USHORT2N: return VK_FORMAT_R16G16_UNORM;
    case D3DDECLTYPE_USHORT4N: return VK_FORMAT_R16G16B16A16_UNORM;
    case D3DDECLTYPE_UDEC3: return VK_FORMAT_A2B10G10R10_USCALED_PACK32;     // sin soporte en Metal: puede fallar el pipeline [S]; el motor no lo usa
    case D3DDECLTYPE_DEC3N: return VK_FORMAT_A2B10G10R10_SNORM_PACK32;
    case D3DDECLTYPE_FLOAT16_2: return VK_FORMAT_R16G16_SFLOAT;
    case D3DDECLTYPE_FLOAT16_4: return VK_FORMAT_R16G16B16A16_SFLOAT;
    default: return VK_FORMAT_UNDEFINED;
    }
}
bool IsEnd(const D3DVERTEXELEMENT9 &e) { return e.Stream == 0xFF || e.Type == D3DDECLTYPE_UNUSED; }

// ------------------------------------------------------------------------------------------------ resolver programa y texturas
LinkedProgram *Prog() { return PCa.prog; }
bool Resolve() {
    ProgCache &c = PCa;
    if (!(c.valid && c.vs == D.vs && c.ps == D.ps && c.decl == D.decl && c.vh == D.vsHash && c.ph == D.psHash && c.dh == D.declHash)) {
        if (!D.vs || !D.ps || !D.decl) { static int n = 0; if (n++ < 5) V9_LOG("draw: sin %s: draw omitido", !D.vs ? "VS" : !D.ps ? "PS" : "decl"); return false; }
        LinkedProgram *p = ShaderGetProgram(D.vs, D.ps, D.decl);
        if (!p) { static int n = 0; if (n++ < 5) V9_LOG("draw: ShaderGetProgram fallo: draw omitido"); c.valid = false; return false; }
        c.vs = D.vs; c.ps = D.ps; c.decl = D.decl; c.vh = D.vsHash; c.ph = D.psHash; c.dh = D.declHash; c.prog = p; c.valid = true;
    }
    LinkedProgram *p = c.prog;
    for (uint32_t m = p->psSamplerMask & 0xFFFF; m; m &= m - 1) { Tex *t = D.tex[__builtin_ctz(m)]; if (t && !t->image) TexMaterialize(t); }
    for (uint32_t m = p->vsSamplerMask & 0xF; m; m &= m - 1) { Tex *t = D.tex[16 + __builtin_ctz(m)]; if (t && !t->image) TexMaterialize(t); }
    return true;
}

// ------------------------------------------------------------------------------------------------ constantes
uint32_t NeedBytes(const uint32_t mx[3], bool vs) {
    const uint32_t lim = vs ? 256 : 224, offI = lim * 16, offB = offI + 16 * 16;
    uint32_t f = std::min(mx[0], lim), i = std::min(mx[1], 16u), b = std::min(mx[2], 16u), n = f * 16;
    if (i) n = std::max(n, offI + i * 16); if (b) n = std::max(n, offB + b * 16);
    return n;
}
void FillConst(uint8_t *dst, const float *F, const int32_t *I, const int32_t *Bv, const uint32_t mx[3], bool vs) {
    const uint32_t lim = vs ? 256 : 224, offI = lim * 16, offB = offI + 16 * 16;
    uint32_t f = std::min(mx[0], lim), i = std::min(mx[1], 16u), b = std::min(mx[2], 16u);
    if (f) memcpy(dst, F, f * 16);
    if (i) memcpy(dst + offI, I, i * 16);
    for (uint32_t k = 0; k < b; k++) { int32_t *p = (int32_t *)(dst + offB + k * 16); p[0] = Bv[k] != 0; p[1] = p[2] = p[3] = 0; }
}
struct UboRef { VkBuffer buf = VK_NULL_HANDLE; uint32_t off = 0, range = 0; };
bool UploadConsts(LinkedProgram *p, UboRef *vsU, UboRef *psU) {
    const uint32_t nv = NeedBytes(p->vsConstMax, true), np = NeedBytes(p->psConstMax, false);
    uint64_t ctx = LastSubmitValue();
    bool okV = !nv || (CC[0].ctx == ctx && CC[0].gen == D.gen[0] && CC[0].need >= nv);
    bool okP = !np || (CC[1].ctx == ctx && CC[1].gen == D.gen[1] && CC[1].need >= np);
    if (!(okV && okP)) {                                // si cualquiera cambio se suben los dos en UNA peticion (un stall invalidaria al otro)
        const uint32_t al = (uint32_t)std::max<VkDeviceSize>(g.props.limits.minUniformBufferOffsetAlignment, 16);
        uint32_t offP = nv ? (nv + al - 1) / al * al : 0, total = offP + np; RingAlloc ra;
        if (!RingAlloc_(RING_UBO, total, al, &ra)) { static int n = 0; if (n++ < 5) V9_LOG("draw: anillo UBO sin sitio (%u B)", total); return false; }
        ctx = LastSubmitValue();                        // un stall hace submit parcial
        if (nv) { FillConst(ra.ptr, D.vsF, D.vsI, D.vsB, p->vsConstMax, true); CC[0].ctx = ctx; CC[0].gen = D.gen[0]; CC[0].need = nv; CC[0].buf = ra.buffer; CC[0].off = ra.offset; }
        if (np) { FillConst(ra.ptr + offP, D.psF, D.psI, D.psB, p->psConstMax, false); CC[1].ctx = ctx; CC[1].gen = D.gen[1]; CC[1].need = np; CC[1].buf = ra.buffer; CC[1].off = ra.offset + offP; }
    }
    if (nv) { vsU->buf = CC[0].buf; vsU->off = CC[0].off; vsU->range = nv; }
    if (np) { psU->buf = CC[1].buf; psU->off = CC[1].off; psU->range = np; }
    return true;
}

// ------------------------------------------------------------------------------------------------ samplers (cache por slot; MAXMIPLEVEL - firstLevel)
VkSampler GetSampler(int slot, const Tex *t) {
    StateMirror &m = State(); SampCache &c = SC[slot];
    if (c.valid && c.first == t->firstLevel && !memcmp(c.s, m.samp[slot], sizeof c.s)) return c.smp;
    DWORD orig = m.samp[slot][D3DSAMP_MAXMIPLEVEL];
    if (t->firstLevel) m.samp[slot][D3DSAMP_MAXMIPLEVEL] = orig > t->firstLevel ? orig - t->firstLevel : 0;
    bool vsStage = slot >= 16; VkSampler s = StateGetSampler(vsStage ? slot - 16 : slot, vsStage, m.samp[slot][D3DSAMP_SRGBTEXTURE] != 0);
    m.samp[slot][D3DSAMP_MAXMIPLEVEL] = orig;
    memcpy(c.s, m.samp[slot], sizeof c.s); c.first = t->firstLevel; c.smp = s; c.valid = true; return s;
}
int TexDim(const Tex *t) { return t->kind == 2 ? 1 : t->kind == 1 ? 2 : 0; }
VkImageLayout SampledLayout(const Tex *t) { return t->isDepth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; }

// ------------------------------------------------------------------------------------------------ Setup
struct UpStream { VkBuffer buf = VK_NULL_HANDLE; VkDeviceSize off = 0; uint32_t stride = 0; };
uint32_t s_feedback = 0;
VkPipeline FindPipeline(const PipelineKey &k, LinkedProgram *prog) {
    if (LastKeyValid && !memcmp(&k, &LastKey, sizeof k)) return LastPipe;
    uint64_t h = HashKey(k); auto &v = PipeMap[h];
    for (PEnt &e : v) if (!memcmp(&e.k, &k, sizeof k)) { LastKey = k; LastPipe = e.p; LastKeyValid = true; return e.p; }
    VkPipeline p = PipelineGet(k, prog); if (!p) return VK_NULL_HANDLE;
    PEnt e; memcpy(&e.k, &k, sizeof k); e.p = p; v.push_back(e); LastKey = k; LastPipe = p; LastKeyValid = true; return p;
}
bool Setup(D3DPRIMITIVETYPE topo, const UpStream *up, VkCommandBuffer *cmdOut) {
    LinkedProgram *prog = Prog();
    // ---- 1. constantes (anillo UBO)
    UboRef vsU, psU; if (!UploadConsts(prog, &vsU, &psU)) return false;
    // ---- 2. texturas: candidata real o nula; transicion de layout ANTES de abrir el pass
    struct Slot { Tex *t = nullptr; int dim = 0; } sl[20];
    uint32_t used[2] = {prog->psSamplerMask & 0xFFFFu, prog->vsSamplerMask & 0xFu};
    for (int part = 0; part < 2; part++) for (uint32_t m = used[part]; m; m &= m - 1) {
        int bit = __builtin_ctz(m), slot = part ? 16 + bit : bit; int dim = part ? 0 : prog->psSamplerDim[bit]; Tex *t = D.tex[slot];
        sl[slot].dim = dim;
        if (t && t->image && t->view && TexDim(t) == dim) { sl[slot].t = t; PassTransitionForSample(t); }
    }
    // ---- 3. pass
    PassFormat pf; VkCommandBuffer cmd = PassEnsureOpen(&pf); uint64_t ctx = LastSubmitValue();
    if (B.ctx != ctx) { B.Reset(); B.ctx = ctx; }
    StateSetTargetSize(pf.w, pf.h);
    // ---- 4. descriptores (bucle de feedback => textura nula)
    DescSig sig; memset(&sig, 0, sizeof sig);
    if (vsU.buf) { sig.ubo[0] = {vsU.buf, vsU.off, vsU.range}; sig.uboMask |= 1; }
    if (psU.buf) { sig.ubo[1] = {psU.buf, psU.off, psU.range}; sig.uboMask |= 2; }
    for (int part = 0; part < 2; part++) for (uint32_t m = used[part]; m; m &= m - 1) {
        int bit = __builtin_ctz(m), slot = part ? 16 + bit : bit; Tex *t = sl[slot].t; VkImageView view = VK_NULL_HANDLE; VkSampler smp = g.nullSampler; VkImageLayout lay = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if (t) {
            lay = SampledLayout(t); bool ok = true;
            if (t->isRT || t->isDepth) for (VkImageLayout l : t->layout) if (l != lay) { ok = false; break; }   // sigue como attachment => es el target actual
            if (ok) { view = (State().samp[slot][D3DSAMP_SRGBTEXTURE] && t->viewSrgb) ? t->viewSrgb : t->view; smp = GetSampler(slot, t); }
            else { s_feedback++; v9b::S().sync_locks += 0; static int n = 0; if (n++ < 3) V9_LOG("draw: textura ligada al sampler %d es el target actual (bucle de feedback): se usa textura nula", slot); }
        }
        if (!view) { if (!EnsureNull(sl[slot].dim)) return false; view = NT[sl[slot].dim].view; smp = g.nullSampler; lay = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; }
        sig.img[slot] = {smp, view, lay}; sig.imgMask |= 1u << slot;
    }
    // ---- 5. clave de pipeline: disposicion de vertices (cacheada) + estado
    uint32_t eff[V9_MAX_STREAMS]; for (int b = 0; b < V9_MAX_STREAMS; b++) eff[b] = (up && b == 0) ? up->stride : D.st[b].stride;
    LayoutCache &lc = LC; bool same = lc.valid && lc.prog == prog && lc.decl == D.decl && lc.declHash == D.declHash;
    if (same) for (uint32_t m = lc.usedMask; m; m &= m - 1) { int b = __builtin_ctz(m); if (lc.stride[b] != eff[b]) { same = false; break; } }
    if (!same) {
        lc.valid = false; PipelineKey &k = lc.key; memset(&k, 0, sizeof k); k.colorMask = 0xF; k.samples = 1;
        k.vsHash = D.vsHash; k.psHash = D.psHash; k.declHash = D.declHash; uint32_t usedMask = 0, na = 0;
        for (const D3DVERTEXELEMENT9 &e : D.decl->el) {
            if (IsEnd(e)) break; if (e.Method != 0 || e.Stream >= V9_MAX_STREAMS) continue;
            int loc = ShaderVsInputLocation(prog, e.Usage, e.UsageIndex); if (loc < 0 || na >= 16) continue;
            VkFormat f = VtxFormat(e.Type); if (f == VK_FORMAT_UNDEFINED) continue;
            k.attr[na].loc = (uint8_t)loc; k.attr[na].binding = (uint8_t)e.Stream; k.attr[na].fmt_hi = 0; k.attr[na].pad = 0; k.attr[na].fmt = (uint32_t)f; k.attr[na].offset = e.Offset; na++;
            usedMask |= 1u << e.Stream;
        }
        if (ShaderVsInputCount(prog) > (int)na) { static int n = 0; if (n++ < 3) V9_LOG("draw: el VS lee %d entradas y la decl aporta %u (las que faltan quedan sin definir)", ShaderVsInputCount(prog), na); }
        k.nAttr = na; k.nBind = (uint32_t)__builtin_popcount(usedMask);
        for (uint32_t m = usedMask; m; m &= m - 1) { int b = __builtin_ctz(m); k.stride[b] = eff[b]; lc.stride[b] = eff[b]; }
        lc.prog = prog; lc.decl = D.decl; lc.declHash = D.declHash; lc.usedMask = usedMask; lc.valid = true;
    }
    for (uint32_t m = lc.usedMask; m; m &= m - 1) {                  // todos los streams usados tienen que estar ligados
        int b = __builtin_ctz(m); if (up && b == 0) continue;
        if (!D.st[b].buf || !D.st[b].buf->buffer) { static int n = 0; if (n++ < 5) V9_LOG("draw: stream %d sin buffer: draw omitido", b); return false; }
    }
    PipelineKey &k = lc.key; k.topoClass = StateTopologyClass(topo); k.samples = 1; k.colorFmt = (uint32_t)pf.color; k.depthFmt = (uint32_t)pf.depth;
    StateApply(cmd, &k, pf.rtIsTexture);
    VkPipeline pipe = FindPipeline(k, prog); if (!pipe) { static int n = 0; if (n++ < 5) V9_LOG("draw: no se pudo crear el pipeline: draw omitido"); return false; }
    if (pipe != B.pipe) { vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe); B.pipe = pipe; }
    // ---- 6. push constants: medio pixel (viewport con signo: (1/ancho, -1/alto)) y alpha test
    {
        const StateMirror &m = State(); V9PushConsts pc; memset(&pc, 0, sizeof pc);
        float vw = m.vp.Width ? (float)m.vp.Width : (float)(pf.w ? pf.w : 1), vh = m.vp.Height ? (float)m.vp.Height : (float)(pf.h ? pf.h : 1);
        pc.halfPx[0] = 1.f / vw; pc.halfPx[1] = -1.f / vh;
        pc.alphaFunc = m.rs[D3DRS_ALPHATESTENABLE] ? (m.rs[D3DRS_ALPHAFUNC] >= 1 && m.rs[D3DRS_ALPHAFUNC] <= 8 ? m.rs[D3DRS_ALPHAFUNC] : 8u) : 8u;
        pc.alphaRef = (float)(m.rs[D3DRS_ALPHAREF] & 0xFF) / 255.f;
        if (!B.pcValid || memcmp(&pc, &B.pc, sizeof pc)) { vkCmdPushConstants(cmd, g.pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc); B.pc = pc; B.pcValid = true; }
    }
    // ---- 7. push descriptors
    if (!B.descValid || memcmp(&sig, &B.desc, sizeof sig)) {
        VkWriteDescriptorSet w[V9_B_COUNT]; uint32_t nw = 0;
        for (int i = 0; i < 2; i++) if (sig.uboMask & (1u << i)) {
            w[nw] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w[nw].dstBinding = i ? V9_B_PS_UBO : V9_B_VS_UBO; w[nw].descriptorCount = 1; w[nw].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w[nw].pBufferInfo = &sig.ubo[i]; nw++;
        }
        for (uint32_t m = sig.imgMask; m; m &= m - 1) {
            int s = __builtin_ctz(m); w[nw] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w[nw].dstBinding = s < 16 ? V9_B_PS_SAMPLER0 + s : V9_B_VS_SAMPLER0 + (s - 16); w[nw].descriptorCount = 1;
            w[nw].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[nw].pImageInfo = &sig.img[s]; nw++;
        }
        if (nw) vkCmdPushDescriptorSetKHR(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipeLayout, 0, nw, w);
        B.desc = sig; B.descValid = true;
    }
    // ---- 8. vertex buffers
    for (uint32_t m = lc.usedMask; m; m &= m - 1) {
        int b = __builtin_ctz(m); VkBuffer buf; VkDeviceSize off;
        if (up && b == 0) { buf = up->buf; off = up->off; }
        else { Buf *vb = D.st[b].buf; buf = vb->buffer; off = vb->baseOffset + D.st[b].off; BufMarkUsed(vb); }
        if (B.vb[b] != buf || B.vbOff[b] != off) { vkCmdBindVertexBuffers(cmd, b, 1, &buf, &off); B.vb[b] = buf; B.vbOff[b] = off; }
    }
    *cmdOut = cmd; return true;
}
void BindIndex(VkCommandBuffer cmd, VkBuffer buf, VkDeviceSize off, VkIndexType t) {
    if (B.ib != buf || B.ibOff != off || B.ibType != t) { vkCmdBindIndexBuffer(cmd, buf, off, t); B.ib = buf; B.ibOff = off; B.ibType = t; }
}
}  // namespace

// ================================================================================================ v9::
namespace v9 {
void DrawFlushState() { B.Reset(); B.ctx = ~0ull; CC[0] = ConstCache(); CC[1] = ConstCache(); }
void DrawShutdown() {
    for (NullTex &n : NT) { if (n.view) vkDestroyImageView(g.dev, n.view, nullptr); if (n.img) vmaDestroyImage(g.vma, n.img, n.a); n = NullTex(); }
    PipeMap.clear(); LastKeyValid = false; LastPipe = VK_NULL_HANDLE; LC.valid = false; PCa = ProgCache(); for (SampCache &s : SC) s = SampCache();
    B.Reset(); B.ctx = ~0ull; CC[0] = ConstCache(); CC[1] = ConstCache(); D = Dr(); s_feedback = 0;
}
uint32_t DrawFeedbackSubstitutions() { return s_feedback; }
}

// ================================================================================================ g9::
namespace g9 {
Decl *DeclCreate(const D3DVERTEXELEMENT9 *el, unsigned n) {
    Decl *d = new Decl; d->el.assign(el, el + n); uint64_t h = 1469598103934665603ull;
    for (const D3DVERTEXELEMENT9 &e : d->el) { if (IsEnd(e)) break; uint32_t v[3] = {(uint32_t)e.Stream | ((uint32_t)e.Offset << 8), (uint32_t)e.Type | ((uint32_t)e.Method << 8), (uint32_t)e.Usage | ((uint32_t)e.UsageIndex << 8)}; h = Fnv(v, sizeof v, h); }
    d->hash = h ? h : 1; return d;
}
void Release(Decl *d) {
    if (!d) return; if (D.decl == d) { D.decl = nullptr; D.declHash = 0; } if (PCa.decl == d) PCa.valid = false; if (LC.decl == d) LC.valid = false;
    delete d;
}
void SetTexture(DWORD s, Tex *t) { if (s < 16) D.tex[s] = t; else if (s >= 256 && s < 260) D.tex[16 + (s - 256)] = t; }
void SetVS(Shader *s) { D.vs = s; D.vsHash = s ? s->hash : 0; }
void SetPS(Shader *s) { D.ps = s; D.psHash = s ? s->hash : 0; }
void SetDecl(Decl *d) { D.decl = d; D.declHash = d ? d->hash : 0; }
void SetStream(UINT n, Buf *b, UINT off, UINT stride) { if (n < V9_MAX_STREAMS) { D.st[n].buf = b; D.st[n].off = off; D.st[n].stride = stride; } }
void SetIndices(Buf *b) { D.ib = b; }
void SetVSConstF(UINT r, const float *d, UINT n) { if (r >= 256 || !d) return; n = std::min(n, 256u - r); memcpy(&D.vsF[r * 4], d, n * 16); D.gen[0]++; }
void SetPSConstF(UINT r, const float *d, UINT n) { if (r >= 224 || !d) return; n = std::min(n, 224u - r); memcpy(&D.psF[r * 4], d, n * 16); D.gen[1]++; }
void SetVSConstI(UINT r, const int *d, UINT n) { if (r >= 16 || !d) return; n = std::min(n, 16u - r); memcpy(&D.vsI[r * 4], d, n * 16); D.gen[0]++; }
void SetPSConstI(UINT r, const int *d, UINT n) { if (r >= 16 || !d) return; n = std::min(n, 16u - r); memcpy(&D.psI[r * 4], d, n * 16); D.gen[1]++; }
void SetVSConstB(UINT r, const int *d, UINT n) { if (r >= 16 || !d) return; n = std::min(n, 16u - r); memcpy(&D.vsB[r], d, n * 4); D.gen[0]++; }
void SetPSConstB(UINT r, const int *d, UINT n) { if (r >= 16 || !d) return; n = std::min(n, 16u - r); memcpy(&D.psB[r], d, n * 4); D.gen[1]++; }

void DrawIndexed(D3DPRIMITIVETYPE t, INT baseVertex, UINT minv, UINT nv, UINT start, UINT prims) {
    Timer tm; Buf *ib = D.ib; if (!ib || !ib->buffer || !prims) return;
    if (!Resolve()) return;
    const uint32_t count = VertexCount(t, prims), isz = ib->indexType == VK_INDEX_TYPE_UINT32 ? 4 : 2;
    if ((uint64_t)(start + count) * isz > ib->len) { static int n = 0; if (n++ < 5) V9_LOG("DrawIndexed: indices fuera del buffer (start %u + %u > %u B): omitido", start, count, ib->len / isz); return; }
    const bool strip = StateTopologyClass(t) >= 3; RingAlloc cv; bool conv = false;
    if (strip && isz == 2 && (nv == 0 || (uint64_t)minv + nv > 0xFFFFull)) {            // Metal reinicia siempre en 0xFFFF
        const uint16_t *p = (const uint16_t *)ib->mapped + start; bool has = false; for (uint32_t i = 0; i < count && !has; i++) has = p[i] == 0xFFFF;
        if (has) {
            if (!RingAlloc_(RING_UPLOAD, count * 4, 4, &cv)) return;
            uint32_t *o = (uint32_t *)cv.ptr; for (uint32_t i = 0; i < count; i++) o[i] = p[i]; conv = true;
        }
    }
    VkCommandBuffer cmd; if (!Setup(t, nullptr, &cmd)) return;
    if (conv) BindIndex(cmd, cv.buffer, cv.offset, VK_INDEX_TYPE_UINT32); else { BindIndex(cmd, ib->buffer, ib->baseOffset, ib->indexType); BufMarkUsed(ib); }
    vkCmdDrawIndexed(cmd, count, 1, conv ? 0 : start, baseVertex, 0); v9b::S().draws++;
}
void Draw(D3DPRIMITIVETYPE t, UINT startVertex, UINT prims) {
    Timer tm; if (!prims || !Resolve()) return;
    VkCommandBuffer cmd; if (!Setup(t, nullptr, &cmd)) return;
    vkCmdDraw(cmd, VertexCount(t, prims), 1, startVertex, 0); v9b::S().draws++;
}
void DrawUP(D3DPRIMITIVETYPE t, UINT prims, const void *verts, UINT stride) {
    Timer tm; if (!prims || !verts || !stride || !Resolve()) return;
    const uint32_t count = VertexCount(t, prims); RingAlloc rv;
    if (!RingAlloc_(RING_UPLOAD, count * stride, 16, &rv)) { static int n = 0; if (n++ < 5) V9_LOG("DrawUP: %u B no caben en el anillo de subida: omitido", count * stride); return; }
    memcpy(rv.ptr, verts, (size_t)count * stride);
    UpStream us; us.buf = rv.buffer; us.off = rv.offset; us.stride = stride;
    VkCommandBuffer cmd; if (!Setup(t, &us, &cmd)) return;
    vkCmdDraw(cmd, count, 1, 0, 0); v9b::S().draws++;
}
void DrawIndexedUP(D3DPRIMITIVETYPE t, UINT minv, UINT nv, UINT prims, const void *idx, D3DFORMAT ifmt, const void *verts, UINT stride) {
    Timer tm; if (!prims || !idx || !verts || !stride || !Resolve()) return;
    const uint32_t count = VertexCount(t, prims); const bool i32 = ifmt == D3DFMT_INDEX32; const uint16_t *i16 = (const uint16_t *)idx; const uint32_t *iw = (const uint32_t *)idx;
    uint32_t lo = minv, hi = minv + nv;                                                  // vertices usados [lo, hi)
    bool hasFFFF = false; const bool strip = StateTopologyClass(t) >= 3;
    if (nv == 0 || (strip && !i32)) {                                                    // CPU: barato; rango desconocido y/o busqueda de 0xFFFF
        uint32_t mn = ~0u, mx = 0; for (uint32_t i = 0; i < count; i++) { uint32_t v = i32 ? iw[i] : i16[i]; mn = std::min(mn, v); mx = std::max(mx, v); if (!i32 && v == 0xFFFF) hasFFFF = true; }
        if (nv == 0) { lo = mn; hi = mx + 1; }
    }
    const uint32_t vbytes = (hi - lo) * stride, vpad = (vbytes + 15u) & ~15u; const bool wide = i32 || (strip && hasFFFF); const uint32_t ibytes = count * (wide ? 4 : 2);
    RingAlloc ra; if (!RingAlloc_(RING_UPLOAD, vpad + ibytes, 16, &ra)) { static int n = 0; if (n++ < 5) V9_LOG("DrawIndexedUP: %u B no caben en el anillo de subida: omitido", vpad + ibytes); return; }
    memcpy(ra.ptr, (const uint8_t *)verts + (size_t)lo * stride, vbytes);
    uint8_t *ip = ra.ptr + vpad;
    if (i32) memcpy(ip, idx, ibytes); else if (wide) { uint32_t *o = (uint32_t *)ip; for (uint32_t i = 0; i < count; i++) o[i] = i16[i]; } else memcpy(ip, idx, ibytes);
    UpStream us; us.buf = ra.buffer; us.off = ra.offset; us.stride = stride;
    VkCommandBuffer cmd; if (!Setup(t, &us, &cmd)) return;
    BindIndex(cmd, ra.buffer, ra.offset + vpad, wide ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
    vkCmdDrawIndexed(cmd, count, 1, 0, -(int32_t)lo, 0); v9b::S().draws++;
}
}  // namespace g9
