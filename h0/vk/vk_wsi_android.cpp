// vk_wsi_android.cpp [T08b] -- WSI Android: superficie ANativeWindow, swapchain, currentTransform, recreacion y perdida de ventana.
// Mismas funciones que vk_wsi_none.cpp / vk_wsi_mac.mm (build_vk.sh enlaza UNA: WSI=android). Se compila solo con el NDK
// (VK_USE_PLATFORM_ANDROID_KHR). Contrato en vk_internal.h (seccion WSI):
//   - WsiCreateSurface(inst, desc): lo llama DevInit ANTES de elegir cola; crea g.surface desde desc.window (ANativeWindow*).
//   - WsiInit(desc): crea la swapchain sobre g.surface.
//   - WsiSetWindow(w): nullptr => espera a la GPU, destruye swapchain+surface (Acquire devuelve false: Present solo hace submit);
//     no-nullptr => recrea surface+swapchain.
//   - WsiAcquire: relee currentTransform/currentExtent en cada frame (Android NO siempre devuelve OUT_OF_DATE al rotar: a veces solo
//     cambia currentTransform o SUBOPTIMAL) y recrea si cambian; el target lleva `transform` para que PresentRecord pre-rote.
#include "vk_internal.h"
#include <algorithm>
#include <android/native_window.h>

