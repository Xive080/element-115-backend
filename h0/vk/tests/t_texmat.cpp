// t_texmat.cpp [T03b] -- TexMaterialize perezosa (DXT), cache T04 (ASTC_4x4 / RGBA8 sin perdida), respaldo RGBA8, subidas agrupadas y contabilidad.
//   t_texmat <paquete.pkg> <dir de la ejecucion grabada con order.log y .lvl>   (el mismo par que usa t_texcache: pkg3.pkg + rec3)
//   A. TODAS las texturas DXT del registro (nivel a nivel con TexLock/TexUnlock): imagen perezosa -> al desbloquear el ultimo nivel se crea la
//      imagen; se cuenta cuantas van a ASTC_4x4, cuantas a RGBA8 sin perdida (acierto) y cuantas al respaldo RGBA8 (tex_fallback_bytes);
//      bytes GPU totales / bytes RGBA8 equivalentes (criterio <= 0,35); upload_bytes == bytes (sin sumar dos veces); n_texture/bytes por categoria.
//      Una de cada 25 se muestrea en GPU (point, lod por nivel) y se compara con la decodificacion DXT de CPU (PSNR por nivel y vista sRGB).
//   B. Fallo de cache: un nivel con un byte cambiado => TODA la textura en RGBA8 (decodificacion exacta), tex_fallback_bytes sube.
//      Re-lock con acierto (mismo contenido) => sigue en ASTC; re-lock sin acierto => se recrea en RGBA8 y el nivel nuevo se muestrea exacto.
//   C. Semantica perezosa: TexCreate no crea imagen; TexMaterialize en primer uso con niveles sin desbloquear; idempotente; no-DXT devuelve true.
//   D. Categorias: solo-DEPTHSTENCIL cuenta en bytes_depth (no en bytes_texture); RENDERTARGET en bytes_rt.
//   E. Cubo DXT con acierto (6 caras) y cubo con una cara distinta (respaldo).
// Uso: run_vk.sh out_mac/tests/t_texmat pkg3.pkg rec3
#include "../vk_internal.h"
#include "../vk_texcache_fmt.h"
#include <math.h>
#include <string.h>
#include <string>
#include <map>
#include <vector>
#include <algorithm>

using namespace v9;
namespace v9 { uint64_t TexCacheLevelBytes(VkFormat fmt, uint32_t w, uint32_t h, uint32_t d); void TexConvertLevel(D3DFORMAT fmt, const uint8_t *src, uint32_t srcRowPitch, uint32_t w, uint32_t h, uint32_t d, uint8_t *dst); }

static const uint32_t kVs[] =
#include "spv/t_tex_vert.inc"
;
static const uint32_t k2D[] =
#include "spv/t_tex_2d_frag.inc"
;
static const uint32_t k3D[] =
#include "spv/t_tex_3d_frag.inc"
;
static const uint32_t kCube[] =
#include "spv/t_tex_cube_frag.inc"
;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)
static inline uint32_t Mip(uint32_t v, uint32_t l) { return v >> l ? v >> l : 1; }
static void FlushDeferred() { for (int i = 0; i <= FrameCount() + 1; i++) g9::Present(); }
typedef unsigned long long U;

