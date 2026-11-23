// shaderbake.cpp [T05] -- bake + validacion offline de los 6159 shaders SM3 volcados con H0_SHADER_DIR (H2), y prueba de pixel exacta.
//
//   shaderbake bake <dir> [--cache f.spvc] [--dump dir] [--no-pipeline] [--limit N]
//       Para cada shader (.vs/.ps) crea UNA pareja VS/PS compatible (un VS cuyas salidas cubren las entradas del PS; para un VS, un PS cuyas
//       entradas cubre), la traduce y enlaza con vk_shader.cpp (cache en disco f.spvc), pasa spirv-tools (spvValidate, vulkan1.3) al SPIR-V
//       EXACTO que se entrega a vkCreateShaderModule, crea los VkShaderModule y un pipeline de prueba en MoltenVK. Con V9_VALIDATE=1 cuenta
//       los errores de validacion. Imprime el resumen y las estadisticas de cache/tiempo.
//   shaderbake pixel <dir> [--png out.png]
//       VS+PS del marco P4 (pimp_shader_vertcolorsimple_356bf76) dibujando el rectangulo (100,100)-(400,300) en 1280x720: bordes exactos
//       con el medio pixel, y alpha test para cada D3DCMP (y varias referencias).
#include "../../vk_internal.h"
#include "../../vk_shader.h"
#define MOJOSHADER_NO_VERSION_INCLUDE 1
#include "../../../../third_party/mojoshader/mojoshader.h"
#include <spirv-tools/libspirv.h>
#include <dirent.h>
#include <algorithm>
#include <array>
#include <bitset>
#include <chrono>
#include <map>
#include <set>
#include <string>
#include <string.h>
#include <zlib.h>

using namespace v9;
using Clock = std::chrono::steady_clock;
static double Ms(Clock::time_point a, Clock::time_point b) { return std::chrono::duration<double, std::milli>(b - a).count(); }

// ====================================================================================================================== utilidades
static std::vector<uint8_t> ReadFile(const std::string &p) {
    std::vector<uint8_t> v; FILE *f = fopen(p.c_str(), "rb"); if (!f) return v;
    fseek(f, 0, SEEK_END); v.resize(ftell(f)); fseek(f, 0, SEEK_SET); if (fread(v.data(), 1, v.size(), f) != v.size()) v.clear(); fclose(f); return v;
}
struct Sh { std::string name; bool vs; std::vector<DWORD> code; std::bitset<256> io; int colorOuts = 1; std::vector<std::array<int, 3>> inputs; bool parsed = false; };   // io: VS = salidas, PS = entradas
static std::vector<Sh> LoadDir(const std::string &dir) {
    std::vector<std::string> names; DIR *d = opendir(dir.c_str()); if (!d) return {};
    while (dirent *e = readdir(d)) { std::string n = e->d_name; if (n.size() > 3 && (n.substr(n.size() - 3) == ".vs" || n.substr(n.size() - 3) == ".ps")) names.push_back(n); }
    closedir(d); std::sort(names.begin(), names.end());
    std::vector<Sh> out;
    for (auto &n : names) {
        auto b = ReadFile(dir + "/" + n); if (b.size() < 8 || b.size() % 4) continue;
        Sh s; s.name = n; s.vs = n.substr(n.size() - 3) == ".vs"; s.code.resize(b.size() / 4); memcpy(s.code.data(), b.data(), b.size()); out.push_back(std::move(s));
    }
    return out;
}
static void Analyze(Sh &s) {
    const MOJOSHADER_parseData *pd = MOJOSHADER_parse("spirv", "main", (const unsigned char *)s.code.data(), (unsigned)(s.code.size() * 4), nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr);
    if (!pd || pd->error_count > 0 || !pd->output) { if (pd) MOJOSHADER_freeParseData(pd); return; }
    s.parsed = true;
    if (s.vs) {
        for (int i = 0; i < pd->output_count; i++) { int u = pd->outputs[i].usage, x = pd->outputs[i].index; if (u >= 0 && u < 16 && x < 16) s.io.set(u * 16 + x); }
        for (int i = 0; i < pd->attribute_count; i++) s.inputs.push_back({(int)pd->attributes[i].usage, pd->attributes[i].index, atoi(pd->attributes[i].name + 1)});
    } else {
        for (int i = 0; i < pd->attribute_count; i++) { int u = pd->attributes[i].usage, x = pd->attributes[i].index; if (u < 0 || u == MOJOSHADER_USAGE_DEPTH || x >= 16) continue; s.io.set(u * 16 + x); }
        for (int i = 0; i < pd->output_count; i++) if (pd->outputs[i].usage == MOJOSHADER_USAGE_COLOR) s.colorOuts = std::max(s.colorOuts, pd->outputs[i].index + 1);
    }
    MOJOSHADER_freeParseData(pd);
}