namespace v9 {
namespace {
struct Wsi {
    ANativeWindow *window = nullptr;
    VkSwapchainKHR sc = VK_NULL_HANDLE;
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    VkExtent2D ext{0, 0};
    VkSurfaceTransformFlagBitsKHR xform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    std::vector<VkImage> images;
    std::vector<VkImageView> views;
    std::vector<VkSemaphore> renderDone;    // uno por IMAGEN de swapchain (lo espera vkQueuePresentKHR)
    std::vector<VkSemaphore> acquire;       // anillo de N+1 semaforos de adquisicion
    uint32_t acqNext = 0;
    bool suboptimal = false;                // el ultimo present/acquire dijo SUBOPTIMAL: recrear en el siguiente Acquire
    uint32_t recreations = 0;               // diagnostico: swapchains creadas con exito (la primera cuenta)
    uint32_t failedCreates = 0;             // diagnostico: vkCreateSwapchainKHR/capacidades que fallaron
    // Semaforos de presentacion RETIRADOS: sin VK_EXT_swapchain_maintenance1 no hay forma de saber que el motor de presentacion
    // ya dejo de esperar un renderDone, y vkDeviceWaitIdle NO lo garantiza (las capas de validacion lo senalan:
    // VUID-vkDestroySemaphore-semaphore-05149). Se destruyen con retraso: tras `age` adquisiciones correctas posteriores
    // (> imagenes de la swapchain nueva, asi toda presentacion anterior ya se completo) o en WsiShutdown.
    struct Retired { VkSemaphore s; uint32_t age; };
    std::vector<Retired> retired;
    // Tras un fallo de creacion: no repetir vkDeviceWaitIdle+recreacion en cada frame. Se reintenta si cambian las capacidades o
    // pasados `kRetryFrames` intentos.
    bool failed = false; bool failNoCaps = false; VkSurfaceTransformFlagBitsKHR failXform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR; VkExtent2D failExt{0, 0}; uint32_t failWait = 0;
} w;
constexpr uint32_t kRetryFrames = 60;
// Marca un fallo de creacion (cualquier ruta): fija la clave del reintento (transform+extent vistos) y el contador. NO toca w.sc: si la
// swapchain vieja sigue viva (la ruta salio antes de DestroyViews) WsiAcquire tambien frena por `failed`, no solo cuando !w.sc.
bool FailCreate(bool haveCaps, VkSurfaceTransformFlagBitsKHR x, VkExtent2D e) {
    w.failedCreates++; w.failed = true; w.failWait = kRetryFrames; w.failNoCaps = !haveCaps;
    if (haveCaps) { w.failXform = x; w.failExt = e; }
    return false;
}

VkSemaphore NewSem() { VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VkSemaphore s = VK_NULL_HANDLE; vkCreateSemaphore(g.dev, &si, nullptr, &s); return s; }

// Destruye imagenes/vistas/semaforos y la swapchain (la GPU debe estar parada). `keepOld` devuelve el handle para oldSwapchain.
void ReapRetired(bool all) {
    size_t k = 0;
    for (auto &r : w.retired) {
        if (all || r.age == 0) vkDestroySemaphore(g.dev, r.s, nullptr); else { r.age--; w.retired[k++] = r; }
    }
    w.retired.resize(k);
}
VkSwapchainKHR DestroyViews() {
    for (auto v : w.views) vkDestroyImageView(g.dev, v, nullptr);
    // renderDone puede seguir siendo esperado por una presentacion en vuelo: se retira (no se destruye ya). Los de adquisicion si
    // se pueden destruir: vkAcquireNextImageKHR ya los senalo y el submit que los espero termino tras vkDeviceWaitIdle.
    for (auto s : w.renderDone) w.retired.push_back({s, (uint32_t)w.images.size() + 2});
    for (auto s : w.acquire) vkDestroySemaphore(g.dev, s, nullptr);
    w.views.clear(); w.renderDone.clear(); w.acquire.clear(); w.images.clear(); w.acqNext = 0;
    VkSwapchainKHR old = w.sc; w.sc = VK_NULL_HANDLE; return old;
}
void DestroySwapchain() { VkSwapchainKHR o = DestroyViews(); if (o) vkDestroySwapchainKHR(g.dev, o, nullptr); w.ext = {0, 0}; w.suboptimal = false; }

bool QueryCaps(VkSurfaceCapabilitiesKHR *c) {
    if (!g.surface) return false;
    return vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g.phys, g.surface, c) == VK_SUCCESS;
}
VkExtent2D PickExtent(const VkSurfaceCapabilitiesKHR &c) {
    VkExtent2D e = c.currentExtent;
    // Android da currentExtent en la orientacion de la ventana; con preTransform 90/270 la imagen debe ir en la orientacion fisica (ancho/alto intercambiados).
    if (e.width != 0xFFFFFFFFu && (c.currentTransform == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR || c.currentTransform == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)) std::swap(e.width, e.height);
    if (e.width == 0xFFFFFFFFu) {   // la plataforma deja elegir: tamano de la ventana (ya rotado segun transform)
        int ww = w.window ? ANativeWindow_getWidth(w.window) : 0, wh = w.window ? ANativeWindow_getHeight(w.window) : 0;
        e = {(uint32_t)std::max(ww, 0), (uint32_t)std::max(wh, 0)};
    }
    e.width = std::min(std::max(e.width, c.minImageExtent.width), c.maxImageExtent.width);
    e.height = std::min(std::max(e.height, c.minImageExtent.height), c.maxImageExtent.height);
    return e;
}

// (Re)crea la swapchain sobre g.surface. Llamar con la GPU parada (WaitIdle) si ya habia una. false => sin swapchain (p.ej. 0x0).
bool CreateSwapchain() {
    VkSurfaceCapabilitiesKHR c; if (!QueryCaps(&c)) { V9_LOG("wsi: no se pudieron leer las capacidades de la surface"); return FailCreate(false, VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, {0, 0}); }
    VkExtent2D e = PickExtent(c);
    if (e.width == 0 || e.height == 0) { DestroySwapchain(); return FailCreate(true, c.currentTransform, e); }   // ventana minimizada / sin tamano: sin swapchain hasta que cambie
    uint32_t nf = 0; vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &nf, nullptr); std::vector<VkSurfaceFormatKHR> fs(nf); vkGetPhysicalDeviceSurfaceFormatsKHR(g.phys, g.surface, &nf, fs.data());
    VkSurfaceFormatKHR pick{VK_FORMAT_UNDEFINED, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    for (VkFormat want : {VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM})   // UNORM: el motor ya entrega valores gamma D3D9, sin conversion sRGB
        { for (auto &f : fs) if (f.format == want && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { pick = f; break; } if (pick.format) break; }
    if (!pick.format) { V9_LOG("wsi: la surface no ofrece B8G8R8A8/R8G8B8A8 UNORM"); return FailCreate(true, c.currentTransform, e); }
    uint32_t minImg = std::max(c.minImageCount + 1, 3u); if (c.maxImageCount) minImg = std::min(minImg, c.maxImageCount);   // triple buffer si cabe
    VkCompositeAlphaFlagBitsKHR ca = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    for (auto cand : {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR})
        if (c.supportedCompositeAlpha & cand) { ca = cand; break; }
    // El blit de vk_present es un DRAW (COLOR_ATTACHMENT): TRANSFER_DST ya no es obligatorio; solo se pide si la surface lo ofrece.
    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (!(c.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) { V9_LOG("wsi: la surface no admite COLOR_ATTACHMENT"); return FailCreate(true, c.currentTransform, e); }
    if (c.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = g.surface; ci.minImageCount = minImg; ci.imageFormat = pick.format; ci.imageColorSpace = pick.colorSpace; ci.imageExtent = e; ci.imageArrayLayers = 1;
    ci.imageUsage = usage; ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.preTransform = c.currentTransform;           // NO identidad: si no, el compositor rota por nosotros (coste y latencia). El blit pre-rota.
    ci.compositeAlpha = ca; ci.presentMode = VK_PRESENT_MODE_FIFO_KHR; ci.clipped = VK_TRUE;
    VkSwapchainKHR old = DestroyViews();            // los views/semaforos de la swapchain vieja ya no valen; el handle se pasa como oldSwapchain
    ci.oldSwapchain = old;
    VkSwapchainKHR sc = VK_NULL_HANDLE; VkResult r = vkCreateSwapchainKHR(g.dev, &ci, nullptr, &sc);
    if (old) vkDestroySwapchainKHR(g.dev, old, nullptr);
    if (r != VK_SUCCESS) { V9_LOG("wsi: vkCreateSwapchainKHR fallo (%d)", (int)r); w.ext = {0, 0}; return FailCreate(true, c.currentTransform, e); }
    w.failed = false; w.failNoCaps = false; w.sc = sc; w.fmt = pick.format; w.ext = e; w.xform = c.currentTransform; w.suboptimal = false; w.recreations++;
    uint32_t n = 0; vkGetSwapchainImagesKHR(g.dev, sc, &n, nullptr); w.images.resize(n); vkGetSwapchainImagesKHR(g.dev, sc, &n, w.images.data());
    for (uint32_t i = 0; i < n; i++) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = w.images[i]; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = pick.format;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; VkImageView v = VK_NULL_HANDLE; vkCreateImageView(g.dev, &vi, nullptr, &v);
        w.views.push_back(v); w.renderDone.push_back(NewSem());
    }
    for (uint32_t i = 0; i < n + 1; i++) w.acquire.push_back(NewSem());
    V9_LOG("wsi: swapchain %ux%u fmt=%d imagenes=%u transform=0x%x (recreaciones=%u)", e.width, e.height, (int)pick.format, n, (unsigned)c.currentTransform, w.recreations);
    return true;
}

void DestroySurface() {
    if (g.surface) { vkDestroySurfaceKHR(g.inst, g.surface, nullptr); g.surface = VK_NULL_HANDLE; }   // DevShutdown solo destruye si != nulo
}

// Crea la VkSurfaceKHR desde una ANativeWindow. VK_NULL_HANDLE si no hay ventana o falla.
VkSurfaceKHR MakeSurface(VkInstance inst, ANativeWindow *win) {
    if (!win) return VK_NULL_HANDLE;
    VkAndroidSurfaceCreateInfoKHR si{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR}; si.window = win;
    VkSurfaceKHR s = VK_NULL_HANDLE; VkResult r = vkCreateAndroidSurfaceKHR(inst, &si, nullptr, &s);
    if (r != VK_SUCCESS) { V9_LOG("wsi: vkCreateAndroidSurfaceKHR fallo (%d)", (int)r); return VK_NULL_HANDLE; }
    return s;
}
}  // namespace

void WsiInstanceExtensions(std::vector<const char *> *out) {
    out->push_back(VK_KHR_SURFACE_EXTENSION_NAME);
    out->push_back(VK_KHR_ANDROID_SURFACE_EXTENSION_NAME);
}

VkSurfaceKHR WsiCreateSurface(VkInstance inst, const g9::InitDesc &d) {
    if (d.wsi != g9::WSI_ANDROID) return VK_NULL_HANDLE;
    w.window = (ANativeWindow *)d.window;
    return MakeSurface(inst, w.window);
}

bool WsiInit(const g9::InitDesc &d) {
    if (d.wsi != g9::WSI_ANDROID) return true;
    if (!g.surface) { V9_LOG("wsi: sin surface al iniciar; el juego arranca sin presentacion hasta SetWindow()"); return true; }   // ventana aun no lista
    VkBool32 ok = VK_FALSE; vkGetPhysicalDeviceSurfaceSupportKHR(g.phys, g.qfam, g.surface, &ok);
    if (!ok) { V9_LOG("wsi: la cola elegida no puede presentar en la surface"); return false; }
    CreateSwapchain();   // si falla (0x0) se reintenta en el primer Acquire
    return true;
}

void WsiShutdown() {
    if (g.dev) vkDeviceWaitIdle(g.dev);
    DestroySwapchain();
    ReapRetired(true);                           // GPU parada y swapchain destruida: ya no hay nadie esperando
    DestroySurface();
    V9_LOG("wsi: cierre; swapchains creadas=%u (recreaciones=%u) fallos=%u", w.recreations, w.recreations ? w.recreations - 1 : 0, w.failedCreates);
    w.window = nullptr;
}

void WsiSetWindow(void *window) {
    if (!g.dev) return;
    vkDeviceWaitIdle(g.dev);                     // la GPU puede estar presentando sobre la surface vieja
    DestroySwapchain(); DestroySurface();        // APP_CMD_TERM_WINDOW (nullptr) o ventana nueva: en ambos casos la vieja ya no vale
    w.failed = false; w.failNoCaps = false;
    w.window = (ANativeWindow *)window;
    if (!w.window) return;                       // sin ventana: WsiAcquire => false, Present solo hace submit
    g.surface = MakeSurface(g.inst, w.window);
    if (!g.surface) return;
    VkBool32 ok = VK_FALSE; vkGetPhysicalDeviceSurfaceSupportKHR(g.phys, g.qfam, g.surface, &ok);
    if (!ok) { V9_LOG("wsi: la familia de cola %u no presenta en la nueva surface", g.qfam); DestroySurface(); return; }
    CreateSwapchain();
}

// Tamano LOGICO (orientacion de la ventana): con pre-rotacion 90/270 la imagen fisica va intercambiada.
static bool Rot90() { return w.xform == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR || w.xform == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR; }
int WsiWidth() { return (int)(Rot90() ? w.ext.height : w.ext.width); }
int WsiHeight() { return (int)(Rot90() ? w.ext.width : w.ext.height); }

bool WsiAcquire(PresentTarget *t) {
    if (!g.surface) return false;                // ventana perdida / offscreen
    // Rotacion o cambio de tamano: Android no siempre lo senala con OUT_OF_DATE. Se compara a mano.
    VkSurfaceCapabilitiesKHR c;
    if (!QueryCaps(&c)) return false;
    VkExtent2D e = PickExtent(c);
    if (w.failed) {   // la ultima creacion fallo (con o sin swapchain vieja viva): sin WaitIdle ni recreacion en cada frame
        bool same = w.failNoCaps || (c.currentTransform == w.failXform && e.width == w.failExt.width && e.height == w.failExt.height);
        if (same && w.failWait > 0) { w.failWait--; return false; }
    }
    bool changed = !w.sc || w.suboptimal || c.currentTransform != w.xform || e.width != w.ext.width || e.height != w.ext.height;
    if (changed) {
        vkDeviceWaitIdle(g.dev);
        if (!CreateSwapchain()) return false;
    }
    for (int attempt = 0; attempt < 2; attempt++) {
        VkSemaphore as = w.acquire[w.acqNext];
        uint32_t idx = 0; VkResult r = vkAcquireNextImageKHR(g.dev, w.sc, UINT64_MAX, as, VK_NULL_HANDLE, &idx);
        if (r == VK_ERROR_OUT_OF_DATE_KHR) { vkDeviceWaitIdle(g.dev); if (!CreateSwapchain()) return false; continue; }
        if (r == VK_ERROR_SURFACE_LOST_KHR) { V9_LOG("wsi: surface perdida; sin presentacion hasta SetWindow()"); vkDeviceWaitIdle(g.dev); DestroySwapchain(); DestroySurface(); return false; }
        if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { V9_LOG("wsi: vkAcquireNextImageKHR fallo (%d)", (int)r); return false; }
        if (r == VK_SUBOPTIMAL_KHR) w.suboptimal = true;
        w.acqNext = (w.acqNext + 1) % (uint32_t)w.acquire.size();
        ReapRetired(false);
        t->image = w.images[idx]; t->view = w.views[idx]; t->fmt = w.fmt; t->w = w.ext.width; t->h = w.ext.height; t->index = idx;
        t->transform = w.xform; t->layoutBefore = VK_IMAGE_LAYOUT_UNDEFINED;   // UNDEFINED siempre es valido: PresentRecord reescribe toda la imagen
        t->acquireSem = as; t->renderDoneSem = w.renderDone[idx]; t->wsiPriv = nullptr;
        return true;
    }
    return false;
}

void WsiPresent(const PresentTarget &t) {
    if (!w.sc) return;
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &t.renderDoneSem;
    pi.swapchainCount = 1; pi.pSwapchains = &w.sc; pi.pImageIndices = &t.index;
    VkResult r = vkQueuePresentKHR(g.queue, &pi);
    if (r == VK_SUBOPTIMAL_KHR || r == VK_ERROR_OUT_OF_DATE_KHR) w.suboptimal = true;   // se recrea en el siguiente WsiAcquire (con la GPU parada)
    else if (r == VK_ERROR_SURFACE_LOST_KHR) { vkDeviceWaitIdle(g.dev); DestroySwapchain(); DestroySurface(); }
    else if (r != VK_SUCCESS) V9_LOG("wsi: vkQueuePresentKHR fallo (%d)", (int)r);
}
}  // namespace v9
