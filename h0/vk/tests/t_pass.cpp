// t_pass.cpp [T07] -- prueba offscreen (Mac, MoltenVK) de vk_pass.cpp: passes perezosos, render targets, clears, StretchRect, lectura.
//   Los modulos T03 (texturas) y T11 (draw) aun son stubs, asi que el test FABRICA sus g9::Tex (imagenes propias con los usos
//   que el backend debe dar a un RT) y dibuja con un pipeline minimo propio (SPIR-V embebido, compilado con glslangValidator
//   desde GLSL que va como comentario al final) sobre g.pipeLayout (push descriptors binding 2 + push constants V9PushConsts).
//   Criterios (DISENO T07): 1 render a textura y muestreo, 2 seis caras de un cubo, 3 pass solo de depth + muestreo (INTZ),
//   4 clear con rects, 5 StretchRect lineal y point, 6 GetRenderTargetData exacto, 7 passes = 5 en un guion de 5 cambios de
//   target, 8 Clear completo antes del primer draw => loadOp=CLEAR (contador interno).
//   uso: t_pass [directorio_de_salida]
#include "../vk_internal.h"
#include <string.h>
#include <map>
#include <tuple>
#include <math.h>

namespace v9 {   // extensiones de vk_pass.cpp fuera del contrato (ver informe)
struct PassDebugCounters { uint32_t passes, loadClear, loadLoad, loadDontCare, clearAttachments, deferredClears, forcedFlushes; };
void PassSetBackbufferSize(uint32_t w, uint32_t h); void PassShutdown(); void PassSetDepthOnly(bool on); PassDebugCounters &PassDebug();
}
using namespace v9;
using g9::Tex; using g9::Surf;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); } } while (0)

