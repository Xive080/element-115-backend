// t_window.cpp [T08a] -- prueba de la WSI del Mac con ventana REAL (NSWindow + NSView con CAMetalLayer) o con un layer suelto.
//   - presenta N frames (600) de un patron animado 1280x720 a traves de PresentRecord (letterbox) + WsiAcquire/WsiPresent
//   - a mitad de la prueba redimensiona la ventana: la swapchain debe recrearse (WsiSwapchainGen sube, SurfaceWidth cambia)
//   - registra el tiempo de frame (wall del bucle + el de la WSI entre presentaciones)
//   - --shot f.png: copia la imagen de swapchain (tras el blit, antes de presentar) en el frame 100; --shot2 f.png en el ultimo
//   - sale con 1 si hay errores de validacion o fallos
// El backbuffer del motor aun no existe (vk_pass.cpp es un stub de T00): el test crea SU imagen origen y la presenta con
// PresentRecord; para avanzar de frame llama g9::Present() (con el stub solo hace submit vacio + BeginFrame).
// La ventana la gestiona t_window_win.mm (Cocoa aparte). Uso: t_window [--frames N] [--size WxH] [--resize WxH] [--resize-at F] [--nowindow] [--shot a.png] [--shot2 b.png]
#include "../vk_internal.h"
#include "t_window_win.h"
#include <zlib.h>
#include <string.h>
#include <algorithm>
#include <mach/mach_time.h>

namespace v9 { uint32_t WsiSwapchainGen(); bool WsiFrameStats(uint64_t *, double *, double *, double *); }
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
static double NowMs() { static mach_timebase_info_data_t tb; if (!tb.denom) mach_timebase_info(&tb); return (double)mach_absolute_time() * tb.numer / tb.denom * 1e-6; }
static void Barrier(VkCommandBuffer c, VkImage img, VkImageLayout from, VkImageLayout to, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; b.srcStageMask = s0; b.srcAccessMask = a0; b.dstStageMask = s1; b.dstAccessMask = a1; b.oldLayout = from; b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo d{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; d.imageMemoryBarrierCount = 1; d.pImageMemoryBarriers = &b; vkCmdPipelineBarrier2(c, &d);
}
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FALLO: %s\n", msg); fails++; } } while (0)

// patron BGRA: degradado + barra animada + marcadores de esquina (TL rojo, TR verde, BL azul, BR blanco, 64x64)
static void MakePattern(uint8_t *p, int W, int H, int frame) {
    int bx = (frame * 8) % (W - 32);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        uint8_t *q = p + ((size_t)y * W + x) * 4; q[0] = 128; q[1] = (uint8_t)(y * 255 / (H - 1)); q[2] = (uint8_t)(x * 255 / (W - 1)); q[3] = 255;
        if (x >= bx && x < bx + 32) { q[0] = 0; q[1] = 255; q[2] = 255; }
        bool l = x < 64, r = x >= W - 64, t = y < 64, b = y >= H - 64;
        if (l && t) { q[0] = 0; q[1] = 0; q[2] = 255; } else if (r && t) { q[0] = 0; q[1] = 255; q[2] = 0; }
        else if (l && b) { q[0] = 255; q[1] = 0; q[2] = 0; } else if (r && b) { q[0] = 255; q[1] = 255; q[2] = 255; }
    }
}