// ---------------------------------------------------------------------------------------------------- spirv-val + RelaxedPrecision
struct ValState {
    spv_context ctx = nullptr; uint32_t checked = 0, failed = 0, relaxed = 0; std::string firstErr; std::string curName; const char *dumpDir = nullptr; bool ownIsVs = false;
    bool ownOk = true; bool lastVsOk = true, lastPsOk = true; std::string dumpVs, dumpPs;
};
static bool HasRelaxed(const uint32_t *w, size_t n) {
    for (size_t i = 5; i < n;) { uint32_t wc = w[i] >> 16, op = w[i] & 0xFFFF; if (!wc) break;
        if (op == 71 && wc >= 3 && w[i + 2] == 0) return true;        // OpDecorate .. RelaxedPrecision
        if (op == 72 && wc >= 4 && w[i + 3] == 0) return true;        // OpMemberDecorate
        i += wc; }
    return false;
}
static void Hook(bool isVs, const uint32_t *w, size_t n, void *u) {
    ValState *v = (ValState *)u; v->checked++;
    spv_const_binary_t bin{w, n}; spv_diagnostic diag = nullptr;
    spv_result_t r = spvValidate(v->ctx, &bin, &diag);
    bool ok = r == SPV_SUCCESS;
    if (!ok) { v->failed++; if (v->firstErr.empty()) v->firstErr = v->curName + (isVs ? " [vs] " : " [ps] ") + (diag ? diag->error : "?"); }
    if (diag) spvDiagnosticDestroy(diag);
    if (HasRelaxed(w, n)) v->relaxed++;
    (isVs ? v->lastVsOk : v->lastPsOk) = ok;
    if (v->dumpDir) { std::string p = std::string(v->dumpDir) + "/" + (isVs ? v->dumpVs : v->dumpPs) + ".spv"; /* un fichero por shader; si se enlaza con otra pareja gana el ultimo */ FILE *f = fopen(p.c_str(), "wb"); if (f) { fwrite(w, 4, n, f); fclose(f); } }
}

// ---------------------------------------------------------------------------------------------------- pipeline de prueba
static VkPipeline MakePipeline(const LinkedProgram *lp, int colorOuts, bool withVertexInput = true, float *outMs = nullptr) {
    VkPipelineShaderStageCreateInfo st[2]{}; st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}; st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = lp->vs; st[0].pName = "main";
    st[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}; st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = lp->ps; st[1].pName = "main";
    int n = ShaderVsInputCount(lp); std::vector<VkVertexInputAttributeDescription> at;
    for (int i = 0; i < n; i++) { int u, x, l; ShaderVsInput(lp, i, &u, &x, &l); VkVertexInputAttributeDescription a{}; a.location = l; a.binding = 0; a.format = VK_FORMAT_R32G32B32A32_SFLOAT; a.offset = 16 * i; at.push_back(a); }
    VkVertexInputBindingDescription bd{0, (uint32_t)(16 * std::max(1, n)), VK_VERTEX_INPUT_RATE_VERTEX};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd; vi.vertexAttributeDescriptionCount = (uint32_t)at.size(); vi.pVertexAttributeDescriptions = at.data();
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_CLOCKWISE; rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState ba[8]{}; for (auto &b : ba) b.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = (uint32_t)std::min(colorOuts, 8); cb.pAttachments = ba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dy.dynamicStateCount = 2; dy.pDynamicStates = dyn;
    VkFormat cf[8]; for (auto &f : cf) f = g.colorFmt;
    VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = cb.attachmentCount; ri.pColorAttachmentFormats = cf; ri.depthAttachmentFormat = g.depthFmt; ri.stencilAttachmentFormat = g.depthFmt;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO}; gi.pNext = &ri; gi.stageCount = 2; gi.pStages = st; gi.pVertexInputState = &vi; gi.pInputAssemblyState = &ia; gi.pViewportState = &vp;
    gi.pRasterizationState = &rs; gi.pMultisampleState = &ms; gi.pDepthStencilState = &ds; gi.pColorBlendState = &cb; gi.pDynamicState = &dy; gi.layout = g.pipeLayout;
    auto t0 = Clock::now(); VkPipeline p = VK_NULL_HANDLE; VkResult r = vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &p);
    if (outMs) *outMs = (float)Ms(t0, Clock::now());
    return r == VK_SUCCESS ? p : VK_NULL_HANDLE;
}

