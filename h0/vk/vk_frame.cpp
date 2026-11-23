// vk_frame.cpp [T00, minimo] -- frames en vuelo, 1 timeline semaphore, command buffers, cola de destruccion diferida, Present, Queries.
// Modelo: F slots. Slot = frameNo % F. Cada slot tiene su VkCommandPool; FrameBegin espera timeline >= lastValue del slot
// (el submit mas reciente que uso ese slot), ejecuta su cola de destruccion y resetea el pool.
#include "vk_internal.h"
#include <string.h>
#include <chrono>

namespace v9 {
namespace {
struct Slot {
    VkCommandPool pool = VK_NULL_HANDLE; std::vector<VkCommandBuffer> cmds; size_t used = 0;
    uint64_t lastValue = 0;                                  // ultimo valor de timeline senalado por un submit de este slot
    std::vector<std::function<void()>> deferred;
};
Slot s_slot[V9_MAX_FRAMES]; int s_F = 0, s_cur = 0; uint64_t s_frameNo = 0, s_next = 0; VkSemaphore s_tl = VK_NULL_HANDLE; bool s_inited = false;
VkCommandBuffer s_cmd = VK_NULL_HANDLE;
VkCommandBuffer s_upCmd = VK_NULL_HANDLE;                    // [Integracion O1] subidas del submit en curso (perezoso), va antes que s_cmd

VkCommandBuffer BeginNewCmd() {
    Slot &S = s_slot[s_cur];
    if (S.used == S.cmds.size()) {
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ai.commandPool = S.pool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
        VkCommandBuffer c; V9_CHECK(vkAllocateCommandBuffers(g.dev, &ai, &c)); S.cmds.push_back(c);
    }
    VkCommandBuffer c = S.cmds[S.used++];
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    V9_CHECK(vkBeginCommandBuffer(c, &bi));
    return c;
}
void OpenCmd() { s_cmd = BeginNewCmd(); }
void BeginFrame() {
    s_cur = (int)(s_frameNo % (uint64_t)s_F); Slot &S = s_slot[s_cur];
    WaitTimeline(S.lastValue);
    for (auto &fn : S.deferred) fn(); S.deferred.clear();
    V9_CHECK(vkResetCommandPool(g.dev, S.pool, 0)); S.used = 0;
    RingBeginFrame(s_cur);
    OpenCmd();
}
uint64_t Submit(const SubmitExtra *x) {
    V9_CHECK(vkEndCommandBuffer(s_cmd));
    VkCommandBufferSubmitInfo cbi[2]{}; uint32_t nc = 0;
    if (s_upCmd) { V9_CHECK(vkEndCommandBuffer(s_upCmd)); cbi[nc++] = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, nullptr, s_upCmd, 0}; s_upCmd = VK_NULL_HANDLE; }
    cbi[nc++] = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, nullptr, s_cmd, 0};
    uint64_t val = ++s_next;
    VkSemaphoreSubmitInfo sig[2]{}; uint32_t ns = 0; VkSemaphoreSubmitInfo wt{};
    sig[ns++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, s_tl, val, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
    if (x && x->signalSem) sig[ns++] = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, x->signalSem, 0, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0};
    VkSubmitInfo2 si{VK_STRUCTURE_TYPE_SUBMIT_INFO_2}; si.commandBufferInfoCount = nc; si.pCommandBufferInfos = cbi; si.signalSemaphoreInfoCount = ns; si.pSignalSemaphoreInfos = sig;
    if (x && x->waitSem) { wt = {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO, nullptr, x->waitSem, 0, x->waitStage ? x->waitStage : VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, 0}; si.waitSemaphoreInfoCount = 1; si.pWaitSemaphoreInfos = &wt; }
    V9_CHECK(vkQueueSubmit2(g.queue, 1, &si, VK_NULL_HANDLE));
    s_slot[s_cur].lastValue = val; return val;
}
}  // namespace

