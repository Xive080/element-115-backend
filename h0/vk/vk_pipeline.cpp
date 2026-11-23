// vk_pipeline.cpp [T06] -- VkPipeline por clave: creacion diferida, VkPipelineCache persistente (por dispositivo, validado por cabecera) y
// registro de claves `pipelines.keys` (texto; v2). Sin GPL (Mali no tiene fast link).
// Portabilidad Mac->Fold de pipelines.keys: los formatos del pass NO se guardan como VkFormat crudo cuando son los del dispositivo: se guardan como
// token logico ("bb" = g.colorFmt, "dsg" = g.depthFmt) y al cargar se resuelven con el g del dispositivo ACTUAL; cualquier otro formato se guarda crudo
// ("f<n>") y la clave se DESCARTA al cargar si el dispositivo no lo soporta como attachment/vertice (contador droppedKeys). Verificado en el Mac con
// claves sinteticas (t_state --xdev); que el Fold las acepte es [S] (no se ha probado en el Fold).
// Directorio: V9_CACHE_DIR o ./v9cache. Ficheros: pipeline_cache_<vendor>_<device>.bin y pipelines.keys.
#include "vk_state_ext.h"
#include <unordered_map>
#include <set>
#include <chrono>
#include <sys/stat.h>

namespace v9 {
void StateShutdownSamplers();                               // vk_state.cpp

static const uint32_t KEYS_VERSION = 2;
// ----- clave canonica: vector de uint64 con los campos reales (el padding del POD no cuenta)
typedef std::vector<uint64_t> KeyVec;
static KeyVec Canon(const PipelineKey &k) {
    KeyVec v = {k.vsHash, k.psHash, k.declHash, k.topoClass, k.blendEnable, k.blendSrc, k.blendDst, k.blendOp, k.blendSrcA, k.blendDstA, k.blendOpA, k.colorMask, k.samples, k.colorFmt, k.depthFmt, k.nAttr, k.nBind};
    for (uint32_t i = 0; i < k.nAttr && i < 16; i++) { v.push_back(k.attr[i].loc); v.push_back(k.attr[i].binding); v.push_back(k.attr[i].fmt); v.push_back(k.attr[i].offset); }
    for (int i = 0; i < V9_MAX_STREAMS; i++) { v.push_back(k.stride[i]); v.push_back(k.perInstance[i]); }
    return v;
}
struct KeyHash { size_t operator()(const KeyVec &v) const { uint64_t h = 1469598103934665603ull; for (uint64_t x : v) { h ^= x; h *= 1099511628211ull; h ^= h >> 29; } return (size_t)h; } };
static std::unordered_map<KeyVec, VkPipeline, KeyHash> s_pipes;
static std::vector<PipelineKey> s_loaded;                   // claves de pipelines.keys
static std::vector<uint64_t> s_loadedPk;                    // pk= (clave del programa en v9_shaders.spvc) de cada una; 0 = linea antigua sin pk
static std::unordered_map<KeyVec, size_t, KeyHash> s_loadedIdx;   // canon -> indice en s_loaded (una linea posterior con pk completa a una sin pk)
static std::set<KeyVec> s_recorded;                         // claves ya en el fichero (leidas + creadas)
static VkPipelineCache s_cache = VK_NULL_HANDLE; static bool s_inited = false; static PipelineInfo s_info; static std::string s_dir;

static std::string CacheFile() { char b[64]; snprintf(b, sizeof b, "/pipeline_cache_%04x_%04x.bin", g.props.vendorID, g.props.deviceID); return s_dir + b; }
static std::string KeysFile() { return s_dir + "/pipelines.keys"; }
// ----- tokens de formato portables (ver cabecera)
static std::string FmtTok(uint32_t f, bool depth) {
    char b[24]; if (f == 0) return "0";
    if (depth && f == (uint32_t)g.depthFmt) return "dsg"; if (!depth && f == (uint32_t)g.colorFmt) return "bb";
    snprintf(b, sizeof b, "f%u", f); return b;
}
static bool ParseTok(const char *t, bool depth, uint32_t *out) {
    if (!strcmp(t, "0")) { *out = 0; return true; }
    if (!strcmp(t, "dsg")) { if (!depth) return false; *out = (uint32_t)g.depthFmt; return true; }
    if (!strcmp(t, "bb")) { if (depth) return false; *out = (uint32_t)g.colorFmt; return true; }
    unsigned v; if (t[0] == 'f' && sscanf(t + 1, "%u", &v) == 1) { *out = v; return true; } return false;
}
static bool FmtFeat(uint32_t f, VkFormatFeatureFlags want, bool buffer) {
    if (!f) return true; VkFormatProperties p{}; vkGetPhysicalDeviceFormatProperties(g.phys, (VkFormat)f, &p);
    return ((buffer ? p.bufferFeatures : p.optimalTilingFeatures) & want) == want;
}
static bool ReadFile(const std::string &p, std::vector<uint8_t> *o) { FILE *f = fopen(p.c_str(), "rb"); if (!f) return false; fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET); o->resize(n > 0 ? n : 0); size_t r = n > 0 ? fread(o->data(), 1, n, f) : 0; fclose(f); return r == (size_t)n; }

