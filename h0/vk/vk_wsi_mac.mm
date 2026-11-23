// vk_wsi_mac.mm [T08a] -- WSI de macOS: VkSurfaceKHR sobre un CAMetalLayer (VK_EXT_metal_surface) + swapchain.
// Mismas funciones que vk_wsi_none.cpp / vk_wsi_android.cpp (contrato WSI de vk_internal.h); build_vk.sh WSI=mac enlaza este.
//
// Reparto: el LLAMADOR (la app o el test) crea la ventana/NSView y pasa su CAMetalLayer* en InitDesc.window con
// wsi=WSI_METAL_LAYER (el backend no posee ninguna ventana ni bucle de eventos: eso es de la app, ver tests/t_window.mm).
// Aqui: surface, swapchain, adquirir/presentar, recreacion y registro del tiempo de frame. El blit (letterbox + rotacion) es
// vk_present.cpp. Hilo unico.
//
// Tamano: se usa surface.currentExtent (MoltenVK = CAMetalLayer.drawableSize, en PIXELES). Si el layer es el backing layer de
// una NSView, AppKit mantiene drawableSize = bounds*contentsScale solo. Se compara en CADA WsiAcquire: si cambia (o cambia
// currentTransform, o OUT_OF_DATE/SUBOPTIMAL) se recrea la swapchain (con vkDeviceWaitIdle: el redimensionado es raro).
// Extent 0x0 (minimizada) => sin swapchain, WsiAcquire devuelve false y Present solo hace submit.
#include "vk_internal.h"
#define BOOL OBJC_BOOL_T   /* compat/prelude.h ya hace typedef int BOOL (Windows.h): se renombra el BOOL de Objective-C mientras se incluyen sus cabeceras */
#import <Foundation/Foundation.h>
#import <QuartzCore/CAMetalLayer.h>
#undef BOOL
#include <mach/mach_time.h>