static const uint32_t spv_q_vert[] = {0x7230203,0x10000,0x8000b,0x3d,0x0,0x20011,0x1,0x6000b,0x1,0x4c534c47,0x6474732e,0x3035342e,0x0,0x3000e,0x0,0x1,0x9000f,0x0,0x4,0x6e69616d,0x0,0xc,0x1c,0x36,0x38,0x30003,0x2,0x1c2,0x40005,0x4,0x6e69616d,0x0,0x30005,0x9,0x63,0x60005,0xc,0x565f6c67,0x65747265,0x646e4978,0x7865,0x60005,0x1a,0x505f6c67,0x65567265,0x78657472,0x0,0x60006,0x1a,0x0,0x505f6c67,0x7469736f,0x6e6f69,0x70006,0x1a,0x1,0x505f6c67,0x746e696f,0x657a6953,0x0,0x70006,0x1a,0x2,0x435f6c67,0x4470696c,0x61747369,0x65636e,0x70006,0x1a,0x3,0x435f6c67,0x446c6c75,0x61747369,0x65636e,0x30005,0x1c,0x0,0x30005,0x1f,0x4350,0x40006,0x1f,0x0,0x72,0x40006,0x1f,0x1,0x6c6f63,0x40006,0x1f,0x2,0x7a,0x40006,0x1f,0x3,0x646170,0x30005,0x21,0x6370,0x30005,0x36,0x7675,0x30005,0x38,0x6c6f63,0x40047,0xc,0xb,0x2a,0x30047,0x1a,0x2,0x50048,0x1a,0x0,0xb,0x0,0x50048,0x1a,0x1,0xb,0x1,0x50048,0x1a,0x2,0xb,0x3,0x50048,0x1a,0x3,0xb,0x4,0x30047,0x1f,0x2,0x50048,0x1f,0x0,0x23,0x0,0x50048,0x1f,0x1,0x23,0x10,0x50048,0x1f,0x2,0x23,0x14,0x50048,0x1f,0x3,0x23,0x18,0x40047,0x36,0x1e,0x0,0x30047,0x38,0xe,0x40047,0x38,0x1e,0x1,0x20013,0x2,0x30021,0x3,0x2,0x30016,0x6,0x20,0x40017,0x7,0x6,0x2,0x40020,0x8,0x7,0x7,0x40015,0xa,0x20,0x1,0x40020,0xb,0x1,0xa,0x4003b,0xb,0xc,0x1,0x4002b,0xa,0xe,0x1,0x40017,0x16,0x6,0x4,0x40015,0x17,0x20,0x0,0x4002b,0x17,0x18,0x1,0x4001c,0x19,0x6,0x18,0x6001e,0x1a,0x16,0x6,0x19,0x19,0x40020,0x1b,0x3,0x1a,0x4003b,0x1b,0x1c,0x3,0x4002b,0xa,0x1d,0x0,0x40017,0x1e,0x17,0x2,0x6001e,0x1f,0x16,0x17,0x6,0x1e,0x40020,0x20,0x9,0x1f,0x4003b,0x20,0x21,0x9,0x40020,0x22,0x9,0x16,0x4002b,0xa,0x2b,0x2,0x40020,0x2c,0x9,0x6,0x4002b,0x6,0x2f,0x3f800000,0x40020,0x33,0x3,0x16,0x40020,0x35,0x3,0x7,0x4003b,0x35,0x36,0x3,0x4003b,0x33,0x38,0x3,0x40020,0x39,0x9,0x17,0x50036,0x2,0x4,0x0,0x3,0x200f8,0x5,0x4003b,0x8,0x9,0x7,0x4003d,0xa,0xd,0xc,0x500c7,0xa,0xf,0xd,0xe,0x4006f,0x6,0x10,0xf,0x4003d,0xa,0x11,0xc,0x500c3,0xa,0x12,0x11,0xe,0x500c7,0xa,0x13,0x12,0xe,0x4006f,0x6,0x14,0x13,0x50050,0x7,0x15,0x10,0x14,0x3003e,0x9,0x15,0x50041,0x22,0x23,0x21,0x1d,0x4003d,0x16,0x24,0x23,0x7004f,0x7,0x25,0x24,0x24,0x0,0x1,0x50041,0x22,0x26,0x21,0x1d,0x4003d,0x16,0x27,0x26,0x7004f,0x7,0x28,0x27,0x27,0x2,0x3,0x4003d,0x7,0x29,0x9,0x8000c,0x7,0x2a,0x1,0x2e,0x25,0x28,0x29,0x50041,0x2c,0x2d,0x21,0x2b,0x4003d,0x6,0x2e,0x2d,0x50051,0x6,0x30,0x2a,0x0,0x50051,0x6,0x31,0x2a,0x1,0x70050,0x16,0x32,0x30,0x31,0x2e,0x2f,0x50041,0x33,0x34,0x1c,0x1d,0x3003e,0x34,0x32,0x4003d,0x7,0x37,0x9,0x3003e,0x36,0x37,0x50041,0x39,0x3a,0x21,0xe,0x4003d,0x17,0x3b,0x3a,0x6000c,0x16,0x3c,0x1,0x40,0x3b,0x3003e,0x38,0x3c,0x100fd,0x10038};
static const uint32_t spv_flat_frag[] = {0x7230203,0x10000,0x8000b,0x10,0x0,0x20011,0x1,0x6000b,0x1,0x4c534c47,0x6474732e,0x3035342e,0x0,0x3000e,0x0,0x1,0x8000f,0x4,0x4,0x6e69616d,0x0,0x9,0xb,0xf,0x30010,0x4,0x7,0x30003,0x2,0x1c2,0x40005,0x4,0x6e69616d,0x0,0x30005,0x9,0x6f,0x30005,0xb,0x6c6f63,0x30005,0xf,0x7675,0x40047,0x9,0x1e,0x0,0x30047,0xb,0xe,0x40047,0xb,0x1e,0x1,0x40047,0xf,0x1e,0x0,0x20013,0x2,0x30021,0x3,0x2,0x30016,0x6,0x20,0x40017,0x7,0x6,0x4,0x40020,0x8,0x3,0x7,0x4003b,0x8,0x9,0x3,0x40020,0xa,0x1,0x7,0x4003b,0xa,0xb,0x1,0x40017,0xd,0x6,0x2,0x40020,0xe,0x1,0xd,0x4003b,0xe,0xf,0x1,0x50036,0x2,0x4,0x0,0x3,0x200f8,0x5,0x4003d,0x7,0xc,0xb,0x3003e,0x9,0xc,0x100fd,0x10038};
static const uint32_t spv_tex_frag[] = {0x7230203,0x10000,0x8000b,0x16,0x0,0x20011,0x1,0x6000b,0x1,0x4c534c47,0x6474732e,0x3035342e,0x0,0x3000e,0x0,0x1,0x8000f,0x4,0x4,0x6e69616d,0x0,0x9,0x11,0x15,0x30010,0x4,0x7,0x30003,0x2,0x1c2,0x40005,0x4,0x6e69616d,0x0,0x30005,0x9,0x6f,0x30005,0xd,0x74,0x30005,0x11,0x7675,0x30005,0x15,0x6c6f63,0x40047,0x9,0x1e,0x0,0x40047,0xd,0x21,0x2,0x40047,0xd,0x22,0x0,0x40047,0x11,0x1e,0x0,0x30047,0x15,0xe,0x40047,0x15,0x1e,0x1,0x20013,0x2,0x30021,0x3,0x2,0x30016,0x6,0x20,0x40017,0x7,0x6,0x4,0x40020,0x8,0x3,0x7,0x4003b,0x8,0x9,0x3,0x90019,0xa,0x6,0x1,0x0,0x0,0x0,0x1,0x0,0x3001b,0xb,0xa,0x40020,0xc,0x0,0xb,0x4003b,0xc,0xd,0x0,0x40017,0xf,0x6,0x2,0x40020,0x10,0x1,0xf,0x4003b,0x10,0x11,0x1,0x40020,0x14,0x1,0x7,0x4003b,0x14,0x15,0x1,0x50036,0x2,0x4,0x0,0x3,0x200f8,0x5,0x4003d,0xb,0xe,0xd,0x4003d,0xf,0x12,0x11,0x50057,0x7,0x13,0xe,0x12,0x3003e,0x9,0x13,0x100fd,0x10038};
static const uint32_t spv_depth_frag[] = {0x7230203,0x10000,0x8000b,0x1e,0x0,0x20011,0x1,0x6000b,0x1,0x4c534c47,0x6474732e,0x3035342e,0x0,0x3000e,0x0,0x1,0x8000f,0x4,0x4,0x6e69616d,0x0,0x10,0x18,0x1d,0x30010,0x4,0x7,0x30003,0x2,0x1c2,0x40005,0x4,0x6e69616d,0x0,0x30005,0x8,0x64,0x30005,0xc,0x74,0x30005,0x10,0x7675,0x30005,0x18,0x6f,0x30005,0x1d,0x6c6f63,0x40047,0xc,0x21,0x2,0x40047,0xc,0x22,0x0,0x40047,0x10,0x1e,0x0,0x40047,0x18,0x1e,0x0,0x30047,0x1d,0xe,0x40047,0x1d,0x1e,0x1,0x20013,0x2,0x30021,0x3,0x2,0x30016,0x6,0x20,0x40020,0x7,0x7,0x6,0x90019,0x9,0x6,0x1,0x0,0x0,0x0,0x1,0x0,0x3001b,0xa,0x9,0x40020,0xb,0x0,0xa,0x4003b,0xb,0xc,0x0,0x40017,0xe,0x6,0x2,0x40020,0xf,0x1,0xe,0x4003b,0xf,0x10,0x1,0x40017,0x12,0x6,0x4,0x40015,0x14,0x20,0x0,0x4002b,0x14,0x15,0x0,0x40020,0x17,0x3,0x12,0x4003b,0x17,0x18,0x3,0x4002b,0x6,0x1a,0x3f800000,0x40020,0x1c,0x1,0x12,0x4003b,0x1c,0x1d,0x1,0x50036,0x2,0x4,0x0,0x3,0x200f8,0x5,0x4003b,0x7,0x8,0x7,0x4003d,0xa,0xd,0xc,0x4003d,0xe,0x11,0x10,0x50057,0x12,0x13,0xd,0x11,0x50051,0x6,0x16,0x13,0x0,0x3003e,0x8,0x16,0x4003d,0x6,0x19,0x8,0x70050,0x12,0x1b,0x19,0x19,0x19,0x1a,0x3003e,0x18,0x1b,0x100fd,0x10038};
static const uint32_t spv_cube_frag[] = {0x7230203,0x10000,0x8000b,0x32,0x0,0x20011,0x1,0x6000b,0x1,0x4c534c47,0x6474732e,0x3035342e,0x0,0x3000e,0x0,0x1,0x9000f,0x4,0x4,0x6e69616d,0x0,0xc,0x23,0x30,0x31,0x30010,0x4,0x7,0x30003,0x2,0x1c2,0x40005,0x4,0x6e69616d,0x0,0x30005,0x8,0x69,0x60005,0xc,0x465f6c67,0x43676172,0x64726f6f,0x0,0x30005,0x17,0x64,0x30005,0x23,0x6f,0x30005,0x27,0x74,0x30005,0x30,0x7675,0x30005,0x31,0x6c6f63,0x40047,0xc,0xb,0xf,0x40047,0x23,0x1e,0x0,0x40047,0x27,0x21,0x2,0x40047,0x27,0x22,0x0,0x40047,0x30,0x1e,0x0,0x30047,0x31,0xe,0x40047,0x31,0x1e,0x1,0x20013,0x2,0x30021,0x3,0x2,0x40015,0x6,0x20,0x1,0x40020,0x7,0x7,0x6,0x30016,0x9,0x20,0x40017,0xa,0x9,0x4,0x40020,0xb,0x1,0xa,0x4003b,0xb,0xc,0x1,0x40015,0xd,0x20,0x0,0x4002b,0xd,0xe,0x0,0x40020,0xf,0x1,0x9,0x40017,0x13,0x9,0x3,0x4002b,0xd,0x14,0x6,0x4001c,0x15,0x13,0x14,0x40020,0x16,0x7,0x15,0x4002b,0x9,0x18,0x3f800000,0x4002b,0x9,0x19,0x0,0x6002c,0x13,0x1a,0x18,0x19,0x19,0x4002b,0x9,0x1b,0xbf800000,0x6002c,0x13,0x1c,0x1b,0x19,0x19,0x6002c,0x13,0x1d,0x19,0x18,0x19,0x6002c,0x13,0x1e,0x19,0x1b,0x19,0x6002c,0x13,0x1f,0x19,0x19,0x18,0x6002c,0x13,0x20,0x19,0x19,0x1b,0x9002c,0x15,0x21,0x1a,0x1c,0x1d,0x1e,0x1f,0x20,0x40020,0x22,0x3,0xa,0x4003b,0x22,0x23,0x3,0x90019,0x24,0x9,0x3,0x0,0x0,0x0,0x1,0x0,0x3001b,0x25,0x24,0x40020,0x26,0x0,0x25,0x4003b,0x26,0x27,0x0,0x40020,0x2a,0x7,0x13,0x40017,0x2e,0x9,0x2,0x40020,0x2f,0x1,0x2e,0x4003b,0x2f,0x30,0x1,0x4003b,0xb,0x31,0x1,0x50036,0x2,0x4,0x0,0x3,0x200f8,0x5,0x4003b,0x7,0x8,0x7,0x4003b,0x16,0x17,0x7,0x50041,0xf,0x10,0xc,0xe,0x4003d,0x9,0x11,0x10,0x4006e,0x6,0x12,0x11,0x3003e,0x8,0x12,0x3003e,0x17,0x21,0x4003d,0x25,0x28,0x27,0x4003d,0x6,0x29,0x8,0x50041,0x2a,0x2b,0x17,0x29,0x4003d,0x13,0x2c,0x2b,0x50057,0xa,0x2d,0x28,0x2c,0x3003e,0x23,0x2d,0x100fd,0x10038};


