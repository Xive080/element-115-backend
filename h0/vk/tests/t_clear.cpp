// t_clear.cpp [T00] -- prueba minima del dispositivo Vulkan en el Mac (offscreen, sin ventana):
//   1. InitEx(WSI_NONE) con el perfil comun, imprime el informe de perfil (funciones requeridas presentes en MoltenVK)
//   2. clear (255,0,0) de una imagen 1280x720 B8G8R8A8, copia a buffer host, escribe PNG RGBA y lo compara EXACTO con una imagen
//      sintetica (255,0,0,255): numero de pixeles distintos = 0
//   3. ejecuta varios frames (FrameEnd) y comprueba la cola de destruccion diferida y el timeline
//   4. falla si hay errores de validacion (V9_VALIDATE=1 los cuenta)
// Uso: t_clear [salida.png]   (por defecto out_mac/t_clear.png)
#include "../vk_internal.h"
#include <zlib.h>
#include <string.h>

using namespace v9;

static uint32_t crc(const uint8_t *p, size_t n, uint32_t c = 0) { return (uint32_t)crc32(c, p, (uInt)n); }
static void put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 3; i >= 0; i--) o.push_back((v >> (8 * i)) & 255); }
static void chunk(std::vector<uint8_t> &o, const char *t, const std::vector<uint8_t> &d) {
    put32(o, (uint32_t)d.size()); std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end());
    o.insert(o.end(), td.begin(), td.end()); put32(o, crc(td.data(), td.size()));
}
static bool WritePNG(const char *path, const uint8_t *rgba, int w, int h) {
    std::vector<uint8_t> raw; raw.reserve((size_t)(w * 4 + 1) * h);
    for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4); }
    uLongf cl = compressBound((uLong)raw.size()); std::vector<uint8_t> comp(cl);
    if (compress2(comp.data(), &cl, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false; comp.resize(cl);
    std::vector<uint8_t> o = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, ih; put32(ih, w); put32(ih, h); ih.insert(ih.end(), {8, 6, 0, 0, 0});
    chunk(o, "IHDR", ih); chunk(o, "IDAT", comp); chunk(o, "IEND", {});
    FILE *f = fopen(path, "wb"); if (!f) return false; fwrite(o.data(), 1, o.size(), f); fclose(f); return true;
}
static void Barrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = s0; b.srcAccessMask = a0; b.dstStageMask = s1; b.dstAccessMask = a1; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FALLO: %s\n", msg); fails++; } } while (0)

int main(int argc, char **argv) {
    const char *out = argc > 1 ? argv[1] : "t_clear.png"; int fails = 0; const int W = 1280, H = 720;
    g9::InitDesc d; d.w = W; d.h = H; d.wsi = g9::WSI_NONE;
    if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
    printf("[t_clear] Info: %s\n", g9::Info());
    DevReportProfile(stdout);
    CHECK(DevProfileOk(), "perfil comun incompleto");
    CHECK(g.setLayout && g.pipeLayout && g.vma, "layout unico / VMA");

    // --- imagen + buffer de lectura
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = g.colorFmt; ici.extent = {W, H, 1}; ici.mipLevels = 1; ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; VkImage img; VmaAllocation ia; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &img, &ia, nullptr));
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)W * H * 4; bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VkBuffer rb; VmaAllocation ra; VmaAllocationInfo rinfo; V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &rb, &ra, &rinfo));

    VkCommandBuffer c = FrameCmd();
    Barrier(c, img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkClearColorValue cv; cv.float32[0] = 1.f; cv.float32[1] = 0.f; cv.float32[2] = 0.f; cv.float32[3] = 1.f;   // (255,0,0,255); el formato B8G8R8A8 reordena solo
    VkImageSubresourceRange rng{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; vkCmdClearColorImage(c, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &cv, 1, &rng);
    Barrier(c, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_CLEAR_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {W, H, 1}; vkCmdCopyImageToBuffer(c, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &bc);
    VkBufferMemoryBarrier2 hb{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2}; hb.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT; hb.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT; hb.dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT; hb.dstAccessMask = VK_ACCESS_2_HOST_READ_BIT;
    hb.srcQueueFamilyIndex = hb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; hb.buffer = rb; hb.size = VK_WHOLE_SIZE;
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.bufferMemoryBarrierCount = 1; di.pBufferMemoryBarriers = &hb; vkCmdPipelineBarrier2(c, &di);

    // --- cola de destruccion diferida: debe ejecutarse tras F+1 frames y no antes
    int destroyed = 0; DeferDestroy([&] { destroyed++; });
    uint64_t v = FrameSubmitPartial();            // submit parcial (mismo frame): prueba el camino de "anillo lleno"
    WaitTimeline(v);
    CHECK(TimelineDone() >= v, "timeline no avanza");
    CHECK(destroyed == 0, "DeferDestroy ejecutado antes de cerrar el frame");
    vmaInvalidateAllocation(g.vma, ra, 0, VK_WHOLE_SIZE);

    // --- BGRA -> RGBA, PNG, comparacion exacta con la imagen sintetica
    const uint8_t *src = (const uint8_t *)rinfo.pMappedData; std::vector<uint8_t> rgba((size_t)W * H * 4), exp((size_t)W * H * 4);
    for (size_t i = 0; i < (size_t)W * H; i++) { rgba[i * 4 + 0] = src[i * 4 + 2]; rgba[i * 4 + 1] = src[i * 4 + 1]; rgba[i * 4 + 2] = src[i * 4 + 0]; rgba[i * 4 + 3] = src[i * 4 + 3]; exp[i * 4 + 0] = 255; exp[i * 4 + 1] = 0; exp[i * 4 + 2] = 0; exp[i * 4 + 3] = 255; }
    size_t diff = 0; for (size_t i = 0; i < (size_t)W * H; i++) if (memcmp(&rgba[i * 4], &exp[i * 4], 4)) diff++;
    CHECK(WritePNG(out, rgba.data(), W, H), "escribir PNG");
    printf("[t_clear] PNG %dx%d -> %s ; pixeles distintos frente al sintetico (255,0,0,255): %zu\n", W, H, out, diff);
    CHECK(diff == 0, "el clear no coincide exacto");

    // --- frames: Present sin WSI = submit + siguiente frame; la destruccion diferida debe ocurrir al reutilizar el slot
    for (int i = 0; i <= FrameCount() + 1; i++) g9::Present();
    CHECK(destroyed == 1, "DeferDestroy no se ejecuto tras F+1 frames");
    CHECK(FrameNumber() == (uint64_t)FrameCount() + 2, "contador de frames");
    printf("[t_clear] frames=%llu F=%d timeline=%llu destroyed=%d\n", (unsigned long long)FrameNumber(), FrameCount(), (unsigned long long)TimelineDone(), destroyed);

    // --- Query EVENT del contrato
    g9::Query *q = g9::QueryCreate(8); g9::QueryIssue(q); bool qd = false; for (int i = 0; i < 1000 && !qd; i++) qd = g9::QueryDone(q, true);   // no bloqueante: se sondea
    CHECK(qd, "QueryDone(flush) no completa"); g9::Release(q);

    vmaDestroyBuffer(g.vma, rb, ra); vmaDestroyImage(g.vma, img, ia);
    uint32_t verr = DevValidationErrors();
    printf("[t_clear] errores de validacion: %u (validacion %s)\n", verr, g.validation ? "ACTIVA" : "desactivada: usar V9_VALIDATE=1");
    CHECK(verr == 0, "errores de validacion");
    g9::Shutdown();
    verr = DevValidationErrors(); CHECK(verr == 0, "errores de validacion en Shutdown");
    printf("[t_clear] %s\n", fails ? "FALLO" : "OK");
    return fails ? 1 : 0;
}