// ====================================================================================================================== modo bake
static int Bake(int argc, char **argv) {
    std::string dir = argv[0], cache = "shaderbake.spvc"; const char *dump = nullptr; bool pipes = true; size_t limit = ~(size_t)0;
    for (int i = 1; i < argc; i++) { std::string a = argv[i]; if (a == "--cache" && i + 1 < argc) cache = argv[++i]; else if (a == "--dump" && i + 1 < argc) dump = argv[++i]; else if (a == "--no-pipeline") pipes = false; else if (a == "--limit" && i + 1 < argc) limit = atoll(argv[++i]); }
    auto t0 = Clock::now(); std::vector<Sh> all = LoadDir(dir);
    if (all.empty()) { fprintf(stderr, "no hay .vs/.ps en %s\n", dir.c_str()); return 2; }
    size_t nvs = 0, nps = 0; for (auto &s : all) (s.vs ? nvs : nps)++;
    int parseFail = 0; for (auto &s : all) { Analyze(s); if (!s.parsed) parseFail++; }
    printf("[bake] %zu shaders (%zu vs, %zu ps) leidos y analizados en %.0f ms; fallos de MojoShader parse: %d\n", all.size(), nvs, nps, Ms(t0, Clock::now()), parseFail);

    g9::InitDesc d; d.w = 64; d.h = 64; d.wsi = g9::WSI_NONE;
    if (!g9::InitEx(d)) { fprintf(stderr, "InitEx fallo\n"); return 2; }
    printf("[bake] %s\n", g9::Info());
    ShaderCacheSetPath(cache.c_str()); ShaderStatsReset();
    ValState vs_; vs_.ctx = spvContextCreate(SPV_ENV_VULKAN_1_3); vs_.dumpDir = dump; ShaderSetSpirvHook(Hook, &vs_);

    // ---- bytecode minimo de respaldo: ps_2_0 mov oC0,c0 (para VS sin PS cubierto)
    static const DWORD kMinPs[] = {0xFFFF0200, 0x02000001, 0x800F0800, 0xA0E40000, 0x0000FFFF};
    Sh minPs; minPs.name = "<min.ps>"; minPs.vs = false; minPs.code.assign(kMinPs, kMinPs + 5); Analyze(minPs);

    std::vector<g9::Shader *> objs(all.size()); for (size_t i = 0; i < all.size(); i++) objs[i] = g9::ShaderCreate(all[i].vs, all[i].code.data(), (unsigned)all[i].code.size());
    g9::Shader *minPsObj = g9::ShaderCreate(false, kMinPs, 5);
    std::vector<size_t> vsIdx, psIdx; for (size_t i = 0; i < all.size(); i++) (all[i].vs ? vsIdx : psIdx).push_back(i);

    size_t done = 0, linkFail = 0, pipeOk = 0, pipeFail = 0, uncoveredVs = 0, uncoveredPs = 0, ownValOk = 0; double pipeMs = 0, pipeMax = 0; uint32_t errs0 = DevValidationErrors(); std::string firstPipeFail;
    auto tLoop = Clock::now();
    for (size_t i = 0; i < all.size() && done < limit; i++) {
        Sh &s = all[i]; if (!s.parsed) { linkFail++; done++; continue; }
        size_t pj = (size_t)-1; bool covered = false;
        if (s.vs) {   // pareja: PS con entradas cubiertas por las salidas del VS (el de menos entradas mas parecido: primero que cubra)
            for (size_t j : psIdx) if (all[j].parsed && (all[j].io & ~s.io).none()) { pj = j; covered = true; break; }
            if (!covered) uncoveredVs++;
        } else {      // pareja: VS que cubre las entradas del PS con las menos salidas sobrantes
            size_t best = 0;
            for (size_t j : vsIdx) if (all[j].parsed && (s.io & ~all[j].io).none()) { size_t c = all[j].io.count(); if (!covered || c < best) { best = c; pj = j; covered = true; } }
            if (!covered) { uncoveredPs++; size_t m = 0; for (size_t j : vsIdx) if (all[j].parsed && all[j].io.count() >= m) { m = all[j].io.count(); pj = j; } }
        }
        g9::Shader *V = s.vs ? objs[i] : (pj != (size_t)-1 ? objs[pj] : nullptr), *P = s.vs ? (covered ? objs[pj] : minPsObj) : objs[i];
        const Sh &vsS = s.vs ? s : all[pj]; const Sh &psS = s.vs ? (covered ? all[pj] : minPs) : s;
        if (!V) { linkFail++; done++; continue; }
        g9::Decl dc; for (size_t k = 0; k < vsS.inputs.size(); k++) { D3DVERTEXELEMENT9 e{}; e.Stream = 0; e.Offset = (WORD)(16 * k); e.Type = D3DDECLTYPE_FLOAT4; e.Usage = (BYTE)vsS.inputs[k][0]; e.UsageIndex = (BYTE)vsS.inputs[k][1]; dc.el.push_back(e); }
        D3DVERTEXELEMENT9 endE = D3DDECL_END(); dc.el.push_back(endE);
        vs_.curName = s.name; vs_.ownIsVs = s.vs; vs_.dumpVs = (s.vs ? s : all[pj]).name; vs_.dumpPs = (s.vs ? (covered ? all[pj].name : std::string("_min.ps")) : s.name); vs_.lastVsOk = vs_.lastPsOk = true;
        LinkedProgram *lp = ShaderGetProgram(V, P, &dc);
        if (!lp) { linkFail++; done++; if (firstPipeFail.empty()) firstPipeFail = "link: " + s.name; continue; }
        if (s.vs ? vs_.lastVsOk : vs_.lastPsOk) ownValOk++;
        if (pipes) {
            float ms = 0; VkPipeline pl = MakePipeline(lp, psS.colorOuts, true, &ms); pipeMs += ms; pipeMax = std::max(pipeMax, (double)ms);
            if (pl) { pipeOk++; vkDestroyPipeline(g.dev, pl, nullptr); } else { pipeFail++; if (firstPipeFail.empty()) firstPipeFail = "pipeline: " + s.name; }
        }
        done++;
        if (done % 1000 == 0) { printf("[bake]   %zu/%zu  (%.1f s)\n", done, all.size(), Ms(tLoop, Clock::now()) / 1000); fflush(stdout); }
    }
    ShaderCacheStats st = ShaderStats();
    uint32_t valErrs = DevValidationErrors() - errs0;
    printf("\n==== RESUMEN bake ====\n");
    printf("shaders procesados            : %zu / %zu\n", done, all.size());
    printf("MojoShader parse fallidos      : %d\n", parseFail);
    printf("parejas sin cobertura (VS|PS)  : %zu | %zu (se usa el PS minimo / el VS con mas salidas)\n", uncoveredVs, uncoveredPs);
    printf("enlace/modulo fallidos         : %zu\n", linkFail);
    printf("spirv-val (vulkan1.3) modulos  : %u comprobados, %u fallidos; shaders propios validos: %zu / %zu\n", vs_.checked, vs_.failed, ownValOk, done);
    if (!vs_.firstErr.empty()) printf("  primer error spirv-val: %s\n", vs_.firstErr.c_str());
    printf("modulos con RelaxedPrecision   : %u (debe ser 0)\n", vs_.relaxed);
    if (pipes) printf("pipelines de prueba            : %zu ok, %zu fallidos (media %.1f ms, max %.0f ms, total %.1f s)\n", pipeOk, pipeFail, pipeMs / std::max<size_t>(1, pipeOk + pipeFail), pipeMax, pipeMs / 1000);
    if (!firstPipeFail.empty()) printf("  primer fallo: %s\n", firstPipeFail.c_str());
    printf("errores de validacion Vulkan   : %u\n", valErrs);
    printf("cache: enlaces=%u memHits=%u diskHits=%u traducciones=%u fallos=%u  traduccion=%.1f ms  modulos=%.1f ms  registros_en_fichero=%u\n",
           st.links, st.memHits, st.diskHits, st.translations, st.failures, st.translateUs / 1000.0, st.moduleUs / 1000.0, st.cacheRecords);
    double hit = st.links ? 100.0 * (st.memHits + st.diskHits) / st.links : 0;
    printf("acierto de cache               : %.2f %% (%u/%u)\n", hit, st.memHits + st.diskHits, st.links);
    printf("tiempo total del bucle         : %.1f s\n", Ms(tLoop, Clock::now()) / 1000);

    ShaderSetSpirvHook(nullptr, nullptr); for (auto *o : objs) g9::Release(o); g9::Release(minPsObj);
    ShaderShutdown(); spvContextDestroy(vs_.ctx);
    uint32_t endErrs = DevValidationErrors() - errs0;
    g9::Shutdown();
    printf("errores de validacion tras destruir (fugas incluidas): %u\n", endErrs);
    bool ok = done == all.size() && parseFail == 0 && linkFail == 0 && vs_.failed == 0 && vs_.relaxed == 0 && ownValOk == done && (!pipes || pipeFail == 0) && endErrs == 0;
    printf("%s\n", ok ? "BAKE OK" : "BAKE CON FALLOS");
    return ok ? 0 : 1;
}

