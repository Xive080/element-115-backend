// vk_device.cpp [T00] -- instancia, volk, perfil comun Mali∩MoltenVK, dispositivo, cola, VMA, validacion, layout unico.
#define VMA_STATIC_VULKAN_FUNCTIONS 0
#define VMA_DYNAMIC_VULKAN_FUNCTIONS 0
#define VMA_VULKAN_VERSION 1003000
#define VMA_IMPLEMENTATION
#include "vk_internal.h"
#include <atomic>
#include <string.h>
#include <algorithm>

namespace v9 {
Dev g;
static std::atomic<uint32_t> s_valErrors{0};
static VkDebugUtilsMessengerEXT s_dbg = VK_NULL_HANDLE;
static bool s_profileOk = false;
static std::vector<std::string> s_report;       // lineas del informe de perfil
static std::vector<std::string> s_missing;

static VKAPI_ATTR VkBool32 VKAPI_CALL DbgCb(VkDebugUtilsMessageSeverityFlagBitsEXT sev, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT *d, void *) {
    if (sev & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) { s_valErrors++; fprintf(stderr, "[v9][VALIDATION ERROR] %s\n", d->pMessage); }
    else if (sev & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) fprintf(stderr, "[v9][validation warn] %s\n", d->pMessage);
    return VK_FALSE;
}
uint32_t DevValidationErrors() { return s_valErrors.load(); }
bool DevProfileOk() { return s_profileOk; }

static void Req(const char *name, bool have, bool required = true) {
    char b[256]; snprintf(b, sizeof b, "  %-46s %s", name, have ? "OK" : (required ? "FALTA (requerido)" : "no (opcional)"));
    s_report.push_back(b); if (!have && required) s_missing.push_back(name);
}
static bool HasExt(const std::vector<VkExtensionProperties> &v, const char *n) { for (auto &e : v) if (!strcmp(e.extensionName, n)) return true; return false; }
static VkFormatFeatureFlags FmtFeat(VkFormat f, bool optimal = true) { VkFormatProperties p; vkGetPhysicalDeviceFormatProperties(g.phys, f, &p); return optimal ? p.optimalTilingFeatures : p.bufferFeatures; }

uint32_t DevFindMemType(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags avoid) {
    for (uint32_t i = 0; i < g.mem.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (g.mem.memoryTypes[i].propertyFlags & want) == want && !(g.mem.memoryTypes[i].propertyFlags & avoid)) return i;
    return UINT32_MAX;
}

void DevReportProfile(FILE *f) {
    fprintf(f, "[v9] === Informe del perfil comun (Mali ∩ MoltenVK) ===\n");
    fprintf(f, "[v9] dispositivo: %s | driver: %s | Vulkan %u.%u.%u%s\n", g.deviceName, g.driverName, VK_API_VERSION_MAJOR(g.caps.apiVersion),
            VK_API_VERSION_MINOR(g.caps.apiVersion), VK_API_VERSION_PATCH(g.caps.apiVersion), g.caps.portabilitySubset ? " (portability subset)" : "");
    for (auto &l : s_report) fprintf(f, "[v9]%s\n", l.c_str());
    fprintf(f, "[v9] depthFmt=%d (%s)  maxPushDescriptors=%u maxPushConstants=%u nonCoherentAtom=%u maxAniso=%.0f\n", (int)g.depthFmt,
            g.depthFmt == VK_FORMAT_D24_UNORM_S8_UINT ? "D24S8" : "D32S8", g.caps.maxPushDescriptors, g.caps.maxPushConstants, g.caps.nonCoherentAtomSize, g.caps.maxAnisotropy);
    fprintf(f, "[v9] resultado: %s", s_profileOk ? "TODAS las funciones requeridas presentes\n" : "FALTAN:");
    for (auto &m : s_missing) fprintf(f, " %s;", m.c_str());
    if (!s_profileOk) fputc('\n', f);
}

bool DevInit(const DevInitParams &P) {
    const char *envv = getenv("V9_VALIDATE"); g.validation = P.validate || (envv && envv[0] == '1');
    const char *envp = getenv("V9_PROFILE"); g.nativeProfile = envp && !strcmp(envp, "native");
    if (volkInitialize() != VK_SUCCESS) { V9_LOG("volkInitialize fallo: no se encuentra el loader Vulkan (en Mac: DYLD_FALLBACK_LIBRARY_PATH=$(brew --prefix)/lib y VK_ICD_FILENAMES, ver vk/run_vk.sh)"); return false; }
    uint32_t instVer = VK_API_VERSION_1_0; vkEnumerateInstanceVersion ? (void)vkEnumerateInstanceVersion(&instVer) : (void)0;
    if (instVer < VK_API_VERSION_1_3) { V9_LOG("el loader solo da Vulkan %u.%u (<1.3)", VK_API_VERSION_MAJOR(instVer), VK_API_VERSION_MINOR(instVer)); return false; }

    uint32_t n = 0; vkEnumerateInstanceExtensionProperties(nullptr, &n, nullptr); std::vector<VkExtensionProperties> ie(n); vkEnumerateInstanceExtensionProperties(nullptr, &n, ie.data());
    std::vector<const char *> iext; VkInstanceCreateFlags icf = 0;
    if (HasExt(ie, "VK_KHR_portability_enumeration")) { iext.push_back("VK_KHR_portability_enumeration"); icf |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR; }
    if (HasExt(ie, "VK_KHR_get_physical_device_properties2")) iext.push_back("VK_KHR_get_physical_device_properties2");   // no-op en 1.1+, inocuo
    if (g.validation && HasExt(ie, VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) iext.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    if (P.desc) { std::vector<const char *> w; WsiInstanceExtensions(&w); if (P.desc->wsi != g9::WSI_NONE) for (auto e : w) { if (!HasExt(ie, e)) { V9_LOG("falta la extension de instancia %s", e); return false; } iext.push_back(e); } }
    std::sort(iext.begin(), iext.end(), [](const char *a, const char *b) { return strcmp(a, b) < 0; }); iext.erase(std::unique(iext.begin(), iext.end(), [](const char *a, const char *b) { return !strcmp(a, b); }), iext.end());

    std::vector<const char *> layers;
    if (g.validation) {
        uint32_t nl = 0; vkEnumerateInstanceLayerProperties(&nl, nullptr); std::vector<VkLayerProperties> lp(nl); vkEnumerateInstanceLayerProperties(&nl, lp.data());
        bool found = false; for (auto &l : lp) if (!strcmp(l.layerName, "VK_LAYER_KHRONOS_validation")) found = true;
        if (found) layers.push_back("VK_LAYER_KHRONOS_validation"); else { V9_LOG("V9_VALIDATE=1 pero no hay VK_LAYER_KHRONOS_validation (VK_LAYER_PATH=$(brew --prefix)/share/vulkan/explicit_layer.d)"); return false; }
    }
    VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.pApplicationName = "bo1-v9"; ai.apiVersion = VK_API_VERSION_1_3;
    VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.flags = icf; ici.pApplicationInfo = &ai;
    ici.enabledExtensionCount = (uint32_t)iext.size(); ici.ppEnabledExtensionNames = iext.data(); ici.enabledLayerCount = (uint32_t)layers.size(); ici.ppEnabledLayerNames = layers.data();
    VkDebugUtilsMessengerCreateInfoEXT dci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    dci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT;
    dci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT; dci.pfnUserCallback = DbgCb;
    if (g.validation) ici.pNext = &dci;   // tambien cubre vkCreateInstance/vkDestroyInstance
    VkResult r = vkCreateInstance(&ici, nullptr, &g.inst); if (r != VK_SUCCESS) { V9_LOG("vkCreateInstance -> %d", (int)r); return false; }
    volkLoadInstance(g.inst);
    if (g.validation && vkCreateDebugUtilsMessengerEXT) vkCreateDebugUtilsMessengerEXT(g.inst, &dci, nullptr, &s_dbg);

    // superficie (si la plataforma la tiene) antes de elegir la cola
    if (P.desc) g.surface = WsiCreateSurface(g.inst, *P.desc);

    // dispositivo fisico: el primero; prefiere discreto/integrado sobre CPU
    uint32_t np = 0; vkEnumeratePhysicalDevices(g.inst, &np, nullptr); if (!np) { V9_LOG("no hay dispositivos Vulkan"); return false; }
    std::vector<VkPhysicalDevice> pds(np); vkEnumeratePhysicalDevices(g.inst, &np, pds.data());
    g.phys = pds[0];
    for (auto p : pds) { VkPhysicalDeviceProperties pr; vkGetPhysicalDeviceProperties(p, &pr); if (pr.deviceType != VK_PHYSICAL_DEVICE_TYPE_CPU) { g.phys = p; break; } }
    vkGetPhysicalDeviceProperties(g.phys, &g.props); vkGetPhysicalDeviceMemoryProperties(g.phys, &g.mem);
    strncpy(g.deviceName, g.props.deviceName, sizeof g.deviceName - 1); g.caps.apiVersion = g.props.apiVersion;
    g.caps.maxAnisotropy = g.props.limits.maxSamplerAnisotropy; g.caps.maxPushConstants = g.props.limits.maxPushConstantsSize; g.caps.nonCoherentAtomSize = (uint32_t)g.props.limits.nonCoherentAtomSize;

    n = 0; vkEnumerateDeviceExtensionProperties(g.phys, nullptr, &n, nullptr); std::vector<VkExtensionProperties> de(n); vkEnumerateDeviceExtensionProperties(g.phys, nullptr, &n, de.data());
    g.caps.portabilitySubset = HasExt(de, "VK_KHR_portability_subset");

    // propiedades 1.2 (driverName) y push descriptor
    VkPhysicalDeviceVulkan12Properties p12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES};
    VkPhysicalDevicePushDescriptorPropertiesKHR ppd{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PUSH_DESCRIPTOR_PROPERTIES_KHR}; p12.pNext = &ppd;
    VkPhysicalDeviceProperties2 pp2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; pp2.pNext = &p12; vkGetPhysicalDeviceProperties2(g.phys, &pp2);
    snprintf(g.driverName, sizeof g.driverName, "%s %s", p12.driverName, p12.driverInfo); g.caps.isMoltenVK = p12.driverID == VK_DRIVER_ID_MOLTENVK;
    g.caps.maxPushDescriptors = ppd.maxPushDescriptors;

    // caracteristicas
    VkPhysicalDevicePortabilitySubsetFeaturesKHR fps{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PORTABILITY_SUBSET_FEATURES_KHR};
    VkPhysicalDeviceIndexTypeUint8FeaturesEXT fu8{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_INDEX_TYPE_UINT8_FEATURES_EXT};
    VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
    VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    f2.pNext = &f12; f12.pNext = &f13; void **tail = &f13.pNext;
    if (g.caps.portabilitySubset) { *tail = &fps; tail = &fps.pNext; }
    if (HasExt(de, "VK_EXT_index_type_uint8")) { *tail = &fu8; tail = &fu8.pNext; }
    vkGetPhysicalDeviceFeatures2(g.phys, &f2);
    g.caps.timeline = f12.timelineSemaphore; g.caps.dynamicRendering = f13.dynamicRendering; g.caps.sync2 = f13.synchronization2; g.caps.maintenance4 = f13.maintenance4;
    g.caps.samplerAnisotropy = f2.features.samplerAnisotropy; g.caps.indexUint8 = HasExt(de, "VK_EXT_index_type_uint8") && fu8.indexTypeUint8;
    g.caps.etc2 = f2.features.textureCompressionETC2; g.caps.astc = f2.features.textureCompressionASTC_LDR; g.caps.bc = f2.features.textureCompressionBC;
    g.caps.pushDescriptor = HasExt(de, "VK_KHR_push_descriptor") && g.caps.maxPushDescriptors >= V9_B_COUNT;
    g.caps.memoryBudget = HasExt(de, "VK_EXT_memory_budget");
    for (uint32_t i = 0; i < g.mem.memoryTypeCount; i++) if (g.mem.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) g.caps.lazilyAllocated = true;
    auto depthOk = [&](VkFormat f) { return (FmtFeat(f) & (VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT)) == (VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT); };
    g.caps.d24s8 = depthOk(VK_FORMAT_D24_UNORM_S8_UINT); g.caps.d32s8 = depthOk(VK_FORMAT_D32_SFLOAT_S8_UINT);
    g.depthFmt = g.caps.d24s8 ? VK_FORMAT_D24_UNORM_S8_UINT : (g.caps.d32s8 ? VK_FORMAT_D32_SFLOAT_S8_UINT : VK_FORMAT_UNDEFINED);
    g.caps.b8g8r8a8Vertex = (FmtFeat(VK_FORMAT_B8G8R8A8_UNORM, false) & VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) != 0;

    // ---- informe de perfil comun
    s_report.clear(); s_missing.clear();
    const VkFormatFeatureFlags samp = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
    const VkFormatFeatureFlags rt = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT;
    Req("Vulkan >= 1.3 (EDS1 core, dynamicRendering...)", g.caps.apiVersion >= VK_API_VERSION_1_3);
    Req("timelineSemaphore (1.2)", g.caps.timeline); Req("dynamicRendering (1.3)", g.caps.dynamicRendering);
    Req("synchronization2 (1.3)", g.caps.sync2); Req("maintenance4 (1.3)", g.caps.maintenance4);
    Req("VK_KHR_push_descriptor (>=22 descriptores)", g.caps.pushDescriptor);
    Req("samplerAnisotropy", g.caps.samplerAnisotropy);
    // [Integracion O1] tabla 2.3 corregida: DXT1/3/5 -> ASTC_4x4 (o RGBA8). ETC2/EAC ya no se usan: pasan a informativos (opcionales).
    Req("textureCompressionETC2 (sin uso tras O1)", g.caps.etc2, false); Req("textureCompressionASTC_LDR", g.caps.astc);
    Req("ETC2_R8G8B8A8 + R8G8B8A1 + EAC_R11G11 muestreables (sin uso tras O1)", g.caps.etc2 && (FmtFeat(VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK) & samp) == samp && (FmtFeat(VK_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK) & samp) == samp && (FmtFeat(VK_FORMAT_EAC_R11G11_UNORM_BLOCK) & samp) == samp, false);
    Req("ASTC_4x4_UNORM muestreable", (FmtFeat(VK_FORMAT_ASTC_4x4_UNORM_BLOCK) & samp) == samp);
    Req("B8G8R8A8_UNORM/SRGB como color attachment+blit", (FmtFeat(VK_FORMAT_B8G8R8A8_UNORM) & rt) == rt && (FmtFeat(VK_FORMAT_B8G8R8A8_SRGB) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT));
    Req("R5G6B5/A1R5G5B5/R8G8_SNORM/R8G8B8A8_SNORM muestreables", (FmtFeat(VK_FORMAT_R5G6B5_UNORM_PACK16) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) && (FmtFeat(VK_FORMAT_A1R5G5B5_UNORM_PACK16) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) && (FmtFeat(VK_FORMAT_R8G8_SNORM) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) && (FmtFeat(VK_FORMAT_R8G8B8A8_SNORM) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT));
    Req("depth+stencil attachment muestreable (D24S8 o D32S8)", g.depthFmt != VK_FORMAT_UNDEFINED);
    Req("D16_UNORM attachment+muestreable", depthOk(VK_FORMAT_D16_UNORM));
    Req("memoryType LAZILY_ALLOCATED", g.caps.lazilyAllocated);
    Req("A4R4G4B4_UNORM_PACK16 muestreable (T03: respaldo CPU si no)", (FmtFeat(VK_FORMAT_A4R4G4B4_UNORM_PACK16) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) != 0, false);
    Req("B8G8R8A8_UNORM como formato de vertice (T11)", g.caps.b8g8r8a8Vertex, false);
    Req("VK_EXT_index_type_uint8", g.caps.indexUint8, false);
    Req("VK_EXT_memory_budget", g.caps.memoryBudget, false);
    Req("BC (PROHIBIDO usarlo; informativo)", g.caps.bc, false);
    s_profileOk = s_missing.empty();
    if (!s_profileOk) { V9_LOG("el dispositivo NO cumple el perfil comun"); DevReportProfile(stderr); return false; }

    // ---- dispositivo
    uint32_t nq = 0; vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &nq, nullptr); std::vector<VkQueueFamilyProperties> qf(nq); vkGetPhysicalDeviceQueueFamilyProperties(g.phys, &nq, qf.data());
    g.qfam = UINT32_MAX;
    for (uint32_t i = 0; i < nq; i++) {
        if (!(qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !(qf[i].queueFlags & VK_QUEUE_TRANSFER_BIT)) continue;
        if (g.surface) { VkBool32 ok = VK_FALSE; vkGetPhysicalDeviceSurfaceSupportKHR(g.phys, i, g.surface, &ok); if (!ok) continue; }
        g.qfam = i; break;
    }
    if (g.qfam == UINT32_MAX) { V9_LOG("no hay familia de cola grafica%s", g.surface ? " con presentacion" : ""); return false; }
    std::vector<const char *> dext = {"VK_KHR_push_descriptor"};
    // [Integracion O1] con WSI de plataforma se activa VK_KHR_swapchain aunque la ventana aun no exista (Android: InitEx con window=nullptr
    // y SetWindow despues). Con WSI_NONE (offscreen) no. Sin surface al iniciar no se puede comprobar la presentacion de la cola [S: en
    // Android todas las colas graficas presentan]; la WSI lo comprueba al crear la surface.
    const bool wantSwap = g.surface || (P.desc && P.desc->wsi != g9::WSI_NONE);
    if (wantSwap) { if (!HasExt(de, "VK_KHR_swapchain")) { V9_LOG("falta VK_KHR_swapchain"); return false; } dext.push_back("VK_KHR_swapchain"); }
    if (g.caps.portabilitySubset) dext.push_back("VK_KHR_portability_subset");
    if (g.caps.memoryBudget) dext.push_back("VK_EXT_memory_budget");
    // Solo se activa lo del perfil comun (nada de extras salvo V9_PROFILE=native, que de momento no anade nada: T-diagnostico)
    VkPhysicalDeviceVulkan12Features e12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES}; e12.timelineSemaphore = VK_TRUE;
    VkPhysicalDeviceVulkan13Features e13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES}; e13.dynamicRendering = VK_TRUE; e13.synchronization2 = VK_TRUE; e13.maintenance4 = VK_TRUE;
    e12.pNext = &e13; void **etail = &e13.pNext;
    VkPhysicalDevicePortabilitySubsetFeaturesKHR eps = fps; eps.pNext = nullptr;       // activa lo que el subset ofrece (triangleFans...)
    if (g.caps.portabilitySubset) { *etail = &eps; etail = &eps.pNext; }
    VkPhysicalDeviceFeatures2 ef2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2}; ef2.pNext = &e12;
    ef2.features.samplerAnisotropy = VK_TRUE; ef2.features.textureCompressionETC2 = g.caps.etc2 ? VK_TRUE : VK_FALSE; ef2.features.textureCompressionASTC_LDR = VK_TRUE;
    float prio = 1.f; VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qci.queueFamilyIndex = g.qfam; qci.queueCount = 1; qci.pQueuePriorities = &prio;
    VkDeviceCreateInfo dci2{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci2.pNext = &ef2; dci2.queueCreateInfoCount = 1; dci2.pQueueCreateInfos = &qci;
    dci2.enabledExtensionCount = (uint32_t)dext.size(); dci2.ppEnabledExtensionNames = dext.data();
    r = vkCreateDevice(g.phys, &dci2, nullptr, &g.dev); if (r != VK_SUCCESS) { V9_LOG("vkCreateDevice -> %d", (int)r); return false; }
    volkLoadDevice(g.dev); vkGetDeviceQueue(g.dev, g.qfam, 0, &g.queue);

    // ---- VMA (funciones dinamicas desde volk)
    VmaVulkanFunctions vf{}; vf.vkGetInstanceProcAddr = vkGetInstanceProcAddr; vf.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    VmaAllocatorCreateInfo vci{}; vci.physicalDevice = g.phys; vci.device = g.dev; vci.instance = g.inst; vci.vulkanApiVersion = VK_API_VERSION_1_3; vci.pVulkanFunctions = &vf;
    if (g.caps.memoryBudget) vci.flags |= VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT;
    { const char *e = getenv("V9_VMA_BLOCK_MB"); long mb = e ? atol(e) : 32; if (mb > 0) vci.preferredLargeHeapBlockSize = (VkDeviceSize)mb << 20; }   // defecto de VMA = 256 MB: en Mali (memoria unificada) se compromete entero (medido: 268 MB de huecos con 2 frames en vuelo)
    // volk entrega los punteros globales; VMA los pide por GetProcAddr con VMA_DYNAMIC desactivado -> rellenarlos a mano:
#define VMAF(n) vf.n = n
    VMAF(vkGetPhysicalDeviceProperties); VMAF(vkGetPhysicalDeviceMemoryProperties); VMAF(vkAllocateMemory); VMAF(vkFreeMemory); VMAF(vkMapMemory); VMAF(vkUnmapMemory);
    VMAF(vkFlushMappedMemoryRanges); VMAF(vkInvalidateMappedMemoryRanges); VMAF(vkBindBufferMemory); VMAF(vkBindImageMemory); VMAF(vkGetBufferMemoryRequirements); VMAF(vkGetImageMemoryRequirements);
    VMAF(vkCreateBuffer); VMAF(vkDestroyBuffer); VMAF(vkCreateImage); VMAF(vkDestroyImage); VMAF(vkCmdCopyBuffer);
    vf.vkGetPhysicalDeviceProperties2KHR = vkGetPhysicalDeviceProperties2; vf.vkGetBufferMemoryRequirements2KHR = vkGetBufferMemoryRequirements2; vf.vkGetImageMemoryRequirements2KHR = vkGetImageMemoryRequirements2;
    vf.vkBindBufferMemory2KHR = vkBindBufferMemory2; vf.vkBindImageMemory2KHR = vkBindImageMemory2; vf.vkGetPhysicalDeviceMemoryProperties2KHR = vkGetPhysicalDeviceMemoryProperties2;
    vf.vkGetDeviceBufferMemoryRequirements = vkGetDeviceBufferMemoryRequirements; vf.vkGetDeviceImageMemoryRequirements = vkGetDeviceImageMemoryRequirements;
#undef VMAF
    V9_CHECK(vmaCreateAllocator(&vci, &g.vma));

    // ---- layout unico (§2.6): set 0 push descriptors, 22 bindings + push constants VS|FS
    VkDescriptorSetLayoutBinding b[V9_B_COUNT]{};
    b[V9_B_VS_UBO] = {V9_B_VS_UBO, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
    b[V9_B_PS_UBO] = {V9_B_PS_UBO, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    for (int i = 0; i < V9_PS_SAMPLERS; i++) b[V9_B_PS_SAMPLER0 + i] = {(uint32_t)(V9_B_PS_SAMPLER0 + i), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    for (int i = 0; i < V9_VS_SAMPLERS; i++) b[V9_B_VS_SAMPLER0 + i] = {(uint32_t)(V9_B_VS_SAMPLER0 + i), VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; dsl.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT_KHR; dsl.bindingCount = V9_B_COUNT; dsl.pBindings = b;
    V9_CHECK(vkCreateDescriptorSetLayout(g.dev, &dsl, nullptr, &g.setLayout));
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(V9PushConsts)};
    VkPipelineLayoutCreateInfo plci{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; plci.setLayoutCount = 1; plci.pSetLayouts = &g.setLayout; plci.pushConstantRangeCount = 1; plci.pPushConstantRanges = &pcr;
    V9_CHECK(vkCreatePipelineLayout(g.dev, &plci, nullptr, &g.pipeLayout));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sci.magFilter = sci.minFilter = VK_FILTER_NEAREST; sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; sci.maxLod = 0.25f;
    V9_CHECK(vkCreateSampler(g.dev, &sci, nullptr, &g.nullSampler));

    snprintf(g.infoString, sizeof g.infoString, "Vulkan %u.%u.%u %s [%s] (profile=%s%s)", VK_API_VERSION_MAJOR(g.caps.apiVersion), VK_API_VERSION_MINOR(g.caps.apiVersion), VK_API_VERSION_PATCH(g.caps.apiVersion),
             g.deviceName, g.driverName, g.nativeProfile ? "native" : "common", g.validation ? ", validation" : "");
    return true;
}

void DevShutdown() {
    if (g.dev) { vkDeviceWaitIdle(g.dev);
        if (g.nullSampler) vkDestroySampler(g.dev, g.nullSampler, nullptr);
        if (g.pipeLayout) vkDestroyPipelineLayout(g.dev, g.pipeLayout, nullptr);
        if (g.setLayout) vkDestroyDescriptorSetLayout(g.dev, g.setLayout, nullptr);
        if (g.vma) vmaDestroyAllocator(g.vma);
        vkDestroyDevice(g.dev, nullptr); }
    if (g.inst) { if (g.surface) vkDestroySurfaceKHR(g.inst, g.surface, nullptr); if (s_dbg) vkDestroyDebugUtilsMessengerEXT(g.inst, s_dbg, nullptr); vkDestroyInstance(g.inst, nullptr); }
    g = Dev();
}
}  // namespace v9

// ================================================================================================== g9:: de este modulo
static long ReadKB(const char *path, const char *key) {   // "key: N kB" en /proc/meminfo, o numero suelto en sysfs (key==nullptr)
    FILE *f = fopen(path, "r"); if (!f) return -1; char l[256]; long v = -1;
    while (fgets(l, sizeof l, f)) { if (!key) { v = atol(l); break; } size_t n = strlen(key); if (!strncmp(l, key, n)) { v = atol(l + n); break; } }
    fclose(f); return v; }
namespace v9 {
void MemReport() {
    VmaTotalStatistics st; vmaCalculateStatistics(g.vma, &st);
    const VmaStatistics &t = st.total.statistics;
    fprintf(stderr, "[v9mem] VMA: bloques=%u (%llu MB reservado) asignado=%u allocs (%llu MB) => huecos dentro de bloques=%llu MB\n", t.blockCount,
            (unsigned long long)(t.blockBytes >> 20), t.allocationCount, (unsigned long long)(t.allocationBytes >> 20), (unsigned long long)((t.blockBytes - t.allocationBytes) >> 20));
    for (uint32_t i = 0; i < g.mem.memoryTypeCount; ++i) { const VmaStatistics &s = st.memoryType[i].statistics; if (!s.blockCount) continue;
        fprintf(stderr, "[v9mem]   tipo %u (flags 0x%x heap %u): bloques=%u %llu MB, asignado %llu MB\n", i, (unsigned)g.mem.memoryTypes[i].propertyFlags, g.mem.memoryTypes[i].heapIndex, s.blockCount,
                (unsigned long long)(s.blockBytes >> 20), (unsigned long long)(s.allocationBytes >> 20)); }
    VmaBudget bud[VK_MAX_MEMORY_HEAPS]; vmaGetHeapBudgets(g.vma, bud);
    for (uint32_t i = 0; i < g.mem.memoryHeapCount; ++i) fprintf(stderr, "[v9mem]   heap %u: uso VMA/driver=%llu MB presupuesto=%llu MB\n", i, (unsigned long long)(bud[i].usage >> 20), (unsigned long long)(bud[i].budget >> 20));
    fprintf(stderr, "[v9mem] sistema: meminfo Gpu=%ld MB mali total_gpu_mem=%ld KB dma_buf_gpu_mem=%ld KB\n", ReadKB("/proc/meminfo", "Gpu:") / 1024,
            ReadKB("/sys/class/misc/mali0/device/total_gpu_mem", nullptr), ReadKB("/sys/class/misc/mali0/device/dma_buf_gpu_mem", nullptr));
}
}
namespace g9 {
static bool s_active = false, s_frameUp = false;
// [Integracion O1] Cierre ordenado, tambien en las rutas de error de InitEx. Orden: cerrar el rendering abierto -> esperar la GPU ->
// pipelines (guarda VkPipelineCache + pipelines.keys; destruye pipelines y samplers) -> shader modules -> backbuffer -> swapchain ->
// blit de presentacion -> paquete de texturas -> frames (cola diferida + anillos + RingShutdown->BufPoolShutdown) -> dispositivo.
// Todas las *Shutdown son idempotentes: los tests que ya las llaman a mano siguen igual.
static void Teardown(bool frameUp) {
    if (v9::g.dev) {
        if (frameUp) v9::PassFlush();
        v9::WaitIdle();
        v9::DrawShutdown(); v9::PipelineShutdown();
        v9::ShaderShutdown();
        v9::PassShutdown();
        v9::WsiShutdown();
        v9::PresentShutdown();
        v9::TexCacheClose();
        if (frameUp) v9::FrameShutdown();
    }
    v9::DevShutdown();
}
bool Active() { return s_active; }
const char *Info() { return v9::g.infoString; }
int SurfaceWidth() { return v9::WsiWidth(); }
int SurfaceHeight() { return v9::DsActive() ? v9::WsiHeight() / 2 : v9::WsiHeight(); }   // modo DS: el motor solo ve la mitad de arriba
void SetDsMode(bool on) { v9::DsSet(on); }
uint8_t *OverlayPixels(int w, int h, int *pitch) { return v9::OverlayPixels(w, h, pitch); }
void OverlayCommit() { v9::OverlayCommit(); }
bool InitEx(const InitDesc &d) {
    v9::DevInitParams P; P.validate = d.validate; P.desc = &d;
    if (!v9::DevInit(P)) { Teardown(false); return false; }
    int F = d.framesInFlight; if (F <= 0) { const char *e = getenv("V9_FRAMES"); F = e ? atoi(e) : 2; }
    if (F < 1) F = 1; if (F > V9_MAX_FRAMES) F = V9_MAX_FRAMES;
    if (!v9::FrameInit(F)) { Teardown(false); return false; }   // FrameInit limpia lo suyo si falla a medias
    s_frameUp = true;
    if (d.w > 0 && d.h > 0) v9::PassSetBackbufferSize((uint32_t)d.w, (uint32_t)d.h);   // sin esto el backbuffer sale 1280x720
    if (!v9::WsiInit(d)) { Teardown(true); s_frameUp = false; return false; }
    { const char *pk = getenv("V9_TEXPKG"); if (pk && *pk) { bool ok = v9::TexCacheOpen(pk); fprintf(stderr, "[v9] paquete de texturas %s: %s\n", pk, ok ? "abierto" : "NO se pudo abrir (respaldo RGBA8)"); } }   // texturas DXT -> ASTC offline
    s_active = true; return true;
}
bool Init(int w, int h, void *nativeWindow) {
    InitDesc d; d.w = w; d.h = h; d.window = nativeWindow;
#ifdef __APPLE__
    d.wsi = nativeWindow ? WSI_METAL_LAYER : WSI_NONE;
#else
    d.wsi = nativeWindow ? WSI_ANDROID : WSI_NONE;
#endif
    return InitEx(d);
}
void Shutdown() { if (!s_active && !v9::g.dev) return; s_active = false; Teardown(s_frameUp); s_frameUp = false; }
void SetWindow(void *w) { v9::WsiSetWindow(w); }
}
