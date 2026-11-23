// vk_pass.cpp [T07] -- superficies, render targets, passes con dynamic rendering PEREZOSO, clears con loadOp, StretchRect,
// GetRenderTargetData, UpdateSurface, ReadbackPNG/RGBA.
//
// MODELO
//  - El motor fija el target con g9::SetRenderTarget/SetDepthStencil. Eso NO abre nada: el pass se abre en el primer draw
//    (vk_draw llama a v9::PassEnsureOpen) o en un clear parcial. Cambiar de target cierra el pass abierto (PassFlush).
//  - Un Clear COMPLETO cuando no hay pass abierto se APLAZA ("pendiente") y el siguiente pass se abre con loadOp=CLEAR (tiler).
//    Si hay pass abierto, o el clear es con rects parciales, va como vkCmdClearAttachments dentro del pass.
//  - Un clear pendiente cuyo target cambia antes de dibujar se materializa como un pass solo de clear (semantica D3D9: el clear
//    ocurre "ya").
//  - Layouts: por subrecurso. Una superficie de textura usa Tex::layout[face*levels+level]; una propia usa Surf::layout.
//  - Barreras sync2 con mascaras generosas (ALL_COMMANDS): correctas; afinarlas es una optimizacion posterior.
//  - Sin feedback loops: muestrear la textura que es el target actual cierra el pass (PassTransitionForSample).
//
// EXTENSIONES FUERA DEL CONTRATO (declaradas aqui, NO en vk_internal.h; ver informe T07):
//  v9::PassSetBackbufferSize(w,h), v9::PassShutdown(), v9::PassSetDepthOnly(bool), v9::PassDebug()
#include "vk_internal.h"
#include <string.h>
#include <algorithm>

namespace v9 {
struct PassDebugCounters { uint32_t passes = 0, loadClear = 0, loadLoad = 0, loadDontCare = 0, clearAttachments = 0, deferredClears = 0, forcedFlushes = 0; };
void PassSetBackbufferSize(uint32_t w, uint32_t h);
void PassShutdown();
void PassSetDepthOnly(bool on);
PassDebugCounters &PassDebug();
}