// ------------------------------------------------------------------------------------------------ infraestructura de muestreo
static VkPipeline s_pipe[3]; static VkSampler s_samp; static VkImage s_tgt; static VmaAllocation s_tgtA; static VkImageView s_tgtV; static VkBuffer s_rb; static VmaAllocation s_rbA; static float *s_rbP;
static const uint32_t TW = 1024, TH = 1024;
static VkShaderModule Mod(const uint32_t *code, size_t bytes) { VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = bytes; ci.pCode = code; VkShaderModule m; V9_CHECK(vkCreateShaderModule(g.dev, &ci, nullptr, &m)); return m; }
static void SetupSampling() {
    VkShaderModule vs = Mod(kVs, sizeof kVs), fs[3] = {Mod(k2D, sizeof k2D), Mod(kCube, sizeof kCube), Mod(k3D, sizeof k3D)};
    VkFormat cf = VK_FORMAT_R32G32B32A32_SFLOAT;
    for (int i = 0; i < 3; i++) {
        VkPipelineShaderStageCreateInfo st[2]{{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}};
        st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[0].pName = "main"; st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs[i]; st[1].pName = "main";
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_CLOCKWISE; rs.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 0xF; VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = 1; cb.pAttachments = &ba;
        VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}; VkPipelineDynamicStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; ds.dynamicStateCount = 2; ds.pDynamicStates = dyn;
        VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf;
        VkGraphicsPipelineCreateInfo pi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; pi.stageCount = 2; pi.pStages = st; pi.pVertexInputState = &vi; pi.pInputAssemblyState = &ia; pi.pViewportState = &vp;
        pi.pRasterizationState = &rs; pi.pMultisampleState = &ms; pi.pColorBlendState = &cb; pi.pDynamicState = &ds; pi.layout = g.pipeLayout;
        V9_CHECK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &pi, nullptr, &s_pipe[i]));
    }
    vkDestroyShaderModule(g.dev, vs, nullptr); for (int i = 0; i < 3; i++) vkDestroyShaderModule(g.dev, fs[i], nullptr);
    VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sc.magFilter = sc.minFilter = VK_FILTER_NEAREST; sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sc.minLod = 0; sc.maxLod = VK_LOD_CLAMP_NONE; V9_CHECK(vkCreateSampler(g.dev, &sc, nullptr, &s_samp));
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = cf; ici.extent = {TW, TH, 1}; ici.mipLevels = ici.arrayLayers = 1; ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT; VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &s_tgt, &s_tgtA, nullptr));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = s_tgt; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = cf; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; V9_CHECK(vkCreateImageView(g.dev, &vi, nullptr, &s_tgtV));
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)TW * TH * 16; bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; VmaAllocationInfo info;
    V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &s_rb, &s_rbA, &info)); s_rbP = (float *)info.pMappedData;
}
static void Bar(VkCommandBuffer c, VkImage img, VkImageLayout a, VkImageLayout b, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 m{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; m.srcStageMask = s0; m.srcAccessMask = a0; m.dstStageMask = s1; m.dstAccessMask = a1; m.oldLayout = a; m.newLayout = b;
    m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; m.image = img; m.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &m; vkCmdPipelineBarrier2(c, &d);
}
// muestrea (face|slice, lod Vulkan) de t con point sampling; out = w*h*4 floats RGBA
static void Sample(g9::Tex *t, int face, uint32_t slice, uint32_t lod, uint32_t w, uint32_t h, uint32_t depthAtLod, bool srgb, std::vector<float> &out) {
    VkCommandBuffer c = FrameCmd(); int pi = t->kind == 2 ? 1 : (t->kind == 1 ? 2 : 0);
    Bar(c, s_tgt, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; ca.imageView = s_tgtV; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ca.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO}; ri.renderArea = {{0, 0}, {w, h}}; ri.layerCount = 1; ri.colorAttachmentCount = 1; ri.pColorAttachments = &ca;
    vkCmdBeginRendering(c, &ri); vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, s_pipe[pi]);
    VkViewport vp{0, 0, (float)w, (float)h, 0, 1}; VkRect2D sc{{0, 0}, {w, h}}; vkCmdSetViewport(c, 0, 1, &vp); vkCmdSetScissor(c, 0, 1, &sc);
    VkDescriptorImageInfo di{s_samp, (srgb && t->viewSrgb) ? t->viewSrgb : t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; wr.dstBinding = V9_B_PS_SAMPLER0; wr.descriptorCount = 1; wr.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; wr.pImageInfo = &di;
    vkCmdPushDescriptorSetKHR(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipeLayout, 0, 1, &wr);
    V9PushConsts pc{}; pc.halfPx[0] = (float)lod; pc.halfPx[1] = t->kind == 1 ? ((float)slice + 0.5f) / (float)depthAtLod : 0.f; pc.alphaFunc = (uint32_t)face;
    vkCmdPushConstants(c, g.pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
    vkCmdDraw(c, 3, 1, 0, 0); vkCmdEndRendering(c);
    Bar(c, s_tgt, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {w, h, 1}; bc.bufferRowLength = w; vkCmdCopyImageToBuffer(c, s_tgt, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s_rb, 1, &bc);
    VkBufferMemoryBarrier2 hb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2}; hb.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT; hb.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; hb.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; hb.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    hb.srcQueueFamilyIndex = hb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; hb.buffer = s_rb; hb.size = VK_WHOLE_SIZE;
    VkDependencyInfo dd{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; dd.bufferMemoryBarrierCount = 1; dd.pBufferMemoryBarriers = &hb; vkCmdPipelineBarrier2(c, &dd);
    WaitTimeline(FrameSubmitPartial()); vmaInvalidateAllocation(g.vma, s_rbA, 0, VK_WHOLE_SIZE);
    out.assign(s_rbP, s_rbP + (size_t)w * h * 4);
}


// ------------------------------------------------------------------------------------------------ datos grabados
struct Lvl { int level; uint64_t hash; uint32_t fmt, w, h; };
struct TexRec { uint32_t id; std::vector<Lvl> lv; };
static std::string gDir;
static bool LoadLevel(const Lvl &l, std::vector<uint8_t> &out) {
    char name[400]; snprintf(name, sizeof name, "%s/%016llx_%08x_%ux%u.lvl", gDir.c_str(), (U)l.hash, l.fmt, l.w, l.h);
    FILE *f = fopen(name, "rb"); if (!f) return false; out.resize(v9tc::DxtLevelBytes(l.fmt, l.w, l.h)); size_t n = fread(out.data(), 1, out.size(), f); fclose(f); return n == out.size();
}
static uint32_t RowOf(uint32_t fmt, uint32_t w) { return ((w + 3) / 4) * v9tc::DxtBlockBytes(fmt); }
// escribe la cadena completa de t (cara `face`) con los bytes dados; devuelve false si TexLock falla
static bool WriteChain(g9::Tex *t, int face, const std::vector<std::vector<uint8_t>> &data, const TexRec &r) {
    for (size_t i = 0; i < r.lv.size(); i++) {
        UINT rp = 0, sp = 0; void *p = g9::TexLock(t, face, r.lv[i].level, &rp, &sp, 0); if (!p) return false;
        CHECK(rp == RowOf(r.lv[i].fmt, r.lv[i].w), "rowPitch %u != %u", rp, RowOf(r.lv[i].fmt, r.lv[i].w));
        memcpy(p, data[i].data(), data[i].size()); g9::TexUnlock(t, face, r.lv[i].level);
    }
    return true;
}
// compara el nivel muestreado en GPU con la decodificacion CPU de los bytes DXT: PSNR sobre RGBA 8 bit
static double PsnrVsDxt(g9::Tex *t, int face, const Lvl &l, const std::vector<uint8_t> &dxt, bool srgb, double *maxAbs) {
    std::vector<float> got; Sample(t, face, 0, l.level - t->firstLevel, l.w, l.h, 1, srgb, got);
    std::vector<uint8_t> ref((size_t)l.w * l.h * 4); TexConvertLevel((D3DFORMAT)l.fmt, dxt.data(), RowOf(l.fmt, l.w), l.w, l.h, 1, ref.data());
    double mse = 0, mx = 0; for (size_t i = 0; i < ref.size(); i++) {
        float rf = ref[i] / 255.f; if (srgb && (i & 3) != 3) rf = rf <= 0.04045f ? rf / 12.92f : powf((rf + 0.055f) / 1.055f, 2.4f);
        double d = (double)got[i] * 255.0 - (double)rf * 255.0; mse += d * d; mx = std::max(mx, fabs(d)); }
    mse /= ref.size(); if (maxAbs) *maxAbs = mx; return mse == 0 ? 99.0 : 10 * log10(255.0 * 255.0 / mse);
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s paquete.pkg dir_registro\n", argv[0]); return 2; }
    gDir = argv[2];
    g9::InitDesc d; d.w = 1280; d.h = 720; if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    v9b::Cfg().abortOnLimit = false; setenv("V9_MAXTEX", "512", 1);
    printf("[t_texmat] %s (validacion %s)\n", g9::Info(), g.validation ? "ACTIVA" : "DESACTIVADA");
    if (!TexCacheOpen(argv[1])) { printf("FALLO: no abre el paquete %s\n", argv[1]); return 1; }
    SetupSampling();
    // ---- leer order.log
    std::map<uint32_t, TexRec> texs; { FILE *f = fopen((gDir + "/order.log").c_str(), "r"); char line[256]; if (!f) { printf("FALLO: sin order.log\n"); return 1; }
        while (fgets(line, sizeof line, f)) { unsigned t, l, fm, w, h; unsigned long long hv; if (sscanf(line, "%u %u %llx %x %u %u", &t, &l, &hv, &fm, &w, &h) != 6 || !t) continue;
            TexRec &r = texs[t]; r.id = t; r.lv.push_back({(int)l, hv, fm, w, h}); } fclose(f); }
    for (auto &kv : texs) std::sort(kv.second.lv.begin(), kv.second.lv.end(), [](const Lvl &a, const Lvl &b) { return a.level < b.level; });
    printf("[t_texmat] texturas del registro: %zu\n", texs.size());
    FlushDeferred();

    // =================================================================================== A. paquete real completo
    printf("== A) todas las texturas del registro por TexCreate/TexLock/TexUnlock ==\n");
    uint64_t nInconsistent = 0, gpuBytes = 0, rgbaBytes = 0, dxtBytes = 0, nAstc = 0, nRgbaHit = 0, nFall = 0, nNoImage = 0, nTex = 0, retainedLevels = 0, upSum = 0;
    uint64_t fb0 = v9b::S().tex_fallback_bytes, up0A = v9b::S().upload_bytes, b0 = v9b::S().bytes_texture; uint32_t n0 = v9b::S().n_texture;
    double psnrSum = 0, psnrMin = 1e9; uint64_t psnrN = 0; double maxSrgbErr = 0, maxSrgbErrAstc = 0; uint64_t srgbN = 0, below = 0; size_t k = 0; std::vector<int> astcIdxForB;
    const uint32_t firstLazyN = n0;
    for (auto &kv : texs) {
        TexRec &r = kv.second; const Lvl &l0 = r.lv[0]; std::vector<std::vector<uint8_t>> data(r.lv.size()); bool ok = true;
        { bool cons = true; for (size_t i = 0; i < r.lv.size(); i++) if (r.lv[i].level != (int)i || r.lv[i].w != Mip(l0.w, (uint32_t)i) || r.lv[i].h != Mip(l0.h, (uint32_t)i)) cons = false;
          if (!cons) { nInconsistent++; continue; } }   // cadena del registro con dimensiones que D3D no produciria (artefacto del grabador): no es una textura real
        for (size_t i = 0; i < r.lv.size(); i++) if (!LoadLevel(r.lv[i], data[i])) ok = false;
        if (!ok) { CHECK(false, "tex %u: falta algun .lvl", r.id); continue; }
        uint64_t fbA = v9b::S().tex_fallback_bytes, upA = v9b::S().upload_bytes, nA = v9b::S().n_texture;
        g9::Tex *t = g9::TexCreate(0, l0.w, l0.h, 1, (UINT)r.lv.size(), 0, (D3DFORMAT)l0.fmt, nullptr);
        if (!t) { CHECK(false, "tex %u: TexCreate nullptr", r.id); continue; }
        CHECK(t->image == VK_NULL_HANDLE && t->bytes == 0 && v9b::S().n_texture == nA + 1, "tex %u: no es perezosa", r.id);
        if (!WriteChain(t, 0, data, r)) { CHECK(false, "tex %u: TexLock", r.id); g9::Release(t); continue; }
        if (t->image == VK_NULL_HANDLE) { nNoImage++; g9::Release(t); continue; }
        nTex++; bool fallback = v9b::S().tex_fallback_bytes != fbA;
        if (t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK) nAstc++; else if (t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM && !fallback) nRgbaHit++; else nFall++;
        uint64_t eq = 0, dx = 0; for (size_t i = 0; i < r.lv.size(); i++) if (r.lv[i].level >= (int)t->firstLevel) { eq += (uint64_t)r.lv[i].w * r.lv[i].h * 4; dx += data[i].size(); retainedLevels++; }
        gpuBytes += t->bytes; rgbaBytes += eq; dxtBytes += dx; upSum += v9b::S().upload_bytes - upA;
        CHECK(v9b::S().upload_bytes - upA == t->bytes, "tex %u: upload_bytes=%llu != bytes=%llu (suma doble o falta)", r.id, (U)(v9b::S().upload_bytes - upA), (U)t->bytes);
        CHECK(t->viewSrgb != VK_NULL_HANDLE && t->layout[t->firstLevel] == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, "tex %u: sin viewSrgb o layout", r.id);
        if (t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK && r.lv.size() >= 3 && astcIdxForB.size() < 4) astcIdxForB.push_back((int)r.id);
        if (k++ % 25 == 0) {   // muestreo en GPU: primer nivel conservado y el ultimo
            size_t ia = 0; while (r.lv[ia].level < (int)t->firstLevel) ia++; size_t ib = r.lv.size() - 1;
            for (size_t i : {ia, ib}) { double mx; double ps = PsnrVsDxt(t, 0, r.lv[i], data[i], false, &mx); psnrSum += ps; psnrN++; psnrMin = std::min(psnrMin, ps); if (ps < 28.0) { below++; fprintf(stderr, "  tex %u nivel %d: PSNR %.2f dB vk=%d\n", r.id, r.lv[i].level, ps, (int)t->vkFmt); } }
            if (t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK || t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM) {   // vista sRGB: la GPU convierte el mismo texel con la curva sRGB
                std::vector<float> u, s; Sample(t, 0, 0, 0, r.lv[ia].w, r.lv[ia].h, 1, false, u); Sample(t, 0, 0, 0, r.lv[ia].w, r.lv[ia].h, 1, true, s);
                double &me = t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK ? maxSrgbErrAstc : maxSrgbErr;   // ASTC sRGB interpola en espacio sRGB: no es exactamente curva(UNORM)
                for (size_t i = 0; i < u.size(); i++) { float x = u[i], e = (i & 3) == 3 ? x : (x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f)); me = std::max(me, (double)fabsf(s[i] - e)); } srgbN++; }
        }
        g9::Release(t); if (k % 60 == 0) FlushDeferred();
    }
    FlushDeferred();
    uint64_t fbA = v9b::S().tex_fallback_bytes - fb0;
    printf("  cadenas del registro con dimensiones imposibles en D3D (omitidas): %llu\n", (U)nInconsistent);
    printf("  texturas con imagen=%llu (sin imagen=%llu): ASTC_4x4=%llu  RGBA8 por acierto de cache=%llu  RGBA8 por respaldo=%llu (tex_fallback_bytes=%llu)\n", (U)nTex, (U)nNoImage, (U)nAstc, (U)nRgbaHit, (U)nFall, (U)fbA);
    double ratio = rgbaBytes ? (double)gpuBytes / rgbaBytes : 1;
    printf("  niveles conservados=%llu  bytes en GPU=%llu (%.1f MB)  RGBA8 equivalente=%llu (%.1f MB)  DXT original=%.1f MB  => GPU/RGBA8 = %.4f (criterio <= 0.35)\n", (U)retainedLevels, (U)gpuBytes, gpuBytes / 1048576.0, (U)rgbaBytes, rgbaBytes / 1048576.0, dxtBytes / 1048576.0, ratio);
    printf("  upload_bytes acumulado=%llu = suma de bytes GPU (%llu): %s\n", (U)upSum, (U)gpuBytes, upSum == gpuBytes ? "IGUAL (no se suma dos veces)" : "DISTINTO");
    printf("  muestreo GPU vs decodificacion DXT CPU: %llu niveles, PSNR medio %.2f dB, minimo %.2f dB, niveles < 28 dB: %llu; vista sRGB (%llu texturas): error maximo vs curva(UNORM) RGBA8 = %.2g, ASTC = %.2g (ASTC decodifica sRGB en su espacio)\n", (U)psnrN, psnrN ? psnrSum / psnrN : 0, psnrMin, (U)below, (U)srgbN, maxSrgbErr, maxSrgbErrAstc);
    CHECK(ratio <= 0.35, "GPU/RGBA8 = %.4f > 0.35", ratio); CHECK(nNoImage == 0, "%llu texturas sin imagen", (U)nNoImage); CHECK(nFall == 0, "%llu texturas del paquete cayeron al respaldo", (U)nFall);
    CHECK(upSum == gpuBytes, "upload_bytes != bytes"); CHECK(below == 0, "niveles muestreados < 28 dB"); CHECK(psnrN && psnrSum / psnrN >= 36.0, "PSNR medio < 36 dB"); CHECK(maxSrgbErr < 2e-3 && maxSrgbErrAstc < 2e-2 && srgbN > 0, "vista sRGB error %.3g / ASTC %.3g", maxSrgbErr, maxSrgbErrAstc);
    CHECK(v9b::S().bytes_texture == b0 && v9b::S().n_texture == n0, "fugas tras A: bytes=%llu (esperado %llu) n=%u (esperado %u)", (U)v9b::S().bytes_texture, (U)b0, v9b::S().n_texture, n0);
    (void)firstLazyN; (void)up0A;

    // =================================================================================== B. fallo de cache y re-lock
    printf("== B) fallo de cache => RGBA8 para toda la textura; re-lock ==\n");
    if (astcIdxForB.size() < 2) { CHECK(false, "no hay texturas ASTC con >= 3 niveles para B"); }
    else {
        TexRec &r = texs[(uint32_t)astcIdxForB[0]]; std::vector<std::vector<uint8_t>> data(r.lv.size()); for (size_t i = 0; i < r.lv.size(); i++) LoadLevel(r.lv[i], data[i]);
        size_t mid = r.lv.size() / 2; data[mid][0] ^= 0x5A; data[mid][data[mid].size() - 1] ^= 0xA5;   // el hash del nivel intermedio ya no esta en el paquete
        uint64_t fb = v9b::S().tex_fallback_bytes, up = v9b::S().upload_bytes;
        g9::Tex *t = g9::TexCreate(0, r.lv[0].w, r.lv[0].h, 1, (UINT)r.lv.size(), 0, (D3DFORMAT)r.lv[0].fmt, nullptr); WriteChain(t, 0, data, r);
        uint64_t eq = 0; for (auto &l : r.lv) if (l.level >= (int)t->firstLevel) eq += (uint64_t)l.w * l.h * 4;
        CHECK(t->image && t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM && t->bytes == eq, "B: tras un fallo de cache la textura no es RGBA8 (vk=%d bytes=%llu esperado=%llu)", (int)t->vkFmt, (U)t->bytes, (U)eq);
        CHECK(v9b::S().tex_fallback_bytes - fb == eq, "B: tex_fallback_bytes +%llu (esperado %llu)", (U)(v9b::S().tex_fallback_bytes - fb), (U)eq);
        CHECK(v9b::S().upload_bytes - up == eq, "B: upload_bytes +%llu (esperado %llu)", (U)(v9b::S().upload_bytes - up), (U)eq);
        double mx0 = 0, mx1 = 0; double p0 = PsnrVsDxt(t, 0, r.lv[0], data[0], false, &mx0), p1 = PsnrVsDxt(t, 0, r.lv[mid], data[mid], false, &mx1);
        CHECK(p0 >= 99.0 && p1 >= 99.0, "B: RGBA8 de respaldo no exacto (PSNR %.2f / %.2f, max %.2f/%.2f)", p0, p1, mx0, mx1);
        printf("  1 nivel modificado => vk=%d (RGBA8), bytes=%llu (= RGBA8 de %zu niveles), tex_fallback_bytes +%llu, PSNR GPU vs CPU nivel 0 = %s, nivel modificado = %s\n", (int)t->vkFmt, (U)t->bytes, r.lv.size(), (U)(v9b::S().tex_fallback_bytes - fb), p0 >= 99 ? "exacto" : "NO", p1 >= 99 ? "exacto" : "NO");
        g9::Release(t); FlushDeferred();
        // re-lock con acierto: misma cadena en ASTC, se re-escribe el nivel 0 con los mismos bytes => sigue en ASTC y sube por la cache
        TexRec &r2 = texs[(uint32_t)astcIdxForB[1]]; std::vector<std::vector<uint8_t>> d2(r2.lv.size()); for (size_t i = 0; i < r2.lv.size(); i++) LoadLevel(r2.lv[i], d2[i]);
        t = g9::TexCreate(0, r2.lv[0].w, r2.lv[0].h, 1, (UINT)r2.lv.size(), 0, (D3DFORMAT)r2.lv[0].fmt, nullptr); WriteChain(t, 0, d2, r2);
        CHECK(t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK, "B: la textura de re-lock no esta en ASTC"); uint64_t upR = v9b::S().upload_bytes, fbR = v9b::S().tex_fallback_bytes; size_t i0 = 0; while (r2.lv[i0].level < (int)t->firstLevel) i0++;
        UINT rp, sp; void *p = g9::TexLock(t, 0, r2.lv[i0].level, &rp, &sp, 0); memcpy(p, d2[i0].data(), d2[i0].size()); g9::TexUnlock(t, 0, r2.lv[i0].level);
        uint64_t lvBytes = TexCacheLevelBytes(t->vkFmt, r2.lv[i0].w, r2.lv[i0].h, 1);
        CHECK(t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK && v9b::S().upload_bytes - upR == lvBytes && v9b::S().tex_fallback_bytes == fbR, "B: re-lock con acierto: vk=%d upload +%llu (esperado %llu) fallback +%llu", (int)t->vkFmt, (U)(v9b::S().upload_bytes - upR), (U)lvBytes, (U)(v9b::S().tex_fallback_bytes - fbR));
        printf("  re-lock con acierto: sigue en ASTC (vk=%d), upload +%llu B (= bloques ASTC del nivel), sin respaldo\n", (int)t->vkFmt, (U)(v9b::S().upload_bytes - upR));
        // re-lock SIN acierto: se recrea una vez en RGBA8 y el nivel nuevo se lee exacto
        std::vector<uint8_t> nw = d2[i0]; for (size_t j = 0; j < nw.size(); j += 7) nw[j] ^= 0x33;
        uint64_t bBefore = v9b::S().bytes_texture, oldBytes = t->bytes; uint32_t nBefore = v9b::S().n_texture;
        p = g9::TexLock(t, 0, r2.lv[i0].level, &rp, &sp, 0); memcpy(p, nw.data(), nw.size()); g9::TexUnlock(t, 0, r2.lv[i0].level);
        double mx; double pp = PsnrVsDxt(t, 0, r2.lv[i0], nw, false, &mx); uint64_t eq2 = 0; for (auto &l : r2.lv) if (l.level >= (int)t->firstLevel) eq2 += (uint64_t)l.w * l.h * 4;
        CHECK(t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM && t->bytes == eq2 && pp >= 99.0 && v9b::S().n_texture == nBefore, "B: re-lock sin acierto: vk=%d bytes=%llu (esp %llu) PSNR %.2f n_texture %u/%u", (int)t->vkFmt, (U)t->bytes, (U)eq2, pp, v9b::S().n_texture, nBefore);
        CHECK(v9b::S().bytes_texture == bBefore - oldBytes + eq2, "B: contabilidad tras recrear: bytes_texture=%llu esperado=%llu", (U)v9b::S().bytes_texture, (U)(bBefore - oldBytes + eq2));
        printf("  re-lock sin acierto: recreada en RGBA8 (vk=%d, bytes %llu -> %llu), nivel nuevo exacto=%s, n_texture sin cambio\n", (int)t->vkFmt, (U)oldBytes, (U)t->bytes, pp >= 99 ? "si" : "NO");
        g9::Release(t); FlushDeferred();
    }

    // =================================================================================== C. semantica perezosa
    printf("== C) semantica perezosa ==\n");
    {
        TexRec &r = texs[(uint32_t)(astcIdxForB.empty() ? texs.begin()->first : astcIdxForB[0])]; std::vector<uint8_t> l0; LoadLevel(r.lv[0], l0);
        uint32_t n = v9b::S().n_texture; uint64_t b = v9b::S().bytes_texture;
        g9::Tex *t = g9::TexCreate(0, r.lv[0].w, r.lv[0].h, 1, (UINT)r.lv.size(), 0, (D3DFORMAT)r.lv[0].fmt, nullptr);
        CHECK(t->image == VK_NULL_HANDLE && t->vkFmt == VK_FORMAT_UNDEFINED && t->bytes == 0 && v9b::S().bytes_texture == b && v9b::S().n_texture == n + 1, "C: TexCreate DXT creo imagen o contabilizo bytes");
        UINT rp, sp; void *p = g9::TexLock(t, 0, 0, &rp, &sp, 0); memcpy(p, l0.data(), l0.size()); g9::TexUnlock(t, 0, 0);
        CHECK(t->image == VK_NULL_HANDLE, "C: se materializo con niveles sin desbloquear");
        uint64_t fb = v9b::S().tex_fallback_bytes; bool ok1 = TexMaterialize(t), ok2 = TexMaterialize(t);
        CHECK(ok1 && ok2 && t->image && t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM && v9b::S().tex_fallback_bytes > fb, "C: primer uso con niveles faltantes => RGBA8 (ok=%d/%d vk=%d)", ok1, ok2, (int)t->vkFmt);
        printf("  TexCreate sin imagen (vk=UNDEFINED, 0 bytes, n_texture+1); TexMaterialize con niveles sin desbloquear => imagen RGBA8 (vk=%d, bytes=%llu), idempotente\n", (int)t->vkFmt, (U)t->bytes);
        g9::Release(t);
        g9::Tex *t2 = g9::TexCreate(0, 16, 16, 1, 1, 0, D3DFMT_A8R8G8B8, nullptr); CHECK(TexMaterialize(t2) && t2->image, "C: no-DXT: TexMaterialize debe devolver true"); g9::Release(t2);
        g9::Tex *t3 = g9::TexCreate(0, 16, 16, 1, 1, 0, D3DFMT_DXT1, nullptr); g9::Release(t3);   // Release de una perezosa sin materializar: sin fugas
        FlushDeferred(); CHECK(v9b::S().n_texture == n && v9b::S().bytes_texture == b, "C: fugas n=%u/%u bytes=%llu/%llu", v9b::S().n_texture, n, (U)v9b::S().bytes_texture, (U)b);
    }

    // =================================================================================== D. categorias de memoria
    printf("== D) depth/RT no cuentan como textura ==\n");
    {
        uint64_t bt = v9b::S().bytes_texture, bd = v9b::S().bytes_depth, br = v9b::S().bytes_rt; uint32_t nt = v9b::S().n_texture;
        g9::Tex *dz = g9::TexCreate(0, 128, 64, 1, 1, D3DUSAGE_DEPTHSTENCIL, D3DFMT_D24S8, nullptr); g9::Tex *rt = g9::TexCreate(0, 128, 64, 1, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, nullptr);
        g9::Tex *rd = g9::TexCreate(0, 64, 64, 1, 1, D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL, D3DFMT_D24S8, nullptr);
        CHECK(v9b::S().bytes_texture == bt && v9b::S().n_texture == nt && v9b::S().bytes_depth == bd + dz->bytes + rd->bytes && v9b::S().bytes_rt == br + rt->bytes, "D: categorias: tex +%llu depth +%llu (esp %llu) rt +%llu (esp %llu)", (U)(v9b::S().bytes_texture - bt), (U)(v9b::S().bytes_depth - bd), (U)(dz->bytes + rd->bytes), (U)(v9b::S().bytes_rt - br), (U)rt->bytes);
        printf("  solo-DEPTHSTENCIL: bytes_depth +%llu, bytes_texture +%llu; RENDERTARGET: bytes_rt +%llu\n", (U)(v9b::S().bytes_depth - bd), (U)(v9b::S().bytes_texture - bt), (U)(v9b::S().bytes_rt - br));
        g9::Release(dz); g9::Release(rt); g9::Release(rd); FlushDeferred();
        CHECK(v9b::S().bytes_depth == bd && v9b::S().bytes_rt == br && v9b::S().bytes_texture == bt && v9b::S().n_texture == nt, "D: fugas tras Release");
    }

    // =================================================================================== E. cubo
    printf("== E) cubo DXT ==\n");
    {
        TexRec *rp6 = nullptr; for (auto &kv : texs) if (kv.second.lv.size() >= 5 && kv.second.lv[0].w == 32 && kv.second.lv[0].h == 32) { rp6 = &kv.second; break; }
        if (!rp6) CHECK(false, "E: sin cadena 32x32");
        else {
            TexRec &r = *rp6; std::vector<std::vector<uint8_t>> data(r.lv.size()); for (size_t i = 0; i < r.lv.size(); i++) LoadLevel(r.lv[i], data[i]);
            uint64_t up = v9b::S().upload_bytes; g9::Tex *t = g9::TexCreate(2, 32, 32, 1, (UINT)r.lv.size(), 0, (D3DFORMAT)r.lv[0].fmt, nullptr);
            for (int f = 0; f < 6; f++) { CHECK(WriteChain(t, f, data, r), "E: TexLock cara %d", f); if (f < 5) CHECK(t->image == VK_NULL_HANDLE, "E: materializada antes de la cara 6"); }
            CHECK(t->image && t->vkFmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK && v9b::S().upload_bytes - up == t->bytes, "E: cubo con acierto: vk=%d upload +%llu bytes=%llu", (int)t->vkFmt, (U)(v9b::S().upload_bytes - up), (U)t->bytes);
            double mx, p3 = PsnrVsDxt(t, 3, r.lv[0], data[0], false, &mx), p5 = PsnrVsDxt(t, 5, r.lv.back(), data.back(), false, &mx);
            CHECK(p3 >= 28 && p5 >= 28, "E: PSNR cubo %.2f / %.2f", p3, p5);
            printf("  cubo 32x32 x6 caras, %zu niveles => vk=%d, bytes=%llu, upload +%llu, PSNR cara3 nivel0 %.1f dB, cara5 ultimo nivel %.1f dB\n", r.lv.size(), (int)t->vkFmt, (U)t->bytes, (U)(v9b::S().upload_bytes - up), p3, p5);
            g9::Release(t);
            uint64_t fb = v9b::S().tex_fallback_bytes; t = g9::TexCreate(2, 32, 32, 1, (UINT)r.lv.size(), 0, (D3DFORMAT)r.lv[0].fmt, nullptr);
            std::vector<std::vector<uint8_t>> alt = data; alt[0][0] ^= 0x77; alt[0][5] ^= 0x11;
            for (int f = 0; f < 6; f++) WriteChain(t, f, f == 4 ? alt : data, r);
            double p4 = PsnrVsDxt(t, 4, r.lv[0], alt[0], false, &mx);
            CHECK(t->image && t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM && v9b::S().tex_fallback_bytes - fb == t->bytes && p4 >= 99, "E: cubo con una cara distinta: vk=%d fallback +%llu bytes=%llu PSNR %.2f", (int)t->vkFmt, (U)(v9b::S().tex_fallback_bytes - fb), (U)t->bytes, p4);
            printf("  cubo con la cara 4 modificada => TODO RGBA8 (vk=%d), tex_fallback_bytes +%llu, cara 4 exacta=%s\n", (int)t->vkFmt, (U)(v9b::S().tex_fallback_bytes - fb), p4 >= 99 ? "si" : "NO");
            g9::Release(t); FlushDeferred();
        }
    }
    printf("[t_texmat] bytes_texture residuales=%llu n_texture=%u bytes_staging=%llu ring_stalls(frame)=%u\n", (U)v9b::S().bytes_texture, v9b::S().n_texture, (U)v9b::S().bytes_staging, v9b::S().ring_stalls);
    CHECK(v9b::S().bytes_texture == 0 && v9b::S().n_texture == 0 && v9b::S().bytes_staging == 0, "fugas de contabilidad");
    WaitIdle();
    for (int i = 0; i < 3; i++) vkDestroyPipeline(g.dev, s_pipe[i], nullptr);
    vkDestroySampler(g.dev, s_samp, nullptr); vkDestroyImageView(g.dev, s_tgtV, nullptr); vmaDestroyImage(g.vma, s_tgt, s_tgtA); vmaDestroyBuffer(g.vma, s_rb, s_rbA);
    uint32_t verr = DevValidationErrors(); printf("[t_texmat] errores de validacion: %u\n", verr); CHECK(verr == 0, "errores de validacion");
    g9::Shutdown(); verr = DevValidationErrors(); CHECK(verr == 0, "errores de validacion tras Shutdown");
    printf("[t_texmat] %s (%d fallos)\n", fails ? "FALLO" : "OK", fails);
    return fails ? 1 : 0;
}
