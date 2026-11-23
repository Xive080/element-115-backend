// vk_texture.cpp [T03 + T03b] -- texturas 2D / 3D / cubo: TexCreate, TexLock/TexUnlock, TexDirty, TexMaterialize, Release(Tex).
//
// Modelo (§2.3 del DISENO + decisiones 10, 11 y 13 de la integracion O1):
//  - Imagen optima en DEVICE_LOCAL (VMA). El VkImage solo contiene los niveles que se conservan tras V9_MAXTEX (como G9_MAXTEX del
//    GLES: se descartan niveles superiores de texturas 2D no-RT mientras max(w,h)>>skip > V9_MAXTEX (def. 512) y queden niveles).
//    Por eso NO hace falta minLod: el nivel 0 de la imagen Vulkan es el primer nivel D3D conservado (Tex::firstLevel).
//    Tex::layout se indexa con el nivel D3D: layout[face*levels + level].
//  - [T03b] DXT1/3/5 = CREACION PEREZOSA: TexCreate NO crea el VkImage (image=VK_NULL_HANDLE, vkFmt=UNDEFINED, bytes=0). TexLock da
//    memoria CPU del nivel (bytes DXT compactos) y TexUnlock la guarda. v9::TexMaterialize(t) crea la imagen cuando todos los
//    (cara,nivel) conservados se han desbloqueado una vez (lo hace TexUnlock solo) o, antes, en el primer uso (lo llama quien necesite la
//    imagen). Se consulta la cache T04 por cada (cara,nivel) con v9tc::HashLevel: si TODOS aciertan con el MISMO formato (ASTC_4x4 o
//    RGBA8 sin perdida) se usa ese; si alguno falla (o 3D, o formato no soportado) toda la textura va a RGBA8 decodificado en CPU
//    (TexConvertLevel) y se suma tex_fallback_bytes. Tras la materializacion no queda copia CPU. Un re-lock posterior consulta de nuevo la
//    cache para ese nivel; si el formato de la imagen es ASTC y falla, se recrea UNA vez en RGBA8 (los demas niveles quedan a cero: ya no
//    hay copia de sus bytes DXT; ver DISENO, T03b).
//  - Subidas agrupadas: la materializacion graba UNA barrera de entrada, una copia por textura (todas las regiones de un mismo buffer) y una
//    barrera de salida. El staging sale del anillo RING_UPLOAD (que ya suma Stats.upload_bytes) o, si no cabe en un sector, de un buffer VMA
//    (que suma upload_bytes RecordUpload/MatUpload). El cmd es FrameUploadCmd() (sin partir el pass) si TODOS los subrecursos estan en
//    UNDEFINED (nunca usados por FrameCmd); si no, PassFlush() + FrameCmd().
//  - TexLock de formatos que no son DXT: memoria de staging VMA (escritura directa, sin copia) -- vive entre Lock y Unlock, que pueden
//    cruzar frames, por eso NO sale del anillo. Texturas DYNAMIC conservan una copia CPU por nivel (DXT DYNAMIC: no perezosa, RGBA8).
//  - sRGB: la imagen lleva MUTABLE_FORMAT + lista {UNORM, SRGB}; view (UNORM) y viewSrgb se crean siempre que hay variante sRGB.
//  - Contabilidad: DEPTHSTENCIL (con o sin RENDERTARGET) = C_DEPTH; RENDERTARGET solo = C_RT; el resto = C_TEXTURE ([T03b] antes una
//    textura solo-DEPTHSTENCIL se contaba como C_TEXTURE).
#include "vk_internal.h"
#include "vk_texcache_fmt.h"
#include <string.h>
#include <algorithm>

namespace v9 {
void TexConvertLevel(D3DFORMAT fmt, const uint8_t *src, uint32_t srcRowPitch, uint32_t w, uint32_t h, uint32_t d, uint8_t *dst);   // vk_formats.cpp
uint64_t TexLevelBytes(const FmtInfo &f, uint32_t w, uint32_t h, uint32_t d);                                                    // vk_formats.cpp
bool TexCacheFormat(VkFormat fmt, VkFormat *srgb);                                                                               // vk_formats.cpp [T03b]
bool TexFormatHasTransferSrc(VkFormat f);                                                                                        // vk_formats.cpp [T03b]
uint64_t TexCacheLevelBytes(VkFormat fmt, uint32_t w, uint32_t h, uint32_t d);                                                   // vk_formats.cpp [T03b]
}
using namespace v9;