namespace {
using namespace v9;
using g9::Surf; using g9::Tex;

// ------------------------------------------------------------------------------------------------ estado
Surf *s_rt = nullptr, *s_ds = nullptr;             // lo que fijo el motor
Surf *s_bbColor = nullptr, *s_bbDepth = nullptr;   // backbuffer (lazy)
uint32_t s_bbW = 1280, s_bbH = 720;
bool s_depthOnly = false;                          // extension: pass solo de depth aunque haya un RT (ver PassSetDepthOnly)

bool s_open = false; Surf *s_openRt = nullptr, *s_openDs = nullptr; VkCommandBuffer s_openCmd = VK_NULL_HANDLE;

struct Pending { bool color = false, depth = false, stencil = false; VkClearColorValue c{}; float z = 1.f; uint32_t st = 0; bool any() const { return color || depth || stencil; } };
Pending s_pend;
PassDebugCounters s_dbg;

// ------------------------------------------------------------------------------------------------ utilidades
bool HasStencil(VkFormat f) { return f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_D32_SFLOAT_S8_UINT || f == VK_FORMAT_D16_UNORM_S8_UINT; }
VkImageAspectFlags AspectOf(VkFormat f, bool depth) { return !depth ? VK_IMAGE_ASPECT_COLOR_BIT : (VK_IMAGE_ASPECT_DEPTH_BIT | (HasStencil(f) ? VK_IMAGE_ASPECT_STENCIL_BIT : 0)); }

// formato de render target de color D3D -> Vulkan (tabla local de T07: no depende de FormatInfo de T03)
VkFormat ColorRtFormat(D3DFORMAT f) {
    switch ((int)f) {
    case 21: case 22: return VK_FORMAT_B8G8R8A8_UNORM;                    // A8R8G8B8 / X8R8G8B8
    case 32: return VK_FORMAT_R8G8B8A8_UNORM;                             // A8B8G8R8
    case 23: return VK_FORMAT_R5G6B5_UNORM_PACK16;
    case 25: return VK_FORMAT_A1R5G5B5_UNORM_PACK16;
    case 26: return VK_FORMAT_A4R4G4B4_UNORM_PACK16;
    case 28: case 50: return VK_FORMAT_R8_UNORM;                          // A8 / L8
    case 35: return VK_FORMAT_A2R10G10B10_UNORM_PACK32;
    case 111: return VK_FORMAT_R16_SFLOAT; case 112: return VK_FORMAT_R16G16_SFLOAT; case 113: return VK_FORMAT_R16G16B16A16_SFLOAT;
    case 114: return VK_FORMAT_R32_SFLOAT; case 115: return VK_FORMAT_R32G32_SFLOAT; case 116: return VK_FORMAT_R32G32B32A32_SFLOAT;
    default: return VK_FORMAT_UNDEFINED;
    }
}
uint32_t BytesPP(VkFormat f) {
    switch (f) {
    case VK_FORMAT_R8_UNORM: return 1;
    case VK_FORMAT_R5G6B5_UNORM_PACK16: case VK_FORMAT_A1R5G5B5_UNORM_PACK16: case VK_FORMAT_A4R4G4B4_UNORM_PACK16: case VK_FORMAT_R16_SFLOAT: return 2;
    case VK_FORMAT_B8G8R8A8_UNORM: case VK_FORMAT_R8G8B8A8_UNORM: case VK_FORMAT_A2R10G10B10_UNORM_PACK32: case VK_FORMAT_R16G16_SFLOAT: case VK_FORMAT_R32_SFLOAT: return 4;
    case VK_FORMAT_R16G16B16A16_SFLOAT: case VK_FORMAT_R32G32_SFLOAT: return 8;
    case VK_FORMAT_R32G32B32A32_SFLOAT: return 16;
    default: return 0;
    }
}

VkImage ImageOf(const Surf *s) { return s->tex ? s->tex->image : s->image; }
uint32_t MipOf(const Surf *s) { return s->tex ? (uint32_t)std::max(0, s->level - (int)s->tex->firstLevel) : 0u; }
uint32_t LayerOf(const Surf *s) { return s->tex ? (uint32_t)s->face : 0u; }
VkImageLayout &LayoutRef(Surf *s) {
    if (!s->tex) return s->layout;
    Tex *t = s->tex; size_t need = (size_t)std::max(1u, t->layers) * std::max(1u, t->levels);
    if (t->layout.size() < need) t->layout.resize(need, VK_IMAGE_LAYOUT_UNDEFINED);
    size_t idx = (size_t)s->face * std::max(1u, t->levels) + (size_t)s->level; if (idx >= t->layout.size()) idx = 0;
    return t->layout[idx];
}

struct LayoutUse { VkPipelineStageFlags2 stage; VkAccessFlags2 access; };
LayoutUse UseOf(VkImageLayout l) {
    switch (l) {
    case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL: return {VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT};
    case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL: return {VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
    default: return {VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
    }
}
void ImageBarrier(VkCommandBuffer c, VkImage img, VkImageAspectFlags aspect, uint32_t mip, uint32_t nMip, uint32_t layer, uint32_t nLayer, VkImageLayout from, VkImageLayout to) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
    b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
    LayoutUse u = UseOf(to); b.dstStageMask = u.stage | VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; b.dstAccessMask = u.access;
    b.oldLayout = from; b.newLayout = to; b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img;
    b.subresourceRange = {aspect, mip, nMip, layer, nLayer};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
// Lleva la superficie al layout pedido (barrera sync2 solo si cambia). NO se llama con un pass abierto.
void ToLayout(VkCommandBuffer c, Surf *s, VkImageLayout to) {
    VkImageLayout &cur = LayoutRef(s); if (cur == to) return;
    ImageBarrier(c, ImageOf(s), s->aspect, MipOf(s), 1, LayerOf(s), 1, cur, to); cur = to;
}

// ------------------------------------------------------------------------------------------------ creacion de imagenes propias
bool CreateOwnImage(Surf *s, uint32_t w, uint32_t h, VkFormat fmt, bool depth) {
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = fmt; ici.extent = {w, h, 1}; ici.mipLevels = 1; ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ici.usage = (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;   // (LAZILY_ALLOCATED solo por lista blanca con evidencia: V9_TRANSIENT, no aqui)
    VmaAllocationInfo ai{}; if (vmaCreateImage(g.vma, &ici, &aci, &s->image, &s->alloc, &ai) != VK_SUCCESS) { V9_LOG("SurfCreate: vmaCreateImage %ux%u fmt=%d fallo", w, h, (int)fmt); return false; }
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = s->image; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = fmt; vi.subresourceRange = {s->aspect, 0, 1, 0, 1};
    if (vkCreateImageView(g.dev, &vi, nullptr, &s->view) != VK_SUCCESS) { vmaDestroyImage(g.vma, s->image, s->alloc); s->image = VK_NULL_HANDLE; return false; }
    v9b::Add(depth ? v9b::C_DEPTH : v9b::C_RT, (int64_t)ai.size, 1, depth ? "depth" : "rt");
    s->impl = (void *)(uintptr_t)ai.size;   // bytes contabilizados (para restar al liberar)
    return true;
}
void DestroyOwn(Surf *s) {
    int64_t bytes = (int64_t)(uintptr_t)s->impl;
    if (s->view) vkDestroyImageView(g.dev, s->view, nullptr);
    if (s->image) vmaDestroyImage(g.vma, s->image, s->alloc);
    if (bytes) v9b::Add(s->depth ? v9b::C_DEPTH : v9b::C_RT, -bytes, -1, "free");
}
Surf *EnsureBackbuffer(bool depth) {
    Surf *&slot = depth ? s_bbDepth : s_bbColor; if (slot) return slot;
    Surf *s = new Surf; s->w = s_bbW; s->h = s_bbH; s->depth = depth; s->backbuffer = true;
    s->vkFmt = depth ? g.depthFmt : g.colorFmt; s->d3dFmt = depth ? D3DFMT_D24S8 : D3DFMT_A8R8G8B8; s->aspect = AspectOf(s->vkFmt, depth);
    if (!CreateOwnImage(s, s->w, s->h, s->vkFmt, depth)) { delete s; return nullptr; }
    slot = s; return s;
}

// ------------------------------------------------------------------------------------------------ pass
// target efectivo: sin RT ni DS => backbuffer color; DS sin RT => solo depth.
void EffectiveTargets(Surf **rt, Surf **ds) {
    *ds = s_ds; *rt = s_rt;
    if (s_depthOnly && *ds) *rt = nullptr;
    else if (!*rt && !*ds) *rt = EnsureBackbuffer(false);
}
void EndPass() {
    if (!s_open) return;
    vkCmdEndRendering(s_openCmd); s_open = false; s_openRt = s_openDs = nullptr;
}
VkCommandBuffer OpenPass(PassFormat *out) {
    VkCommandBuffer cmd = FrameCmd();
    if (s_open && s_openCmd != cmd) { V9_LOG("PASS: el cmd buffer cambio con un pass abierto (falta PassFlush antes de FrameSubmitPartial); se descarta el estado"); s_open = false; }
    Surf *rt, *ds; EffectiveTargets(&rt, &ds);
    if (s_open && s_openRt == rt && s_openDs == ds) goto fill;
    if (s_open) { EndPass(); s_dbg.forcedFlushes++; }
    {
        VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}, da{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}, sa{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        uint32_t w = 0xFFFFFFFFu, h = 0xFFFFFFFFu; bool hasStencil = false;
        auto decide = [&](bool wasUndef, bool clear, VkAttachmentLoadOp *op) {
            if (clear) { *op = VK_ATTACHMENT_LOAD_OP_CLEAR; s_dbg.loadClear++; }
            else if (wasUndef) { *op = VK_ATTACHMENT_LOAD_OP_DONT_CARE; s_dbg.loadDontCare++; }   // contenido indefinido: no se lee
            else { *op = VK_ATTACHMENT_LOAD_OP_LOAD; s_dbg.loadLoad++; v9b::S().loads++; }
        };
        if (rt) {
            bool undef = LayoutRef(rt) == VK_IMAGE_LAYOUT_UNDEFINED; ToLayout(cmd, rt, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            ca.imageView = rt->view; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE; decide(undef, s_pend.color, &ca.loadOp);
            ca.clearValue.color = s_pend.c; w = std::min(w, rt->w); h = std::min(h, rt->h);
        }
        if (ds) {
            bool undef = LayoutRef(ds) == VK_IMAGE_LAYOUT_UNDEFINED; ToLayout(cmd, ds, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            da.imageView = ds->view; da.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL; da.storeOp = VK_ATTACHMENT_STORE_OP_STORE; decide(undef, s_pend.depth, &da.loadOp);
            da.clearValue.depthStencil = {s_pend.z, s_pend.st}; w = std::min(w, ds->w); h = std::min(h, ds->h);
            hasStencil = HasStencil(ds->vkFmt);
            if (hasStencil) {   // el stencil comparte imagen/layout con el depth, pero su loadOp es propio (no se cuenta dos veces)
                sa = da; sa.loadOp = s_pend.stencil ? VK_ATTACHMENT_LOAD_OP_CLEAR : (undef ? VK_ATTACHMENT_LOAD_OP_DONT_CARE : VK_ATTACHMENT_LOAD_OP_LOAD);
            }
        }
        VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
        if (w == 0xFFFFFFFFu) { w = s_bbW; h = s_bbH; }   // (inalcanzable: EffectiveTargets garantiza al menos un attachment)
        ri.renderArea = {{0, 0}, {w, h}}; ri.layerCount = 1;
        if (rt) { ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca; }
        if (ds) { ri.pDepthAttachment = &da; if (hasStencil) ri.pStencilAttachment = &sa; }
        vkCmdBeginRendering(cmd, &ri);
        s_open = true; s_openRt = rt; s_openDs = ds; s_openCmd = cmd; s_pend = Pending();
        v9b::S().passes++; s_dbg.passes++;
    }
fill:
    if (out) {
        out->color = s_openRt ? s_openRt->vkFmt : VK_FORMAT_UNDEFINED; out->depth = s_openDs ? s_openDs->vkFmt : VK_FORMAT_UNDEFINED;
        out->w = std::min(s_openRt ? s_openRt->w : ~0u, s_openDs ? s_openDs->w : ~0u); out->h = std::min(s_openRt ? s_openRt->h : ~0u, s_openDs ? s_openDs->h : ~0u);
        out->rtIsTexture = s_openRt && !s_openRt->backbuffer;
    }
    return cmd;
}

// ------------------------------------------------------------------------------------------------ lectura a CPU
struct HostBuf { VkBuffer b = VK_NULL_HANDLE; VmaAllocation a = nullptr; uint8_t *p = nullptr; };
bool MakeHostBuf(HostBuf *h, VkDeviceSize size) {
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = size; bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo info; if (vmaCreateBuffer(g.vma, &bci, &ai, &h->b, &h->a, &info) != VK_SUCCESS) return false; h->p = (uint8_t *)info.pMappedData; return true;
}
// Copia el subrecurso de `s` a un buffer host, espera la GPU. Devuelve false si el formato no se sabe leer.
bool ReadSurface(Surf *s, HostBuf *hb, uint32_t *bpp) {
    if (!s || s->depth) return false;
    *bpp = BytesPP(s->vkFmt); if (!*bpp) return false;
    if (!MakeHostBuf(hb, (VkDeviceSize)s->w * s->h * *bpp)) return false;
    PassFlush(); VkCommandBuffer c = FrameCmd();
    ToLayout(c, s, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, MipOf(s), LayerOf(s), 1}; bc.imageExtent = {s->w, s->h, 1};
    vkCmdCopyImageToBuffer(c, ImageOf(s), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, hb->b, 1, &bc);
    VkBufferMemoryBarrier2 mb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2}; mb.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT; mb.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    mb.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; mb.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT; mb.srcQueueFamilyIndex = mb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; mb.buffer = hb->b; mb.size = VK_WHOLE_SIZE;
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.bufferMemoryBarrierCount = 1; di.pBufferMemoryBarriers = &mb; vkCmdPipelineBarrier2(c, &di);
    uint64_t v = FrameSubmitPartial(); WaitTimeline(v);
    vmaInvalidateAllocation(g.vma, hb->a, 0, VK_WHOLE_SIZE); v9b::S().sync_readbacks++;
    return true;
}
void FreeHostBuf(HostBuf *h) { if (h->b) vmaDestroyBuffer(g.vma, h->b, h->a); *h = HostBuf(); }

// ------------------------------------------------------------------------------------------------ PNG sin zlib (deflate "stored")
uint32_t s_crcT[256]; bool s_crcInit = false;
uint32_t Crc(const uint8_t *p, size_t n, uint32_t c = 0) {
    if (!s_crcInit) { for (uint32_t i = 0; i < 256; i++) { uint32_t x = i; for (int k = 0; k < 8; k++) x = (x & 1) ? 0xEDB88320u ^ (x >> 1) : x >> 1; s_crcT[i] = x; } s_crcInit = true; }
    c = ~c; for (size_t i = 0; i < n; i++) c = s_crcT[(c ^ p[i]) & 255] ^ (c >> 8); return ~c;
}
void Put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 3; i >= 0; i--) o.push_back((uint8_t)(v >> (8 * i))); }
void Chunk(std::vector<uint8_t> &o, const char *t, const uint8_t *d, size_t n) {
    Put32(o, (uint32_t)n); size_t at = o.size(); o.insert(o.end(), t, t + 4); if (n) o.insert(o.end(), d, d + n); Put32(o, Crc(&o[at], n + 4));
}
bool WritePngRGBA(const char *path, const uint8_t *rgba, int w, int h) {
    std::vector<uint8_t> raw; raw.reserve((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4); }
    std::vector<uint8_t> z = {0x78, 0x01}; size_t pos = 0; uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    while (pos < raw.size() || raw.empty()) {
        size_t n = std::min<size_t>(65535, raw.size() - pos); bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(n & 255); z.push_back(n >> 8); z.push_back(~n & 255); z.push_back((~n >> 8) & 255);
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n; if (last) break;
    }
    Put32(z, (b << 16) | a);
    std::vector<uint8_t> o = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, ih; Put32(ih, w); Put32(ih, h); ih.insert(ih.end(), {8, 6, 0, 0, 0});
    Chunk(o, "IHDR", ih.data(), ih.size()); Chunk(o, "IDAT", z.data(), z.size()); Chunk(o, "IEND", nullptr, 0);
    FILE *f = fopen(path, "wb"); if (!f) return false; bool ok = fwrite(o.data(), 1, o.size(), f) == o.size(); fclose(f); return ok;
}

// ------------------------------------------------------------------------------------------------ blit / copy comunes
bool IsFullClear(const D3DRECT &r, uint32_t w, uint32_t h) { return r.x1 <= 0 && r.y1 <= 0 && r.x2 >= (LONG)w && r.y2 >= (LONG)h; }
void BlitSurf(Surf *src, const RECT *sr, Surf *dst, const RECT *dr, VkFilter filter, bool copyOnly, int dx, int dy) {
    PassFlush(); VkCommandBuffer c = FrameCmd();
    ToLayout(c, src, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL); ToLayout(c, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    int sx1 = 0, sy1 = 0, sx2 = (int)src->w, sy2 = (int)src->h; if (sr) { sx1 = sr->left; sy1 = sr->top; sx2 = sr->right; sy2 = sr->bottom; }
    sx1 = std::max(0, sx1); sy1 = std::max(0, sy1); sx2 = std::min((int)src->w, sx2); sy2 = std::min((int)src->h, sy2);
    VkImageAspectFlags asp = src->aspect;
    if (copyOnly) {   // UpdateSurface: copia 1:1 con destino (dx,dy)
        int w = sx2 - sx1, h = sy2 - sy1; w = std::min(w, (int)dst->w - dx); h = std::min(h, (int)dst->h - dy); if (w <= 0 || h <= 0) return;
        if (src->vkFmt == dst->vkFmt) {
            VkImageCopy cp{}; cp.srcSubresource = {asp, MipOf(src), LayerOf(src), 1}; cp.dstSubresource = {asp, MipOf(dst), LayerOf(dst), 1};
            cp.srcOffset = {sx1, sy1, 0}; cp.dstOffset = {dx, dy, 0}; cp.extent = {(uint32_t)w, (uint32_t)h, 1};
            vkCmdCopyImage(c, ImageOf(src), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ImageOf(dst), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &cp); return;
        }
        VkImageBlit bl{}; bl.srcSubresource = {asp, MipOf(src), LayerOf(src), 1}; bl.dstSubresource = {dst->aspect, MipOf(dst), LayerOf(dst), 1};
        bl.srcOffsets[0] = {sx1, sy1, 0}; bl.srcOffsets[1] = {sx1 + w, sy1 + h, 1}; bl.dstOffsets[0] = {dx, dy, 0}; bl.dstOffsets[1] = {dx + w, dy + h, 1};
        vkCmdBlitImage(c, ImageOf(src), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ImageOf(dst), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_NEAREST); return;
    }
    int dx1 = 0, dy1 = 0, dx2 = (int)dst->w, dy2 = (int)dst->h; if (dr) { dx1 = dr->left; dy1 = dr->top; dx2 = dr->right; dy2 = dr->bottom; }
    dx1 = std::max(0, dx1); dy1 = std::max(0, dy1); dx2 = std::min((int)dst->w, dx2); dy2 = std::min((int)dst->h, dy2);
    if (sx2 <= sx1 || sy2 <= sy1 || dx2 <= dx1 || dy2 <= dy1) return;
    if (src->depth) {   // blit de depth: solo mismo formato y NEAREST
        if (src->vkFmt != dst->vkFmt) { V9_LOG("StretchRect: depth con formatos distintos, ignorado"); return; }
        filter = VK_FILTER_NEAREST;
    }
    VkImageBlit bl{}; bl.srcSubresource = {asp, MipOf(src), LayerOf(src), 1}; bl.dstSubresource = {dst->aspect, MipOf(dst), LayerOf(dst), 1};
    bl.srcOffsets[0] = {sx1, sy1, 0}; bl.srcOffsets[1] = {sx2, sy2, 1}; bl.dstOffsets[0] = {dx1, dy1, 0}; bl.dstOffsets[1] = {dx2, dy2, 1};
    vkCmdBlitImage(c, ImageOf(src), VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ImageOf(dst), VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, filter);
}
}  // namespace

// ================================================================================================ v9::
namespace v9 {
VkCommandBuffer PassEnsureOpen(PassFormat *out) { return OpenPass(out); }

void PassFlush() {
    if (!s_open && s_pend.any()) { s_dbg.deferredClears++; OpenPass(nullptr); }   // clear pendiente cuyo target se va: se materializa
    EndPass();
}

void PassTransitionForSample(g9::Tex *t) {
    if (!t || !t->image) return;
    const uint32_t layers = std::max(1u, t->layers), levels = std::max(1u, t->levels);
    if (t->layout.size() < (size_t)layers * levels) t->layout.resize((size_t)layers * levels, VK_IMAGE_LAYOUT_UNDEFINED);
    const VkImageLayout want = t->isDepth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    bool need = false; for (VkImageLayout l : t->layout) if (l != want) { need = true; break; }
    if (!need) return;
    // una barrera de layout no puede ir dentro de un pass de dynamic rendering: se cierra (al seguir dibujando se reabre con LOAD)
    if (s_open || s_pend.any()) { s_dbg.forcedFlushes++; PassFlush(); }
    VkCommandBuffer c = FrameCmd(); const VkImageAspectFlags asp = AspectOf(t->vkFmt, t->isDepth);
    // subrecursos con el mismo layout viejo se agrupan en una barrera (caso habitual: toda la textura igual)
    for (uint32_t f = 0; f < layers; f++) for (uint32_t l = 0; l < levels; l++) {
        VkImageLayout &cur = t->layout[(size_t)f * levels + l]; if (cur == want) continue;
        int mip = (int)l - (int)t->firstLevel; if (mip < 0) { cur = want; continue; }
        ImageBarrier(c, t->image, asp, (uint32_t)mip, 1, f, 1, cur, want); cur = want;
    }
}

bool PassBackbufferForPresent(PresentSrc *out) {
    if (!s_bbColor) return false;
    PassFlush(); VkCommandBuffer c = FrameCmd();
    ToLayout(c, s_bbColor, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    out->image = s_bbColor->image; out->view = s_bbColor->view; out->fmt = s_bbColor->vkFmt; out->w = s_bbColor->w; out->h = s_bbColor->h; out->layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    return true;
}

// ---- extensiones (fuera del contrato; ver informe)
void PassSetBackbufferSize(uint32_t w, uint32_t h) {
    if ((s_bbColor || s_bbDepth) && (w != s_bbW || h != s_bbH)) { V9_LOG("PassSetBackbufferSize(%u,%u): el backbuffer ya existe con %ux%u; sin cambios", w, h, s_bbW, s_bbH); return; }
    s_bbW = w; s_bbH = h;
}
void PassSetDepthOnly(bool on) { PassFlush(); s_depthOnly = on; }
PassDebugCounters &PassDebug() { return s_dbg; }
void PassShutdown() {
    if (g.dev) WaitIdle();
    s_open = false; s_pend = Pending(); s_rt = s_ds = nullptr; s_depthOnly = false;
    for (Surf **sp : {&s_bbColor, &s_bbDepth}) if (*sp) { DestroyOwn(*sp); delete *sp; *sp = nullptr; }
}
}  // namespace v9

// ================================================================================================ g9::
namespace g9 {
Surf *SurfFromTex(Tex *t, int face, int level, UINT w, UINT h) {
    if (!t || !t->image) return nullptr;
    Surf *s = new Surf; s->tex = t; s->face = face; s->level = level; s->w = w; s->h = h; s->d3dFmt = t->d3dFmt; s->vkFmt = t->vkFmt; s->depth = t->isDepth;
    s->aspect = AspectOf(t->vkFmt, t->isDepth);
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = t->image; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = t->vkFmt;
    vi.subresourceRange = {s->aspect, MipOf(s), 1, LayerOf(s), 1};
    if (vkCreateImageView(g.dev, &vi, nullptr, &s->view) != VK_SUCCESS) { delete s; return nullptr; }
    LayoutRef(s);   // dimensiona Tex::layout
    return s;
}
Surf *SurfCreate(UINT w, UINT h, D3DFORMAT fmt, bool depth) {
    Surf *s = new Surf; s->w = w; s->h = h; s->d3dFmt = fmt; s->depth = depth;
    s->vkFmt = depth ? DepthFormatFor(fmt) : ColorRtFormat(fmt);
    if (s->vkFmt == VK_FORMAT_UNDEFINED) { V9_LOG("SurfCreate: D3DFORMAT %d sin equivalente de render target", (int)fmt); delete s; return nullptr; }
    s->aspect = AspectOf(s->vkFmt, depth);
    if (!CreateOwnImage(s, w, h, s->vkFmt, depth)) { delete s; return nullptr; }
    return s;
}
Surf *SurfBackbuffer(bool depth) { return EnsureBackbuffer(depth); }

void SetRenderTarget(DWORD i, Surf *s) {
    if (i != 0 || !s || s == s_rt) return;       // contrato: solo i==0; nullptr ignorado
    v9::PassFlush(); s_rt = s;
}
void SetDepthStencil(Surf *s) {
    if (s == s_ds) return;
    v9::PassFlush(); s_ds = s;
}

void Clear(DWORD n, const D3DRECT *rects, DWORD flags, D3DCOLOR col, float z, DWORD st) {
    Surf *rt, *ds; EffectiveTargets(&rt, &ds);
    bool doC = (flags & D3DCLEAR_TARGET) && rt, doD = (flags & D3DCLEAR_ZBUFFER) && ds, doS = (flags & D3DCLEAR_STENCIL) && ds && HasStencil(ds->vkFmt);
    if (!doC && !doD && !doS) return;
    VkClearColorValue cv; cv.float32[0] = ((col >> 16) & 255) / 255.f; cv.float32[1] = ((col >> 8) & 255) / 255.f; cv.float32[2] = (col & 255) / 255.f; cv.float32[3] = ((col >> 24) & 255) / 255.f;
    uint32_t w = 0xFFFFFFFFu, h = 0xFFFFFFFFu; if (rt) { w = std::min(w, rt->w); h = std::min(h, rt->h); } if (ds) { w = std::min(w, ds->w); h = std::min(h, ds->h); }
    bool full = (n == 0 || !rects); for (DWORD i = 0; !full && i < n; i++) if (IsFullClear(rects[i], w, h)) full = true;
    if (full && !s_open) {   // aplazado: el siguiente pass se abre con loadOp=CLEAR
        if (doC) { s_pend.color = true; s_pend.c = cv; }
        if (doD) { s_pend.depth = true; s_pend.z = z; }
        if (doS) { s_pend.stencil = true; s_pend.st = st; }
        return;
    }
    // dentro del pass: se abre (aplica lo pendiente) y se limpia con vkCmdClearAttachments
    PassFormat pf; VkCommandBuffer c = OpenPass(&pf);
    VkClearAttachment ca[2]; uint32_t na = 0;
    if (doC) { ca[na] = {}; ca[na].aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; ca[na].colorAttachment = 0; ca[na].clearValue.color = cv; na++; }
    if (doD || doS) { ca[na] = {}; ca[na].aspectMask = (doD ? VK_IMAGE_ASPECT_DEPTH_BIT : 0) | (doS ? VK_IMAGE_ASPECT_STENCIL_BIT : 0); ca[na].clearValue.depthStencil = {z, st}; na++; }
    VkClearRect cr[64]; uint32_t nr = 0;
    if (full) { cr[nr++] = {{{0, 0}, {w, h}}, 0, 1}; }
    else for (DWORD i = 0; i < n && nr < 64; i++) {
        int x1 = std::max<LONG>(0, rects[i].x1), y1 = std::max<LONG>(0, rects[i].y1), x2 = std::min<LONG>((LONG)w, rects[i].x2), y2 = std::min<LONG>((LONG)h, rects[i].y2);
        if (x2 <= x1 || y2 <= y1) continue; cr[nr++] = {{{x1, y1}, {(uint32_t)(x2 - x1), (uint32_t)(y2 - y1)}}, 0, 1};
    }
    if (nr && na) { vkCmdClearAttachments(c, na, ca, nr, cr); s_dbg.clearAttachments++; }
}

void StretchRect(Surf *src, const RECT *sr, Surf *dst, const RECT *dr, DWORD filter) {
    if (!src || !dst || src == dst) return;
    BlitSurf(src, sr, dst, dr, filter == D3DTEXF_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST, false, 0, 0);
}
void UpdateSurface(Surf *src, const RECT *sr, Surf *dst, const POINT *dp) {
    if (!src || !dst || src == dst) return;
    BlitSurf(src, sr, dst, nullptr, VK_FILTER_NEAREST, true, dp ? dp->x : 0, dp ? dp->y : 0);
}

bool GetRenderTargetData(Surf *rt, void *dst, UINT pitch) {
    if (!rt || !dst) return false;
    HostBuf hb; uint32_t bpp; if (!ReadSurface(rt, &hb, &bpp)) { FreeHostBuf(&hb); return false; }
    for (uint32_t y = 0; y < rt->h; y++) memcpy((uint8_t *)dst + (size_t)y * pitch, hb.p + (size_t)y * rt->w * bpp, (size_t)rt->w * bpp);
    FreeHostBuf(&hb); return true;
}
bool ReadbackRGBA(std::vector<uint8_t> &out, int *w, int *h) {
    Surf *bb = s_bbColor; if (!bb) return false;
    HostBuf hb; uint32_t bpp; if (!ReadSurface(bb, &hb, &bpp) || bpp != 4) { FreeHostBuf(&hb); return false; }
    out.resize((size_t)bb->w * bb->h * 4); const bool bgra = bb->vkFmt == VK_FORMAT_B8G8R8A8_UNORM;
    for (size_t i = 0; i < (size_t)bb->w * bb->h; i++) { const uint8_t *p = hb.p + i * 4; out[i * 4] = bgra ? p[2] : p[0]; out[i * 4 + 1] = p[1]; out[i * 4 + 2] = bgra ? p[0] : p[2]; out[i * 4 + 3] = p[3]; }
    if (w) *w = (int)bb->w; if (h) *h = (int)bb->h; FreeHostBuf(&hb); return true;
}
bool ReadbackPNG(const char *path, int *w, int *h) {
    std::vector<uint8_t> px; int ww = 0, hh = 0; if (!ReadbackRGBA(px, &ww, &hh)) return false;
    if (w) *w = ww; if (h) *h = hh; return WritePngRGBA(path, px.data(), ww, hh);
}

void Release(Surf *s) {
    if (!s || s->backbuffer) return;   // el backbuffer vive hasta PassShutdown
    if (s == s_rt || s == s_ds || s == s_openRt || s == s_openDs) { v9::PassFlush(); if (s == s_rt) s_rt = nullptr; if (s == s_ds) s_ds = nullptr; }
    DeferDestroy([s] {
        if (s->tex) { if (s->view) vkDestroyImageView(g.dev, s->view, nullptr); } else DestroyOwn(s);
        delete s;
    });
}
}  // namespace g9
