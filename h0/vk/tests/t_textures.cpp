// t_textures.cpp [T03] -- prueba de texturas y formatos en el Mac (offscreen, MoltenVK, validacion activa).
// Por cada D3DFORMAT de la tabla 2.3 y por cada tipo (2D, 2D no potencia de 2, cubo, 3D) con cadena de mips:
//   1. se rellena cada nivel con datos aleatorios via g9::TexLock/TexUnlock y se muestrea con point sampling (un quad con
//      textureLod, un pixel por texel) hacia un render target RGBA32F que se lee de vuelta.
//      Comparacion EXACTA con la decodificacion CPU de referencia: formatos UNORM/SNORM, el CODIGO entero recuperado
//      (round(v*escala)) coincide en el 100% de los texels y ademas |v-ref|<=1e-6; formatos float, igualdad de bits.
//      DXT (respaldo RGBA8): PSNR frente a la referencia CPU >= 40 dB.
//   2. sRGB on/off: el mismo A8R8G8B8/X8R8G8B8/DXT5 con view UNORM y viewSrgb da los dos valores esperados.
//   3. bytes contabilizados (Tex::bytes y v9b::S().bytes_texture) = tamano nativo del formato Vulkan usado, y vuelven a 0 al liberar.
//   4. mip-drop V9_MAXTEX=512 (firstLevel, vkLevels, bytes, el nivel D3D conservado esta en el nivel 0 del VkImage).
//   + extras: textura DYNAMIC (relock conserva contenido), camino GLES-compatible (mem!=nullptr + TexDirty), RT y depth.
// Uso: run_vk.sh out_mac/tests/t_textures
#include "../vk_internal.h"
#include <math.h>
#include <string.h>
#include <string>

using namespace v9;
namespace v9 { uint64_t TexLevelBytes(const FmtInfo &f, uint32_t w, uint32_t h, uint32_t d); }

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

// ------------------------------------------------------------------------------------------------ utilidades
struct Rng { uint64_t s = 0x9E3779B97F4A7C15ull; uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 16); } };
static float HalfToFloat(uint16_t h) {
    uint32_t s = (h >> 15) & 1, e = (h >> 10) & 31, m = h & 1023; float v;
    if (e == 0) v = ldexpf((float)m, -24); else v = ldexpf((float)(m | 1024), (int)e - 25);
    return s ? -v : v;
}
static inline uint32_t Mip(uint32_t v, uint32_t l) { return v >> l ? v >> l : 1; }

// ------------------------------------------------------------------------------------------------ referencia CPU
// bytes D3D por texel (o bloque) y por formato
struct FmtCase { const char *name; D3DFORMAT fmt; uint32_t bpt /*bytes por texel o bloque D3D*/; bool dxt; uint32_t vkBpt /*bytes/texel Vulkan nativo*/; };
static const FmtCase kFmts[] = {
    {"A8R8G8B8", D3DFMT_A8R8G8B8, 4, false, 4}, {"X8R8G8B8", D3DFMT_X8R8G8B8, 4, false, 4}, {"R5G6B5", D3DFMT_R5G6B5, 2, false, 2},
    {"A1R5G5B5", D3DFMT_A1R5G5B5, 2, false, 2}, {"A4R4G4B4", D3DFMT_A4R4G4B4, 2, false, 2}, {"A8", D3DFMT_A8, 1, false, 1},
    {"L8", D3DFMT_L8, 1, false, 1}, {"A8L8", D3DFMT_A8L8, 2, false, 2}, {"V8U8", D3DFMT_V8U8, 2, false, 2}, {"Q8W8V8U8", D3DFMT_Q8W8V8U8, 4, false, 4},
    {"R16F", D3DFMT_R16F, 2, false, 2}, {"G16R16F", D3DFMT_G16R16F, 4, false, 4}, {"A16B16G16R16F", D3DFMT_A16B16G16R16F, 8, false, 8},
    {"R32F", D3DFMT_R32F, 4, false, 4}, {"G32R32F", D3DFMT_G32R32F, 8, false, 8}, {"A32B32G32R32F", D3DFMT_A32B32G32R32F, 16, false, 16},
    {"DXT1", D3DFMT_DXT1, 8, true, 4}, {"DXT3", D3DFMT_DXT3, 16, true, 4}, {"DXT5", D3DFMT_DXT5, 16, true, 4},
};