static void LoadKeys() {
    std::vector<uint8_t> raw; if (!ReadFile(KeysFile(), &raw)) return;
    std::string txt((char *)raw.data(), raw.size()); size_t p = 0;
    while (p < txt.size()) {
        size_t e = txt.find('\n', p); if (e == std::string::npos) e = txt.size(); std::string line = txt.substr(p, e - p); p = e + 1;
        if (line.size() < 3 || line[0] != 'K') continue;
        unsigned ver = 0; unsigned long long vs, ps, dc; unsigned topo, be, bs, bd, bo, bsa, bda, boa, cm, sm, na, nb; char cft[24] = {}, dft[24] = {}; int n = 0;
        if (sscanf(line.c_str(), "K%u vs=%llx ps=%llx decl=%llx topo=%u blend=%u,%u,%u,%u,%u,%u,%u cm=%u s=%u cf=%15s df=%15s na=%u nb=%u%n", &ver, &vs, &ps, &dc, &topo, &be, &bs, &bd, &bo, &bsa, &bda, &boa, &cm, &sm, cft, dft, &na, &nb, &n) < 18 || ver != KEYS_VERSION || na > 16) continue;
        PipelineKey k{}; k.vsHash = vs; k.psHash = ps; k.declHash = dc; k.topoClass = topo; k.blendEnable = be; k.blendSrc = bs; k.blendDst = bd; k.blendOp = bo; k.blendSrcA = bsa; k.blendDstA = bda; k.blendOpA = boa;
        k.colorMask = cm; k.samples = sm; k.nAttr = na; k.nBind = nb; const char *c = line.c_str() + n; bool ok = true;
        for (unsigned i = 0; i < na && ok; i++) { unsigned l, b, f, o, cn = 0; if (sscanf(c, " a=%u,%u,%u,%u%n", &l, &b, &f, &o, &cn) != 4) ok = false; else { k.attr[i].loc = l; k.attr[i].binding = b; k.attr[i].fmt = f; k.attr[i].offset = o; c += cn; } }
        for (int i = 0; i < V9_MAX_STREAMS && ok; i++) { unsigned st, pi, cn = 0; if (sscanf(c, " t=%u,%u%n", &st, &pi, &cn) != 2) ok = false; else { k.stride[i] = st; k.perInstance[i] = pi; c += cn; } }
        unsigned long long pk = 0; if (ok) sscanf(c, " pk=%llx", &pk);   // opcional (lineas antiguas sin pk: no se pueden precompilar)
        if (ok) ok = ParseTok(cft, false, &k.colorFmt) && ParseTok(dft, true, &k.depthFmt);
        if (!ok) continue;
        // validacion contra ESTE dispositivo: formatos de attachment y de vertice soportados; si no, la clave se descarta (no se puede precompilar)
        bool sup = FmtFeat(k.colorFmt, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT, false) && FmtFeat(k.depthFmt, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT, false);
        for (uint32_t i = 0; i < k.nAttr && sup; i++) sup = FmtFeat(k.attr[i].fmt, VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT, true);
        if (!sup) { s_info.droppedKeys++; continue; }
        KeyVec kv = Canon(k);
        if (s_recorded.insert(kv).second) { s_loadedIdx[kv] = s_loaded.size(); s_loaded.push_back(k); s_loadedPk.push_back(pk); }
        else if (pk) { auto it = s_loadedIdx.find(kv); if (it != s_loadedIdx.end() && !s_loadedPk[it->second]) s_loadedPk[it->second] = pk; }
    }
    s_info.loadedKeys = (uint32_t)s_loaded.size();
}
static std::string KeyLine(const PipelineKey &k, uint64_t pk) {
    char b[256]; std::string s;
    snprintf(b, sizeof b, "K%u vs=%llx ps=%llx decl=%llx topo=%u blend=%u,%u,%u,%u,%u,%u,%u cm=%u s=%u cf=%s df=%s na=%u nb=%u", KEYS_VERSION, (unsigned long long)k.vsHash, (unsigned long long)k.psHash, (unsigned long long)k.declHash, k.topoClass,
             k.blendEnable, k.blendSrc, k.blendDst, k.blendOp, k.blendSrcA, k.blendDstA, k.blendOpA, k.colorMask, k.samples, FmtTok(k.colorFmt, false).c_str(), FmtTok(k.depthFmt, true).c_str(), k.nAttr, k.nBind); s = b;
    for (uint32_t i = 0; i < k.nAttr; i++) { snprintf(b, sizeof b, " a=%u,%u,%u,%u", k.attr[i].loc, k.attr[i].binding, k.attr[i].fmt, k.attr[i].offset); s += b; }
    for (int i = 0; i < V9_MAX_STREAMS; i++) { snprintf(b, sizeof b, " t=%u,%u", k.stride[i], k.perInstance[i]); s += b; }
    if (pk) { snprintf(b, sizeof b, " pk=%llx", (unsigned long long)pk); s += b; }
    return s;
}