namespace v9 {
void PresentShutdown();   // vk_present.cpp
namespace {
struct Sc {
    VkSwapchainKHR sc = VK_NULL_HANDLE; VkFormat fmt = VK_FORMAT_UNDEFINED; VkExtent2D ext{0, 0};
    VkSurfaceTransformFlagBitsKHR tr = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    std::vector<VkImage> img; std::vector<VkImageView> view; std::vector<VkSemaphore> done;   // done[i]: render terminado de la imagen i
    std::vector<VkSemaphore> acq; uint32_t acqNext = 0;                                          // anillo de semaforos de adquisicion
    bool recreate = false; uint32_t gen = 0;            // gen: n. de (re)creaciones de la swapchain
    CAMetalLayer *layer = nullptr;
} S;
// tiempo de frame (entre vkQueuePresentKHR consecutivos)
struct FT { uint64_t last = 0, n = 0; double sum = 0, mx = 0, mn = 1e9, prevMs = 0; } FTs;
double NowMs() { static mach_timebase_info_data_t tb; if (!tb.denom) mach_timebase_info(&tb); return (double)mach_absolute_time() * tb.numer / tb.denom * 1e-6; }

void DestroySwapchainObjects(bool keepSwapchain) {
    for (auto v : S.view) vkDestroyImageView(g.dev, v, nullptr); S.view.clear();
    for (auto s : S.done) vkDestroySemaphore(g.dev, s, nullptr); S.done.clear();
    for (auto s : S.acq) vkDestroySemaphore(g.dev, s, nullptr); S.acq.clear(); S.acqNext = 0; S.img.clear();
    if (!keepSwapchain && S.sc) { vkDestroySwapchainKHR(g.dev, S.sc, nullptr); S.sc = VK_NULL_HANDLE; }
}
// Crea (o recrea) la swapchain. false => no hay swapchain utilizable ahora (minimizada o error).
bool CreateSwapchain() {
    if (!g.surface) return false;
    VkSurfaceCapabilitiesKHR c; if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, g.surface, &c) != VK_SUCCESS) { V9_LOG("wsi: no se pudo leer las capacidades de la surface"); return false; }
    VkExtent2D e = c.currentExtent;
    if (e.width == 0xFFFFFFFFu) { CGSize z = S.layer ? S.layer.drawableSize : CGSizeMake(0, 0); e.width = (uint32_t)z.width; e.height = (uint32_t)z.height; }
    if (e.width == 0 || e.height == 0) { WaitIdle(); DestroySwapchainObjects(false); S.ext = {0, 0}; S.recreate = false; return false; }
    uint32_t nf = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &nf, nullptr); std::vector<VkSurfaceFormatKHR> fs(nf); vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &nf, fs.data());
    VkSurfaceFormatKHR sf = fs.empty() ? VkSurfaceFormatKHR{VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR} : fs[0];
    for (auto &f : fs) if (f.format == VK_FORMAT_B8G8R8A8_UNORM && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { sf = f; break; }
    uint32_t n = c.minImageCount < 3 ? 3 : c.minImageCount; if (c.maxImageCount && n > c.maxImageCount) n = c.maxImageCount;
    VkImageUsageFlags use = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (c.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT));
    VkCompositeAlphaFlagBitsKHR ca = (c.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR}; ci.surface = g.surface; ci.minImageCount = n; ci.imageFormat = sf.format; ci.imageColorSpace = sf.colorSpace;
    ci.imageExtent = e; ci.imageArrayLayers = 1; ci.imageUsage = use; ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE; ci.preTransform = c.currentTransform; ci.compositeAlpha = ca;
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR; ci.clipped = VK_TRUE; ci.oldSwapchain = S.sc;
    WaitIdle(); DestroySwapchainObjects(true);                        // vistas/semaforos viejos; el swapchain viejo se pasa como oldSwapchain
    VkSwapchainKHR ns = VK_NULL_HANDLE; VkResult r = vkCreateSwapchainKHR(g.dev, &ci, nullptr, &ns);
    if (S.sc) { vkDestroySwapchainKHR(g.dev, S.sc, nullptr); S.sc = VK_NULL_HANDLE; }
    if (r != VK_SUCCESS) { V9_LOG("wsi: vkCreateSwapchainKHR -> %d", (int)r); S.ext = {0, 0}; return false; }
    S.sc = ns; S.fmt = sf.format; S.ext = e; S.tr = c.currentTransform;
    uint32_t ni = 0; vkGetSwapchainImagesKHR(g.dev, S.sc, &ni, nullptr); S.img.resize(ni); vkGetSwapchainImagesKHR(g.dev, S.sc, &ni, S.img.data());
    VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (uint32_t i = 0; i < ni; i++) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = S.img[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = S.fmt; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VkImageView v; V9_CHECK(vkCreateImageView(g.dev, &vi, nullptr, &v)); S.view.push_back(v);
        VkSemaphore d; V9_CHECK(vkCreateSemaphore(g.dev, &si, nullptr, &d)); S.done.push_back(d);
    }
    for (uint32_t i = 0; i < ni + 3; i++) { VkSemaphore a; V9_CHECK(vkCreateSemaphore(g.dev, &si, nullptr, &a)); S.acq.push_back(a); }
    S.recreate = false; S.gen++;
    V9_LOG("wsi: swapchain #%u %ux%u, %u imagenes, formato %d, transform 0x%x, usage 0x%x", S.gen, e.width, e.height, ni, (int)S.fmt, (unsigned)S.tr, (unsigned)use);
    return true;
}
}  // namespace

void WsiInstanceExtensions(std::vector<const char *> *out) { out->push_back("VK_KHR_surface"); out->push_back("VK_EXT_metal_surface"); }