// DXT: decodificacion de referencia independiente (enteros), un texel
static void RefDxtTexel(D3DFORMAT f, const uint8_t *blk, int px, int py, uint8_t out[4]) {
    const uint8_t *cb = (f == D3DFMT_DXT1) ? blk : blk + 8; unsigned c0 = cb[0] | (cb[1] << 8), c1 = cb[2] | (cb[3] << 8);
    int col[4][3]; unsigned cs[2] = {c0, c1};
    for (int i = 0; i < 2; i++) { int r = (cs[i] >> 11) & 31, gg = (cs[i] >> 5) & 63, b = cs[i] & 31; col[i][0] = (r << 3) | (r >> 2); col[i][1] = (gg << 2) | (gg >> 4); col[i][2] = (b << 3) | (b >> 2); }
    bool four = (f != D3DFMT_DXT1) || c0 > c1;
    for (int k = 0; k < 3; k++) { if (four) { col[2][k] = (2 * col[0][k] + col[1][k]) / 3; col[3][k] = (col[0][k] + 2 * col[1][k]) / 3; } else { col[2][k] = (col[0][k] + col[1][k]) / 2; col[3][k] = 0; } }
    int i = py * 4 + px; unsigned bits = cb[4] | (cb[5] << 8) | (cb[6] << 16) | ((unsigned)cb[7] << 24); int idx = (bits >> (2 * i)) & 3;
    out[0] = (uint8_t)col[idx][0]; out[1] = (uint8_t)col[idx][1]; out[2] = (uint8_t)col[idx][2]; out[3] = 255;
    if (f == D3DFMT_DXT1 && !four && idx == 3) out[3] = 0;
    if (f == D3DFMT_DXT3) { int n = (blk[i / 2] >> ((i & 1) * 4)) & 15; out[3] = (uint8_t)(n * 17); }
    if (f == D3DFMT_DXT5) {
        int a0 = blk[0], a1 = blk[1]; int al[8]; al[0] = a0; al[1] = a1;
        if (a0 > a1) for (int k = 1; k <= 6; k++) al[1 + k] = ((7 - k) * a0 + k * a1) / 7; else { for (int k = 1; k <= 4; k++) al[1 + k] = ((5 - k) * a0 + k * a1) / 5; al[6] = 0; al[7] = 255; }
        uint64_t ab = 0; for (int k = 0; k < 6; k++) ab |= (uint64_t)blk[2 + k] << (8 * k); out[3] = (uint8_t)al[(ab >> (3 * i)) & 7];
    }
}
// Escala por canal para recuperar el codigo entero (0 => float: igualdad exacta)
static void Scales(D3DFORMAT f, float s[4]) {
    float v[4] = {255, 255, 255, 255};
    switch ((int)f) {
    case D3DFMT_X8R8G8B8: v[3] = 1; break;
    case D3DFMT_R5G6B5: v[0] = 31; v[1] = 63; v[2] = 31; v[3] = 1; break;
    case D3DFMT_A1R5G5B5: v[0] = v[1] = v[2] = 31; v[3] = 1; break;
    case D3DFMT_A4R4G4B4: v[0] = v[1] = v[2] = v[3] = 15; break;
    case D3DFMT_A8: v[0] = v[1] = v[2] = 1; break;
    case D3DFMT_L8: v[3] = 1; break;
    case D3DFMT_A8L8: break;
    case D3DFMT_V8U8: v[0] = v[1] = 127; v[2] = v[3] = 1; break;
    case D3DFMT_Q8W8V8U8: v[0] = v[1] = v[2] = v[3] = 127; break;
    case D3DFMT_R16F: case D3DFMT_R32F: v[0] = 0; v[1] = v[2] = v[3] = 1; break;
    case D3DFMT_G16R16F: case D3DFMT_G32R32F: v[0] = v[1] = 0; v[2] = v[3] = 1; break;
    case D3DFMT_A16B16G16R16F: case D3DFMT_A32B32G32R32F: v[0] = v[1] = v[2] = v[3] = 0; break;
    default: break;
    }
    for (int i = 0; i < 4; i++) s[i] = v[i];
}
// referencia de UN texel (semantica de muestreo D3D9)
static void RefTexel(D3DFORMAT f, const uint8_t *lvl, uint32_t row, uint32_t slice, int x, int y, int z, float o[4]) {
    const uint8_t *p = lvl + (size_t)slice * z; auto u16 = [&](const uint8_t *q) { return (unsigned)(q[0] | (q[1] << 8)); };
    auto sn = [](int8_t v) { float r = (float)v / 127.f; return r < -1.f ? -1.f : r; };
    switch ((int)f) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: { const uint8_t *q = p + (size_t)y * row + x * 4; o[0] = q[2] / 255.f; o[1] = q[1] / 255.f; o[2] = q[0] / 255.f; o[3] = f == D3DFMT_X8R8G8B8 ? 1.f : q[3] / 255.f; break; }
    case D3DFMT_R5G6B5: { unsigned v = u16(p + (size_t)y * row + x * 2); o[0] = ((v >> 11) & 31) / 31.f; o[1] = ((v >> 5) & 63) / 63.f; o[2] = (v & 31) / 31.f; o[3] = 1.f; break; }
    case D3DFMT_A1R5G5B5: { unsigned v = u16(p + (size_t)y * row + x * 2); o[0] = ((v >> 10) & 31) / 31.f; o[1] = ((v >> 5) & 31) / 31.f; o[2] = (v & 31) / 31.f; o[3] = (float)(v >> 15); break; }
    case D3DFMT_A4R4G4B4: { unsigned v = u16(p + (size_t)y * row + x * 2); o[0] = ((v >> 8) & 15) / 15.f; o[1] = ((v >> 4) & 15) / 15.f; o[2] = (v & 15) / 15.f; o[3] = ((v >> 12) & 15) / 15.f; break; }
    case D3DFMT_A8: { o[0] = o[1] = o[2] = 0.f; o[3] = p[(size_t)y * row + x] / 255.f; break; }
    case D3DFMT_L8: { float l = p[(size_t)y * row + x] / 255.f; o[0] = o[1] = o[2] = l; o[3] = 1.f; break; }
    case D3DFMT_A8L8: { const uint8_t *q = p + (size_t)y * row + x * 2; o[0] = o[1] = o[2] = q[0] / 255.f; o[3] = q[1] / 255.f; break; }
    case D3DFMT_V8U8: { const uint8_t *q = p + (size_t)y * row + x * 2; o[0] = sn((int8_t)q[0]); o[1] = sn((int8_t)q[1]); o[2] = o[3] = 1.f; break; }
    case D3DFMT_Q8W8V8U8: { const uint8_t *q = p + (size_t)y * row + x * 4; for (int i = 0; i < 4; i++) o[i] = sn((int8_t)q[i]); break; }
    case D3DFMT_R16F: { o[0] = HalfToFloat((uint16_t)u16(p + (size_t)y * row + x * 2)); o[1] = o[2] = o[3] = 1.f; break; }
    case D3DFMT_G16R16F: { const uint8_t *q = p + (size_t)y * row + x * 4; o[0] = HalfToFloat((uint16_t)u16(q)); o[1] = HalfToFloat((uint16_t)u16(q + 2)); o[2] = o[3] = 1.f; break; }
    case D3DFMT_A16B16G16R16F: { const uint8_t *q = p + (size_t)y * row + x * 8; for (int i = 0; i < 4; i++) o[i] = HalfToFloat((uint16_t)u16(q + 2 * i)); break; }
    case D3DFMT_R32F: { float v; memcpy(&v, p + (size_t)y * row + x * 4, 4); o[0] = v; o[1] = o[2] = o[3] = 1.f; break; }
    case D3DFMT_G32R32F: { const uint8_t *q = p + (size_t)y * row + x * 8; memcpy(&o[0], q, 4); memcpy(&o[1], q + 4, 4); o[2] = o[3] = 1.f; break; }
    case D3DFMT_A32B32G32R32F: { memcpy(o, p + (size_t)y * row + x * 16, 16); break; }
    default: {   // DXT
        uint32_t bpb = f == D3DFMT_DXT1 ? 8 : 16; const uint8_t *blk = p + (size_t)(y / 4) * row + (size_t)(x / 4) * bpb; uint8_t c[4]; RefDxtTexel(f, blk, x & 3, y & 3, c);
        for (int i = 0; i < 4; i++) o[i] = c[i] / 255.f; break; }
    }
}
static float RandNormalHalfBitsToFloat(Rng &r, uint16_t *bits) {
    uint16_t h = (uint16_t)(r.next() & 0xFFFF); unsigned e = (h >> 10) & 31; if (e == 0 || e == 31) { h = (uint16_t)((h & 0x83FF) | (((r.next() % 30) + 1) << 10)); }
    *bits = h; return HalfToFloat(h);
}
static void GenLevel(D3DFORMAT f, uint8_t *dst, size_t n, Rng &r) {
    switch ((int)f) {
    case D3DFMT_R16F: case D3DFMT_G16R16F: case D3DFMT_A16B16G16R16F: for (size_t i = 0; i + 1 < n; i += 2) { uint16_t b; RandNormalHalfBitsToFloat(r, &b); memcpy(dst + i, &b, 2); } break;
    case D3DFMT_R32F: case D3DFMT_G32R32F: case D3DFMT_A32B32G32R32F: for (size_t i = 0; i + 3 < n; i += 4) { float v = ((int)(r.next() % 200001) - 100000) / 100.f; memcpy(dst + i, &v, 4); } break;
    default: for (size_t i = 0; i < n; i++) dst[i] = (uint8_t)r.next(); break;
    }
}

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