// ----------------------------------------------------------------------------------------------------- recursos de prueba
static bool HasSt(VkFormat f) { return f == VK_FORMAT_D24_UNORM_S8_UINT || f == VK_FORMAT_D32_SFLOAT_S8_UINT; }
static Tex *MakeTex(int kind, uint32_t w, uint32_t h, VkFormat vk, D3DFORMAT d3d, bool depth) {
    Tex *t = new Tex; t->kind = kind; t->w = w; t->h = h; t->layers = kind == 2 ? 6 : 1; t->d3dFmt = d3d; t->vkFmt = vk; t->isDepth = depth; t->isRT = !depth;
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = vk; ici.extent = {w, h, 1}; ici.mipLevels = 1; ici.arrayLayers = t->layers;
    if (kind == 2) ici.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ici.usage = (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &t->image, &t->alloc, nullptr));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = t->image; vi.viewType = kind == 2 ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D; vi.format = vk;
    vi.subresourceRange = {depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, t->layers}; V9_CHECK(vkCreateImageView(g.dev, &vi, nullptr, &t->view));
    t->layout.assign(t->layers, VK_IMAGE_LAYOUT_UNDEFINED); return t;
}
static void FreeTex(Tex *t) { vkDestroyImageView(g.dev, t->view, nullptr); vmaDestroyImage(g.vma, t->image, t->alloc); delete t; }
static VkSampler s_samp;
static std::vector<std::pair<VkBuffer, VmaAllocation>> s_stage;
static void UploadBGRA(Tex *t, const uint8_t *px) {   // sube t->w x t->h BGRA (cara 0) con layout tracking correcto
    v9::PassFlush(); VkCommandBuffer c = FrameCmd(); size_t n = (size_t)t->w * t->h * 4;
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = n; bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VkBuffer b; VmaAllocation a; VmaAllocationInfo info; V9_CHECK(vmaCreateBuffer(g.vma, &bci, &ai, &b, &a, &info)); memcpy(info.pMappedData, px, n); vmaFlushAllocation(g.vma, a, 0, VK_WHOLE_SIZE); s_stage.push_back({b, a});
    VkImageMemoryBarrier2 br{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; br.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; br.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT; br.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; br.dstAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
    br.oldLayout = t->layout[0]; br.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; br.srcQueueFamilyIndex = br.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; br.image = t->image; br.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &br; vkCmdPipelineBarrier2(c, &di);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {t->w, t->h, 1}; vkCmdCopyBufferToImage(c, b, t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
    t->layout[0] = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
}
// pipelines minimos
enum Mode { M_FLAT = 0, M_TEX = 1, M_DEPTH = 2, M_CUBE = 3 };
static std::map<std::tuple<int, int, int>, VkPipeline> s_pipes; static VkShaderModule s_vs, s_fs[4];
static VkShaderModule Mod(const uint32_t *w, size_t bytes) { VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; ci.codeSize = bytes; ci.pCode = w; VkShaderModule m; V9_CHECK(vkCreateShaderModule(g.dev, &ci, nullptr, &m)); return m; }
static VkPipeline Pipe(int mode, VkFormat cf, VkFormat df) {
    auto key = std::make_tuple(mode, (int)cf, (int)df); auto it = s_pipes.find(key); if (it != s_pipes.end()) return it->second;
    if (!s_vs) { s_vs = Mod(spv_q_vert, sizeof spv_q_vert); s_fs[0] = Mod(spv_flat_frag, sizeof spv_flat_frag); s_fs[1] = Mod(spv_tex_frag, sizeof spv_tex_frag); s_fs[2] = Mod(spv_depth_frag, sizeof spv_depth_frag); s_fs[3] = Mod(spv_cube_frag, sizeof spv_cube_frag); }
    VkPipelineShaderStageCreateInfo st[2]{}; st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, s_vs, "main"};
    st[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, s_fs[mode], "main"};
    VkPipelineVertexInputStateCreateInfo vin{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE; rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO}; ds.depthTestEnable = df != VK_FORMAT_UNDEFINED; ds.depthWriteEnable = ds.depthTestEnable; ds.depthCompareOp = VK_COMPARE_OP_ALWAYS;
    VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 0xF; VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = cf != VK_FORMAT_UNDEFINED ? 1 : 0; cb.pAttachments = &ba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}; VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dy.dynamicStateCount = 2; dy.pDynamicStates = dyn;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = cf != VK_FORMAT_UNDEFINED ? 1 : 0; ri.pColorAttachmentFormats = &cf; ri.depthAttachmentFormat = df; ri.stencilAttachmentFormat = HasSt(df) ? df : VK_FORMAT_UNDEFINED;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &ri}; gi.stageCount = cf != VK_FORMAT_UNDEFINED ? 2 : 1; gi.pStages = st; gi.pVertexInputState = &vin; gi.pInputAssemblyState = &ia; gi.pViewportState = &vp; gi.pRasterizationState = &rs;
    gi.pMultisampleState = &ms; gi.pDepthStencilState = &ds; gi.pColorBlendState = &cb; gi.pDynamicState = &dy; gi.layout = g.pipeLayout;
    VkPipeline p; V9_CHECK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &p)); s_pipes[key] = p; return p;
}
static uint32_t Pk(int r, int gg, int b, int a = 255) { return (uint32_t)r | ((uint32_t)gg << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24); }
static uint32_t Argb(int r, int gg, int b, int a = 255) { return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)gg << 8) | (uint32_t)b; }
// dibuja un rect en pixeles del target actual (tras PassEnsureOpen). Para mode!=FLAT: view/layout de la textura muestreada (ya transicionada).
static void Rect(float x0, float y0, float x1, float y1, uint32_t col, float z, int mode, VkImageView view = VK_NULL_HANDLE, VkImageLayout lay = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, bool noColorFs = false) {
    PassFormat pf; VkCommandBuffer c = PassEnsureOpen(&pf);
    vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipe(mode, pf.color, pf.depth));
    VkViewport v{0, 0, (float)pf.w, (float)pf.h, 0, 1}; VkRect2D sc{{0, 0}, {pf.w, pf.h}}; vkCmdSetViewport(c, 0, 1, &v); vkCmdSetScissor(c, 0, 1, &sc);
    if (mode != M_FLAT) {
        VkDescriptorImageInfo ii{s_samp, view, lay}; VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w.dstBinding = V9_B_PS_SAMPLER0; w.descriptorCount = 1; w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
        vkCmdPushDescriptorSetKHR(c, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipeLayout, 0, 1, &w);
    }
    struct { float r[4]; uint32_t col; float z; uint32_t pad[2]; } pc = {{x0 * 2 / pf.w - 1, y0 * 2 / pf.h - 1, x1 * 2 / pf.w - 1, y1 * 2 / pf.h - 1}, col, z, {0, 0}};
    vkCmdPushConstants(c, g.pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc); vkCmdDraw(c, 4, 1, 0, 0);
}
static std::vector<uint8_t> Rd(Surf *s) { std::vector<uint8_t> o((size_t)s->w * s->h * 4, 0xEE); bool ok = g9::GetRenderTargetData(s, o.data(), s->w * 4); CHECK(ok, "GetRenderTargetData"); return o; }
struct Img { int w, h; std::vector<uint8_t> p; Img(int w_, int h_, uint32_t bg) : w(w_), h(h_), p((size_t)w_ * h_ * 4) { fill(0, 0, w, h, bg); }
    void fill(int x0, int y0, int x1, int y1, uint32_t rgba) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { uint8_t *q = &p[((size_t)y * w + x) * 4]; q[0] = (rgba >> 16) & 255; q[1] = (rgba >> 8) & 255; q[2] = rgba & 255; q[3] = rgba >> 24; } } };   // memoria BGRA; rgba = Pk() NO: se pasa Pk() => r en bits bajos
