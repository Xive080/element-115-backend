// t_present.cpp [T08a] -- prueba del blit de presentacion SIN ventana: PresentLayout (calculo puro) + PresentRecord sobre una imagen
// destino propia con cada currentTransform (0/90/180/270) y tamanos distintos. Lee de vuelta y compara EXACTO:
//   - las barras del letterbox son (0,0,0,255); - los marcadores de esquina del origen (TL rojo, TR verde, BL azul, BR blanco)
//     aparecen en la esquina fisica que corresponde a la rotacion horaria del transform (SUPUESTO de convencion, ver vk_present.cpp).
// Uso: t_present   (sale con 1 si algo falla o hay errores de validacion)
#include "../vk_internal.h"
#include "t_window_win.h"
#include <string.h>
using namespace v9;
namespace v9 { void PresentShutdown(); void PresentLayout(uint32_t, uint32_t, uint32_t, uint32_t, VkSurfaceTransformFlagBitsKHR, int[4], int *); }
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "FALLO: "); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)
static void Barrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = s0; b.srcAccessMask = a0; b.dstStageMask = s1; b.dstAccessMask = a1; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
struct Px { uint8_t b, g, r, a; };
static void Pattern(Px *p, int W, int H) {   // zonas planas de colores distintos + marcadores 64x64 en las esquinas
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        Px q{(uint8_t)(100 + (x * 40 / W)), (uint8_t)(100 + (y * 40 / H)), 120, 255};
        bool l = x < 64, r = x >= W - 64, t = y < 64, b = y >= H - 64;
        if (l && t) q = {0, 0, 255, 255}; else if (r && t) q = {0, 255, 0, 255}; else if (l && b) q = {255, 0, 0, 255}; else if (r && b) q = {255, 255, 255, 255};
        p[(size_t)y * W + x] = q;
    }
}
int main() {
    const int W = 1280, H = 720;
    // Se inicia con un CAMetalLayer suelto (sin ventana) SOLO para que el dispositivo habilite VK_KHR_swapchain: sin ella el layout
    // PRESENT_SRC_KHR (con el que PresentRecord deja el destino) no es valido en barreras. El destino de las pruebas es una imagen propia.
    void *layerPtr = WinOpen(64, 64, 0);
    g9::InitDesc d; d.w = W; d.h = H; d.wsi = g9::WSI_METAL_LAYER; d.window = layerPtr; d.validate = true;
    if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    // ---- calculo puro: casos conocidos
    { int r[4], m; PresentLayout(2000, 1000, 1280, 720, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, r, &m);
      printf("[t_present] layout 2000x1000: rect=(%d,%d,%d,%d) mode=%d\n", r[0], r[1], r[2], r[3], m); CHECK(r[0] == 111 && r[1] == 0 && r[2] == 1778 && r[3] == 1000 && m == 0, "layout 2000x1000"); }
    { int r[4], m; PresentLayout(1280, 720, 1280, 720, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, r, &m); CHECK(r[0] == 0 && r[1] == 0 && r[2] == 1280 && r[3] == 720, "layout 1:1"); }
    { int r[4], m; PresentLayout(720, 1280, 1280, 720, VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR, r, &m); printf("[t_present] layout 720x1280 rot90: rect=(%d,%d,%d,%d) mode=%d\n", r[0], r[1], r[2], r[3], m); CHECK(r[0] == 0 && r[1] == 0 && r[2] == 720 && r[3] == 1280 && m == 1, "layout rot90 1:1 (imagen 720x1280)"); }
    // ---- origen
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = g.colorFmt; ici.extent = {W, H, 1}; ici.mipLevels = 1; ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; VkImage src; VmaAllocation sa; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &src, &sa, nullptr));
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vci.image = src; vci.viewType = VK_IMAGE_VIEW_TYPE_2D; vci.format = g.colorFmt; vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView srcView; V9_CHECK(vkCreateImageView(g.dev, &vci, nullptr, &srcView));
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)W * H * 4; bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; VmaAllocationInfo inf;
    VkBuffer stg; VmaAllocation stgA; V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &stg, &stgA, &inf)); Pattern((Px *)inf.pMappedData, W, H);
    VkImageLayout srcLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    {   VkCommandBuffer c = FrameCmd();
        Barrier(c, src, srcLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
        VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {W, H, 1}; vkCmdCopyBufferToImage(c, stg, src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
        Barrier(c, src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
        srcLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; }
    struct Case { int tw, th; VkSurfaceTransformFlagBitsKHR tr; const char *name; };
    Case cases[] = {{1280, 720, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, "1:1 identity"}, {2000, 1000, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, "2000x1000 identity (pillarbox)"},
                    {1000, 1000, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, "1000x1000 identity (letterbox)"}, {720, 1280, VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR, "720x1280 rot90"},
                    {1280, 720, VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR, "1280x720 rot180"}, {1080, 2400, VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR, "1080x2400 rot270 (letterbox)"},
                    {1500, 900, VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR, "1500x900 rot90 (letterbox)"}};
    for (auto &cs : cases) {
        VkImageCreateInfo ti = ici; ti.extent = {(uint32_t)cs.tw, (uint32_t)cs.th, 1}; ti.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT; VkImage tim; VmaAllocation ta; V9_CHECK(vmaCreateImage(g.vma, &ti, &aci, &tim, &ta, nullptr));
        VkImageViewCreateInfo tv = vci; tv.image = tim; VkImageView tview; V9_CHECK(vkCreateImageView(g.dev, &tv, nullptr, &tview));
        VkBufferCreateInfo rci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; rci.size = (VkDeviceSize)cs.tw * cs.th * 4; rci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        VmaAllocationCreateInfo rai{}; rai.usage = VMA_MEMORY_USAGE_AUTO; rai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; VkBuffer rb; VmaAllocation ra; VmaAllocationInfo ri; V9_CHECK(vmaCreateBuffer(g.vma, &rci, &rai, &rb, &ra, &ri));
        VkCommandBuffer c = FrameCmd(); PresentTarget t; t.image = tim; t.view = tview; t.fmt = g.colorFmt; t.w = cs.tw; t.h = cs.th; t.transform = cs.tr; t.layoutBefore = VK_IMAGE_LAYOUT_UNDEFINED;
        PresentSrc ps; ps.image = src; ps.view = srcView; ps.fmt = g.colorFmt; ps.w = W; ps.h = H; ps.layout = srcLayout;
        PresentRecord(c, ps, t);
        Barrier(c, tim, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        VkBufferImageCopy rc{}; rc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; rc.imageExtent = {(uint32_t)cs.tw, (uint32_t)cs.th, 1}; vkCmdCopyImageToBuffer(c, tim, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &rc);
        uint64_t v = FrameSubmitPartial(); WaitTimeline(v); vmaInvalidateAllocation(g.vma, ra, 0, VK_WHOLE_SIZE);
        const Px *o = (const Px *)ri.pMappedData; int rect[4], mode; PresentLayout(cs.tw, cs.th, W, H, cs.tr, rect, &mode);
        // 1) barras exactamente negras
        long bars = 0, badBars = 0, inner = 0;
        for (int y = 0; y < cs.th; y++) for (int x = 0; x < cs.tw; x++) {
            bool inside = x >= rect[0] && x < rect[0] + rect[2] && y >= rect[1] && y < rect[1] + rect[3]; const Px &p = o[(size_t)y * cs.tw + x];
            if (!inside) { bars++; if (p.b || p.g || p.r || p.a != 255) badBars++; } else inner++;
        }
        // 2) esquinas: el marcador TL del origen debe caer en la esquina fisica rotada (horario); se mira un pixel a 8 px de la esquina del rect
        auto at = [&](int cx, int cy) -> Px { return o[(size_t)cy * cs.tw + cx]; };
        int x0 = rect[0], y0 = rect[1], x1 = rect[0] + rect[2] - 1, y1 = rect[1] + rect[3] - 1; const int in = 8;
        Px PC[4] = {at(x0 + in, y0 + in), at(x1 - in, y0 + in), at(x0 + in, y1 - in), at(x1 - in, y1 - in)};   // fisicas: [0]=arriba-izq [1]=arriba-der [2]=abajo-izq [3]=abajo-der
        // esquina logica -> indice fisico segun rotacion horaria: logicas TL,TR,BL,BR
        static const int mapRot[4][4] = {{0, 1, 2, 3}, {1, 3, 0, 2}, {3, 2, 1, 0}, {2, 0, 3, 1}};   // [modo][logica]
        Px want[4] = {{0, 0, 255, 255}, {0, 255, 0, 255}, {255, 0, 0, 255}, {255, 255, 255, 255}}; int badC = 0;
        for (int lg = 0; lg < 4; lg++) { Px a = PC[mapRot[mode][lg]], b = want[lg]; bool close = abs(a.b - b.b) <= 2 && abs(a.g - b.g) <= 2 && abs(a.r - b.r) <= 2; if (!close) badC++; }
        bool exact11 = (mode == 0 && rect[2] == W && rect[3] == H);
        long exactDiff = 0; if (exact11) { const Px *sp = (const Px *)inf.pMappedData; for (size_t i = 0; i < (size_t)W * H; i++) if (memcmp(&sp[i], &o[i], 4)) exactDiff++; }
        printf("[t_present] %-34s rect=(%d,%d,%d,%d) mode=%d barras=%ld (distintas de negro: %ld) interior=%ld esquinas_mal=%d%s\n", cs.name, rect[0], rect[1], rect[2], rect[3], mode, bars, badBars, inner, badC,
               exact11 ? (exactDiff ? " 1:1 NO exacto" : " 1:1 EXACTO (0 px distintos)") : "");
        CHECK(badBars == 0, "%s: %ld pixeles de barra no negros", cs.name, badBars); CHECK(badC == 0, "%s: esquinas mal orientadas (%d)", cs.name, badC); CHECK(exactDiff == 0, "%s: 1:1 no exacto (%ld)", cs.name, exactDiff);
        vmaDestroyBuffer(g.vma, rb, ra); vkDestroyImageView(g.dev, tview, nullptr); vmaDestroyImage(g.vma, tim, ta);
    }
    WaitIdle(); vmaDestroyBuffer(g.vma, stg, stgA); vkDestroyImageView(g.dev, srcView, nullptr); vmaDestroyImage(g.vma, src, sa);
    uint32_t ve = DevValidationErrors(); printf("[t_present] errores de validacion: %u\n", ve); CHECK(ve == 0, "errores de validacion");
    PresentShutdown(); g9::Shutdown(); printf(fails ? "[t_present] FALLO (%d)\n" : "[t_present] OK\n", fails); return fails ? 1 : 0;
}