namespace {
struct Lk { uint8_t *ptr = nullptr; bool heap = false, readonly = false, active = false, dropped = false; VkBuffer buf = VK_NULL_HANDLE; VmaAllocation alloc = nullptr; uint32_t size = 0; };
struct TexImpl {
    FmtInfo fi;
    std::vector<std::vector<uint8_t>> *mem = nullptr;    // camino GLES-compatible (el motor es el dueno)
    std::vector<Lk> lk;                                  // [face*levels + level]
    std::vector<std::vector<uint8_t>> dyn;               // copia CPU (solo DYNAMIC) [face*levels + level]
    v9b::Cat cat = v9b::C_TEXTURE;
    // ---- [T03b] DXT perezosa
    bool lazy = false, materialized = false;
    std::vector<std::vector<uint8_t>> cpu;               // bytes DXT compactos por subrecurso (hasta materializar)
    std::vector<uint8_t> have;                           // el subrecurso se ha desbloqueado alguna vez con datos
    uint32_t pending = 0;                                // subrecursos conservados que aun no tienen datos
    bool viaCache = false;                               // la imagen actual viene de la cache (ASTC o RGBA8 sin perdida)
};
struct Stg { VkBuffer buf = VK_NULL_HANDLE; VmaAllocation alloc = nullptr; uint8_t *p = nullptr; uint32_t size = 0; };

bool StgAlloc(uint32_t size, Stg *s) {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size ? size : 4; bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo info; if (vmaCreateBuffer(g.vma, &bi, &ai, &s->buf, &s->alloc, &info) != VK_SUCCESS) return false;
    s->p = (uint8_t *)info.pMappedData; s->size = size; v9b::Add(v9b::C_STAGING, (int64_t)size, 1, "tex staging"); return true;
}
void StgFreeDeferred(VkBuffer b, VmaAllocation a, uint32_t size) {
    DeferDestroy([b, a, size] { vmaDestroyBuffer(g.vma, b, a); v9b::Add(v9b::C_STAGING, -(int64_t)size, -1, "tex staging"); });
}
inline uint32_t Mip(uint32_t v, uint32_t l) { return std::max(1u, v >> l); }
uint32_t MaxMips(uint32_t w, uint32_t h, uint32_t d) { uint32_t m = std::max(w, std::max(h, d)), n = 1; while (m > 1) { m >>= 1; n++; } return n; }

// Staging de UNA subida: anillo RING_UPLOAD si cabe (ya suma upload_bytes) o buffer VMA (suma el llamador). Una peticion hecha antes de
// un stall del anillo y aun no grabada quedaria solapada: grabar la copia justo despues de pedirla (FrameUploadCmd/FrameCmd se piden DESPUES).
struct Stage { VkBuffer buf = VK_NULL_HANDLE; uint32_t off = 0; uint8_t *p = nullptr; bool ring = false; VmaAllocation alloc = nullptr; uint32_t size = 0; };
bool StageGet(uint32_t size, Stage *s) {
    const uint32_t kRingMax = 8u << 20;                  // por encima, VMA directo (evita el aviso del anillo y un stall por una sola textura)
    if (size && size <= kRingMax) { RingAlloc a; if (RingAlloc_(RING_UPLOAD, size, 16, &a)) { s->buf = a.buffer; s->off = a.offset; s->p = a.ptr; s->ring = true; s->size = size; return true; } }
    Stg g2; if (!StgAlloc(size, &g2)) return false;
    s->buf = g2.buf; s->alloc = g2.alloc; s->p = g2.p; s->off = 0; s->ring = false; s->size = size; return true;
}
void StageDone(Stage &s) {                                // tras grabar la copia: el staging VMA se destruye diferido; el del anillo se recicla solo
    if (!s.ring) { vmaFlushAllocation(g.vma, s.alloc, 0, VK_WHOLE_SIZE); StgFreeDeferred(s.buf, s.alloc, s.size); v9b::S().upload_bytes += s.size; }
}
}  // namespace

// geometria D3D de un nivel: rowPitch y slicePitch en bytes del formato D3D de origen (DXT: por filas de bloques)
static void LevelGeom(const FmtInfo &fi, uint32_t w, uint32_t h, uint32_t *row, uint32_t *slice) {
    uint32_t bw = (w + fi.blockW - 1) / fi.blockW, bh = (h + fi.blockH - 1) / fi.blockH; *row = bw * fi.bytesPerBlock; *slice = *row * bh;
}

static const VkPipelineStageFlags2 kShaders = VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
static void Barrier(VkCommandBuffer c, VkImage img, VkImageAspectFlags asp, uint32_t mip, uint32_t nMip, uint32_t layer, uint32_t nLayer, VkImageLayout from, VkImageLayout to,
                    VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = s0; b.srcAccessMask = a0; b.dstStageMask = s1; b.dstAccessMask = a1; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {asp, mip, nMip, layer, nLayer};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}

// cmd donde grabar una subida a subrecursos con estos layouts: si TODOS estan en UNDEFINED, FrameCmd() no los ha usado en este submit => cmd de
// subidas (sin partir el pass abierto). Si no, hay que copiar en FrameCmd() tras PassFlush() (decision 13 de la integracion O1).
static VkCommandBuffer UploadCmdFor(bool allUndefined) {
    if (allUndefined) return FrameUploadCmd();
    PassFlush(); return FrameCmd();
}