VkSurfaceKHR WsiCreateSurface(VkInstance inst, const g9::InitDesc &d) {
    if (d.wsi != g9::WSI_METAL_LAYER || !d.window) return VK_NULL_HANDLE;
    S.layer = (__bridge CAMetalLayer *)d.window;
    VkMetalSurfaceCreateInfoEXT ci{VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT}; ci.pLayer = (const CAMetalLayer *)d.window;
    VkSurfaceKHR s = VK_NULL_HANDLE; VkResult r = vkCreateMetalSurfaceEXT(inst, &ci, nullptr, &s);
    if (r != VK_SUCCESS) { V9_LOG("wsi: vkCreateMetalSurfaceEXT -> %d", (int)r); return VK_NULL_HANDLE; }
    return s;
}
bool WsiInit(const g9::InitDesc &d) {
    FTs = FT(); if (!g.surface) return true;                        // offscreen: nada que hacer
    if (!S.layer && d.window) S.layer = (__bridge CAMetalLayer *)d.window;
    CreateSwapchain(); return true;                                 // extent 0 al inicio no es un error: se reintenta en WsiAcquire
}
void WsiShutdown() {
    if (FTs.n) V9_LOG("wsi: %llu presentaciones, frame ms: medio %.3f, min %.3f, max %.3f", (unsigned long long)FTs.n, FTs.sum / FTs.n, FTs.mn, FTs.mx);
    if (g.dev) { WaitIdle(); PresentShutdown(); DestroySwapchainObjects(false); }
    S = Sc(); FTs = FT();                                           // la surface la destruye DevShutdown (g.surface)
}
void WsiSetWindow(void *w) {
    if (!g.dev) return;
    WaitIdle(); DestroySwapchainObjects(false); S.ext = {0, 0};
    if (g.surface) { vkDestroySurfaceKHR(g.inst, g.surface, nullptr); g.surface = VK_NULL_HANDLE; }
    S.layer = nullptr; if (!w) return;
    if (!vkCreateSwapchainKHR) { V9_LOG("wsi: SetWindow con ventana pero el dispositivo se creo SIN swapchain (InitEx con wsi=NONE)"); return; }
    g9::InitDesc d; d.wsi = g9::WSI_METAL_LAYER; d.window = w;
    g.surface = WsiCreateSurface(g.inst, d); if (!g.surface) return;
    VkBool32 ok = VK_FALSE; vkGetPhysicalDeviceSurfaceSupportKHR(g.phys, g.qfam, g.surface, &ok);
    if (!ok) { V9_LOG("wsi: la familia de cola %u no presenta en la surface nueva", g.qfam); return; }
    CreateSwapchain();
}
int WsiWidth() { return (int)S.ext.width; }
int WsiHeight() { return (int)S.ext.height; }

bool WsiAcquire(PresentTarget *t) {
    if (!g.surface) return false;
    for (int attempt = 0; attempt < 3; attempt++) {
        VkSurfaceCapabilitiesKHR c; bool have = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, g.surface, &c) == VK_SUCCESS;
        if (have && c.currentExtent.width != 0xFFFFFFFFu && (c.currentExtent.width != S.ext.width || c.currentExtent.height != S.ext.height || c.currentTransform != S.tr)) S.recreate = true;
        if (!S.sc || S.recreate) { if (!CreateSwapchain()) return false; }
        VkSemaphore as = S.acq[S.acqNext]; S.acqNext = (S.acqNext + 1) % (uint32_t)S.acq.size();
        uint32_t idx = 0; VkResult r = vkAcquireNextImageKHR(g.dev, S.sc, UINT64_MAX, as, VK_NULL_HANDLE, &idx);
        if (r == VK_ERROR_OUT_OF_DATE_KHR) { S.recreate = true; continue; }
        if (r == VK_SUBOPTIMAL_KHR) S.recreate = true;                // se usa esta imagen y se recrea en el siguiente Acquire
        else if (r != VK_SUCCESS) { V9_LOG("wsi: vkAcquireNextImageKHR -> %d", (int)r); return false; }
        t->image = S.img[idx]; t->view = S.view[idx]; t->fmt = S.fmt; t->w = S.ext.width; t->h = S.ext.height; t->index = idx; t->transform = S.tr;
        t->layoutBefore = VK_IMAGE_LAYOUT_UNDEFINED;                // el blit limpia toda la imagen: no importa el contenido previo
        t->acquireSem = as; t->renderDoneSem = S.done[idx]; t->wsiPriv = nullptr; return true;
    }
    return false;
}
void WsiPresent(const PresentTarget &t) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &t.renderDoneSem; pi.swapchainCount = 1; pi.pSwapchains = &S.sc; pi.pImageIndices = &t.index;
    VkResult r = vkQueuePresentKHR(g.queue, &pi);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) S.recreate = true;
    else if (r != VK_SUCCESS) V9_FATAL("vkQueuePresentKHR -> %d", (int)r);
    double now = NowMs(); if (FTs.last) { double d = now - FTs.prevMs; FTs.n++; FTs.sum += d; if (d > FTs.mx) FTs.mx = d; if (d < FTs.mn) FTs.mn = d; } FTs.prevMs = now; FTs.last = 1;
}
// ---- extras de DIAGNOSTICO propios de este WSI (no son contrato): los usa tests/t_window.mm
uint32_t WsiSwapchainGen() { return S.gen; }
bool WsiFrameStats(uint64_t *n, double *avg, double *mn, double *mx) { if (!FTs.n) return false; *n = FTs.n; *avg = FTs.sum / FTs.n; *mn = FTs.mn; *mx = FTs.mx; return true; }
}  // namespace v9