// ------------------------------------------------------------------------------------------------ casos
struct Stat { uint64_t texels = 0, bad = 0; double maxErr = 0, mse = 0; uint64_t cnt = 0; };
// compara un nivel muestreado frente a la referencia. levelData en formato D3D con row/slice
static void Compare(const FmtCase &fc, const std::vector<uint8_t> &lvl, uint32_t row, uint32_t slice, uint32_t w, uint32_t h, uint32_t z, const std::vector<float> &got, Stat &st, const char *what) {
    float sc[4]; Scales(fc.fmt, sc);
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
        float ref[4]; RefTexel(fc.fmt, lvl.data(), row, slice, x, y, z, ref); st.texels++; bool bad = false;
        for (int k = 0; k < 4; k++) {
            float v = got[((size_t)y * w + x) * 4 + k]; float e = fabsf(v - ref[k]); if (e > st.maxErr) st.maxErr = e;
            if (fc.dxt) { double d = (double)(roundf(v * 255.f) - roundf(ref[k] * 255.f)); st.mse += d * d; st.cnt++; if (fabsf(roundf(v * 255.f) - roundf(ref[k] * 255.f)) > 0.5f) bad = true; }
            else if (sc[k] == 0) { if (!(v == ref[k])) bad = true; }
            else { if (lrintf(v * sc[k]) != lrintf(ref[k] * sc[k]) || e > 1e-6f) bad = true; }
        }
        if (bad) { if (st.bad < 3) fprintf(stderr, "  [%s] texel (%u,%u,z%u) ref=(%g %g %g %g) gpu=(%g %g %g %g)\n", what, x, y, z, ref[0], ref[1], ref[2], ref[3], got[((size_t)y * w + x) * 4], got[((size_t)y * w + x) * 4 + 1], got[((size_t)y * w + x) * 4 + 2], got[((size_t)y * w + x) * 4 + 3]); st.bad++; }
    }
}
static void Geom(const FmtCase &fc, uint32_t w, uint32_t h, uint32_t *row, uint32_t *slice) {
    if (fc.dxt) { uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4; *row = bw * fc.bpt; *slice = *row * bh; } else { *row = w * fc.bpt; *slice = *row * h; }
}
static void FlushDeferred() { for (int i = 0; i <= FrameCount() + 1; i++) g9::Present(); }