// ====================================================================================================================== modo pixel
static uint32_t crc_(const uint8_t *p, size_t n, uint32_t c = 0) { return (uint32_t)crc32(c, p, (uInt)n); }
static void put32(std::vector<uint8_t> &o, uint32_t v) { for (int i = 3; i >= 0; i--) o.push_back((v >> (8 * i)) & 255); }
static void chunk(std::vector<uint8_t> &o, const char *t, const std::vector<uint8_t> &d) { put32(o, (uint32_t)d.size()); std::vector<uint8_t> td(t, t + 4); td.insert(td.end(), d.begin(), d.end()); o.insert(o.end(), td.begin(), td.end()); put32(o, crc_(td.data(), td.size())); }
static bool WritePNG(const char *path, const uint8_t *rgba, int w, int h) {
    std::vector<uint8_t> raw; for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba + (size_t)y * w * 4, rgba + (size_t)(y + 1) * w * 4); }
    uLongf cl = compressBound((uLong)raw.size()); std::vector<uint8_t> comp(cl); if (compress2(comp.data(), &cl, raw.data(), (uLong)raw.size(), 6) != Z_OK) return false; comp.resize(cl);
    std::vector<uint8_t> o = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, ih; put32(ih, w); put32(ih, h); ih.insert(ih.end(), {8, 6, 0, 0, 0});
    chunk(o, "IHDR", ih); chunk(o, "IDAT", comp); chunk(o, "IEND", {}); FILE *f = fopen(path, "wb"); if (!f) return false; fwrite(o.data(), 1, o.size(), f); fclose(f); return true;
}