// graba la copia staging -> nivel (face, level D3D) con barreras. `size` = bytes del staging en formato VULKAN.
static void RecordUpload(g9::Tex *t, int face, int level, VkBuffer buf, VkDeviceSize bufOff) {
    size_t li = (size_t)face * t->levels + level; uint32_t mip = level - t->firstLevel; VkImageLayout old = t->layout[li];
    VkCommandBuffer c = UploadCmdFor(old == VK_IMAGE_LAYOUT_UNDEFINED);
    Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, face, 1, old, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            old == VK_IMAGE_LAYOUT_UNDEFINED ? VK_PIPELINE_STAGE_2_NONE : kShaders, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkBufferImageCopy bc{}; bc.bufferOffset = bufOff; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, (uint32_t)face, 1};
    bc.imageExtent = {Mip(t->w, level), Mip(t->h, level), t->kind == 1 ? Mip(t->d, level) : 1};
    vkCmdCopyBufferToImage(c, buf, t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
    Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, face, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kShaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    t->layout[li] = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

// sube un nivel ya en formato VULKAN (bytes compactos) copiandolo a un staging nuevo (anillo o VMA)
static void UploadRaw(g9::Tex *t, int face, int level, const void *data, uint32_t bytes) {
    Stage s; if (!StageGet(bytes, &s)) { V9_LOG("TexUnlock: sin memoria de staging (%u B)", bytes); return; }
    memcpy(s.p, data, bytes); RecordUpload(t, face, level, s.buf, s.off); StageDone(s);
}

// sube un nivel desde bytes D3D (src, rowPitch D3D). Convierte si hace falta.
static void UploadLevel(g9::Tex *t, int face, int level, const uint8_t *src, uint32_t srcRowPitch) {
    TexImpl *I = (TexImpl *)t->impl; if (!t->image || level < (int)t->firstLevel || t->isRT || t->isDepth) return;
    uint32_t w = Mip(t->w, level), h = Mip(t->h, level), d = t->kind == 1 ? Mip(t->d, level) : 1;
    uint32_t vkBytes = (uint32_t)TexLevelBytes(I->fi, w, h, d); Stage s;
    if (!StageGet(vkBytes, &s)) { V9_LOG("TexUnlock: sin memoria de staging (%u B)", vkBytes); return; }
    if (I->fi.needsCpuConvert) { TexConvertLevel(t->d3dFmt, src, srcRowPitch, w, h, d, s.p); if (I->fi.compressed) v9b::S().tex_fallback_bytes += vkBytes; }
    else {   // mismo disposicion: copia respetando el pitch D3D (el de origen puede ser mayor que el compacto de Vulkan)
        uint32_t tight = w * I->fi.bytesPerBlock;
        if (srcRowPitch == tight) memcpy(s.p, src, vkBytes); else for (uint32_t r = 0; r < h * d; r++) memcpy(s.p + (size_t)r * tight, src + (size_t)r * srcRowPitch, tight);
    }
    RecordUpload(t, face, level, s.buf, s.off); StageDone(s);
}

// crea image + vistas (UNORM y SRGB si hay) con el formato dado. Rellena t->image/alloc/view/viewSrgb/vkFmt. false si falla (sin recursos a medias).
static bool MakeImage(g9::Tex *t, VkFormat vk, VkFormat srgb, VkComponentMapping sw, bool rt, bool ds) {
    uint32_t skip = t->firstLevel, iw = Mip(t->w, skip), ih = Mip(t->h, skip), id = t->kind == 1 ? Mip(t->d, skip) : 1;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; VkFormat list[2] = {vk, srgb};
    VkImageFormatListCreateInfo fl{VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO}; fl.viewFormatCount = 2; fl.pViewFormats = list;
    ci.imageType = t->kind == 1 ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D; ci.format = vk; ci.extent = {iw, ih, id}; ci.mipLevels = t->vkLevels; ci.arrayLayers = t->layers;
    ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_OPTIMAL; ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; if (TexFormatHasTransferSrc(vk)) ci.usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    if (ds) ci.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT; else if (rt) ci.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (t->kind == 2) ci.flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    if (srgb != VK_FORMAT_UNDEFINED) { ci.flags |= VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT; ci.pNext = &fl; }
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; if (rt || ds) ai.flags = VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT;
    if (vmaCreateImage(g.vma, &ci, &ai, &t->image, &t->alloc, nullptr) != VK_SUCCESS) { t->image = VK_NULL_HANDLE; t->alloc = nullptr; return false; }
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = t->image; vi.format = vk; vi.components = sw;
    vi.viewType = t->kind == 1 ? VK_IMAGE_VIEW_TYPE_3D : (t->kind == 2 ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D);
    vi.subresourceRange = {ds ? (VkImageAspectFlags)VK_IMAGE_ASPECT_DEPTH_BIT : (VkImageAspectFlags)VK_IMAGE_ASPECT_COLOR_BIT, 0, t->vkLevels, 0, t->layers};
    V9_CHECK(vkCreateImageView(g.dev, &vi, nullptr, &t->view));
    if (srgb != VK_FORMAT_UNDEFINED) { vi.format = srgb; V9_CHECK(vkCreateImageView(g.dev, &vi, nullptr, &t->viewSrgb)); }
    t->vkFmt = vk; return true;
}

// destruye (diferido) image+vistas actuales y los deja a null
static void DropImage(g9::Tex *t) {
    VkImage im = t->image; VmaAllocation al = t->alloc; VkImageView v0 = t->view, v1 = t->viewSrgb;
    t->image = VK_NULL_HANDLE; t->alloc = nullptr; t->view = t->viewSrgb = VK_NULL_HANDLE;
    DeferDestroy([=] { if (v0) vkDestroyImageView(g.dev, v0, nullptr); if (v1) vkDestroyImageView(g.dev, v1, nullptr); if (im) vmaDestroyImage(g.vma, im, al); });
}

// ------------------------------------------------------------------------------------------------ materializacion (DXT perezosa)
// Crea el VkImage de una DXT y sube TODOS los niveles conservados en una sola tanda. forceRgba: no consultar la cache.
// OLA 18: degradar en vez de morir. Si el total vivo pasa del 80 % de V9_MAX_MB, la textura 2D que se materializa ahora pierde su mip
// mayor (dos por encima del 92 %): un cuarto (o un dieciseisavo) de memoria. Antes la primera que no cabia abortaba (Kino sin tex.pkg:
// 880 MB de texturas RGBA8 contra un tope de 1024). Solo afecta a texturas nuevas; el resto del juego sigue igual. El tope sigue siendo duro.
static uint32_t BudgetExtraSkip(const g9::Tex *t) {
    const uint64_t cap = v9b::Cfg().maxBytes; if (!cap || t->kind != 0 || t->vkLevels <= 1) return 0;
    const uint64_t tot = v9b::S().bytes_total; uint32_t e = tot > cap / 100 * 92 ? 2 : tot > cap / 100 * 80 ? 1 : 0;
    if (e > t->vkLevels - 1) e = t->vkLevels - 1;
    if (e) { static uint32_t n; if (n++ % 200 == 0) V9_LOG("presupuesto al %llu %% de V9_MAX_MB: texturas nuevas sin %u mip(s) mayor(es) (%u veces)", (unsigned long long)(tot * 100 / cap), e, n); }
    return e;
}
static bool Materialize(g9::Tex *t, TexImpl *I, bool forceRgba) {
    if (!forceRgba && !I->materialized && !t->image) if (const uint32_t e = BudgetExtraSkip(t)) { t->firstLevel += e; t->vkLevels -= e; }   // solo la primera vez (sin imagen aun)
    const uint32_t first = t->firstLevel;
    struct Sub { int face, level; uint32_t w, h, d, row, dxtBytes; const uint8_t *src; TexCacheHit hit; uint64_t outBytes; };
    std::vector<Sub> subs; bool allHit = !forceRgba && t->kind != 1; VkFormat common = VK_FORMAT_UNDEFINED, commonSrgb = VK_FORMAT_UNDEFINED;
    for (uint32_t f = 0; f < t->layers; f++) for (uint32_t l = first; l < t->levels; l++) {
        Sub s; s.face = (int)f; s.level = (int)l; s.w = Mip(t->w, l); s.h = Mip(t->h, l); s.d = t->kind == 1 ? Mip(t->d, l) : 1; LevelGeom(I->fi, s.w, s.h, &s.row, &s.dxtBytes); s.dxtBytes *= s.d;
        size_t li = (size_t)f * t->levels + l; s.src = (I->have[li] && I->cpu[li].size() >= s.dxtBytes) ? I->cpu[li].data() : nullptr; s.outBytes = 0;
        { static const char *rd = getenv("V9_TEXREC"); static uint32_t nid = 0; if (rd && *rd && s.src && t->kind != 1) { if (f == 0 && l == first) ++nid; TexCacheRecord(s.src, s.dxtBytes, t->d3dFmt, s.w, s.h, nid, (uint32_t)li); } }
        if (allHit) {
            if (!s.src) allHit = false;
            else if (!TexCacheLookup(v9tc::HashLevel(s.src, s.dxtBytes), t->d3dFmt, s.w, s.h, &s.hit) || s.hit.size != TexCacheLevelBytes(s.hit.fmt, s.w, s.h, 1)) allHit = false;
            else if (common == VK_FORMAT_UNDEFINED) { common = s.hit.fmt; if (!TexCacheFormat(common, &commonSrgb)) allHit = false; }
            else if (common != s.hit.fmt) allHit = false;
        }
        subs.push_back(s);
    }
    VkFormat vk = allHit ? common : VK_FORMAT_R8G8B8A8_UNORM, srgb = allHit ? commonSrgb : VK_FORMAT_R8G8B8A8_SRGB; uint64_t total = 0;
    for (Sub &s : subs) { s.outBytes = allHit ? s.hit.size : (uint64_t)s.w * s.h * s.d * 4; total += s.outBytes; }
    if (v9b::WouldReject(v9b::C_TEXTURE, (int64_t)total)) { V9_LOG("TexMaterialize: textura de %llu B rechazada por el tope por recurso", (unsigned long long)total); return false; }
    if (!MakeImage(t, vk, srgb, {VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY}, false, false)) {
        V9_LOG("TexMaterialize: vmaCreateImage fallo (%ux%u fmt %d vk %d)", t->w, t->h, (int)t->d3dFmt, (int)vk); return false;
    }
    // staging: UNA peticion con todos los niveles empaquetados (offsets multiplo de 16 en ASTC, de 4 en RGBA8: validos como bufferOffset)
    std::vector<uint64_t> offs(subs.size()); uint64_t cursor = 0; for (size_t i = 0; i < subs.size(); i++) { offs[i] = cursor; cursor += subs[i].outBytes; }
    std::vector<Stage> stg; Stage whole; bool one = cursor <= 0xFFFFFFFFull && StageGet((uint32_t)cursor, &whole);
    std::vector<VkBufferImageCopy> regs; std::vector<VkBuffer> regBuf;
    std::vector<uint8_t> zero;
    for (size_t i = 0; i < subs.size(); i++) {
        Sub &s = subs[i]; uint8_t *dst; VkDeviceSize bo; VkBuffer bf;
        if (one) { dst = whole.p + offs[i]; bo = whole.off + offs[i]; bf = whole.buf; }
        else { Stage st; if (!StageGet((uint32_t)s.outBytes, &st)) { V9_LOG("TexMaterialize: sin staging (%llu B)", (unsigned long long)s.outBytes); dst = nullptr; bo = 0; bf = VK_NULL_HANDLE; } else { stg.push_back(st); dst = st.p; bo = st.off; bf = st.buf; } }
        if (!dst) continue;
        if (allHit) memcpy(dst, s.hit.data, s.hit.size);
        else if (s.src) TexConvertLevel(t->d3dFmt, s.src, s.row, s.w, s.h, s.d, dst);
        else memset(dst, 0, s.outBytes);
        VkBufferImageCopy bc{}; bc.bufferOffset = bo; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, (uint32_t)(s.level - first), (uint32_t)s.face, 1}; bc.imageExtent = {s.w, s.h, s.d};
        regs.push_back(bc); regBuf.push_back(bf);
    }
    bool allUndef = true; for (VkImageLayout l : t->layout) if (l != VK_IMAGE_LAYOUT_UNDEFINED) allUndef = false;
    VkCommandBuffer c = UploadCmdFor(allUndef);   // DESPUES de pedir el staging: un stall del anillo envia el cmd de subidas anterior
    Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, 0, t->vkLevels, 0, t->layers, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    for (size_t i = 0; i < regs.size();) {   // una llamada por buffer distinto (con el anillo: una sola con todas las regiones)
        size_t j = i; while (j < regs.size() && regBuf[j] == regBuf[i]) j++;
        vkCmdCopyBufferToImage(c, regBuf[i], t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, (uint32_t)(j - i), &regs[i]); i = j;
    }
    Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, 0, t->vkLevels, 0, t->layers, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, kShaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    for (VkImageLayout &l : t->layout) l = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    if (one) StageDone(whole); for (Stage &st : stg) StageDone(st);
    t->bytes = total; v9b::Add(v9b::C_TEXTURE, (int64_t)total, 0, "tex dxt");   // n_texture ya se conto en TexCreate
    if (!allHit) v9b::S().tex_fallback_bytes += total;
    I->viaCache = allHit; I->materialized = true;
    for (size_t k = 0; k < I->cpu.size(); k++) if (!I->lk[k].active) std::vector<uint8_t>().swap(I->cpu[k]);   // un lock activo conserva su vector hasta TexUnlock
    return true;
}