// crea+rellena+muestrea toda la cadena. kind 0/1/2. Devuelve estadisticas.
static void RunCase(const FmtCase &fc, int kind, uint32_t W, uint32_t H, uint32_t D, uint32_t levels, const char *tag) {
    Rng rng; rng.s ^= (uint64_t)fc.fmt * 0x1234567ull + kind * 77 + W; uint32_t layers = kind == 2 ? 6 : 1;
    uint64_t b0 = v9b::S().bytes_texture; uint32_t n0 = v9b::S().n_texture;
    g9::Tex *t = g9::TexCreate(kind, W, H, D, levels, 0, fc.fmt, nullptr);
    if (!t) { CHECK(false, "%s %s: TexCreate devolvio nullptr", fc.name, tag); return; }
    // --- 3) bytes: tamano nativo del formato Vulkan usado
    uint32_t vkBpt = fc.vkBpt; if (fc.fmt == D3DFMT_A4R4G4B4 && t->vkFmt != VK_FORMAT_A4R4G4B4_UNORM_PACK16) vkBpt = 4;
    uint64_t expect = 0; for (uint32_t l = t->firstLevel; l < levels; l++) expect += (uint64_t)Mip(W, l) * Mip(H, l) * (kind == 1 ? Mip(D, l) : 1) * vkBpt; expect *= layers;
    // [T03b] DXT = creacion perezosa: sin imagen ni bytes hasta desbloquear todos los niveles (se comprueba tras subir); n_texture si cuenta ya
    auto chkBytes = [&](const char *when) { uint64_t dbytes = v9b::S().bytes_texture - b0;
        CHECK(t->bytes == expect && dbytes == expect && v9b::S().n_texture == n0 + 1, "%s %s (%s): bytes tex=%llu contabilizado=%llu esperado(nativo)=%llu", fc.name, tag, when, (unsigned long long)t->bytes, (unsigned long long)dbytes, (unsigned long long)expect); };
    if (fc.dxt) { CHECK(t->image == VK_NULL_HANDLE && t->bytes == 0 && v9b::S().bytes_texture == b0 && v9b::S().n_texture == n0 + 1, "%s %s: DXT no es perezosa tras TexCreate", fc.name, tag); }
    else chkBytes("creacion");
    // --- subir
    std::vector<std::vector<uint8_t>> data((size_t)layers * levels); uint64_t up0 = v9b::S().upload_bytes;
    for (uint32_t f = 0; f < layers; f++) for (uint32_t l = 0; l < levels; l++) {
        uint32_t w = Mip(W, l), h = Mip(H, l), d = kind == 1 ? Mip(D, l) : 1, row, slice; Geom(fc, w, h, &row, &slice); UINT rp = 0, sp = 0;
        void *p = g9::TexLock(t, (int)f, (int)l, &rp, &sp, 0); CHECK(p && rp == row && (kind != 1 || sp == slice), "%s %s: TexLock f%u l%u rp=%u (esperado %u) sp=%u (esp %u)", fc.name, tag, f, l, rp, row, sp, slice);
        if (!p) { g9::Release(t); return; }
        auto &v = data[f * levels + l]; v.resize((size_t)slice * d); GenLevel(fc.fmt, v.data(), v.size(), rng); memcpy(p, v.data(), v.size()); g9::TexUnlock(t, (int)f, (int)l);
    }
    if (fc.dxt) { CHECK(t->image != VK_NULL_HANDLE && t->vkFmt == VK_FORMAT_R8G8B8A8_UNORM, "%s %s: DXT sin imagen RGBA8 tras desbloquear todos los niveles (vk=%d)", fc.name, tag, (int)t->vkFmt); chkBytes("tras subir"); }
    uint64_t upl = v9b::S().upload_bytes - up0; CHECK(upl == expect, "%s %s: upload_bytes=%llu esperado=%llu", fc.name, tag, (unsigned long long)upl, (unsigned long long)expect);
    // --- 1) muestrear todo y comparar
    Stat st; std::vector<float> got;
    for (uint32_t f = 0; f < layers; f++) for (uint32_t l = 0; l < levels; l++) {
        uint32_t w = Mip(W, l), h = Mip(H, l), d = kind == 1 ? Mip(D, l) : 1, row, slice; Geom(fc, w, h, &row, &slice);
        for (uint32_t z = 0; z < d; z++) { Sample(t, (int)f, z, l - t->firstLevel, w, h, d, false, got); char wh[64]; snprintf(wh, sizeof wh, "%s f%u l%u", tag, f, l); Compare(fc, data[f * levels + l], row, slice, w, h, z, got, st, wh); }
    }
    char psnr[64] = ""; if (fc.dxt) { double ps = st.mse == 0 ? INFINITY : 10 * log10(255.0 * 255.0 / (st.mse / st.cnt)); if (std::isinf(ps)) snprintf(psnr, sizeof psnr, " PSNR=inf dB (>=40 OK)"); else snprintf(psnr, sizeof psnr, " PSNR=%.1f dB%s", ps, ps >= 40 ? " (>=40 OK)" : ""); CHECK(ps >= 40.0, "%s %s: PSNR %.2f < 40", fc.name, tag, ps); }
    CHECK(st.bad == 0, "%s %s: %llu/%llu texels difieren de la referencia", fc.name, tag, (unsigned long long)st.bad, (unsigned long long)st.texels);
    printf("  %-14s %-18s vk=%-3d texels=%-7llu distintos=%llu maxErr=%.2g bytes=%llu%s\n", fc.name, tag, (int)t->vkFmt, (unsigned long long)st.texels, (unsigned long long)st.bad, st.maxErr, (unsigned long long)t->bytes, psnr);
    g9::Release(t); FlushDeferred();
    CHECK(v9b::S().bytes_texture == b0 && v9b::S().n_texture == n0, "%s %s: tras Release bytes=%llu (esperado %llu)", fc.name, tag, (unsigned long long)v9b::S().bytes_texture, (unsigned long long)b0);
}

