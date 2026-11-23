#pragma once
// ============================================================================================================
// vk_internal.h -- tipos internos compartidos y prototipos entre modulos del backend Vulkan (T00, oleada 0).
//
// REGLA: este fichero y g9_api.h son de T00. Los duenos de modulo NO lo editan: si necesitan un campo mas usan
// `impl` (puntero opaco propio, presente en cada tipo) o piden el cambio a T00/coordinador. Los structs de recursos
// tienen campos "de lectura comun" (los pueden leer todos) y un unico dueno que los ESCRIBE (indicado entre [ ]).
//
// Convenciones:
//  - Todo en namespace v9 salvo los tipos opacos del contrato (g9::Tex ...), que se DEFINEN aqui.
//  - Hilo unico de render: nada es thread-safe.
//  - Vulkan se carga con volk (volk.h): NUNCA incluir <vulkan/vulkan.h> directamente, incluir este fichero.
//  - Fallos: V9_CHECK(expr) aborta con [v9] FATAL y la linea; V9_LOG(...) escribe a stderr con prefijo [v9].
//  - Perfil comun Mali ∩ MoltenVK (§1.2.2 del DISENO): solo funciones de Vulkan 1.3 core + push_descriptor + EDS1 (core 1.3).
//    Prohibido pedir: BC, clipDistance, fillModeNonSolid, multiViewport, robustness2/nullDescriptor,
//    vertex_input_dynamic_state, EDS2/EDS3, custom_border_color, mipLodBias. Ver DevProfile() en vk_device.cpp.
// ============================================================================================================
#define VK_NO_PROTOTYPES
#include "volk.h"
#include "vk_mem_alloc.h"     // VMA (cabecera; la implementacion se compila SOLO en vk_device.cpp con VMA_IMPLEMENTATION)
#include "g9_api.h"
#include "vk_budget.h"
#include <functional>
#include <string>
#include <vector>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define V9_LOG(...) do { fprintf(stderr, "[v9] " __VA_ARGS__); fputc('\n', stderr); } while (0)
#define V9_FATAL(...) do { fprintf(stderr, "[v9] FATAL %s:%d: ", __FILE__, __LINE__); fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); abort(); } while (0)
#define V9_CHECK(x) do { VkResult _r = (x); if (_r != VK_SUCCESS) V9_FATAL("%s -> VkResult %d", #x, (int)_r); } while (0)

// ------------------------------------------------------------------------------------------ layout de descriptores unico (§2.6)
// Un solo VkPipelineLayout para todo (lo crea vk_device.cpp, lo usan T06/T11): set 0 = push descriptors.
enum {
    V9_B_VS_UBO = 0,          // UBO de constantes del VS (float4[256] + int4[16] + bool[16] empaquetado; ver V9_VS_UBO_BYTES)
    V9_B_PS_UBO = 1,          // UBO de constantes del PS (float4[224] + int4[16] + bool[16])
    V9_B_PS_SAMPLER0 = 2,     // 16 combined image samplers del PS: bindings 2..17
    V9_B_VS_SAMPLER0 = 18,    // 4 del VS: bindings 18..21
    V9_B_COUNT = 22,
    V9_PS_SAMPLERS = 16, V9_VS_SAMPLERS = 4,
    V9_VS_UBO_BYTES = 256 * 16 + 16 * 16 + 16 * 16,   // 4608
    V9_PS_UBO_BYTES = 224 * 16 + 16 * 16 + 16 * 16,   // 4096
    V9_MAX_STREAMS = 16,
    V9_MAX_FRAMES = 3,
};
// Push constants (<=256 B en el Fold; usamos 32). Los rellena vk_draw (T11); los lee el shader parcheado (T05).
struct V9PushConsts {
    float halfPx[4];          // xy = (1/vk.width, 1/vk.height) con el VkViewport CON SIGNO que fija StateApply: medio pixel D3D9
                              // (pos.xy += halfPx.xy * pos.w); zw sin uso. T06 usa altura negativa => (+1/W, -1/H). [Integracion O1:
                              // T05 midio (+1/W,+1/H) con viewport POSITIVO; es la misma formula. Con viewport negativo: S, lo verifica T11]
    uint32_t alphaFunc;       // D3DCMP_* (1..8); 8 = ALWAYS => desactivado
    float alphaRef;           // 0..1
    uint32_t pad[2];
};
static_assert(sizeof(V9PushConsts) == 32, "V9PushConsts");