bool PipelineInit() {
    if (s_inited) return true; s_inited = true;
    const char *e = getenv("V9_CACHE_DIR"); s_dir = e && *e ? e : "./v9cache"; mkdir(s_dir.c_str(), 0755);
    std::vector<uint8_t> blob; bool good = false;
    if (ReadFile(CacheFile(), &blob) && blob.size() > 32) {       // cabecera: u32 len, u32 version(1), u32 vendor, u32 device, uuid[16]
        uint32_t h[4]; memcpy(h, blob.data(), 16);
        good = h[1] == VK_PIPELINE_CACHE_HEADER_VERSION_ONE && h[2] == g.props.vendorID && h[3] == g.props.deviceID && !memcmp(blob.data() + 16, g.props.pipelineCacheUUID, VK_UUID_SIZE);
        if (!good) V9_LOG("pipeline cache de otro dispositivo/driver: se descarta");
    }
    VkPipelineCacheCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO}; if (good) { ci.initialDataSize = blob.size(); ci.pInitialData = blob.data(); s_info.cacheBytesLoaded = blob.size(); }
    if (vkCreatePipelineCache(g.dev, &ci, nullptr, &s_cache) != VK_SUCCESS) { s_cache = VK_NULL_HANDLE; V9_LOG("vkCreatePipelineCache fallo"); }
    LoadKeys(); return true;
}

static std::vector<std::string> s_newLines;
static void FlushKeys() {
    if (s_newLines.empty()) return;
    FILE *f = fopen(KeysFile().c_str(), "ab"); if (!f) return;
    if (ftell(f) == 0) fprintf(f, "# pipelines.keys v%u (hashes + estado de pipeline; formatos como tokens bb/dsg o f<VkFormat>)\n", KEYS_VERSION);
    for (auto &l : s_newLines) fprintf(f, "%s\n", l.c_str());
    fclose(f); s_newLines.clear();
}

bool PipelineSave() {
    if (!s_inited) return false; bool ok = true;
    if (s_cache) {
        size_t n = 0; if (vkGetPipelineCacheData(g.dev, s_cache, &n, nullptr) == VK_SUCCESS && n) {
            std::vector<uint8_t> d(n); if (vkGetPipelineCacheData(g.dev, s_cache, &n, d.data()) == VK_SUCCESS) {
                std::string tmp = CacheFile() + ".tmp"; FILE *f = fopen(tmp.c_str(), "wb"); if (f) { ok &= fwrite(d.data(), 1, n, f) == n; fclose(f); ok &= rename(tmp.c_str(), CacheFile().c_str()) == 0; } else ok = false;
            }
        }
    }
    FlushKeys();
    return ok;
}
void PipelineShutdown() {
    if (!s_inited) return;
    if (g.dev) {
        vkDeviceWaitIdle(g.dev); PipelineSave(); FlushKeys();
        for (auto &kv : s_pipes) vkDestroyPipeline(g.dev, kv.second, nullptr);
        if (s_cache) vkDestroyPipelineCache(g.dev, s_cache, nullptr);
        StateShutdownSamplers();
    }
    s_pipes.clear(); s_cache = VK_NULL_HANDLE; s_inited = false; s_loaded.clear(); s_loadedPk.clear(); s_loadedIdx.clear(); s_recorded.clear(); s_newLines.clear(); s_info = PipelineInfo();
}
PipelineInfo PipelineGetInfo() { return s_info; }
const std::vector<PipelineKey> &PipelineLoadedKeys() { return s_loaded; }

