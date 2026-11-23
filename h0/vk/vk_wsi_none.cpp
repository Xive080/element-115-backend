// vk_wsi_none.cpp [T00] -- WSI sin ventana (offscreen): pruebas y capturas. Present = solo submit (no hay swapchain).
// Mismas funciones que vk_wsi_mac.mm / vk_wsi_android.cpp; build_vk.sh enlaza UNA sola de las tres (WSI=none|mac|android).
#include "vk_internal.h"
namespace v9 {
void WsiInstanceExtensions(std::vector<const char *> *) {}
VkSurfaceKHR WsiCreateSurface(VkInstance, const g9::InitDesc &) { return VK_NULL_HANDLE; }
bool WsiInit(const g9::InitDesc &) { return true; }
void WsiShutdown() {}
void WsiSetWindow(void *) {}
int WsiWidth() { return 0; }
int WsiHeight() { return 0; }
bool WsiAcquire(PresentTarget *) { return false; }
void WsiPresent(const PresentTarget &) {}
}