namespace v9 {

// ============================================================================================================ DISPOSITIVO [T00: vk_device.cpp]
struct DevCaps {                       // lo que se detecto (informe de perfil)
    uint32_t apiVersion = 0;           // del dispositivo fisico
    bool portabilitySubset = false;    // MoltenVK: hay que activar VK_KHR_portability_subset
    bool isMoltenVK = false;
    bool pushDescriptor = false, dynamicRendering = false, sync2 = false, timeline = false, maintenance4 = false;
    bool samplerAnisotropy = false, indexUint8 = false;
    bool etc2 = false, astc = false, bc = false;          // formatos comprimidos (bc: informativo, PROHIBIDO usarlo)
    bool d24s8 = false, d32s8 = false;                    // formatos de depth+stencil como attachment
    bool b8g8r8a8Vertex = false;                          // B8G8R8A8_UNORM como formato de vertice (T11 lo confirma)
    bool lazilyAllocated = false;
    bool memoryBudget = false;
    float maxAnisotropy = 1.f;
    uint32_t maxPushDescriptors = 0, maxPushConstants = 0;
    uint32_t nonCoherentAtomSize = 1;
};
struct Dev {
    VkInstance inst = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;                 // UNA cola grafica (+ transferencia + presentacion)
    uint32_t qfam = 0;
    VmaAllocator vma = nullptr;
    VkPhysicalDeviceProperties props{};
    VkPhysicalDeviceMemoryProperties mem{};
    DevCaps caps;
    VkFormat depthFmt = VK_FORMAT_UNDEFINED;        // D24_UNORM_S8_UINT (Fold) o D32_SFLOAT_S8_UINT (Mac): T07/T06 escalan el bias segun esto
    VkFormat colorFmt = VK_FORMAT_B8G8R8A8_UNORM;   // backbuffer del motor
    VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;   // set 0 push descriptors (22 bindings, ver enum arriba)
    VkPipelineLayout pipeLayout = VK_NULL_HANDLE;       // unico layout: setLayout + push constants V9PushConsts (VS|FS)
    VkSampler nullSampler = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;              // lo crea vk_wsi_* (VK_NULL_HANDLE en offscreen). Tras DevInit el WSI es DUENO de g.surface:
                                                        // puede destruirla/recrearla (SetWindow) y dejarla a VK_NULL_HANDLE; DevShutdown solo destruye la que quede.
    bool validation = false;                            // V9_VALIDATE=1 / InitDesc.validate
    bool nativeProfile = false;                         // V9_PROFILE=native: permite extras por plataforma (solo diagnostico)
    char deviceName[256] = {};
    char driverName[128] = {};
    char infoString[512] = {};                          // lo que devuelve g9::Info()
};
extern Dev g;                                           // singleton; valido tras DevInit()

struct DevInitParams { bool validate = false; const g9::InitDesc *desc = nullptr; };   // DevInit pide a WSI las extensiones (WsiInstanceExtensions) y la surface (WsiCreateSurface) ANTES de elegir cola
bool DevInit(const DevInitParams &);                    // instancia, volk, perfil comun, dispositivo, VMA, layout unico. false => log
void DevShutdown();
void DevReportProfile(FILE *f);                         // imprime el informe del perfil comun (presente/ausente por funcion)
bool DevProfileOk();                                    // true si TODAS las requeridas del perfil comun estan
uint32_t DevValidationErrors();                         // errores de validacion contados desde DevInit (criterio de aceptacion: 0)
uint32_t DevFindMemType(uint32_t typeBits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags avoid = 0);
// Estados de uso frecuente de depth para VkFormat de depth segun D3DFORMAT (D24S8/INTZ/D24X8 -> g.depthFmt; D16 -> D16_UNORM)

// ============================================================================================================ FRAMES [T00 minimo: vk_frame.cpp]
// F frames en vuelo (2 por defecto, env V9_FRAMES), un command buffer por frame, UN timeline semaphore (valor = n. de submit).
struct SubmitExtra {                                    // para Present con swapchain (lo rellena vk_frame con los datos del WSI)
    VkSemaphore waitSem = VK_NULL_HANDLE; VkPipelineStageFlags2 waitStage = 0;
    VkSemaphore signalSem = VK_NULL_HANDLE;
};
bool FrameInit(int framesInFlight);                     // crea pools/cmds/timeline y hace FrameBegin del frame 0
void FrameShutdown();
VkCommandBuffer FrameCmd();                             // cmd buffer en grabacion del frame actual (siempre valido tras FrameInit)
int  FrameSlot();                                       // 0..F-1 del frame actual (los anillos indexan por esto)
int  FrameCount();                                      // F
uint64_t FrameNumber();                                 // contador de frames (Present) desde 0
// Cierra y envia lo grabado, SIN cambiar de frame (submit parcial: anillo lleno, GetRenderTargetData...). Abre un cmd nuevo
// en el mismo frame. Devuelve el valor del timeline que senala ESTE submit.
uint64_t FrameSubmitPartial(const SubmitExtra *x = nullptr);
// Fin de frame: submit + (si hay WSI) present + BeginFrame del siguiente (espera timeline>=valor del frame-F, vacia colas
// diferidas de ese slot, resetea el pool). Lo llama g9::Present().
void FrameEnd();
void WaitTimeline(uint64_t value);                      // espera CPU a que el timeline >= value
uint64_t TimelineDone();                                // valor completado actual
uint64_t LastSubmitValue();                             // ultimo valor enviado (para QueryIssue)
void WaitFrame(int framesAgo);                          // espera al frame de hace n frames (n>=1); WaitFrame(0) = todo lo enviado
void WaitIdle();                                        // vkDeviceWaitIdle
// Cola de destruccion diferida: `fn` se ejecuta cuando la GPU ha terminado TODO lo enviado hasta ahora (el frame actual
// incluido). Usarlo en TODA liberacion de recursos del motor (Release).
void DeferDestroy(std::function<void()> fn);
// [Integracion O1] Command buffer de SUBIDAS del frame (perezoso): lo que se graba aqui se envia ANTES que FrameCmd() en el mismo
// submit (orden de envio => sus barreras valen para FrameCmd). Para copias de staging -> imagen/buffer sin partir el pass abierto.
// REGLA: solo para subrecursos que FrameCmd() aun no ha referenciado en este submit (texturas nuevas o no usadas desde el ultimo
// submit); si ya se usaron, hay que grabar en FrameCmd() tras PassFlush() (si no, la copia se adelantaria a draws anteriores).
VkCommandBuffer FrameUploadCmd();

// ============================================================================================================ ANILLOS [T02: vk_ring.cpp]
// Anillo por frame en vuelo: memoria host-visible, mapeada persistente. Nunca crece sin tope: si no cabe -> espera al frame
// mas antiguo (RingStalls++) tras FrameSubmitPartial si hace falta.
enum RingKind { RING_UPLOAD /*staging de texturas + DrawUP*/, RING_UBO /*constantes*/, RING_DYN /*bloques de buffers dinamicos*/ };
struct RingAlloc { VkBuffer buffer = VK_NULL_HANDLE; uint32_t offset = 0; uint32_t size = 0; uint8_t *ptr = nullptr; };
bool RingInit();                                        // crea los 3 anillos con los topes V9_* (llamado por FrameInit)
void RingShutdown();
void RingBeginFrame(int slot);                          // recicla el sector del slot (lo llama FrameBegin tras esperar el timeline)
// false solo si size > SECTOR por frame del anillo (V9_UPLOAD_KB..., 16 MB por defecto en RING_UPLOAD), no el total: mayores => malloc/VMA propio.
// Si no cabe hace un STALL (PassFlush + FrameSubmitPartial + espera) y reinicia el sector: un puntero obtenido ANTES del stall y aun no
// consumido por un comando grabado queda solapado => grabar la copia/draw antes de pedir mas. RING_UPLOAD ya suma Stats.upload_bytes:
// los llamadores (T03, T11 DrawUP) NO lo suman otra vez.
bool RingAlloc_(RingKind k, uint32_t size, uint32_t align, RingAlloc *out);
// ============================================================================================================ BUFFERS [T02: vk_buffer.cpp]
void BufPoolShutdown();                                 // libera pool dinamico y buffers vivos; lo llama RingShutdown (FrameShutdown), tras WaitIdle
// [Integracion O1] vk_draw (T11) lo llama por cada VB/IB ligado en un draw: marca el buffer como usado por el submit en curso
// (LastSubmitValue()+1). T02 lo usa para renombrar en el relock de estaticos/dinamicos sin flags SOLO si sigue en vuelo. Lo implementa T02.
void BufMarkUsed(g9::Buf *b);
}  // namespace v9