bool FrameInit(int F) {
    s_F = F; s_frameNo = 0; s_next = 0;
    VkSemaphoreTypeCreateInfo tci{VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO}; tci.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE; tci.initialValue = 0;
    VkSemaphoreCreateInfo sci{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, &tci}; V9_CHECK(vkCreateSemaphore(g.dev, &sci, nullptr, &s_tl));
    for (int i = 0; i < F; i++) { VkCommandPoolCreateInfo ci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; ci.queueFamilyIndex = g.qfam; V9_CHECK(vkCreateCommandPool(g.dev, &ci, nullptr, &s_slot[i].pool)); }
    if (!RingInit()) { s_inited = true; FrameShutdown(); return false; }   // [Integracion O1] no dejar pools/timeline sin liberar
    s_inited = true; BeginFrame(); return true;
}
void FrameShutdown() {
    if (!s_inited) return; WaitIdle();
    for (int i = 0; i < s_F; i++) { for (auto &fn : s_slot[i].deferred) fn(); s_slot[i].deferred.clear(); }
    RingShutdown();
    for (int i = 0; i < s_F; i++) { vkDestroyCommandPool(g.dev, s_slot[i].pool, nullptr); s_slot[i] = Slot(); }
    vkDestroySemaphore(g.dev, s_tl, nullptr); s_tl = VK_NULL_HANDLE; s_inited = false; s_cmd = VK_NULL_HANDLE; s_upCmd = VK_NULL_HANDLE;
}
VkCommandBuffer FrameCmd() { return s_cmd; }
VkCommandBuffer FrameUploadCmd() { if (!s_upCmd && s_inited) s_upCmd = BeginNewCmd(); return s_upCmd; }
int FrameSlot() { return s_cur; }
int FrameCount() { return s_F; }
uint64_t FrameNumber() { return s_frameNo; }
uint64_t FrameSubmitPartial(const SubmitExtra *x) { uint64_t v = Submit(x); OpenCmd(); DrawFlushState(); return v; }
bool MemPressure();   // OLA 18: vk_texcache.cpp (presion de memguard)
void FrameEnd() {
    PassFlush();
    PresentSrc src; PresentTarget t; bool present = false;
    if (PassBackbufferForPresent(&src) && WsiAcquire(&t)) { PresentRecord(s_cmd, src, t); present = true; }
    if (present) { SubmitExtra x; x.waitSem = t.acquireSem; x.waitStage = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT; x.signalSem = t.renderDoneSem; Submit(&x); WsiPresent(t); }
    else Submit(nullptr);
    s_frameNo++; v9b::S().frame = s_frameNo;
    // [Integracion O1] T09: ventana MB/s, linea [v9] cada 60 frames, CSV (V9_CSV); aborta solo si abortOnLimit. ANTES de ResetFrameStats.
    { static uint64_t nf; if (++nf % 10 == 0 || v9::MemPressure()) v9::TexCacheTrim(); }   // OLA 18: con presion de memguard, cada frame   // OLA 15A; OLA 16: cada 10 frames (no hace nada si no se leyo el paquete): en el Fold el pico de RSS tras la carga (1458 MB, 888 de fichero) llegaba antes del primer recorte (frame 120)
    v9b::EndFrame(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count());
    g9::ResetFrameStats();
    BeginFrame();
}
void WaitTimeline(uint64_t v) {
    if (!v || !s_tl) return;
    VkSemaphoreWaitInfo wi{VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO}; wi.semaphoreCount = 1; wi.pSemaphores = &s_tl; wi.pValues = &v;
    V9_CHECK(vkWaitSemaphores(g.dev, &wi, UINT64_MAX));
}
uint64_t TimelineDone() { uint64_t v = 0; if (s_tl) vkGetSemaphoreCounterValue(g.dev, s_tl, &v); return v; }
uint64_t LastSubmitValue() { return s_next; }
void WaitFrame(int ago) {
    if (ago <= 0) { WaitTimeline(s_next); return; }
    if ((uint64_t)ago > s_frameNo) return;
    WaitTimeline(s_slot[(s_frameNo - (uint64_t)ago) % (uint64_t)s_F].lastValue);
}
void WaitIdle() { if (g.dev) vkDeviceWaitIdle(g.dev); }
void DeferDestroy(std::function<void()> fn) { if (!s_inited) { fn(); return; } s_slot[s_cur].deferred.push_back(std::move(fn)); }
}  // namespace v9

namespace g9 {
void Present() { v9::FrameEnd(); }
Query *QueryCreate(int type) { Query *q = new Query; q->type = type; return q; }
void QueryIssue(Query *q) { if (!q) return; q->issued = true; q->value = v9::LastSubmitValue() + 1; }   // se completa con el proximo submit
bool QueryDone(Query *q, bool flush) {
    if (!q || !q->issued) return true;
    if (v9::TimelineDone() >= q->value) return true;
    if (flush && v9::LastSubmitValue() < q->value) { v9::PassFlush(); v9::FrameSubmitPartial(); }
    return v9::TimelineDone() >= q->value;
}
void Release(Query *q) { delete q; }
}