// 2) sRGB: gradiente conocido, view UNORM y viewSrgb
static float SrgbToLin(float c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }
static void RunSrgb(const FmtCase &fc) {
    const uint32_t N = 16; g9::Tex *t = g9::TexCreate(0, N, N, 1, 1, 0, fc.fmt, nullptr); if (!t) { CHECK(false, "sRGB %s: TexCreate", fc.name); return; }
    uint32_t row, slice; Geom(fc, N, N, &row, &slice); std::vector<uint8_t> src(slice, 0);
    if (!fc.dxt) { for (uint32_t i = 0; i < N * N; i++) { uint8_t v = (uint8_t)(i); src[i * 4 + 0] = v; src[i * 4 + 1] = (uint8_t)(255 - v); src[i * 4 + 2] = (uint8_t)(v ^ 0x55); src[i * 4 + 3] = 200; } }
    else { Rng r; for (auto &b : src) b = (uint8_t)r.next(); }
    UINT rp, sp; void *p = g9::TexLock(t, 0, 0, &rp, &sp, 0); memcpy(p, src.data(), src.size()); g9::TexUnlock(t, 0, 0);
    CHECK(t->viewSrgb != VK_NULL_HANDLE, "sRGB %s: sin viewSrgb", fc.name);
    std::vector<float> lin, srgb; Sample(t, 0, 0, 0, N, N, 1, false, lin); Sample(t, 0, 0, 0, N, N, 1, true, srgb);
    double maxLinErr = 0, maxSrgbErr = 0; uint32_t samp = 0; float ex = 0, el = 0, es = 0;
    for (uint32_t y = 0; y < N; y++) for (uint32_t x = 0; x < N; x++) {
        float ref[4]; RefTexel(fc.fmt, src.data(), row, slice, x, y, 0, ref);
        for (int k = 0; k < 3; k++) { double e0 = fabs(lin[(y * N + x) * 4 + k] - ref[k]), e1 = fabs(srgb[(y * N + x) * 4 + k] - SrgbToLin(ref[k])); if (e0 > maxLinErr) maxLinErr = e0; if (e1 > maxSrgbErr) maxSrgbErr = e1; }
        double ea = fabs(srgb[(y * N + x) * 4 + 3] - ref[3]); if (ea > maxSrgbErr) maxSrgbErr = ea;   // el alfa NO se convierte
        if (!samp && ref[0] > 0.45f && ref[0] < 0.55f) { samp = 1; ex = ref[0]; el = lin[(y * N + x) * 4]; es = srgb[(y * N + x) * 4]; }
    }
    CHECK(maxLinErr < 1e-6 && maxSrgbErr < 5e-4, "sRGB %s: err lineal=%.3g srgb=%.3g", fc.name, maxLinErr, maxSrgbErr);
    printf("  sRGB %-10s err(UNORM)=%.2g err(SRGB vs curva)=%.2g  ejemplo canal R: codigo/255=%.4f -> UNORM=%.4f SRGB=%.4f (esperado %.4f)\n", fc.name, maxLinErr, maxSrgbErr, ex, el, es, SrgbToLin(ex));
    g9::Release(t); FlushDeferred();
}