// subrecurso de una DXT YA materializada que el motor ha reescrito (re-lock/TexDirty): cache -> RGBA8 -> recrear en RGBA8
static void RelockUpdate(g9::Tex *t, TexImpl *I, int face, int level, const uint8_t *data, uint32_t row) {
    if (!t->image || level < (int)t->firstLevel) return;
    uint32_t w = Mip(t->w, level), h = Mip(t->h, level), d = t->kind == 1 ? Mip(t->d, level) : 1, rr, slice; LevelGeom(I->fi, w, h, &rr, &slice); slice *= d;
    TexCacheHit hit;
    if (t->kind != 1 && I->viaCache && TexCacheLookup(v9tc::HashLevel(data, slice), t->d3dFmt, w, h, &hit) && hit.fmt == t->vkFmt && hit.size == TexCacheLevelBytes(hit.fmt, w, h, 1)) { UploadRaw(t, face, level, hit.data, (uint32_t)hit.size); return; }
    if (t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM) { UploadLevel(t, face, level, data, row); return; }          // imagen RGBA8: se decodifica el nivel
    // imagen ASTC y el nivel nuevo no esta en la cache: se recrea UNA vez en RGBA8; los demas niveles ya no tienen copia DXT => cero
    V9_LOG("TexMaterialize: relock de DXT en ASTC sin acierto de cache (%dx%d nivel %d): se recrea en RGBA8; los demas niveles quedan a cero", (int)t->w, (int)t->h, level);
    size_t li = (size_t)face * t->levels + level; std::vector<uint8_t> keep(data, data + slice);
    int64_t old = (int64_t)t->bytes; DropImage(t); v9b::Add(v9b::C_TEXTURE, -old, 0, "tex dxt"); t->bytes = 0; t->vkFmt = VK_FORMAT_UNDEFINED;
    I->materialized = false; I->viaCache = false; std::fill(I->have.begin(), I->have.end(), 0); I->cpu.assign(I->cpu.size(), std::vector<uint8_t>());
    I->cpu[li] = std::move(keep); I->have[li] = 1; I->pending = 0;
    for (VkImageLayout &l : t->layout) l = VK_IMAGE_LAYOUT_UNDEFINED;
    Materialize(t, I, true);
}