struct Gpu {
    VkCommandPool pool = VK_NULL_HANDLE; VkCommandBuffer cmd = VK_NULL_HANDLE; VkFence fence = VK_NULL_HANDLE;
    void Init() { VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; pi.queueFamilyIndex = g.qfam; pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT; V9_CHECK(vkCreateCommandPool(g.dev, &pi, nullptr, &pool));
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ai.commandPool = pool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1; V9_CHECK(vkAllocateCommandBuffers(g.dev, &ai, &cmd));
        VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; V9_CHECK(vkCreateFence(g.dev, &fi, nullptr, &fence)); }
    void Begin() { vkResetCommandBuffer(cmd, 0); VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; V9_CHECK(vkBeginCommandBuffer(cmd, &bi)); }
    void SubmitWait() { V9_CHECK(vkEndCommandBuffer(cmd)); VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cmd; vkResetFences(g.dev, 1, &fence); V9_CHECK(vkQueueSubmit(g.queue, 1, &si, fence)); V9_CHECK(vkWaitForFences(g.dev, 1, &fence, VK_TRUE, ~0ull)); }
    void Done() { vkDestroyFence(g.dev, fence, nullptr); vkDestroyCommandPool(g.dev, pool, nullptr); }
};
static void Bar(VkCommandBuffer c, VkImage img, VkImageLayout a, VkImageLayout b, VkPipelineStageFlags2 s0, VkAccessFlags2 a0, VkPipelineStageFlags2 s1, VkAccessFlags2 a1) {
    VkImageMemoryBarrier2 m{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2}; m.srcStageMask = s0; m.srcAccessMask = a0; m.dstStageMask = s1; m.dstAccessMask = a1; m.oldLayout = a; m.newLayout = b;
    m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; m.image = img; m.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkDependencyInfo di{VK_STRUCTURE_TYPE_DEPENDENCY_INFO}; di.imageMemoryBarrierCount = 1; di.pImageMemoryBarriers = &m; vkCmdPipelineBarrier2(c, &di);
}
struct Buf { VkBuffer b = VK_NULL_HANDLE; VmaAllocation a = nullptr; void *p = nullptr; };
static Buf MkBuf(size_t size, VkBufferUsageFlags u) {
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size; bi.usage = u; VmaAllocationCreateInfo ai{}; ai.usage = VMA_MEMORY_USAGE_AUTO; ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    Buf r; VmaAllocationInfo inf; V9_CHECK(vmaCreateBuffer(g.vma, &bi, &ai, &r.b, &r.a, &inf)); r.p = inf.pMappedData; return r;
}