static void Fill(Img &im, int x0, int y0, int x1, int y1, int r, int g_, int b, int a = 255) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { uint8_t *q = &im.p[((size_t)y * im.w + x) * 4]; q[0] = (uint8_t)b; q[1] = (uint8_t)g_; q[2] = (uint8_t)r; q[3] = (uint8_t)a; } }
static int Cmp(const char *what, const std::vector<uint8_t> &got, const std::vector<uint8_t> &exp, int w, int tol = 0) {
    int bad = 0, first = -1, worst = 0; if (got.size() != exp.size()) { CHECK(false, "%s: tamanos distintos", what); return -1; }
    for (size_t i = 0; i < got.size() / 4; i++) { int d = 0; for (int k = 0; k < 4; k++) d = std::max(d, abs((int)got[i * 4 + k] - (int)exp[i * 4 + k])); if (d > tol) { bad++; if (first < 0) first = (int)i; } worst = std::max(worst, d); }
    printf("  [%s] pixeles distintos (tol=%d): %d de %zu ; max |d|=%d", what, tol, bad, got.size() / 4, worst);
    if (bad) printf(" ; primero en (%d,%d): got BGRA=%d,%d,%d,%d exp=%d,%d,%d,%d", first % w, first / w, got[first * 4], got[first * 4 + 1], got[first * 4 + 2], got[first * 4 + 3], exp[first * 4], exp[first * 4 + 1], exp[first * 4 + 2], exp[first * 4 + 3]);
    printf("\n"); CHECK(bad == 0, "%s: %d pixeles distintos", what, bad); return bad;
}
static v9::PassDebugCounters Dbg() { return v9::PassDebug(); }