int main() {
    g9::InitDesc d; d.w = 1280; d.h = 720; if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_textures] %s  (validacion %s)\n", g9::Info(), g.validation ? "ACTIVA" : "DESACTIVADA");
    unsetenv("V9_MAXTEX"); setenv("V9_MAXTEX", "512", 1);
    SetupSampling();
    printf("[t_textures] A4R4G4B4 nativo en este dispositivo: %s\n", FormatInfo(D3DFMT_A4R4G4B4).vk == VK_FORMAT_A4R4G4B4_UNORM_PACK16 ? "SI" : "NO (respaldo RGBA8)");

    printf("== 1) formato x tipo (muestreo point, comparacion con la referencia CPU) ==\n");
    for (const FmtCase &fc : kFmts) {
        RunCase(fc, 0, 64, 64, 1, 7, "2D 64x64 L7");
        RunCase(fc, 0, 40, 24, 1, 6, "2D 40x24 L6");
        RunCase(fc, 2, 32, 32, 1, 6, "cubo 32 L6");
        RunCase(fc, 1, 16, 16, 8, 5, "3D 16x16x8 L5");
    }
    printf("== 2) sRGB on/off ==\n");
    RunSrgb(kFmts[0]); RunSrgb(kFmts[1]); RunSrgb(kFmts[18]);

    printf("== 4) mip-drop V9_MAXTEX=512 ==\n");
    {
        const FmtCase &fc = kFmts[0]; const uint32_t W = 1024, L = 11; Rng rng; g9::Tex *t = g9::TexCreate(0, W, W, 1, L, 0, fc.fmt, nullptr);
        uint64_t expect = 0; for (uint32_t l = 1; l < L; l++) expect += (uint64_t)Mip(W, l) * Mip(W, l) * 4;
        CHECK(t && t->firstLevel == 1 && t->vkLevels == 10 && t->bytes == expect, "mip-drop: firstLevel=%u vkLevels=%u bytes=%llu (esperado 1/10/%llu)", t ? t->firstLevel : 99, t ? t->vkLevels : 99, t ? (unsigned long long)t->bytes : 0ull, (unsigned long long)expect);
        std::vector<std::vector<uint8_t>> data(L); uint64_t up0 = v9b::S().upload_bytes;
        for (uint32_t l = 0; l < L; l++) { UINT rp, sp; void *p = g9::TexLock(t, 0, (int)l, &rp, &sp, 0); data[l].resize((size_t)Mip(W, l) * Mip(W, l) * 4); GenLevel(fc.fmt, data[l].data(), data[l].size(), rng); memcpy(p, data[l].data(), data[l].size()); g9::TexUnlock(t, 0, (int)l);
                                  if (l == 0) CHECK(v9b::S().upload_bytes == up0, "mip-drop: el nivel 0 descartado subio %llu B", (unsigned long long)(v9b::S().upload_bytes - up0)); }
        CHECK(v9b::S().upload_bytes - up0 == expect, "mip-drop: upload=%llu esperado=%llu", (unsigned long long)(v9b::S().upload_bytes - up0), (unsigned long long)expect);
        Stat st; std::vector<float> got; for (uint32_t l : {1u, 3u, 6u, 10u}) { uint32_t w = Mip(W, l), row = w * 4; Sample(t, 0, 0, l - t->firstLevel, w, w, 1, false, got); Compare(fc, data[l], row, row * w, w, w, 0, got, st, "mipdrop"); }
        CHECK(st.bad == 0, "mip-drop: %llu texels distintos", (unsigned long long)st.bad);
        printf("  1024x1024 L11 A8R8G8B8 -> firstLevel=%u vkLevels=%u bytes=%llu (sin drop serian %llu); niveles D3D 1,3,6,10 en lod %u,%u,%u,%u: texels=%llu distintos=%llu\n", t->firstLevel, t->vkLevels, (unsigned long long)t->bytes,
               (unsigned long long)(expect + 1024ull * 1024 * 4), 0u, 2u, 5u, 9u, (unsigned long long)st.texels, (unsigned long long)st.bad);
        g9::Release(t);
        g9::Tex *t1 = g9::TexCreate(0, 1024, 512, 1, 1, 0, fc.fmt, nullptr); CHECK(t1 && t1->firstLevel == 0, "mip-drop: una textura de 1 nivel no se puede reducir"); g9::Release(t1);
        setenv("V9_MAXTEX", "0", 1); g9::Tex *t2 = g9::TexCreate(0, 1024, 1024, 1, 11, 0, fc.fmt, nullptr); CHECK(t2 && t2->firstLevel == 0, "V9_MAXTEX=0 debe desactivar el drop"); g9::Release(t2); setenv("V9_MAXTEX", "512", 1);
        FlushDeferred();
    }

    printf("== extras ==\n");
    {   // DYNAMIC: el relock conserva el contenido
        g9::Tex *t = g9::TexCreate(0, 8, 8, 1, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, nullptr); UINT rp, sp; uint8_t *p = (uint8_t *)g9::TexLock(t, 0, 0, &rp, &sp, D3DLOCK_DISCARD);
        for (int i = 0; i < 8 * 8 * 4; i++) p[i] = (uint8_t)(i * 7); g9::TexUnlock(t, 0, 0);
        p = (uint8_t *)g9::TexLock(t, 0, 0, &rp, &sp, 0); bool keep = true; for (int i = 0; i < 8 * 8 * 4; i++) if (p[i] != (uint8_t)(i * 7)) keep = false; p[0] = 99; p[1] = 98; p[2] = 97; p[3] = 96; g9::TexUnlock(t, 0, 0);
        std::vector<float> got; Sample(t, 0, 0, 0, 8, 8, 1, false, got); bool ok = fabsf(got[0] - 97 / 255.f) < 1e-6 && fabsf(got[1] - 98 / 255.f) < 1e-6 && fabsf(got[2] - 99 / 255.f) < 1e-6 && fabsf(got[3] - 96 / 255.f) < 1e-6 && fabsf(got[4] - (uint8_t)(6 * 7) / 255.f) < 1e-6;
        CHECK(keep && ok, "DYNAMIC: relock conserva=%d, muestreo tras el segundo unlock=%d", keep, ok); printf("  DYNAMIC relock conserva contenido=%s, segundo upload correcto=%s\n", keep ? "si" : "NO", ok ? "si" : "NO"); g9::Release(t);
    }
    {   // camino GLES-compatible: mem!=nullptr + TexDirty
        std::vector<std::vector<uint8_t>> mem(2); mem[0].resize(4 * 4 * 4); mem[1].resize(2 * 2 * 4); for (size_t i = 0; i < mem[0].size(); i++) mem[0][i] = (uint8_t)(i * 3 + 1); for (size_t i = 0; i < mem[1].size(); i++) mem[1][i] = (uint8_t)(200 - i);
        g9::Tex *t = g9::TexCreate(0, 4, 4, 1, 2, 0, D3DFMT_A8R8G8B8, &mem); std::vector<float> got; Sample(t, 0, 0, 1, 2, 2, 1, false, got); bool a = fabsf(got[0] - mem[1][2] / 255.f) < 1e-6;
        mem[1][0] = 7; mem[1][1] = 8; mem[1][2] = 9; mem[1][3] = 10; g9::TexDirty(t, 0, 1); Sample(t, 0, 0, 1, 2, 2, 1, false, got); bool b = fabsf(got[0] - 9 / 255.f) < 1e-6 && fabsf(got[3] - 10 / 255.f) < 1e-6;
        CHECK(a && b, "camino mem: inicial=%d tras TexDirty=%d", a, b); printf("  camino GLES-compatible (mem + TexDirty): inicial=%s TexDirty=%s\n", a ? "ok" : "NO", b ? "ok" : "NO"); g9::Release(t);
    }
    {   // RT y depth: se crean con los usos correctos
        g9::Tex *rt = g9::TexCreate(0, 128, 64, 1, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, nullptr); g9::Tex *dz = g9::TexCreate(0, 128, 64, 1, 1, D3DUSAGE_DEPTHSTENCIL, D3DFMT_D24S8, nullptr);
        bool ok = rt && rt->isRT && rt->view && dz && dz->isDepth && dz->view && dz->vkFmt == g.depthFmt; CHECK(ok, "RT/depth");
        printf("  RT A8R8G8B8 128x64 bytes=%llu ; depth D24S8 -> vk=%d bytes=%llu ; TexLock sobre RT=%s\n", rt ? (unsigned long long)rt->bytes : 0ull, dz ? (int)dz->vkFmt : 0, dz ? (unsigned long long)dz->bytes : 0ull, (rt && !g9::TexLock(rt, 0, 0, nullptr, nullptr, 0)) ? "nullptr (correcto)" : "NO");
        g9::Release(rt); g9::Release(dz);
    }
    FlushDeferred();
    printf("[t_textures] bytes_texture residuales=%llu n_texture=%u bytes_staging=%llu\n", (unsigned long long)v9b::S().bytes_texture, v9b::S().n_texture, (unsigned long long)v9b::S().bytes_staging);
    CHECK(v9b::S().bytes_texture == 0 && v9b::S().n_texture == 0 && v9b::S().bytes_staging == 0, "fugas de contabilidad");
    WaitIdle();
    for (int i = 0; i < 3; i++) vkDestroyPipeline(g.dev, s_pipe[i], nullptr);
    vkDestroySampler(g.dev, s_samp, nullptr); vkDestroyImageView(g.dev, s_tgtV, nullptr); vmaDestroyImage(g.vma, s_tgt, s_tgtA); vmaDestroyBuffer(g.vma, s_rb, s_rbA);
    uint32_t verr = DevValidationErrors(); printf("[t_textures] errores de validacion: %u\n", verr); CHECK(verr == 0, "errores de validacion");
    g9::Shutdown(); verr = DevValidationErrors(); CHECK(verr == 0, "errores de validacion tras Shutdown");
    printf("[t_textures] %s (%d fallos)\n", fails ? "FALLO" : "OK", fails);
    return fails ? 1 : 0;
}