static VkPipeline Create(const PipelineKey &k, LinkedProgram *prog) {
    // ---- etapas
    VkPipelineShaderStageCreateInfo st[2]{}; uint32_t ns = 0;
    st[ns] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}; st[ns].stage = VK_SHADER_STAGE_VERTEX_BIT; st[ns].module = prog->vs; st[ns].pName = "main"; ns++;
    if (prog->ps) { st[ns] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}; st[ns].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[ns].module = prog->ps; st[ns].pName = "main"; ns++; }
    // ---- vertices: bindings = los referenciados por algun atributo; stride/perInstance de la clave
    VkVertexInputAttributeDescription va[16]{}; uint32_t na = k.nAttr > 16 ? 16 : k.nAttr; uint32_t usedMask = 0;
    for (uint32_t i = 0; i < na; i++) { va[i].location = k.attr[i].loc; va[i].binding = k.attr[i].binding; va[i].format = (VkFormat)k.attr[i].fmt; va[i].offset = k.attr[i].offset; if (k.attr[i].binding < V9_MAX_STREAMS) usedMask |= 1u << k.attr[i].binding; }
    VkVertexInputBindingDescription vb[V9_MAX_STREAMS]{}; uint32_t nb = 0;
    for (uint32_t b = 0; b < V9_MAX_STREAMS; b++) if (usedMask & (1u << b)) { vb[nb].binding = b; vb[nb].stride = k.stride[b]; vb[nb].inputRate = k.perInstance[b] ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX; nb++; }
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; vi.vertexBindingDescriptionCount = nb; vi.pVertexBindingDescriptions = vb; vi.vertexAttributeDescriptionCount = na; vi.pVertexAttributeDescriptions = va;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    // topoClass (vease StateTopologyClass): 0 puntos, 1 lista de lineas, 2 lista de triangulos, 3 tira de lineas, 4 tira de triangulos, 5 abanico. Topologia ESTATICA:
    // con topologia dinamica MoltenVK avisa "Metal does not support disabling primitive restart" en CADA pipeline (medido: 308 avisos en 308 pipelines).
    static const VkPrimitiveTopology TP[6] = {VK_PRIMITIVE_TOPOLOGY_POINT_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_LINE_STRIP, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN};
    ia.topology = TP[k.topoClass < 6 ? k.topoClass : 2];
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = 1; vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.lineWidth = 1.f; rs.depthBiasEnable = VK_TRUE;   // valores dinamicos
    rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_CLOCKWISE;                                                                                                          // dinamicos
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = (VkSampleCountFlagBits)(k.samples ? k.samples : 1);
    bool hasDepth = k.depthFmt != 0; bool hasStencil = k.depthFmt == VK_FORMAT_D24_UNORM_S8_UINT || k.depthFmt == VK_FORMAT_D32_SFLOAT_S8_UINT || k.depthFmt == VK_FORMAT_D16_UNORM_S8_UINT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};   // todo dinamico; maxDepthBounds sin usar
    ds.maxDepthBounds = 1.f;
    VkPipelineColorBlendAttachmentState cba{}; cba.blendEnable = k.blendEnable ? VK_TRUE : VK_FALSE; cba.srcColorBlendFactor = (VkBlendFactor)k.blendSrc; cba.dstColorBlendFactor = (VkBlendFactor)k.blendDst; cba.colorBlendOp = (VkBlendOp)k.blendOp;
    cba.srcAlphaBlendFactor = (VkBlendFactor)k.blendSrcA; cba.dstAlphaBlendFactor = (VkBlendFactor)k.blendDstA; cba.alphaBlendOp = (VkBlendOp)k.blendOpA; cba.colorWriteMask = k.colorMask;
    if (!k.blendEnable) { cba.srcColorBlendFactor = cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; cba.dstColorBlendFactor = cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; cba.colorBlendOp = cba.alphaBlendOp = VK_BLEND_OP_ADD; }
    bool hasColor = k.colorFmt != 0;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = hasColor ? 1 : 0; cb.pAttachments = &cba;
    static const VkDynamicState dyn[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS, VK_DYNAMIC_STATE_BLEND_CONSTANTS, VK_DYNAMIC_STATE_STENCIL_COMPARE_MASK, VK_DYNAMIC_STATE_STENCIL_WRITE_MASK,
        VK_DYNAMIC_STATE_STENCIL_REFERENCE, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE, VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE, VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE,
        VK_DYNAMIC_STATE_DEPTH_COMPARE_OP, VK_DYNAMIC_STATE_STENCIL_TEST_ENABLE, VK_DYNAMIC_STATE_STENCIL_OP};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dy.dynamicStateCount = sizeof dyn / sizeof dyn[0]; dy.pDynamicStates = dyn;
    VkFormat cf = (VkFormat)k.colorFmt; VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = hasColor ? 1 : 0; ri.pColorAttachmentFormats = &cf;
    ri.depthAttachmentFormat = hasDepth ? (VkFormat)k.depthFmt : VK_FORMAT_UNDEFINED; ri.stencilAttachmentFormat = hasStencil ? (VkFormat)k.depthFmt : VK_FORMAT_UNDEFINED;
    // ---- creation feedback (core 1.3): dice si vino de la cache
    VkPipelineCreationFeedback fb{}, sfb[2]{}; VkPipelineCreationFeedbackCreateInfo fci{VK_STRUCTURE_TYPE_PIPELINE_CREATION_FEEDBACK_CREATE_INFO}; fci.pPipelineCreationFeedback = &fb; fci.pipelineStageCreationFeedbackCount = ns; fci.pPipelineStageCreationFeedbacks = sfb;
    ri.pNext = &fci;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO}; gp.pNext = &ri; gp.stageCount = ns; gp.pStages = st; gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia; gp.pViewportState = &vp;
    gp.pRasterizationState = &rs; gp.pMultisampleState = &ms; gp.pDepthStencilState = &ds; gp.pColorBlendState = &cb; gp.pDynamicState = &dy; gp.layout = g.pipeLayout; gp.renderPass = VK_NULL_HANDLE;
    auto t0 = std::chrono::steady_clock::now(); VkPipeline p = VK_NULL_HANDLE; VkResult r = vkCreateGraphicsPipelines(g.dev, s_cache, 1, &gp, nullptr, &p); double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (r != VK_SUCCESS) { V9_LOG("vkCreateGraphicsPipelines -> %d", (int)r); return VK_NULL_HANDLE; }
    s_info.created++; s_info.createMs += ms_; if (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_VALID_BIT) { s_info.feedbackValid++; if (fb.flags & VK_PIPELINE_CREATION_FEEDBACK_APPLICATION_PIPELINE_CACHE_HIT_BIT) s_info.cacheHits++; }
    v9b::S().pipelines_created++; v9b::Add(v9b::C_PIPELINE, 0, 1, "pipeline");
    return p;
}