int main(int argc, char **argv) {
    int frames = 600, iw = 1000, ih = 500, rw = 800, rh = 600, resizeAt = 300, rot = 0; bool nowin = false; const char *shot1 = nullptr, *shot2 = nullptr;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--frames" && i + 1 < argc) frames = atoi(argv[++i]);
        else if (a == "--size" && i + 1 < argc) sscanf(argv[++i], "%dx%d", &iw, &ih);
        else if (a == "--resize" && i + 1 < argc) sscanf(argv[++i], "%dx%d", &rw, &rh);
        else if (a == "--resize-at" && i + 1 < argc) resizeAt = atoi(argv[++i]);
        else if (a == "--nowindow") nowin = true;
        else if (a == "--shot" && i + 1 < argc) shot1 = argv[++i];
        else if (a == "--shot2" && i + 1 < argc) shot2 = argv[++i];
        else if (a == "--rot" && i + 1 < argc) rot = atoi(argv[++i]);
    }
    const int W = 1280, H = 720; (void)rot;
    {
        void *layerPtr = WinOpen(iw, ih, nowin ? 0 : 1); double scale = WinScale(); int dw0, dh0; WinDrawable(&dw0, &dh0);
        printf("[t_window] modo=%s contenido=%dx%d escala=%.1f drawable=%dx%d\n", nowin ? "layer-suelto" : "ventana", iw, ih, scale, dw0, dh0);

        g9::InitDesc d; d.w = W; d.h = H; d.wsi = g9::WSI_METAL_LAYER; d.window = layerPtr; d.validate = true;
        if (!g9::InitEx(d)) { fprintf(stderr, "FALLO: InitEx\n"); return 2; }
        printf("[t_window] Info: %s\n", g9::Info());
        CHECK(g.surface != VK_NULL_HANDLE, "no hay VkSurfaceKHR");
        CHECK(g9::SurfaceWidth() > 0, "swapchain sin crear tras InitEx");
        printf("[t_window] swapchain inicial %dx%d gen=%u\n", g9::SurfaceWidth(), g9::SurfaceHeight(), WsiSwapchainGen());

        // imagen origen + staging por slot
        VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = g.colorFmt; ici.extent = {W, H, 1}; ici.mipLevels = 1; ici.arrayLayers = 1;
        ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL; ici.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; VkImage src; VmaAllocation sa; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &src, &sa, nullptr));
        VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vci.image = src; vci.viewType = VK_IMAGE_VIEW_TYPE_2D; vci.format = g.colorFmt; vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView srcView; V9_CHECK(vkCreateImageView(g.dev, &vci, nullptr, &srcView));
        VkBuffer stg[V9_MAX_FRAMES]; VmaAllocation stgA[V9_MAX_FRAMES]; uint8_t *stgP[V9_MAX_FRAMES];
        for (int i = 0; i < FrameCount(); i++) {
            VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)W * H * 4; bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
            VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; VmaAllocationInfo inf;
            V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &stg[i], &stgA[i], &inf)); stgP[i] = (uint8_t *)inf.pMappedData;
        }
        VkImageLayout srcLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        std::vector<double> ft; ft.reserve(frames); uint32_t genBefore = 0; int wBefore = 0, hBefore = 0; bool resized = false; uint32_t genAfter = 0; int wAfter = 0, hAfter = 0;
        double tPrev = NowMs();
        for (int f = 0; f < frames; f++) {
            WinPump();
            if (f == resizeAt) {
                genBefore = WsiSwapchainGen(); wBefore = g9::SurfaceWidth(); hBefore = g9::SurfaceHeight();
                WinResize(rw, rh);
                resized = true;
            }
            int slot = FrameSlot(); MakePattern(stgP[slot], W, H, f);
            VkCommandBuffer c = FrameCmd();
            Barrier(c, src, srcLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {W, H, 1}; vkCmdCopyBufferToImage(c, stg[slot], src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
            Barrier(c, src, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
            srcLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            PresentTarget t; PresentSrc ps; ps.image = src; ps.view = srcView; ps.fmt = g.colorFmt; ps.w = W; ps.h = H; ps.layout = srcLayout;
            if (WsiAcquire(&t)) {
                PresentRecord(c, ps, t);
                const char *sp = (f == 100) ? shot1 : (f == frames - 1) ? shot2 : nullptr; VkBuffer rb = VK_NULL_HANDLE; VmaAllocation ra = nullptr; VmaAllocationInfo rinfo{};
                if (sp) {
                    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)t.w * t.h * 4; bci.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
                    VmaAllocationCreateInfo bai{}; bai.usage = VMA_MEMORY_USAGE_AUTO; bai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT; V9_CHECK(vmaCreateBuffer(g.vma, &bci, &bai, &rb, &ra, &rinfo));
                    Barrier(c, t.image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
                    VkBufferImageCopy rc{}; rc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; rc.imageExtent = {t.w, t.h, 1}; vkCmdCopyImageToBuffer(c, t.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb, 1, &rc);
                    Barrier(c, t.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_2_NONE, 0);
                }
                SubmitExtra x; x.waitSem = t.acquireSem; x.waitStage = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; x.signalSem = t.renderDoneSem;
                uint64_t val = FrameSubmitPartial(&x); WsiPresent(t);
                if (sp) {
                    WaitTimeline(val); vmaInvalidateAllocation(g.vma, ra, 0, VK_WHOLE_SIZE); const uint8_t *bgra = (const uint8_t *)rinfo.pMappedData; std::vector<uint8_t> rgba((size_t)t.w * t.h * 4);
                    for (size_t i = 0; i < (size_t)t.w * t.h; i++) { rgba[i * 4] = bgra[i * 4 + 2]; rgba[i * 4 + 1] = bgra[i * 4 + 1]; rgba[i * 4 + 2] = bgra[i * 4]; rgba[i * 4 + 3] = bgra[i * 4 + 3]; }
                    bool ok = WritePNG(sp, rgba.data(), (int)t.w, (int)t.h); printf("[t_window] --shot frame %d: swapchain %ux%u fmt=%d -> %s (%s)\n", f, t.w, t.h, (int)t.fmt, sp, ok ? "ok" : "ERROR"); CHECK(ok, "escribir PNG");
                    vmaDestroyBuffer(g.vma, rb, ra);
                }
            }
            g9::Present();                                       // avanza de frame (con el stub de T07 solo submit vacio)
            double now = NowMs(); ft.push_back(now - tPrev); tPrev = now;
            if (resized && genAfter == 0 && f == resizeAt + 5) { genAfter = WsiSwapchainGen(); wAfter = g9::SurfaceWidth(); hAfter = g9::SurfaceHeight(); }
        }
        WaitIdle();
        if (resized) {
            printf("[t_window] redimensionado en frame %d: antes %dx%d gen=%u -> despues %dx%d gen=%u\n", resizeAt, wBefore, hBefore, genBefore, wAfter, hAfter, genAfter);
            CHECK(genAfter > genBefore, "la swapchain NO se recreo al redimensionar");
            CHECK(wAfter != wBefore || hAfter != hBefore, "el tamano de la swapchain no cambio");
        }
        std::vector<double> s = ft; std::sort(s.begin(), s.end()); double sum = 0; for (double v : ft) sum += v;
        printf("[t_window] frames=%zu tiempo de frame (wall, ms): medio=%.3f mediana=%.3f p95=%.3f max=%.3f\n", ft.size(), sum / ft.size(), s[s.size() / 2], s[(size_t)(s.size() * 0.95)], s.back());
        uint64_t n; double avg, mn, mx; if (WsiFrameStats(&n, &avg, &mn, &mx)) printf("[t_window] tiempo entre presentaciones (WSI, ms): n=%llu medio=%.3f min=%.3f max=%.3f\n", (unsigned long long)n, avg, mn, mx);
        CHECK((int)ft.size() == frames, "n. de frames");
        for (int i = 0; i < FrameCount(); i++) vmaDestroyBuffer(g.vma, stg[i], stgA[i]);
        vkDestroyImageView(g.dev, srcView, nullptr); vmaDestroyImage(g.vma, src, sa);
        uint32_t ve = DevValidationErrors(); printf("[t_window] errores de validacion: %u\n", ve); CHECK(ve == 0, "errores de validacion");
        g9::Shutdown();
        WinClose();
    }
    printf(fails ? "[t_window] FALLO (%d)\n" : "[t_window] OK\n", fails); return fails ? 1 : 0;
}