namespace g9 {
// ---- Tipos opacos del contrato, DEFINIDOS aqui. "[dueno]" = quien escribe los campos.
struct Buf {                                            // [T02 vk_buffer.cpp]
    bool index = false, dynamic = false;
    uint32_t len = 0; DWORD usage = 0; D3DFORMAT ifmt = D3DFMT_UNKNOWN;
    VkIndexType indexType = VK_INDEX_TYPE_UINT16;
    VkBuffer buffer = VK_NULL_HANDLE; VmaAllocation alloc = nullptr; uint8_t *mapped = nullptr;   // bloque actual (VB/IB estatico o respaldo dinamico)
    uint32_t baseOffset = 0;                            // offset del bloque actual dentro de `buffer` (pools suballocados)
    void *impl = nullptr;                               // estado propio del modulo (pool, bloque en vuelo, lock activo)
};
struct Tex {                                            // [T03 vk_texture.cpp]; vk_pass lee image/views para RT y StretchRect
    int kind = 0;                                       // 0=2D 1=3D 2=cubo
    uint32_t w = 0, h = 0, d = 1, levels = 1 /*D3D*/, vkLevels = 1 /*tras V9_MAXTEX*/, firstLevel = 0 /*niveles descartados*/, layers = 1;
    DWORD usage = 0; D3DFORMAT d3dFmt = D3DFMT_UNKNOWN; VkFormat vkFmt = VK_FORMAT_UNDEFINED;
    bool isRT = false, isDepth = false, dynamic = false;
    VkImage image = VK_NULL_HANDLE; VmaAllocation alloc = nullptr;
    VkImageView view = VK_NULL_HANDLE;                  // vista UNORM (completa: todos los niveles/caras)
    VkImageView viewSrgb = VK_NULL_HANDLE;              // vista SRGB (nullptr si el formato no la tiene)
    std::vector<VkImageLayout> layout;                  // por subrecurso [face*levels + level] (barreras sync2). `levels` y `level` son D3D;
                                                        // con mip-drop el VkImage solo tiene los niveles >= firstLevel: mip Vulkan = level - firstLevel.
                                                        // Sin minLod: lod 0 del sampler = primer nivel conservado; MAXMIPLEVEL se resta firstLevel (T11).
                                                        // Imagen de DXT: puede ser VK_NULL_HANDLE hasta TexMaterialize (ver TEXTURAS).
    uint64_t bytes = 0;                                 // bytes contabilizados en GPU
    void *impl = nullptr;
};
struct Surf {                                           // [T07 vk_pass.cpp]
    uint32_t w = 0, h = 0; D3DFORMAT d3dFmt = D3DFMT_UNKNOWN; VkFormat vkFmt = VK_FORMAT_UNDEFINED;
    bool depth = false, backbuffer = false, transient = false;
    Tex *tex = nullptr; int face = 0, level = 0;        // si es una superficie de textura (SurfFromTex)
    VkImage image = VK_NULL_HANDLE; VmaAllocation alloc = nullptr;   // si es propia (SurfCreate / backbuffer)
    VkImageView view = VK_NULL_HANDLE;                  // vista de attachment (nivel/cara unicos)
    VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    void *impl = nullptr;
};
struct Shader {                                         // [T05 vk_shader.cpp]
    bool vs = false; std::vector<DWORD> code;           // bytecode SM3 original (copia)
    uint64_t hash = 0;                                  // xxh64 del bytecode
    void *impl = nullptr;                               // parseData, SPIR-V, modulos
};
struct Decl {                                           // [T11 vk_draw.cpp]
    std::vector<D3DVERTEXELEMENT9> el;
    uint64_t hash = 0;
    void *impl = nullptr;
};
struct Query {                                          // [T00 vk_frame.cpp]
    int type = 0; bool issued = false; uint64_t value = 0;   // value = valor del timeline al emitir
};
}  // namespace g9