VkPipeline PipelineGet(const PipelineKey &k, LinkedProgram *prog) {
    if (!s_inited) PipelineInit();           // T00 no llama a PipelineInit: init perezoso
    if (!prog || !prog->vs) return VK_NULL_HANDLE;
    KeyVec kv = Canon(k); auto it = s_pipes.find(kv); if (it != s_pipes.end()) return it->second;
    VkPipeline p = Create(k, prog); if (!p) return VK_NULL_HANDLE;
    s_pipes.emplace(kv, p);
    bool fresh = s_recorded.insert(kv).second;
    if (!fresh && prog->key) { auto it = s_loadedIdx.find(kv); if (it != s_loadedIdx.end() && !s_loadedPk[it->second]) { s_loadedPk[it->second] = prog->key; fresh = true; } }   // linea antigua sin pk: se reescribe con pk
    if (fresh) { s_newLines.push_back(KeyLine(k, prog->key)); if (s_newLines.size() >= 64) FlushKeys(); }   // vuelca cada 64 por si nadie llama a PipelineShutdown
    return p;
}
}  // namespace v9

// ---------------------------------------------------------------------------------------------------- precompilado ("Loading shaders")
// La app/harness lo recorre al arrancar, antes de cargar el mapa: PrewarmCount() abre la cache y dice cuantas claves hay; PrewarmStep(i) crea el pipeline i
// (programa desde v9_shaders.spvc por pk=; VkPipeline desde la VkPipelineCache si ya estaba). Asi el primer arranque compila todo con progreso real y
// los siguientes salen de la cache (sin tirones en partida). PrewarmCold(): true si no habia VkPipelineCache valida (primer arranque / driver nuevo).
namespace v9 { LinkedProgram *ShaderProgramByKey(uint64_t key); }
namespace g9 {
int PrewarmCount() { v9::PipelineInit(); return (int)v9::s_loaded.size(); }
bool PrewarmCold() { v9::PipelineInit(); return v9::s_info.cacheBytesLoaded == 0; }
int PrewarmStep(int i) {   // 1 creado (o ya estaba), 0 sin pk o sin programa en la cache de shaders, -1 fallo de Vulkan
    if (i < 0 || i >= (int)v9::s_loaded.size()) return 0;
    uint64_t pk = v9::s_loadedPk[i]; if (!pk) return 0;
    v9::LinkedProgram *lp = v9::ShaderProgramByKey(pk); if (!lp) return 0;
    return v9::PipelineGet(v9::s_loaded[i], lp) ? 1 : -1;
}
}  // namespace g9
