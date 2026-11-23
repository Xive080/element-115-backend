// vk_state.cpp [T06] -- Estado D3D9 -> Vulkan: espejo de render/sampler states, estado DINAMICO (viewport, scissor, depth bias, blend consts,
// stencil, cull, front face, depth test/write/func, topologia) y cache de VkSampler. Perfil comun: core 1.3 (EDS1) sin EDS2/EDS3, sin mipLodBias
// ni custom border color. Los bits NO dinamicos (blend, colorMask) se vuelcan en la PipelineKey.
#include "vk_state_ext.h"
#include <map>
#include <set>
#include <array>
#include <math.h>

namespace v9 {
// ------------------------------------------------------------------------------------------------ espejo con los valores por defecto de D3D9
StateMirror &State() {
    static StateMirror m; static bool init = false;
    if (!init) {
        init = true;
        m.rs[D3DRS_ZENABLE] = 1; m.rs[D3DRS_ZWRITEENABLE] = 1; m.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; m.rs[D3DRS_CULLMODE] = D3DCULL_CCW;
        m.rs[D3DRS_SRCBLEND] = D3DBLEND_ONE; m.rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO; m.rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
        m.rs[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE; m.rs[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO; m.rs[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;
        m.rs[D3DRS_COLORWRITEENABLE] = 0xF; m.rs[D3DRS_BLENDFACTOR] = 0xFFFFFFFFu;
        m.rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS; m.rs[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS;
        m.rs[D3DRS_STENCILFAIL] = m.rs[D3DRS_STENCILZFAIL] = m.rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
        m.rs[D3DRS_CCW_STENCILFAIL] = m.rs[D3DRS_CCW_STENCILZFAIL] = m.rs[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
        m.rs[D3DRS_STENCILMASK] = m.rs[D3DRS_STENCILWRITEMASK] = 0xFFFFFFFFu; m.rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
        for (int s = 0; s < 20; s++) {
            m.samp[s][D3DSAMP_ADDRESSU] = m.samp[s][D3DSAMP_ADDRESSV] = m.samp[s][D3DSAMP_ADDRESSW] = D3DTADDRESS_WRAP;
            m.samp[s][D3DSAMP_MAGFILTER] = m.samp[s][D3DSAMP_MINFILTER] = D3DTEXF_POINT; m.samp[s][D3DSAMP_MIPFILTER] = D3DTEXF_NONE;
            m.samp[s][D3DSAMP_MAXANISOTROPY] = 1; m.samp[s][D3DSAMP_BORDERCOLOR] = 0;
        }
    }
    return m;
}

float DepthBiasScale(VkFormat f) {
    if (f == VK_FORMAT_D16_UNORM || f == VK_FORMAT_D16_UNORM_S8_UINT) return 65536.f;
    if (f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_X8_D24_UNORM_PACK32) return 16777216.f;
    // D32F: Vulkan aplica r = 2^(exp(zmax)-23) por primitiva; para z en [0.5,1) (donde cae casi toda la geometria con proyeccion D3D) r = 2^-24, asi que
    // la escala que reproduce el bias de D3D (en unidades de z) es 2^24, igual que en D24. Para z < 0.5 r es menor (2^-25...) y el bias real sale MAS PEQUENO
    // (la mitad por cada octava por debajo de 0.5; medido en z=0.375) [S: no hay escala unica]. (Comentario corregido en la integracion O1.) t_state mide la magnitud en z=0.75 (exacta) y solo informa en z=0.375.
    return 16777216.f;
}

// ------------------------------------------------------------------------------------------------ traducciones D3D -> VK
static VkCompareOp CmpOp(DWORD d) { return (d >= 1 && d <= 8) ? (VkCompareOp)(d - 1) : VK_COMPARE_OP_ALWAYS; }
static VkStencilOp StOp(DWORD d) {
    switch (d) { case D3DSTENCILOP_KEEP: return VK_STENCIL_OP_KEEP; case D3DSTENCILOP_ZERO: return VK_STENCIL_OP_ZERO; case D3DSTENCILOP_REPLACE: return VK_STENCIL_OP_REPLACE;
        case D3DSTENCILOP_INCRSAT: return VK_STENCIL_OP_INCREMENT_AND_CLAMP; case D3DSTENCILOP_DECRSAT: return VK_STENCIL_OP_DECREMENT_AND_CLAMP; case D3DSTENCILOP_INVERT: return VK_STENCIL_OP_INVERT;
        case D3DSTENCILOP_INCR: return VK_STENCIL_OP_INCREMENT_AND_WRAP; case D3DSTENCILOP_DECR: return VK_STENCIL_OP_DECREMENT_AND_WRAP; }
    return VK_STENCIL_OP_KEEP;
}
static VkBlendFactor BlendF(DWORD d) {
    switch (d) { case D3DBLEND_ZERO: return VK_BLEND_FACTOR_ZERO; case D3DBLEND_ONE: return VK_BLEND_FACTOR_ONE; case D3DBLEND_SRCCOLOR: return VK_BLEND_FACTOR_SRC_COLOR;
        case D3DBLEND_INVSRCCOLOR: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR; case D3DBLEND_SRCALPHA: return VK_BLEND_FACTOR_SRC_ALPHA; case D3DBLEND_INVSRCALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case D3DBLEND_DESTALPHA: return VK_BLEND_FACTOR_DST_ALPHA; case D3DBLEND_INVDESTALPHA: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA; case D3DBLEND_DESTCOLOR: return VK_BLEND_FACTOR_DST_COLOR;
        case D3DBLEND_INVDESTCOLOR: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR; case D3DBLEND_SRCALPHASAT: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
        case D3DBLEND_BLENDFACTOR: return VK_BLEND_FACTOR_CONSTANT_COLOR; case D3DBLEND_INVBLENDFACTOR: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR; }
    return VK_BLEND_FACTOR_ONE;
}
static VkBlendOp BlendO(DWORD d) {
    switch (d) { case D3DBLENDOP_SUBTRACT: return VK_BLEND_OP_SUBTRACT; case D3DBLENDOP_REVSUBTRACT: return VK_BLEND_OP_REVERSE_SUBTRACT; case D3DBLENDOP_MIN: return VK_BLEND_OP_MIN; case D3DBLENDOP_MAX: return VK_BLEND_OP_MAX; }
    return VK_BLEND_OP_ADD;
}
// BOTHSRCALPHA / BOTHINVSRCALPHA (solo valen como SRCBLEND y fijan tambien DESTBLEND): se resuelven a un par (src,dst).
static void ResolveSrcDst(DWORD s, DWORD d, DWORD *os, DWORD *od) {
    if (s == D3DBLEND_BOTHSRCALPHA) { *os = D3DBLEND_SRCALPHA; *od = D3DBLEND_INVSRCALPHA; }
    else if (s == D3DBLEND_BOTHINVSRCALPHA) { *os = D3DBLEND_INVSRCALPHA; *od = D3DBLEND_SRCALPHA; }
    else { *os = s; *od = d; }
}

// ------------------------------------------------------------------------------------------------ estado dinamico
static uint32_t s_tw = 0, s_th = 0;                       // tamano del target (StateSetTargetSize)
void StateSetTargetSize(uint32_t w, uint32_t h) { s_tw = w; s_th = h; }
// Clase de topologia para PipelineKey::topoClass (la topologia es ESTATICA del pipeline; ver vk_pipeline.cpp): 0 puntos, 1 lista de lineas, 2 lista de triangulos,
// 3 tira de lineas, 4 tira de triangulos, 5 abanico (VK_KHR_portability_subset triangleFans: activo en MoltenVK).
uint8_t StateTopologyClass(D3DPRIMITIVETYPE t) {
    switch (t) { case D3DPT_POINTLIST: return 0; case D3DPT_LINELIST: return 1; case D3DPT_LINESTRIP: return 3; case D3DPT_TRIANGLESTRIP: return 4; case D3DPT_TRIANGLEFAN: return 5; default: return 2; }
}

struct Dyn {                                              // todo lo dinamico, comparable por bytes (se pone a cero antes de rellenar)
    VkViewport vp; VkRect2D sc; float bias[2]; float blendC[4];
    uint32_t cull, front, ztest, zwrite, zfunc, stTest;
    uint32_t stOp[2][4];                                  // [cara: 0=front(CW) 1=back(CCW)][fail,pass,depthFail,compare]
    uint32_t stCmpMask, stWriteMask, stRef;
};
static Dyn s_last; static bool s_haveLast = false; static VkCommandBuffer s_lastCmd = nullptr; static uint64_t s_lastCtx = ~0ull;

void StateApply(VkCommandBuffer cmd, PipelineKey *k, bool /*rtIsTexture: el sentido de giro es unico (viewport de altura negativa), sin vpFlip*/) {
    StateMirror &m = State(); const DWORD *rs = m.rs;
    // ---- parte NO dinamica: blend y mascara de color a la clave. Canonico: con blend apagado el resto a cero (menos claves distintas).
    if (k) {
        k->colorMask = (uint8_t)(rs[D3DRS_COLORWRITEENABLE] & 0xF);
        bool be = rs[D3DRS_ALPHABLENDENABLE] != 0; k->blendEnable = be;
        if (!be) { k->blendSrc = k->blendDst = k->blendOp = k->blendSrcA = k->blendDstA = k->blendOpA = 0; }
        else {
            DWORD s, d; ResolveSrcDst(rs[D3DRS_SRCBLEND], rs[D3DRS_DESTBLEND], &s, &d);
            k->blendSrc = (uint8_t)BlendF(s); k->blendDst = (uint8_t)BlendF(d); k->blendOp = (uint8_t)BlendO(rs[D3DRS_BLENDOP]);
            if (rs[D3DRS_SEPARATEALPHABLENDENABLE]) {
                DWORD sa, da; ResolveSrcDst(rs[D3DRS_SRCBLENDALPHA], rs[D3DRS_DESTBLENDALPHA], &sa, &da);
                k->blendSrcA = (uint8_t)BlendF(sa); k->blendDstA = (uint8_t)BlendF(da); k->blendOpA = (uint8_t)BlendO(rs[D3DRS_BLENDOPALPHA]);
            } else { k->blendSrcA = k->blendSrc; k->blendDstA = k->blendDst; k->blendOpA = k->blendOp; }
        }
    }
    // ---- parte dinamica
    Dyn d; memset(&d, 0, sizeof d);
    const D3DVIEWPORT9 &v = m.vp; float vw = v.Width ? (float)v.Width : (float)(s_tw ? s_tw : 1), vh = v.Height ? (float)v.Height : (float)(s_th ? s_th : 1);
    float vx = (float)v.X, vy = (float)v.Y; bool noVp = (v.Width == 0 || v.Height == 0);
    if (noVp) { vx = 0; vy = 0; }
    d.vp.x = vx; d.vp.y = vy + vh; d.vp.width = vw; d.vp.height = -vh;      // altura negativa (maintenance1, core 1.1): +Y arriba como D3D
    d.vp.minDepth = noVp ? 0.f : v.MinZ; d.vp.maxDepth = noVp ? 1.f : v.MaxZ;
    if (rs[D3DRS_SCISSORTESTENABLE]) {
        int32_t l = m.scissor.left < 0 ? 0 : m.scissor.left, t = m.scissor.top < 0 ? 0 : m.scissor.top; int32_t w = m.scissor.right - l, h = m.scissor.bottom - t;
        d.sc.offset = {l, t}; d.sc.extent = {(uint32_t)(w < 0 ? 0 : w), (uint32_t)(h < 0 ? 0 : h)};
    } else { d.sc.offset = {0, 0}; d.sc.extent = {s_tw ? s_tw : 16384u, s_th ? s_th : 16384u}; }
    float zb; memcpy(&zb, &rs[D3DRS_DEPTHBIAS], 4); float zs; memcpy(&zs, &rs[D3DRS_SLOPESCALEDEPTHBIAS], 4);
    d.bias[0] = zb * DepthBiasScale(g.depthFmt); d.bias[1] = zs;       // constante = bias * 2^N del formato; pendiente tal cual
    DWORD bc = rs[D3DRS_BLENDFACTOR]; d.blendC[0] = ((bc >> 16) & 255) / 255.f; d.blendC[1] = ((bc >> 8) & 255) / 255.f; d.blendC[2] = (bc & 255) / 255.f; d.blendC[3] = ((bc >> 24) & 255) / 255.f;  // D3DCOLOR ARGB -> RGBA
    // D3DCULL_CW corta los CW (= cara "front" con frontFace=CLOCKWISE); D3DCULL_CCW corta los CCW (= back); NONE nada.
    d.cull = rs[D3DRS_CULLMODE] == D3DCULL_CW ? VK_CULL_MODE_FRONT_BIT : rs[D3DRS_CULLMODE] == D3DCULL_NONE ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
    d.front = VK_FRONT_FACE_CLOCKWISE;
    d.ztest = rs[D3DRS_ZENABLE] ? 1 : 0; d.zwrite = rs[D3DRS_ZWRITEENABLE] ? 1 : 0; d.zfunc = CmpOp(rs[D3DRS_ZFUNC]);
    d.stTest = rs[D3DRS_STENCILENABLE] ? 1 : 0;
    bool two = rs[D3DRS_TWOSIDEDSTENCILMODE] != 0;                      // D3D: front = CW. Sin two-sided la cara trasera usa los mismos valores
    d.stOp[0][0] = StOp(rs[D3DRS_STENCILFAIL]); d.stOp[0][1] = StOp(rs[D3DRS_STENCILPASS]); d.stOp[0][2] = StOp(rs[D3DRS_STENCILZFAIL]); d.stOp[0][3] = CmpOp(rs[D3DRS_STENCILFUNC]);
    if (two) { d.stOp[1][0] = StOp(rs[D3DRS_CCW_STENCILFAIL]); d.stOp[1][1] = StOp(rs[D3DRS_CCW_STENCILPASS]); d.stOp[1][2] = StOp(rs[D3DRS_CCW_STENCILZFAIL]); d.stOp[1][3] = CmpOp(rs[D3DRS_CCW_STENCILFUNC]); }
    else memcpy(d.stOp[1], d.stOp[0], sizeof d.stOp[0]);
    d.stCmpMask = rs[D3DRS_STENCILMASK] & 0xFF; d.stWriteMask = rs[D3DRS_STENCILWRITEMASK] & 0xFF; d.stRef = rs[D3DRS_STENCILREF] & 0xFF;

    uint64_t ctx = FrameNumber() * 1000003ull + LastSubmitValue();       // el cmd se reutiliza entre frames y submits parciales: el contexto invalida la cache
    bool same = s_haveLast && cmd == s_lastCmd && ctx == s_lastCtx; const Dyn &o = s_last;
#define CHG(f) (!same || memcmp(&d.f, &o.f, sizeof d.f))
    if (CHG(vp)) vkCmdSetViewport(cmd, 0, 1, &d.vp);
    if (CHG(sc)) vkCmdSetScissor(cmd, 0, 1, &d.sc);
    if (CHG(bias)) vkCmdSetDepthBias(cmd, d.bias[0], 0.f, d.bias[1]);
    if (CHG(blendC)) vkCmdSetBlendConstants(cmd, d.blendC);
    if (CHG(cull)) vkCmdSetCullMode(cmd, (VkCullModeFlags)d.cull);
    if (CHG(front)) vkCmdSetFrontFace(cmd, (VkFrontFace)d.front);
    if (CHG(ztest)) vkCmdSetDepthTestEnable(cmd, d.ztest);
    if (CHG(zwrite)) vkCmdSetDepthWriteEnable(cmd, d.zwrite);
    if (CHG(zfunc)) vkCmdSetDepthCompareOp(cmd, (VkCompareOp)d.zfunc);
    if (CHG(stTest)) vkCmdSetStencilTestEnable(cmd, d.stTest);
    if (CHG(stOp)) {
        vkCmdSetStencilOp(cmd, VK_STENCIL_FACE_FRONT_BIT, (VkStencilOp)d.stOp[0][0], (VkStencilOp)d.stOp[0][1], (VkStencilOp)d.stOp[0][2], (VkCompareOp)d.stOp[0][3]);
        vkCmdSetStencilOp(cmd, VK_STENCIL_FACE_BACK_BIT, (VkStencilOp)d.stOp[1][0], (VkStencilOp)d.stOp[1][1], (VkStencilOp)d.stOp[1][2], (VkCompareOp)d.stOp[1][3]);
    }
    if (CHG(stCmpMask)) vkCmdSetStencilCompareMask(cmd, VK_STENCIL_FACE_FRONT_AND_BACK, d.stCmpMask);
    if (CHG(stWriteMask)) vkCmdSetStencilWriteMask(cmd, VK_STENCIL_FACE_FRONT_AND_BACK, d.stWriteMask);
    if (CHG(stRef)) vkCmdSetStencilReference(cmd, VK_STENCIL_FACE_FRONT_AND_BACK, d.stRef);
#undef CHG
    s_last = d; s_haveLast = true; s_lastCmd = cmd; s_lastCtx = ctx; m.dirty = false;
}

// ------------------------------------------------------------------------------------------------ samplers
// El VkSampler NO depende de SRGBTEXTURE (en Vulkan es una vista, §2.3): el parametro srgb se ignora para la clave (misma entrada de cache).
static VkSamplerAddressMode AddrMode(DWORD a, bool *border) {
    *border = false;
    switch (a) { case D3DTADDRESS_MIRROR: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT; case D3DTADDRESS_CLAMP: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case D3DTADDRESS_BORDER: *border = true; return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        case D3DTADDRESS_MIRRORONCE: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;       // MIRROR_CLAMP_TO_EDGE exige samplerMirrorClampToEdge (no esta en el perfil comun): aproximacion
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT; }
}
static VkBorderColor BorderPreset(DWORD c, bool *exact) {     // D3DCOLOR ARGB -> preset mas cercano (§2.4)
    float a = (c >> 24) / 255.f, r = ((c >> 16) & 255) / 255.f, g_ = ((c >> 8) & 255) / 255.f, b = (c & 255) / 255.f;
    const float P[3][4] = {{0, 0, 0, 0}, {0, 0, 0, 1}, {1, 1, 1, 1}}; const VkBorderColor B[3] = {VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK, VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK, VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE};
    int best = 0; float bd = 1e9f;
    for (int i = 0; i < 3; i++) { float dd = (r - P[i][0]) * (r - P[i][0]) + (g_ - P[i][1]) * (g_ - P[i][1]) + (b - P[i][2]) * (b - P[i][2]) + (a - P[i][3]) * (a - P[i][3]); if (dd < bd) { bd = dd; best = i; } }
    *exact = bd < 1e-6f; return B[best];
}
typedef std::array<uint32_t, 12> SKey;
static std::map<SKey, VkSampler> s_samplers; static std::set<uint32_t> s_nonPreset;

VkSampler StateGetSampler(uint32_t stage, bool vsStage, bool /*srgb*/) {
    StateMirror &m = State(); if (stage >= 256) stage -= 256;
    uint32_t idx = vsStage ? 16 + (stage > 3 ? 3 : stage) : (stage > 15 ? 15 : stage); const DWORD *S = m.samp[idx];
    bool bU, bV, bW; VkSamplerAddressMode au = AddrMode(S[D3DSAMP_ADDRESSU], &bU), av = AddrMode(S[D3DSAMP_ADDRESSV], &bV), aw = AddrMode(S[D3DSAMP_ADDRESSW], &bW);
    bool exact = true; VkBorderColor bc = BorderPreset(S[D3DSAMP_BORDERCOLOR], &exact);
    bool usesBorder = bU || bV || bW; if (!usesBorder) bc = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    DWORD mag = S[D3DSAMP_MAGFILTER], mn = S[D3DSAMP_MINFILTER], mp = S[D3DSAMP_MIPFILTER];
    bool aniso = (mag == D3DTEXF_ANISOTROPIC || mn == D3DTEXF_ANISOTROPIC) && g.caps.samplerAnisotropy;
    float maxA = (float)S[D3DSAMP_MAXANISOTROPY]; if (maxA < 1.f) maxA = 1.f; if (maxA > 16.f) maxA = 16.f; if (maxA > g.caps.maxAnisotropy) maxA = g.caps.maxAnisotropy; if (!aniso) maxA = 1.f;
    float minLod = (float)S[D3DSAMP_MAXMIPLEVEL];          // D3D: nivel mas detallado permitido (indice)
    bool noMip = (mp == D3DTEXF_NONE || mp == 0);
    SKey key = {au, av, aw, (uint32_t)bc, mag == D3DTEXF_POINT || mag == D3DTEXF_NONE ? 0u : 1u, mn == D3DTEXF_POINT || mn == D3DTEXF_NONE ? 0u : 1u,
                noMip ? 2u : (mp == D3DTEXF_POINT ? 0u : 1u), aniso ? (uint32_t)maxA : 0u, 0, 0, 0, 0}; memcpy(&key[8], &minLod, 4);
    if (usesBorder && !exact && s_nonPreset.insert(S[D3DSAMP_BORDERCOLOR]).second) v9b::S().border_nonpreset++;   // colores de borde no preset DISTINTOS vistos (aunque comparta VkSampler)
    auto it = s_samplers.find(key); if (it != s_samplers.end()) return it->second;
    // contadores de lo que NO podemos reproducir (§2.4): se cuentan al CREAR el sampler (no por draw)
    g9::Stats &st = v9b::S();

    DWORD lb = S[D3DSAMP_MIPMAPLODBIAS]; float lbf; memcpy(&lbf, &lb, 4); if (lb != 0 && lbf != 0.f) st.lodbias_ignored++;
    VkSamplerCreateInfo ci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    ci.magFilter = key[4] ? VK_FILTER_LINEAR : VK_FILTER_NEAREST; ci.minFilter = key[5] ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    ci.mipmapMode = (key[6] == 1u) ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    ci.addressModeU = au; ci.addressModeV = av; ci.addressModeW = aw; ci.mipLodBias = 0.f;            // perfil comun: sin lodBias
    ci.anisotropyEnable = aniso ? VK_TRUE : VK_FALSE; ci.maxAnisotropy = maxA; ci.compareEnable = VK_FALSE; ci.compareOp = VK_COMPARE_OP_ALWAYS;
    ci.minLod = noMip ? 0.f : minLod; ci.maxLod = noMip ? 0.f : VK_LOD_CLAMP_NONE; ci.borderColor = bc;   // sin mips: solo el nivel base
    VkSampler s = VK_NULL_HANDLE; if (vkCreateSampler(g.dev, &ci, nullptr, &s) != VK_SUCCESS) return g.nullSampler;
    s_samplers[key] = s; return s;
}
void StateShutdownSamplers() {              // lo llama PipelineShutdown (el que cierra el modulo de T06)
    for (auto &kv : s_samplers) vkDestroySampler(g.dev, kv.second, nullptr);
    s_samplers.clear(); s_nonPreset.clear(); s_haveLast = false; s_lastCmd = nullptr;
}
}  // namespace v9

namespace g9 {
void SetRS(D3DRENDERSTATETYPE s, DWORD v) { if ((unsigned)s < 256) { v9::StateMirror &m = v9::State(); if (m.rs[s] != v) { m.rs[s] = v; m.dirty = true; } } }
void SetSampler(DWORD s, D3DSAMPLERSTATETYPE t, DWORD v) { unsigned i = s >= 256 ? 16 + (s - 256) : s; if (i < 20 && (unsigned)t < 16) { v9::StateMirror &m = v9::State(); if (m.samp[i][t] != v) { m.samp[i][t] = v; m.dirty = true; } } }
void SetViewport(const D3DVIEWPORT9 *v) { if (v) { v9::State().vp = *v; v9::State().dirty = true; } }
void SetScissor(const RECT *r) { if (r) { v9::State().scissor = *r; v9::State().scissorSet = true; v9::State().dirty = true; } }
}