namespace v9 {
// ============================================================================================================ TEXTURAS [T03]
struct FmtInfo {                                        // tabla D3DFORMAT -> Vulkan (§2.3). vk_formats.cpp
    bool supported = false;
    VkFormat vk = VK_FORMAT_UNDEFINED, vkSrgb = VK_FORMAT_UNDEFINED;   // vkSrgb undefined si no hay variante sRGB
    VkComponentMapping swizzle{VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY, VK_COMPONENT_SWIZZLE_IDENTITY};
    uint32_t blockW = 1, blockH = 1, bytesPerBlock = 4; // bloque D3D de ORIGEN (DXT: 4x4, 8 o 16 B)
    bool compressed = false /*DXT*/, depth = false, stencil = false;
    bool needsCpuConvert = false;                       // el dato D3D no coincide con el formato Vulkan (se convierte al subir)
};
FmtInfo FormatInfo(D3DFORMAT f);                        // [T03 vk_formats.cpp]
VkFormat DepthFormatFor(D3DFORMAT f);                   // D24S8/INTZ/D24X8 -> g.depthFmt; D16 -> D16_UNORM; D32F -> D32_SFLOAT
float DepthBiasScale(VkFormat depthFmt);                // 2^24 (D24), 2^24 (D32F: exacto solo con z en [0.5,1); con z<0.5 el bias real es menor [S]), 2^16 (D16)  [T06]
uint64_t TexLevelBytes(const FmtInfo &f, uint32_t w, uint32_t h, uint32_t d);   // [T03 vk_formats.cpp] bytes de un nivel en el formato VULKAN
// [T03 vk_formats.cpp] DXT1/3/5 -> RGBA8 (respaldo sin cache) y A4R4G4B4 -> RGBA8 (si falta el formato)
void TexConvertLevel(D3DFORMAT fmt, const uint8_t *src, uint32_t srcRowPitch, uint32_t w, uint32_t h, uint32_t d, uint8_t *dst);
// [Integracion O1, lo implementa T03] Formato de DXT decidido ANTES de crear la imagen = CREACION PEREZOSA. TexCreate de una DXT deja
// image=VK_NULL_HANDLE y vkFmt=UNDEFINED; TexLock da memoria CPU del nivel y TexUnlock la guarda. TexMaterialize crea el VkImage cuando
// (a) todos los (cara,nivel) conservados se han desbloqueado una vez, o (b) primer uso: vk_draw ANTES de PassTransitionForSample, SurfFromTex,
// StretchRect/UpdateSurface. Consulta TexCacheLookup(v9tc::HashLevel(...)) por cada (cara,nivel): si TODOS aciertan con el mismo fmt
// => ese formato (ASTC_4x4 o R8G8B8A8 sin perdida); si alguno falla => RGBA8 por TexConvertLevel para TODOS (un formato por imagen).
// Re-lock de una DXT ya materializada en ASTC que falle en la cache => se recrea una vez en RGBA8 (log + tex_fallback_bytes).
// No-DXT: la imagen se crea en TexCreate como hoy y TexMaterialize devuelve true. false = sin imagen (log).
bool TexMaterialize(g9::Tex *t);

// ============================================================================================================ TEXCACHE [T04: vk_texcache.cpp]
// fmt: VK_FORMAT_ASTC_4x4_UNORM_BLOCK (DXT1/3/5, tabla 2.3 corregida) o VK_FORMAT_R8G8B8A8_UNORM (11 cadenas que ASTC no deja >= 30 dB).
// El paquete solo guarda UNORM: sRGB => imagen MUTABLE_FORMAT + vista _SRGB. Cubos: se consulta cada (cara,nivel) por separado.
struct TexCacheHit { VkFormat fmt = VK_FORMAT_UNDEFINED; const void *data = nullptr; uint64_t size = 0; };
void MemReport();                       // V9_MEMREPORT=1: VMA (bloques vs asignado) + medidores del sistema, a stderr
bool TexCacheOpen(const char *path);                    // mmap del paquete; false si no existe (=> respaldo RGBA8)
void TexCacheClose();
void TexCacheTrim();                                    // OLA 15A: suelta del RSS las paginas ya leidas del paquete (vk_frame, cada 10 frames si se leyo)
bool TexCacheLookup(uint64_t hash, D3DFORMAT srcFmt, uint32_t w, uint32_t h, TexCacheHit *out);   // hash = xxh64 de los bytes DXT del nivel
void TexCacheRecord(const void *dxtBytes, uint64_t size, D3DFORMAT srcFmt, uint32_t w, uint32_t h, uint32_t texId = 0, uint32_t level = 0);  // V9_TEXREC=dir

// ============================================================================================================ SHADERS [T05: vk_shader.cpp]
struct LinkedProgram {                                  // par VS/PS enlazado (§2.5)
    VkShaderModule vs = VK_NULL_HANDLE, ps = VK_NULL_HANDLE;
    uint32_t vsConstMax[3] = {0, 0, 0};                 // F,I,B: registros usados por el VS (rango a copiar al UBO)
    uint32_t psConstMax[3] = {0, 0, 0};
    uint32_t vsSamplerMask = 0, psSamplerMask = 0;      // samplers que el shader lee
    uint8_t psSamplerDim[16] = {};                      // 0=2D 1=cubo 2=3D por sampler del PS
    void *impl = nullptr;
    uint64_t key = 0;                                   // clave de la cache de shaders (v9_shaders.spvc); pipelines.keys la guarda como pk= para precompilar
};
// `decl` aporta los tipos de atributo (float/int) que se parchean en el enlace. Devuelve nullptr si falla (log).
LinkedProgram *ShaderGetProgram(g9::Shader *vs, g9::Shader *ps, const g9::Decl *decl);
void ShaderShutdown();                                  // destruye los VkShaderModule (tambien en vk_shader.h); lo llama g9::Shutdown
// Entradas del VS (location = registro v#, no el usage): ShaderVsInputLocation() etc. en vk_shader.h (T11 lo incluye).

// ============================================================================================================ ESTADO Y PIPELINES [T06]
// Mirror CPU del estado D3D9 (lo escribe vk_state.cpp via g9::SetRS/SetSampler/SetViewport/SetScissor).
struct StateMirror {
    DWORD rs[256] = {};                                 // D3DRS_* indexado por valor del enum
    DWORD samp[20][16] = {};                            // [0..15]=PS, [16..19]=VS (D3DVERTEXTEXTURESAMPLER0..3 -> 16..19); [stage][D3DSAMP_*]
    D3DVIEWPORT9 vp{}; RECT scissor{}; bool scissorSet = false;
    bool dirty = true;                                  // alguien lo toco desde el ultimo draw
};
StateMirror &State();                                   // [T06] singleton
struct PipelineKey {                                    // lo que NO puede ser dinamico (§2.4). Es POD con padding a cero => hash/== por bytes
    uint64_t vsHash = 0, psHash = 0; uint64_t declHash = 0;   // identifican el LinkedProgram y la disposicion de vertices
    uint8_t topoClass = 0;                              // TOPOLOGIA ESTATICA (Integracion O1, T06): 0 punto 1 lista lineas 2 lista tri 3 tira lineas
                                                        // 4 tira tri 5 abanico. vk_draw: v9::StateTopologyClass(D3DPRIMITIVETYPE) (vk_state_ext.h); sin vkCmdSetPrimitiveTopology.
    uint8_t blendEnable = 0, blendSrc = 0, blendDst = 0, blendOp = 0, blendSrcA = 0, blendDstA = 0, blendOpA = 0;   // VkBlendFactor/Op
    uint8_t colorMask = 0xF;
    uint8_t samples = 1;
    uint32_t colorFmt = 0, depthFmt = 0;                // VkFormat del pass (0 = sin attachment)
    uint8_t pad[4] = {};
    // La disposicion de vertices (por stream: stride, por atributo: formato/offset) la aporta vk_draw junto a la clave:
    struct Attr { uint8_t loc, binding, fmt_hi; uint8_t pad; uint32_t fmt, offset; };
    uint32_t nAttr = 0, nBind = 0; Attr attr[16] = {}; uint32_t stride[V9_MAX_STREAMS] = {}; uint8_t perInstance[V9_MAX_STREAMS] = {};
};
VkPipeline PipelineGet(const PipelineKey &k, LinkedProgram *prog);   // creacion diferida + VkPipelineCache persistente. nullptr si falla
bool PipelineInit(); void PipelineShutdown();           // abre/guarda VkPipelineCache y pipelines.keys (en V9_CACHE_DIR o ./v9cache).
                                                        // Init perezoso en PipelineGet; Shutdown lo llama g9::Shutdown (idempotente). colorFmt/depthFmt
                                                        // de la clave: usar g.colorFmt/g.depthFmt para que se guarden como tokens portables bb/dsg.
// Registra TODO el estado dinamico del mirror en el cmd (viewport/scissor/depth bias/blend consts/stencil/cull/frontface/depth*/topologia)
// y rellena la parte de blend/colormask de `k` desde el mirror. `rtIsBackbuffer`: se fija el sentido de giro una vez para todos (sin vpFlip).
void StateApply(VkCommandBuffer cmd, PipelineKey *k, bool rtIsTexture);
VkSampler StateGetSampler(uint32_t stage, bool vsStage, bool srgb);   // cache de VkSampler por clave; nunca VK_NULL_HANDLE

// ============================================================================================================ PASSES [T07: vk_pass.cpp]
// Pass perezoso con dynamic rendering: se abre en el primer draw/clear tras cambiar de target. vk_draw llama a PassEnsureOpen().
struct PassFormat { VkFormat color = VK_FORMAT_UNDEFINED, depth = VK_FORMAT_UNDEFINED; uint32_t w = 0, h = 0; bool rtIsTexture = false; };
VkCommandBuffer PassEnsureOpen(PassFormat *fmtOut);     // abre el pass si hace falta; devuelve el cmd en grabacion
void PassFlush();                                       // cierra el pass abierto (antes de submit, de StretchRect, de lecturas)
void PassTransitionForSample(g9::Tex *t);               // barrera sync2 a SHADER_READ_ONLY antes de muestrear (la pide vk_draw para cada textura ligada)
struct PresentSrc { VkImage image = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkFormat fmt = VK_FORMAT_UNDEFINED;
                    uint32_t w = 0, h = 0; VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED; };
// Rellena el backbuffer del motor para presentar. Lo deja en `out->layout` (hoy TRANSFER_SRC_OPTIMAL; usos SAMPLED|COLOR|TRANSFER_SRC|DST).
// false si no hay backbuffer. PresentRecord debe leer src.layout, no suponerlo.
bool PassBackbufferForPresent(PresentSrc *out);
// [Integracion O1] extensiones de T07 que pasan al contrato:
void PassSetBackbufferSize(uint32_t w, uint32_t h);     // tamano del backbuffer del motor (g9::InitEx lo llama con InitDesc.w/h antes del 1er uso)
void PassShutdown();                                    // destruye el backbuffer; idempotente; lo llama g9::Shutdown
void PassSetDepthOnly(bool on);                         // pass solo de depth con el DS fijado aunque haya RT (INTZ/sombras); T12 decide quien lo llama
struct PassDebugCounters;                               // definido en vk_pass.cpp (contadores internos: loadClear/loadLoad/...); solo tests
PassDebugCounters &PassDebug();
// Las texturas RT (SurfFromTex) las crea T03 con COLOR|DEPTH_STENCIL_ATTACHMENT|SAMPLED|TRANSFER_SRC|TRANSFER_DST; la vista de muestreo
// de depth con aspecto DEPTH solo. vk_draw: PassTransitionForSample(tex) para cada textura ligada ANTES de PassEnsureOpen.

// ============================================================================================================ DRAW [T11: vk_draw.cpp]
// (No exporta mas que los g9::Draw*/Set*. Ver tabla de reparto en g9_api.h.) Hook para vaciar al submit parcial:
void DrawFlushState();                                  // invalida el estado ligado en el cmd actual (tras FrameSubmitPartial)
void DrawShutdown();                                   // [T11] libera texturas nulas y caches locales (Teardown, tras WaitIdle y antes de PipelineShutdown)

// ============================================================================================================ WSI [T00 wsi_none; T08a mac; T08b android]
struct PresentTarget {                                  // imagen de swapchain adquirida
    VkImage image = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; VkFormat fmt = VK_FORMAT_UNDEFINED;
    uint32_t w = 0, h = 0, index = 0;
    VkSurfaceTransformFlagBitsKHR transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;   // currentTransform: el blit pre-rota
    VkImageLayout layoutBefore = VK_IMAGE_LAYOUT_UNDEFINED;
    VkSemaphore acquireSem = VK_NULL_HANDLE;            // el submit espera este (stage COLOR_ATTACHMENT|TRANSFER)
    VkSemaphore renderDoneSem = VK_NULL_HANDLE;         // el submit senala este; vkQueuePresentKHR lo espera
    void *wsiPriv = nullptr;
};
void WsiInstanceExtensions(std::vector<const char *> *out);   // extensiones de instancia que pide la plataforma (surface, metal_surface/android_surface...)
VkSurfaceKHR WsiCreateSurface(VkInstance inst, const g9::InitDesc &d);   // lo llama DevInit (necesita la surface para elegir la familia de cola con presentacion). none => VK_NULL_HANDLE
bool WsiInit(const g9::InitDesc &d);                    // crea la swapchain sobre g.surface (no-op en none). Tras DevInit+FrameInit.
void WsiShutdown();
void WsiSetWindow(void *window);                        // SetWindow(): destruye (nullptr) o recrea la surface+swapchain
int  WsiWidth(); int WsiHeight();                       // 0 en offscreen
bool WsiAcquire(PresentTarget *t);                      // false => no hay swapchain (offscreen o ventana perdida): Present solo hace submit
void WsiPresent(const PresentTarget &t);                // vkQueuePresentKHR; recrea ante OUT_OF_DATE/SUBOPTIMAL
// vk_present.cpp [T08a]: graba en `cmd` el blit src->target con letterbox y rotacion `t.transform`; deja el target en PRESENT_SRC_KHR.
// Tolera t.layoutBefore=UNDEFINED y reescribe TODA la imagen (barras incluidas); devuelve src a src.layout.
void PresentRecord(VkCommandBuffer cmd, const PresentSrc &src, const PresentTarget &t);
void PresentShutdown();                                 // [Integracion O1] libera los recursos del blit; idempotente; lo llama g9::Shutdown (y la WSI de Mac)
void DsSet(bool on); bool DsActive(); uint8_t *OverlayPixels(int w, int h, int *pitch); void OverlayCommit();   // modo DS (ver vk_present.cpp)
void PresentLayout(uint32_t tw, uint32_t th, uint32_t sw, uint32_t sh, VkSurfaceTransformFlagBitsKHR tr, int rect[4], int *mode);   // calculo puro (tests)
uint32_t WsiSwapchainGen();                             // diagnostico; HOY solo en vk_wsi_mac.mm (no llamarlo desde codigo comun)
bool WsiFrameStats(uint64_t *n, double *avg, double *mn, double *mx);   // idem

}  // namespace v9