static int Pixel(int argc, char **argv) {
    std::string dir = argv[0]; const char *png = nullptr; for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--png") && i + 1 < argc) png = argv[++i];
    const int W = 1280, H = 720; int fails = 0;
    #define CHECK(c, ...) do { bool _ok = (c); printf("%s ", _ok ? "OK   " : "FALLA"); printf(__VA_ARGS__); printf("\n"); if (!_ok) fails++; } while (0)
    auto vsb = ReadFile(dir + "/pimp_shader_vertcolorsimple_356bf76.hlsl.vs"), psb = ReadFile(dir + "/pimp_shader_vertcolorsimple_356bf76.hlsl.ps");
    if (vsb.empty() || psb.empty()) { fprintf(stderr, "faltan los shaders del marco P4 en %s\n", dir.c_str()); return 2; }
    g9::InitDesc d; d.w = W; d.h = H; d.wsi = g9::WSI_NONE; if (!g9::InitEx(d)) { fprintf(stderr, "InitEx fallo\n"); return 2; }
    printf("[pixel] %s\n", g9::Info()); uint32_t errs0 = DevValidationErrors();
    ShaderCacheSetPath("off");
    g9::Shader *V = g9::ShaderCreate(true, (const DWORD *)vsb.data(), (unsigned)(vsb.size() / 4)), *P = g9::ShaderCreate(false, (const DWORD *)psb.data(), (unsigned)(psb.size() / 4));
    // decl del marco P4 (decl#39: 3 elementos, stride 32): POSITION float4 @0, COLOR @16 (aqui RGBA8 en orden de bytes R,G,B,A), TEXCOORD0 float2 @20
    g9::Decl dc; auto E = [&](WORD off, BYTE type, BYTE usage) { D3DVERTEXELEMENT9 e{}; e.Offset = off; e.Type = type; e.Usage = usage; dc.el.push_back(e); };
    E(0, D3DDECLTYPE_FLOAT4, D3DDECLUSAGE_POSITION); E(16, D3DDECLTYPE_D3DCOLOR, D3DDECLUSAGE_COLOR); E(20, D3DDECLTYPE_FLOAT2, D3DDECLUSAGE_TEXCOORD); D3DVERTEXELEMENT9 en = D3DDECL_END(); dc.el.push_back(en);
    LinkedProgram *lp = ShaderGetProgram(V, P, &dc);
    CHECK(lp != nullptr, "VS+PS del marco P4 enlazados y modulos creados");
    if (!lp) return 1;
    printf("       entradas VS (usage,index -> location):"); for (int i = 0, u, x, l; ShaderVsInput(lp, i, &u, &x, &l); i++) printf(" (%d,%d)->%d", u, x, l); printf("\n");
    printf("       VS constantes F/I/B max = %u/%u/%u, PS samplers mask=0x%x dim0=%d\n", lp->vsConstMax[0], lp->vsConstMax[1], lp->vsConstMax[2], lp->psSamplerMask, lp->psSamplerDim[0]);
    // pipeline: vertex input propio (3 atributos segun las locations reales)
    VkVertexInputAttributeDescription at[3]; int nat = 0;
    struct { int u, x; VkFormat f; uint32_t off; } want[3] = {{D3DDECLUSAGE_POSITION, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 0}, {D3DDECLUSAGE_COLOR, 0, VK_FORMAT_R8G8B8A8_UNORM, 16}, {D3DDECLUSAGE_TEXCOORD, 0, VK_FORMAT_R32G32_SFLOAT, 20}};
    for (auto &w : want) { int l = ShaderVsInputLocation(lp, w.u, w.x); if (l >= 0) { at[nat++] = {(uint32_t)l, 0, w.f, w.off}; } }
    CHECK(nat == 3, "las 3 entradas del VS tienen location (nat=%d)", nat);
    VkPipelineShaderStageCreateInfo st[2]{}; st[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}; st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = lp->vs; st[0].pName = "main"; st[1] = st[0]; st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = lp->ps;
    VkVertexInputBindingDescription bd{0, 32, VK_VERTEX_INPUT_RATE_VERTEX};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; vi.vertexBindingDescriptionCount = 1; vi.pVertexBindingDescriptions = &bd; vi.vertexAttributeDescriptionCount = nat; vi.pVertexAttributeDescriptions = at;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO}; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; rs.cullMode = VK_CULL_MODE_NONE; rs.frontFace = VK_FRONT_FACE_CLOCKWISE; rs.lineWidth = 1.f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO}; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ba{}; ba.colorWriteMask = 0xF; VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; cb.attachmentCount = 1; cb.pAttachments = &ba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}; VkPipelineDynamicStateCreateInfo dy{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; dy.dynamicStateCount = 2; dy.pDynamicStates = dyn;
    VkFormat cf = g.colorFmt; VkPipelineRenderingCreateInfo ri{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf;
    VkGraphicsPipelineCreateInfo gi{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO}; gi.pNext = &ri; gi.stageCount = 2; gi.pStages = st; gi.pVertexInputState = &vi; gi.pInputAssemblyState = &ia; gi.pViewportState = &vp; gi.pRasterizationState = &rs;
    gi.pMultisampleState = &ms; gi.pColorBlendState = &cb; gi.pDynamicState = &dy; gi.layout = g.pipeLayout; VkPipeline pipe; V9_CHECK(vkCreateGraphicsPipelines(g.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &pipe));

    // recursos: rt, readback, vb (6 vertices), ubo VS, textura blanca 1x1
    Gpu gpu; gpu.Init();
    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ici.imageType = VK_IMAGE_TYPE_2D; ici.format = g.colorFmt; ici.extent = {W, H, 1}; ici.mipLevels = ici.arrayLayers = 1; ici.samples = VK_SAMPLE_COUNT_1_BIT; ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT; VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE; VkImage rt; VmaAllocation rta; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &rt, &rta, nullptr));
    VkImageViewCreateInfo vci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vci.image = rt; vci.viewType = VK_IMAGE_VIEW_TYPE_2D; vci.format = g.colorFmt; vci.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}; VkImageView rtv; V9_CHECK(vkCreateImageView(g.dev, &vci, nullptr, &rtv));
    Buf rb = MkBuf((size_t)W * H * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT), vb = MkBuf(6 * 32, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT), ub = MkBuf(V9_VS_UBO_BYTES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT), stg = MkBuf(4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT);
    ici.extent = {1, 1, 1}; ici.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; ici.format = VK_FORMAT_R8G8B8A8_UNORM; VkImage wt; VmaAllocation wta; V9_CHECK(vmaCreateImage(g.vma, &ici, &aci, &wt, &wta, nullptr));
    vci.image = wt; vci.format = VK_FORMAT_R8G8B8A8_UNORM; VkImageView wtv; V9_CHECK(vkCreateImageView(g.dev, &vci, nullptr, &wtv));
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; sci.magFilter = sci.minFilter = VK_FILTER_NEAREST; sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; VkSampler smp; V9_CHECK(vkCreateSampler(g.dev, &sci, nullptr, &smp));
    memset(stg.p, 255, 4);
    gpu.Begin(); Bar(gpu.cmd, wt, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    VkBufferImageCopy bc{}; bc.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; bc.imageExtent = {1, 1, 1}; vkCmdCopyBufferToImage(gpu.cmd, stg.b, wt, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bc);
    Bar(gpu.cmd, wt, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT); gpu.SubmitWait();

    // constantes del VS (como el marco P4, indexadas por registro): c0..c3 = proyeccion 2D con el desplazamiento de -0.5 px del motor ya horneado (c0.w = -1 - 1/1280);
    // c4..c7 = identidad (modelo)
    float *c = (float *)ub.p; memset(c, 0, V9_VS_UBO_BYTES);
    c[0 * 4 + 0] = 2.f / W; c[0 * 4 + 3] = -1.f - 1.f / W;          // x' = 2x/W - 1 - 0.5px
    c[1 * 4 + 1] = 2.f / H; c[1 * 4 + 3] = -1.f - 1.f / H;          // y' = 2y/H - 1 - 0.5px (viewport sin invertir: y abajo)
    c[2 * 4 + 3] = 0.5f; c[3 * 4 + 3] = 1.f; c[4 * 4 + 0] = c[5 * 4 + 1] = c[6 * 4 + 2] = c[7 * 4 + 3] = 1.f;
    auto Verts = [&](uint8_t alpha) { float *v = (float *)vb.p; float x0 = 100, y0 = 100, x1 = 400, y1 = 300; float q[6][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y0}, {x1, y1}, {x0, y1}};
        for (int i = 0; i < 6; i++) { float *p = v + i * 8; p[0] = q[i][0]; p[1] = q[i][1]; p[2] = 0; p[3] = 1; uint8_t *col = (uint8_t *)(p + 4); col[0] = 255; col[1] = 0; col[2] = 0; col[3] = alpha; p[5] = 0; p[6] = 0; p[7] = 0; } };

    struct Result { long red = 0, black = 0, other = 0; int minX = 1 << 30, maxX = -1, minY = 1 << 30, maxY = -1; std::vector<uint8_t> img; };
    auto Render = [&](float hx, float hy, uint32_t func, float ref, uint8_t alpha) {
        Verts(alpha); gpu.Begin();
        Bar(gpu.cmd, rt, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT);
        VkRenderingAttachmentInfo ca{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO}; ca.imageView = rtv; ca.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; ca.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; ca.storeOp = VK_ATTACHMENT_STORE_OP_STORE; ca.clearValue.color = {{0.f, 0.f, 0.f, 1.f}};
        VkRenderingInfo rin{VK_STRUCTURE_TYPE_RENDERING_INFO}; rin.renderArea = {{0, 0}, {W, H}}; rin.layerCount = 1; rin.colorAttachmentCount = 1; rin.pColorAttachments = &ca; vkCmdBeginRendering(gpu.cmd, &rin);
        vkCmdBindPipeline(gpu.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe); VkViewport vpt{0, 0, (float)W, (float)H, 0, 1}; VkRect2D sc{{0, 0}, {W, H}}; vkCmdSetViewport(gpu.cmd, 0, 1, &vpt); vkCmdSetScissor(gpu.cmd, 0, 1, &sc);
        VkDescriptorBufferInfo dbi{ub.b, 0, V9_VS_UBO_BYTES}; VkDescriptorImageInfo dii{smp, wtv, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w[2]{}; w[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w[0].dstBinding = V9_B_VS_UBO; w[0].descriptorCount = 1; w[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; w[0].pBufferInfo = &dbi;
        w[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}; w[1].dstBinding = V9_B_PS_SAMPLER0; w[1].descriptorCount = 1; w[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w[1].pImageInfo = &dii;
        vkCmdPushDescriptorSetKHR(gpu.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, g.pipeLayout, 0, 2, w);
        V9PushConsts pc{}; pc.halfPx[0] = hx; pc.halfPx[1] = hy; pc.alphaFunc = func; pc.alphaRef = ref; vkCmdPushConstants(gpu.cmd, g.pipeLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        VkDeviceSize off = 0; vkCmdBindVertexBuffers(gpu.cmd, 0, 1, &vb.b, &off); vkCmdDraw(gpu.cmd, 6, 1, 0, 0); vkCmdEndRendering(gpu.cmd);
        Bar(gpu.cmd, rt, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        VkBufferImageCopy cp{}; cp.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; cp.imageExtent = {W, H, 1}; vkCmdCopyImageToBuffer(gpu.cmd, rt, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, rb.b, 1, &cp); gpu.SubmitWait();
        // B8G8R8A8 -> RGBA
        Result r; r.img.resize((size_t)W * H * 4); const uint8_t *s = (const uint8_t *)rb.p;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t *q = s + ((size_t)y * W + x) * 4; uint8_t *o = &r.img[((size_t)y * W + x) * 4]; o[0] = q[2]; o[1] = q[1]; o[2] = q[0]; o[3] = q[3];
            if (o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 255) { r.red++; r.minX = std::min(r.minX, x); r.maxX = std::max(r.maxX, x); r.minY = std::min(r.minY, y); r.maxY = std::max(r.maxY, y); }
            else if (o[0] == 0 && o[1] == 0 && o[2] == 0 && o[3] == 255) r.black++; else r.other++; }
        return r; };

    // ---- 1. medio pixel
    Result a = Render(1.f / W, 1.f / H, 8 /*ALWAYS*/, 0.f, 255);
    CHECK(a.red == 300L * 200 && a.other == 0, "medio pixel ON: %ld px rojos (esperado 60000), %ld otros", a.red, a.other);
    CHECK(a.minX == 100 && a.maxX == 399 && a.minY == 100 && a.maxY == 299, "medio pixel ON: bordes exactos x[%d..%d] y[%d..%d] (esperado x[100..399] y[100..299], +-0 px)", a.minX, a.maxX, a.minY, a.maxY);
    // control: sin la correccion el rect se desplaza (el -0.5 px horneado por el motor no se compensa)
    Result b = Render(0.f, 0.f, 8, 0.f, 255);
    CHECK(!(b.minX == 100 && b.maxX == 399 && b.minY == 100 && b.maxY == 299), "control sin medio pixel: bordes x[%d..%d] y[%d..%d] (deben DIFERIR de los exactos; demuestra que la correccion actua)", b.minX, b.maxX, b.minY, b.maxY);
    if (png) { WritePNG(png, a.img.data(), W, H); printf("       PNG: %s\n", png); }
    // ---- 2. alpha test: cada D3DCMP x refs {127,128,129} con alfa de vertice 128
    static const char *fn[9] = {"", "NEVER", "LESS", "EQUAL", "LESSEQUAL", "GREATER", "NOTEQUAL", "GREATEREQUAL", "ALWAYS"};
    int alphaFails = 0, cases = 0;
    for (uint32_t f = 1; f <= 8; f++) for (int ref : {127, 128, 129}) {
        int av = 128; bool pass = f == 1 ? false : f == 2 ? av < ref : f == 3 ? av == ref : f == 4 ? av <= ref : f == 5 ? av > ref : f == 6 ? av != ref : f == 7 ? av >= ref : true;
        Result r = Render(1.f / W, 1.f / H, f, ref / 255.f, (uint8_t)av);
        bool ok;
        if (pass) ok = r.red == 0 && r.other == 60000 && r.minX == 1 << 30;   // alfa 128 sobre el fondo: el PS escribe (255,0,0,128) -> contado como "otros" (sin blend)
        else ok = r.red == 0 && r.other == 0 && r.black == (long)W * H;
        // el PS escribe alfa=128: pasa => 60000 pixeles (255,0,0,128) exactos; falla => ninguno
        if (pass) { long exact = 0; int mnx = 1 << 30, mxx = -1, mny = 1 << 30, mxy = -1; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t *o = &r.img[((size_t)y * W + x) * 4]; if (o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 128) { exact++; mnx = std::min(mnx, x); mxx = std::max(mxx, x); mny = std::min(mny, y); mxy = std::max(mxy, y); } }
            ok = exact == 60000 && mnx == 100 && mxx == 399 && mny == 100 && mxy == 299; }
        cases++; if (!ok) { alphaFails++; printf("FALLA alpha %-12s ref=%d: esperado %s\n", fn[f], ref, pass ? "pasa (60000 px, bordes exactos)" : "descartado (0 px)"); }
    }
    CHECK(alphaFails == 0, "alpha test: %d/%d casos (8 D3DCMP x refs 127/128/129, alfa de vertice 128) exactos", cases - alphaFails, cases);
    // ---- 3. 6 funciones sin alpha: ALWAYS con alfa 0 no descarta
    Result z = Render(1.f / W, 1.f / H, 8, 1.f, 0);
    long ex0 = 0; for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const uint8_t *o = &z.img[((size_t)y * W + x) * 4]; if (o[0] == 255 && o[1] == 0 && o[2] == 0 && o[3] == 0) ex0++; }
    CHECK(ex0 == 60000, "ALWAYS (8) no descarta aunque alfa=0 y ref=1: %ld px", ex0);

    gpu.Done(); vkDestroySampler(g.dev, smp, nullptr); vkDestroyImageView(g.dev, wtv, nullptr); vkDestroyImageView(g.dev, rtv, nullptr); vmaDestroyImage(g.vma, wt, wta); vmaDestroyImage(g.vma, rt, rta);
    for (Buf *bb : {&rb, &vb, &ub, &stg}) vmaDestroyBuffer(g.vma, bb->b, bb->a);
    vkDestroyPipeline(g.dev, pipe, nullptr); g9::Release(V); g9::Release(P); ShaderShutdown();
    uint32_t verr = DevValidationErrors() - errs0; CHECK(verr == 0, "errores de validacion Vulkan: %u", verr);
    g9::Shutdown();
    printf("%s (%d fallos)\n", fails ? "PIXEL FALLA" : "PIXEL OK", fails);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc >= 3 && !strcmp(argv[1], "bake")) return Bake(argc - 2, argv + 2);
    if (argc >= 3 && !strcmp(argv[1], "pixel")) return Pixel(argc - 2, argv + 2);
    fprintf(stderr, "uso: shaderbake bake <dir> [--cache f] [--dump dir] [--no-pipeline] [--limit N]\n     shaderbake pixel <dir> [--png out.png]\n"); return 2;
}