// guarda los bytes DXT compactos de un subrecurso (TexUnlock/TexDirty) de una textura perezosa aun sin imagen
static void LazyStore(TexImpl *I, size_t li) { if (!I->have[li]) { I->have[li] = 1; if (I->pending) I->pending--; } }
static bool LazyActiveLocks(TexImpl *I) { for (Lk &k : I->lk) if (k.active) return true; return false; }

namespace v9 {
bool TexMaterialize(g9::Tex *t) {
    if (!t || !t->impl) return false; TexImpl *I = (TexImpl *)t->impl;
    if (!I->lazy) return t->image != VK_NULL_HANDLE;
    if (I->materialized) return t->image != VK_NULL_HANDLE;
    return Materialize(t, I, false);
}
}

namespace v9 { bool MemPressure(); }   // OLA 18: vk_texcache.cpp (presion de memguard)
namespace g9 {

Tex *TexCreate(int kind, UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT fmt, std::vector<std::vector<uint8_t>> *mem) {
    FmtInfo fi = FormatInfo(fmt);
    if (!fi.supported) { V9_LOG("TexCreate: formato D3D %d no soportado", (int)fmt); return nullptr; }
    if (kind == 2) d = 1; if (kind == 0) d = 1; if (!w) w = 1; if (!h) h = 1; if (!d) d = 1;
    bool rt = (usage & D3DUSAGE_RENDERTARGET) != 0, ds = (usage & D3DUSAGE_DEPTHSTENCIL) != 0 || fi.depth;
    if (fi.depth && !(usage & D3DUSAGE_DEPTHSTENCIL)) usage |= D3DUSAGE_DEPTHSTENCIL;
    uint32_t maxM = MaxMips(w, h, kind == 1 ? d : 1); if (!levels || levels > maxM) levels = maxM;
    if (rt || ds) levels = 1;
    Tex *t = new Tex; TexImpl *I = new TexImpl; t->impl = I; I->fi = fi; I->mem = mem;
    t->kind = kind; t->w = w; t->h = h; t->d = d; t->levels = levels; t->usage = usage; t->d3dFmt = fmt; t->vkFmt = fi.vk; t->isRT = rt; t->isDepth = ds;
    t->dynamic = (usage & D3DUSAGE_DYNAMIC) != 0; t->layers = kind == 2 ? 6 : 1;
    I->cat = ds ? v9b::C_DEPTH : (rt ? v9b::C_RT : v9b::C_TEXTURE);      // [T03b] solo-DEPTHSTENCIL = C_DEPTH (antes C_TEXTURE)
    // mip-drop (V9_MAXTEX, defecto 512; igual que G9_MAXTEX del GLES: solo 2D, sin RT/depth)
    unsigned skip = 0;
    if (kind == 0 && !rt && !ds) {
        const char *e = getenv("V9_MAXTEX"); unsigned maxdim = e ? (unsigned)atoi(e) : 512;
        if (maxdim > 128 && v9::MemPressure()) maxdim >>= 1;   // OLA 18: presion de memoria (memguard): las texturas NUEVAS pierden un mip en vez de morir
        if (maxdim) while (std::max(w, h) >> skip > maxdim && skip + 1 < levels) skip++;
    }
    t->firstLevel = skip; t->vkLevels = levels - skip;
    t->layout.assign((size_t)t->layers * levels, VK_IMAGE_LAYOUT_UNDEFINED); I->lk.resize((size_t)t->layers * levels);
    if (t->dynamic) I->dyn.resize((size_t)t->layers * levels);
    if (fi.compressed && !t->dynamic && !rt && !ds) {   // [T03b] DXT perezosa: sin imagen hasta TexMaterialize
        I->lazy = true; t->vkFmt = VK_FORMAT_UNDEFINED; t->image = VK_NULL_HANDLE; t->bytes = 0;
        I->cpu.resize((size_t)t->layers * levels); I->have.assign((size_t)t->layers * levels, 0); I->pending = t->layers * (levels - skip);
        v9b::Add(v9b::C_TEXTURE, 0, 1, "tex dxt (perezosa)");
        if (mem) for (uint32_t f = 0; f < t->layers; f++) for (uint32_t l = skip; l < levels; l++) TexDirty(t, (int)f, (int)l);
        return t;
    }
    // bytes contabilizados = tamano NATIVO del formato Vulkan usado (todos los niveles conservados x caras)
    uint64_t bytes = 0; for (uint32_t l = skip; l < levels; l++) bytes += TexLevelBytes(fi, Mip(w, l), Mip(h, l), kind == 1 ? Mip(d, l) : 1);
    bytes *= t->layers;
    if (v9b::WouldReject(I->cat, (int64_t)bytes)) { V9_LOG("TexCreate: %llu B rechazado por el tope por recurso", (unsigned long long)bytes); delete I; delete t; return nullptr; }
    if (!MakeImage(t, fi.vk, fi.vkSrgb, fi.swizzle, rt, ds)) { V9_LOG("TexCreate: vmaCreateImage fallo (%ux%ux%u fmt %d)", w, h, d, (int)fmt); delete I; delete t; return nullptr; }
    t->bytes = bytes; v9b::Add(I->cat, (int64_t)bytes, 1, "tex");
    if (mem && !rt && !ds) {   // camino GLES-compatible: subir lo que ya trae el motor
        for (uint32_t f = 0; f < t->layers; f++) for (uint32_t l = skip; l < levels; l++) TexDirty(t, (int)f, (int)l);
    }
    return t;
}

void TexDirty(Tex *t, int face, int level) {
    if (!t || !t->impl) return; TexImpl *I = (TexImpl *)t->impl; if (!I->mem || t->isRT || t->isDepth) return;
    size_t idx = (size_t)(t->kind == 2 ? face * t->levels + level : level); if (idx >= I->mem->size()) return;
    const std::vector<uint8_t> &m = (*I->mem)[idx]; uint32_t row, slice; LevelGeom(I->fi, Mip(t->w, level), Mip(t->h, level), &row, &slice);
    if (m.size() < (size_t)slice * (t->kind == 1 ? Mip(t->d, level) : 1)) return;
    if (I->lazy) {
        if (level < (int)t->firstLevel) return;
        size_t li = (size_t)face * t->levels + level; uint32_t bytes = slice * (t->kind == 1 ? Mip(t->d, level) : 1);
        if (!I->materialized) { I->cpu[li].assign(m.begin(), m.begin() + bytes); LazyStore(I, li); if (I->pending == 0 && !LazyActiveLocks(I)) Materialize(t, I, false); }
        else RelockUpdate(t, I, face, level, m.data(), row);
        return;
    }
    UploadLevel(t, face, level, m.data(), row);
}

void *TexLock(Tex *t, int face, int level, UINT *rowPitch, UINT *slicePitch, DWORD flags) {
    if (!t || !t->impl) return nullptr; TexImpl *I = (TexImpl *)t->impl;
    if (t->isRT || t->isDepth || face < 0 || (uint32_t)face >= t->layers || level < 0 || (uint32_t)level >= t->levels) return nullptr;
    size_t li = (size_t)face * t->levels + level; Lk &k = I->lk[li]; if (k.active) { V9_LOG("TexLock: nivel ya bloqueado"); return nullptr; }
    uint32_t w = Mip(t->w, level), h = Mip(t->h, level), d = t->kind == 1 ? Mip(t->d, level) : 1, row, slice; LevelGeom(I->fi, w, h, &row, &slice);
    if (rowPitch) *rowPitch = row; if (slicePitch) *slicePitch = slice;
    uint32_t size = slice * d; k = Lk(); k.active = true; k.size = size; k.readonly = (flags & D3DLOCK_READONLY) != 0;
    if (k.readonly) v9b::S().readonly_locks++;
    if (level < (int)t->firstLevel) { k.dropped = true; k.heap = true; k.ptr = (uint8_t *)calloc(1, size); return k.ptr; }   // nivel descartado por V9_MAXTEX
    if (I->lazy) {
        if (!I->materialized) { auto &v = I->cpu[li]; if (v.size() != size) v.assign(size, 0); k.ptr = v.data(); return k.ptr; }   // memoria CPU del nivel
        k.heap = true; k.ptr = (uint8_t *)calloc(1, size); return k.ptr;                                                          // ya en GPU: bloque temporal
    }
    if (t->dynamic) { auto &v = I->dyn[li]; if (v.size() != size) v.assign(size, 0); k.ptr = v.data(); return k.ptr; }          // copia CPU persistente
    if (I->fi.needsCpuConvert) { k.heap = true; k.ptr = (uint8_t *)calloc(1, size); return k.ptr; }
    // OLA 15F: D3D9 devuelve el contenido actual del nivel salvo con D3DLOCK_DISCARD. Si el nivel ya tiene datos en la GPU (layout != UNDEFINED)
    // se copia imagen -> staging y se espera a la GPU (lectura SINCRONA: cuenta en sync_readbacks). V9_LOCKREAD=0 vuelve al staging a cero.
    static const bool lockRead = !(getenv("V9_LOCKREAD") && !atoi(getenv("V9_LOCKREAD")));
    const VkImageLayout cur = t->image ? t->layout[li] : VK_IMAGE_LAYOUT_UNDEFINED;
    if (lockRead && !(flags & D3DLOCK_DISCARD) && cur != VK_IMAGE_LAYOUT_UNDEFINED) {
        VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size ? size : 4; bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
        VmaAllocationInfo info; VkBuffer b; VmaAllocation a;
        if (vmaCreateBuffer(g.vma, &bi, &ai, &b, &a, &info) == VK_SUCCESS) {
            v9b::Add(v9b::C_STAGING, (int64_t)size, 1, "tex staging");
            const uint32_t mip = level - t->firstLevel; PassFlush(); VkCommandBuffer c = FrameCmd();
            Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, face, 1, cur, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    kShaders | VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
            VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, (uint32_t)face, 1}; bc.imageExtent = {w, h, d};
            vkCmdCopyImageToBuffer(c, t->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b, 1, &bc);
            Barrier(c, t->image, VK_IMAGE_ASPECT_COLOR_BIT, mip, 1, face, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_PIPELINE_STAGE_2_COPY_BIT, 0, kShaders, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
            t->layout[li] = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            VkBufferMemoryBarrier2 mb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2}; mb.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT; mb.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            mb.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; mb.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT; mb.srcQueueFamilyIndex = mb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; mb.buffer = b; mb.size = VK_WHOLE_SIZE;
            VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.bufferMemoryBarrierCount = 1; di.pBufferMemoryBarriers = &mb; vkCmdPipelineBarrier2(c, &di);
            WaitTimeline(FrameSubmitPartial()); vmaInvalidateAllocation(g.vma, a, 0, VK_WHOLE_SIZE); v9b::S().sync_readbacks++;
            k.buf = b; k.alloc = a; k.ptr = (uint8_t *)info.pMappedData; return k.ptr;
        }
    }
    Stg s; if (!StgAlloc(size, &s)) return nullptr;   // el dato D3D coincide con Vulkan (pitch compacto): el motor escribe directo en el staging
    k.buf = s.buf; k.alloc = s.alloc; k.ptr = s.p; if (k.readonly) memset(k.ptr, 0, size);
    return k.ptr;
}