int main(int argc, char **argv) {
    std::string outDir = argc > 1 ? argv[1] : "."; const VkFormat BGRA = VK_FORMAT_B8G8R8A8_UNORM;
    g9::InitDesc d; d.w = 64; d.h = 64; d.wsi = g9::WSI_NONE;
    if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_pass] Info: %s ; depthFmt=%d\n", g9::Info(), (int)g.depthFmt);
    v9::PassSetBackbufferSize(64, 64);
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sci.magFilter = sci.minFilter = VK_FILTER_NEAREST; sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; V9_CHECK(vkCreateSampler(g.dev, &sci, nullptr, &s_samp));
    Surf *bbc = g9::SurfBackbuffer(false); CHECK(bbc && bbc->w == 64, "backbuffer");

    // ===================================================== 1. render a textura y su muestreo (+ ReadbackRGBA/PNG del backbuffer)
    printf("[1] render a textura y muestreo\n");
    {
        Tex *A = MakeTex(0, 64, 64, BGRA, D3DFMT_A8R8G8B8, false); Surf *sA = g9::SurfFromTex(A, 0, 0, 64, 64);
        g9::SetRenderTarget(0, sA); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(0, 0, 255), 0, 0); Rect(16, 16, 48, 48, Pk(255, 0, 0), 0, M_FLAT);
        g9::SetRenderTarget(0, bbc); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(0, 0, 0), 0, 0);
        PassTransitionForSample(A); Rect(0, 0, 64, 64, 0, 0, M_TEX, A->view);
        Img e(64, 64, 0); Fill(e, 0, 0, 64, 64, 0, 0, 255); Fill(e, 16, 16, 48, 48, 255, 0, 0);
        Cmp("RT->tex->backbuffer", Rd(bbc), e.p, 64);
        // 6. GetRenderTargetData con pitch mayor que el ancho: no debe tocar el relleno
        std::vector<uint8_t> big((size_t)(64 * 4 + 16) * 64, 0xCD); CHECK(g9::GetRenderTargetData(bbc, big.data(), 64 * 4 + 16), "GRTD pitch");
        int badPad = 0, badPx = 0; for (int y = 0; y < 64; y++) { for (int k = 0; k < 16; k++) badPad += big[(size_t)y * 272 + 256 + k] != 0xCD; badPx += memcmp(&big[(size_t)y * 272], &e.p[(size_t)y * 256], 256) != 0; }
        printf("  [6 GetRenderTargetData pitch=272] filas distintas=%d ; bytes de relleno tocados=%d\n", badPx, badPad); CHECK(!badPad && !badPx, "GRTD pitch");
        // ReadbackRGBA / PNG
        std::vector<uint8_t> rgba; int w = 0, h = 0; CHECK(g9::ReadbackRGBA(rgba, &w, &h) && w == 64 && h == 64, "ReadbackRGBA");
        std::vector<uint8_t> er(64 * 64 * 4); for (int i = 0; i < 64 * 64; i++) { er[i * 4] = e.p[i * 4 + 2]; er[i * 4 + 1] = e.p[i * 4 + 1]; er[i * 4 + 2] = e.p[i * 4]; er[i * 4 + 3] = e.p[i * 4 + 3]; }
        Cmp("ReadbackRGBA (RGBA)", rgba, er, 64);
        std::string png = outDir + "/t_pass_bb.png", raw = outDir + "/t_pass_bb.rgba"; CHECK(g9::ReadbackPNG(png.c_str(), &w, &h), "ReadbackPNG");
        FILE *f = fopen(raw.c_str(), "wb"); if (f) { fwrite(rgba.data(), 1, rgba.size(), f); fclose(f); } printf("  PNG: %s  RAW: %s\n", png.c_str(), raw.c_str());
        g9::SetRenderTarget(0, bbc); g9::Release(sA); FreeTex(A);   // A se libera tras la GPU: Release de Surf es diferido, FreeTex directo tras espera
    }
    v9::WaitIdle();

    // ===================================================== 2. las 6 caras de un cubo
    printf("[2] cubo: 6 caras\n");
    {
        Tex *C = MakeTex(2, 16, 16, BGRA, D3DFMT_A8R8G8B8, false); Surf *fs[6]; const int base[6][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 255, 255}, {255, 0, 255}}, inner[6][3] = {{10, 20, 30}, {40, 50, 60}, {70, 80, 90}, {100, 110, 120}, {130, 140, 150}, {160, 170, 180}};
        for (int i = 0; i < 6; i++) { fs[i] = g9::SurfFromTex(C, i, 0, 16, 16); CHECK(fs[i] != nullptr, "SurfFromTex cara %d", i); }
        for (int i = 0; i < 6; i++) { g9::SetRenderTarget(0, fs[i]); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(base[i][0], base[i][1], base[i][2]), 0, 0); Rect(4, 4, 12, 12, Pk(inner[i][0], inner[i][1], inner[i][2]), 0, M_FLAT); }
        int badFaces = 0;
        for (int i = 0; i < 6; i++) { Img e(16, 16, 0); Fill(e, 0, 0, 16, 16, base[i][0], base[i][1], base[i][2]); Fill(e, 4, 4, 12, 12, inner[i][0], inner[i][1], inner[i][2]); char nm[32]; snprintf(nm, sizeof nm, "cara %d", i); badFaces += Cmp(nm, Rd(fs[i]), e.p, 16) != 0; }
        Surf *R6 = g9::SurfCreate(6, 1, D3DFMT_A8R8G8B8, false); g9::SetRenderTarget(0, R6); PassTransitionForSample(C); Rect(0, 0, 6, 1, 0, 0, M_CUBE, C->view);
        Img e(6, 1, 0); for (int i = 0; i < 6; i++) Fill(e, i, 0, i + 1, 1, inner[i][0], inner[i][1], inner[i][2]);
        Cmp("muestreo del cubo (+X -X +Y -Y +Z -Z)", Rd(R6), e.p, 6);
        g9::SetRenderTarget(0, bbc); for (int i = 0; i < 6; i++) g9::Release(fs[i]); g9::Release(R6); v9::WaitIdle(); FreeTex(C);
    }

    // ===================================================== 3. pass solo de depth y su muestreo (INTZ)
    printf("[3] pass solo de depth + muestreo\n");
    {
        Tex *D = MakeTex(0, 64, 64, g.depthFmt, D3DFMT_D24S8, true); Surf *sD = g9::SurfFromTex(D, 0, 0, 64, 64); CHECK(sD && sD->depth, "SurfFromTex depth");
        Surf *R = g9::SurfCreate(64, 64, D3DFMT_A8R8G8B8, false); uint32_t p0 = Dbg().passes; uint32_t c0 = Dbg().loadClear;
        v9::PassSetDepthOnly(true); g9::SetDepthStencil(sD); g9::Clear(0, nullptr, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1.0f, 0);
        Rect(0, 0, 32, 64, 0, 0.25f, M_FLAT);                    // z=0.25 en la mitad izquierda (pass SIN color: PassFormat.color==UNDEFINED)
        PassFormat pf; PassEnsureOpen(&pf); CHECK(pf.color == VK_FORMAT_UNDEFINED && pf.depth == g.depthFmt, "PassFormat depth-only color=%d depth=%d", (int)pf.color, (int)pf.depth);
        v9::PassSetDepthOnly(false); g9::SetDepthStencil(nullptr);
        printf("  passes del pass depth-only: %u ; loadOp CLEAR: %u\n", Dbg().passes - p0, Dbg().loadClear - c0); CHECK(Dbg().passes - p0 == 1 && Dbg().loadClear - c0 >= 1, "pass depth-only");
        g9::SetRenderTarget(0, R); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(0, 0, 0), 0, 0);
        PassTransitionForSample(D); Rect(0, 0, 64, 64, 0, 0, M_DEPTH, D->view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        Img e(64, 64, 0); Fill(e, 0, 0, 64, 64, 255, 255, 255); Fill(e, 0, 0, 32, 64, 64, 64, 64);   // 0.25 -> 64 (UNORM8), 1.0 -> 255
        Cmp("depth muestreado (0.25 izq / 1.0 der)", Rd(R), e.p, 64);
        g9::SetRenderTarget(0, bbc); g9::Release(R); g9::Release(sD); v9::WaitIdle(); FreeTex(D);
    }

    // ===================================================== 4. Clear con rects
    printf("[4] Clear con rects\n");
    {
        Surf *R = g9::SurfCreate(64, 64, D3DFMT_A8R8G8B8, false); Surf *DS = g9::SurfCreate(64, 64, D3DFMT_D24S8, true); CHECK(R && DS, "SurfCreate");
        g9::SetRenderTarget(0, R); g9::SetDepthStencil(DS);
        g9::Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, Argb(255, 0, 0), 1.f, 0);
        D3DRECT rc[2] = {{8, 8, 24, 24}, {40, 16, 56, 48}}; g9::SetRenderTarget(0, R);
        uint32_t ca0 = Dbg().clearAttachments; g9::Clear(1, &rc[0], D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, Argb(0, 255, 0), 0.5f, 0); g9::Clear(1, &rc[1], D3DCLEAR_TARGET | D3DCLEAR_STENCIL, Argb(0, 0, 255), 1.f, 7);
        Img e(64, 64, 0); Fill(e, 0, 0, 64, 64, 255, 0, 0); Fill(e, 8, 8, 24, 24, 0, 255, 0); Fill(e, 40, 16, 56, 48, 0, 0, 255);
        Cmp("clear completo + 2 rects", Rd(R), e.p, 64); printf("  vkCmdClearAttachments usados: %u\n", Dbg().clearAttachments - ca0); CHECK(Dbg().clearAttachments - ca0 == 2, "clearAttachments");
        // clear completo con un pass ya abierto (tras dibujar) => vkCmdClearAttachments dentro del pass
        Rect(0, 0, 64, 64, Pk(1, 2, 3), 0, M_FLAT); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(255, 255, 255), 1.f, 0);
        Img w(64, 64, 0); Fill(w, 0, 0, 64, 64, 255, 255, 255); Cmp("clear completo con pass abierto", Rd(R), w.p, 64);
        g9::SetDepthStencil(nullptr); g9::SetRenderTarget(0, bbc); g9::Release(R); g9::Release(DS);
    }

    // ===================================================== 5. StretchRect point/lineal + UpdateSurface
    printf("[5] StretchRect + UpdateSurface\n");
    {
        Tex *S = MakeTex(0, 8, 8, BGRA, D3DFMT_A8R8G8B8, false); Img src(8, 8, 0);
        for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) Fill(src, x, y, x + 1, y + 1, x * 30 + 5, y * 30 + 5, ((x ^ y) * 20 + 7) & 255);
        UploadBGRA(S, src.p.data()); Surf *sS = g9::SurfFromTex(S, 0, 0, 8, 8);
        Surf *Dp = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false), *Dl = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false), *D4 = g9::SurfCreate(4, 4, D3DFMT_A8R8G8B8, false);
        g9::StretchRect(sS, nullptr, Dp, nullptr, D3DTEXF_POINT);
        Img ep(16, 16, 0); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) memcpy(&ep.p[((size_t)y * 16 + x) * 4], &src.p[((size_t)(y / 2) * 8 + x / 2) * 4], 4);
        Cmp("StretchRect POINT 8x8->16x16 (replicado)", Rd(Dp), ep.p, 16);
        g9::StretchRect(sS, nullptr, Dl, nullptr, D3DTEXF_LINEAR);
        Img el(16, 16, 0); for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            float u = (x + .5f) / 2 - .5f, v = (y + .5f) / 2 - .5f; int x0 = (int)floorf(u), y0 = (int)floorf(v); float fx = u - x0, fy = v - y0; auto at = [&](int xx, int yy, int c) { xx = std::min(7, std::max(0, xx)); yy = std::min(7, std::max(0, yy)); return (float)src.p[((size_t)yy * 8 + xx) * 4 + c]; };
            for (int c = 0; c < 4; c++) el.p[((size_t)y * 16 + x) * 4 + c] = (uint8_t)lroundf(at(x0, y0, c) * (1 - fx) * (1 - fy) + at(x0 + 1, y0, c) * fx * (1 - fy) + at(x0, y0 + 1, c) * (1 - fx) * fy + at(x0 + 1, y0 + 1, c) * fx * fy); }
        Cmp("StretchRect LINEAR 8x8->16x16 (bilineal CPU, tol 2)", Rd(Dl), el.p, 16, 2);
        g9::StretchRect(sS, nullptr, D4, nullptr, D3DTEXF_LINEAR);
        Img e4(4, 4, 0); for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) for (int c = 0; c < 4; c++) { int s = 0; for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) s += src.p[((size_t)(2 * y + dy) * 8 + 2 * x + dx) * 4 + c]; e4.p[((size_t)y * 4 + x) * 4 + c] = (uint8_t)lroundf(s / 4.f); }
        Cmp("StretchRect LINEAR 8x8->4x4 (caja 2x2, tol 1)", Rd(D4), e4.p, 4, 1);
        RECT sr = {2, 2, 6, 6}, dr = {8, 8, 16, 16}; g9::StretchRect(sS, &sr, Dp, &dr, D3DTEXF_POINT);
        for (int y = 8; y < 16; y++) for (int x = 8; x < 16; x++) memcpy(&ep.p[((size_t)y * 16 + x) * 4], &src.p[((size_t)(2 + (y - 8) / 2) * 8 + 2 + (x - 8) / 2) * 4], 4);
        Cmp("StretchRect con sub-rects", Rd(Dp), ep.p, 16);
        Surf *U = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false); g9::SetRenderTarget(0, U); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(0, 0, 0), 0, 0);
        RECT usr = {1, 1, 5, 5}; POINT up = {4, 4}; g9::UpdateSurface(sS, &usr, U, &up);
        Img eu(16, 16, 0); Fill(eu, 0, 0, 16, 16, 0, 0, 0); for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) memcpy(&eu.p[((size_t)(4 + y) * 16 + 4 + x) * 4], &src.p[((size_t)(1 + y) * 8 + 1 + x) * 4], 4);
        Cmp("UpdateSurface sub-rect (1,1,5,5)->(4,4)", Rd(U), eu.p, 16);
        g9::SetRenderTarget(0, bbc); for (Surf *s : {sS, Dp, Dl, D4, U}) g9::Release(s); v9::WaitIdle(); FreeTex(S);
    }

    // ===================================================== 7. passes = 5 en un guion de 5 cambios de target (+ Present con backbuffer)
    printf("[7] contador de passes\n");
    {
        Surf *P1 = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false), *P2 = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false), *P3 = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false);
        g9::SetRenderTarget(0, bbc); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(9, 9, 9), 0, 0); g9::Present();   // cierra el frame (usa PassBackbufferForPresent) y pone a 0 los contadores
        const g9::Stats &st = g9::GetStats(); CHECK(st.passes == 0, "contadores por frame no reiniciados (passes=%u)", st.passes);
        uint32_t pd0 = Dbg().passes;
        g9::SetRenderTarget(0, P1); g9::Clear(0, nullptr, D3DCLEAR_TARGET, 0x00000000, 0, 0); Rect(0, 0, 8, 8, Pk(255, 0, 0), 0, M_FLAT); Rect(8, 8, 16, 16, Pk(255, 0, 0), 0, M_FLAT);
        g9::SetRenderTarget(0, P2); Rect(0, 0, 8, 8, Pk(0, 255, 0), 0, M_FLAT);
        g9::SetRenderTarget(0, P1); Rect(0, 8, 8, 16, Pk(0, 0, 255), 0, M_FLAT);
        g9::SetRenderTarget(0, P3); Rect(0, 0, 16, 16, Pk(1, 1, 1), 0, M_FLAT); Rect(0, 0, 4, 4, Pk(2, 2, 2), 0, M_FLAT);
        g9::SetRenderTarget(0, bbc); g9::SetRenderTarget(0, bbc); Rect(0, 0, 64, 64, Pk(7, 7, 7), 0, M_FLAT);
        PassFlush();
        printf("  guion: P1,P2,P1,P3,backbuffer (con 9 draws y un SetRenderTarget repetido) -> Stats.passes=%u (esperado 5) ; PassDebug.passes=%u ; Stats.loads=%u (P1 reabierto + backbuffer)\n", st.passes, Dbg().passes - pd0, st.loads);
        CHECK(st.passes == 5, "passes=%u != 5", st.passes); CHECK(Dbg().passes - pd0 == 5, "debug passes");
        Img e(16, 16, 0); Fill(e, 0, 0, 16, 16, 0, 0, 0, 0); Fill(e, 0, 0, 8, 8, 255, 0, 0); Fill(e, 8, 8, 16, 16, 255, 0, 0); Fill(e, 0, 8, 8, 16, 0, 0, 255);
        Cmp("P1 conserva contenido entre passes (LOAD)", Rd(P1), e.p, 16);   // la zona sin dibujar no se comprueba por separado: ver abajo
        g9::Present();   // otro frame completo con backbuffer: layout TRANSFER_SRC -> ATTACHMENT sin errores
        g9::SetRenderTarget(0, bbc); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(30, 40, 50), 0, 0); Rect(8, 8, 24, 24, Pk(200, 100, 50), 0, M_FLAT);
        Img eb(64, 64, 0); Fill(eb, 0, 0, 64, 64, 30, 40, 50); Fill(eb, 8, 8, 24, 24, 200, 100, 50); Cmp("backbuffer tras Present", Rd(bbc), eb.p, 64);
        for (Surf *s : {P1, P2, P3}) g9::Release(s);
    }

    // ===================================================== 8. Clear completo antes del primer draw => loadOp=CLEAR
    printf("[8] loadOp\n");
    {
        Surf *Q1 = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false), *Q2 = g9::SurfCreate(16, 16, D3DFMT_A8R8G8B8, false); auto D0 = Dbg();
        g9::SetRenderTarget(0, Q1); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(1, 2, 3), 0, 0); Rect(0, 0, 8, 8, Pk(9, 9, 9), 0, M_FLAT);
        auto D1 = Dbg(); printf("  a) Clear completo + draw: loadOp CLEAR +%u, LOAD +%u, DONT_CARE +%u\n", D1.loadClear - D0.loadClear, D1.loadLoad - D0.loadLoad, D1.loadDontCare - D0.loadDontCare);
        CHECK(D1.loadClear - D0.loadClear == 1 && D1.loadLoad == D0.loadLoad, "Clear completo antes del primer draw debe dar loadOp=CLEAR");
        g9::SetRenderTarget(0, Q2); Rect(0, 0, 4, 4, Pk(9, 9, 9), 0, M_FLAT); auto D2 = Dbg(); printf("  b) draw sin clear en una superficie nueva: LOAD +%u, DONT_CARE +%u (contenido indefinido)\n", D2.loadLoad - D1.loadLoad, D2.loadDontCare - D1.loadDontCare);
        CHECK(D2.loadDontCare - D1.loadDontCare == 1 && D2.loadLoad == D1.loadLoad, "superficie nueva sin clear => DONT_CARE");
        g9::SetRenderTarget(0, Q1); Rect(8, 8, 12, 12, Pk(9, 9, 9), 0, M_FLAT); auto D3 = Dbg(); printf("  c) volver a Q1 sin clear: LOAD +%u, CLEAR +%u\n", D3.loadLoad - D2.loadLoad, D3.loadClear - D2.loadClear);
        CHECK(D3.loadLoad - D2.loadLoad == 1 && D3.loadClear == D2.loadClear, "reapertura => LOAD");
        D3DRECT rc = {0, 0, 4, 4}; g9::SetRenderTarget(0, Q2); g9::Clear(1, &rc, D3DCLEAR_TARGET, Argb(5, 5, 5), 0, 0); Rect(8, 8, 12, 12, Pk(9, 9, 9), 0, M_FLAT);
        auto D4 = Dbg(); printf("  d) Clear con rect parcial + draw: LOAD +%u, CLEAR +%u, ClearAttachments +%u\n", D4.loadLoad - D3.loadLoad, D4.loadClear - D3.loadClear, D4.clearAttachments - D3.clearAttachments);
        CHECK(D4.loadLoad - D3.loadLoad == 1 && D4.loadClear == D3.loadClear && D4.clearAttachments - D3.clearAttachments == 1, "clear parcial => LOAD + ClearAttachments");
        g9::SetRenderTarget(0, Q1); g9::Clear(0, nullptr, D3DCLEAR_TARGET, Argb(7, 7, 7), 0, 0); g9::SetRenderTarget(0, Q2); auto D5 = Dbg();
        printf("  e) Clear completo y cambio de target sin dibujar: pass de solo-clear (deferredClears +%u, CLEAR +%u, passes +%u)\n", D5.deferredClears - D4.deferredClears, D5.loadClear - D4.loadClear, D5.passes - D4.passes);
        CHECK(D5.deferredClears - D4.deferredClears == 1 && D5.loadClear - D4.loadClear == 1, "clear pendiente materializado");
        Img e(16, 16, 0); Fill(e, 0, 0, 16, 16, 7, 7, 7); Cmp("Q1 tras clear materializado", Rd(Q1), e.p, 16);
        g9::SetRenderTarget(0, bbc); g9::Release(Q1); g9::Release(Q2);
    }

    // ----------------------------------------------------------------------------------------------------- cierre
    v9::PassShutdown(); v9::WaitIdle();
    for (auto &p : s_pipes) vkDestroyPipeline(g.dev, p.second, nullptr);
    if (s_vs) { vkDestroyShaderModule(g.dev, s_vs, nullptr); for (auto m : s_fs) vkDestroyShaderModule(g.dev, m, nullptr); }
    for (auto &b : s_stage) vmaDestroyBuffer(g.vma, b.first, b.second); vkDestroySampler(g.dev, s_samp, nullptr);
    uint32_t verr = v9::DevValidationErrors(); printf("[t_pass] errores de validacion: %u (validacion %s)\n", verr, g.validation ? "ACTIVA" : "desactivada: usar V9_VALIDATE=1");
    CHECK(verr == 0, "errores de validacion"); CHECK(g.validation, "ejecutar con V9_VALIDATE=1");
    g9::Shutdown(); verr = v9::DevValidationErrors(); CHECK(verr == 0, "errores de validacion en Shutdown");
    printf("[t_pass] %d comprobaciones, %d fallos -> %s\n", checks, fails, fails ? "FALLO" : "OK"); return fails ? 1 : 0;
}

/* GLSL de los shaders embebidos (glslangValidator -V):
// q.vert
#version 450
layout(push_constant) uniform PC { vec4 r; uint col; float z; uvec2 pad; } pc;
layout(location=0) out vec2 uv; layout(location=1) flat out vec4 col;
void main(){ vec2 c = vec2(float(gl_VertexIndex & 1), float((gl_VertexIndex >> 1) & 1)); gl_Position = vec4(mix(pc.r.xy, pc.r.zw, c), pc.z, 1.0); uv = c; col = unpackUnorm4x8(pc.col); }
// flat.frag:  o = col;
// tex.frag:   layout(set=0,binding=2) uniform sampler2D t;  o = texture(t, uv);
// depth.frag: layout(set=0,binding=2) uniform sampler2D t;  float d = texture(t, uv).r; o = vec4(d,d,d,1);
// cube.frag:  layout(set=0,binding=2) uniform samplerCube t; int i = int(gl_FragCoord.x); o = texture(t, dir[i]);  // dir = +X,-X,+Y,-Y,+Z,-Z
*/