void TexUnlock(Tex *t, int face, int level) {
    if (!t || !t->impl) return; TexImpl *I = (TexImpl *)t->impl; if (face < 0 || level < 0 || (uint32_t)face >= t->layers || (uint32_t)level >= t->levels) return;
    size_t li = (size_t)face * t->levels + level; Lk k = I->lk[li]; if (!k.active) return; I->lk[li] = Lk();
    uint32_t w = Mip(t->w, level), h = Mip(t->h, level), row, slice; LevelGeom(I->fi, w, h, &row, &slice);
    if (k.dropped) { free(k.ptr); return; }
    if (I->lazy) {
        if (!I->materialized) {
            if (!k.readonly) { LazyStore(I, li); if (I->pending == 0 && !LazyActiveLocks(I)) Materialize(t, I, false); }
            return;                                         // los bytes siguen en I->cpu[li] hasta materializar
        }
        if (!k.readonly) RelockUpdate(t, I, face, level, k.ptr, row);
        if (k.heap) free(k.ptr); else std::vector<uint8_t>().swap(I->cpu[li]);   // el lock se abrio antes de materializar: el vector sigue en I->cpu
        return;
    }
    if (k.readonly) { if (k.heap) free(k.ptr); if (k.buf) StgFreeDeferred(k.buf, k.alloc, k.size); return; }   // solo lectura: nada que subir
    if (k.buf) {   // el motor escribio directo en el staging: ya esta en el formato Vulkan
        vmaFlushAllocation(g.vma, k.alloc, 0, VK_WHOLE_SIZE); RecordUpload(t, face, level, k.buf, 0); v9b::S().upload_bytes += k.size; StgFreeDeferred(k.buf, k.alloc, k.size); return;
    }
    UploadLevel(t, face, level, k.ptr, row);   // DYNAMIC (copia persistente) o conversion CPU (heap)
    if (k.heap) free(k.ptr);
}

void Release(Tex *t) {
    if (!t) return; TexImpl *I = (TexImpl *)t->impl;
    for (Lk &k : I->lk) { if (k.active) { if (k.heap) free(k.ptr); if (k.buf) StgFreeDeferred(k.buf, k.alloc, k.size); } }
    VkImage im = t->image; VmaAllocation al = t->alloc; VkImageView v0 = t->view, v1 = t->viewSrgb; uint64_t bytes = t->bytes; v9b::Cat cat = I->cat;
    delete I; delete t;
    DeferDestroy([=] {
        if (v0) vkDestroyImageView(g.dev, v0, nullptr); if (v1) vkDestroyImageView(g.dev, v1, nullptr);
        if (im) vmaDestroyImage(g.vma, im, al);
        v9b::Add(cat, -(int64_t)bytes, -1, "tex");
    });
}
}  // namespace g9
