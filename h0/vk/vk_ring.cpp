// vk_ring.cpp [T02] -- anillos por frame en vuelo (subida/staging, UBO de constantes, bloques dinamicos transitorios).
//
// Modelo: cada anillo es UN VkBuffer host-visible+coherente (mapeado persistente) de F sectores (F = FrameCount()). El sector del slot
// actual es un bump allocator: RingBeginFrame(slot) lo reinicia (FrameBegin ya espero el timeline del frame que lo uso por ultima vez).
// Si no cabe en el sector: PassFlush + FrameSubmitPartial + WaitTimeline (la GPU termina TODO lo enviado), se reinicia el sector y
// ring_stalls++. NUNCA crece. RingAlloc_ devuelve false solo si size > tamano del sector (tope por frame).
// Entorno (KB por frame en vuelo, es decir POR SECTOR): V9_UPLOAD_KB (16384), V9_UBO_KB (8192), V9_DYNRING_KB (8192, anillo creado
// de forma perezosa en el primer uso). V9_RING_REPORT=1 imprime las marcas de agua al cerrar.
// AVISO (contrato): tras un stall el sector se reutiliza desde 0; un puntero devuelto ANTES del stall y aun no consumido por un
// comando grabado (p.ej. staging bloqueado con TexLock y sin TexUnlock) queda solapado. Grabad la copia antes de pedir mas memoria.
// upload_bytes (Stats) lo cuenta ESTE modulo para RING_UPLOAD (tamano pedido): T03/T11 no deben sumarlo otra vez.
#include "vk_internal.h"
#include <string.h>

namespace v9 {
void BufPoolShutdown();     // vk_buffer.cpp [T02]: libera el pool de bloques dinamicos y los buffers vivos (tras WaitIdle)
namespace {
struct Ring {
    const char *name = ""; const char *env = ""; uint32_t defKB = 0; VkBufferUsageFlags usage = 0; v9b::Cat cat = v9b::C_RING_UPLOAD; bool lazy = false;
    uint32_t sector = 0, minAlign = 1, off = 0, hi = 0; VkBuffer buf = VK_NULL_HANDLE; VmaAllocation alloc = nullptr; uint8_t *map = nullptr; bool made = false;
};
Ring s_r[3]; int s_F = 0, s_slot = 0; bool s_up = false;

uint32_t EnvKB(const char *n, uint32_t d) { const char *e = getenv(n); if (!e || !*e) return d; long v = atol(e); return v > 0 ? (uint32_t)v : d; }
uint32_t AlignUp(uint32_t x, uint32_t a) { return a <= 1 ? x : (uint32_t)(((uint64_t)x + a - 1) / a * a); }

bool Make(Ring &r) {
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = (VkDeviceSize)r.sector * (VkDeviceSize)s_F; bci.usage = r.usage; bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO; aci.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    aci.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT; aci.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    VmaAllocationInfo ai{}; VkResult rr = vmaCreateBuffer(g.vma, &bci, &aci, &r.buf, &r.alloc, &ai);
    if (rr != VK_SUCCESS) { V9_LOG("anillo %s: no hay memoria host-visible+coherente (%d)", r.name, (int)rr); return false; }
    r.map = (uint8_t *)ai.pMappedData; if (!r.map) { V9_LOG("anillo %s: sin mapeo persistente", r.name); return false; }
    r.made = true; r.off = 0; r.hi = 0; v9b::Add(r.cat, (int64_t)bci.size, 1, r.name);
    V9_LOG("anillo %s: %u KB x %d sectores (alin min %u)", r.name, r.sector / 1024, s_F, r.minAlign); return true;
}
}  // namespace

bool RingInit() {
    s_F = FrameCount(); if (s_F < 1) s_F = 1; s_slot = 0; s_up = true;
    const VkDeviceSize ubo = g.props.limits.minUniformBufferOffsetAlignment;
    s_r[RING_UPLOAD].name = "upload"; s_r[RING_UPLOAD].env = "V9_UPLOAD_KB"; s_r[RING_UPLOAD].defKB = 16384; s_r[RING_UPLOAD].cat = v9b::C_RING_UPLOAD;
    s_r[RING_UPLOAD].usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    s_r[RING_UPLOAD].minAlign = 4;
    s_r[RING_UBO].name = "ubo"; s_r[RING_UBO].env = "V9_UBO_KB"; s_r[RING_UBO].defKB = 8192; s_r[RING_UBO].cat = v9b::C_RING_UBO;
    s_r[RING_UBO].usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT; s_r[RING_UBO].minAlign = (uint32_t)(ubo ? ubo : 256);
    s_r[RING_DYN].name = "dyn"; s_r[RING_DYN].env = "V9_DYNRING_KB"; s_r[RING_DYN].defKB = 8192; s_r[RING_DYN].cat = v9b::C_RING_UPLOAD; s_r[RING_DYN].lazy = true;
    s_r[RING_DYN].usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    s_r[RING_DYN].minAlign = 16;
    for (int k = 0; k < 3; k++) {
        Ring &r = s_r[k]; r.sector = AlignUp(EnvKB(r.env, r.defKB) * 1024u, 256);
        if (!r.lazy && !Make(r)) return false;
    }
    return true;
}

void RingShutdown() {
    if (!s_up) return;
    BufPoolShutdown();
    for (int k = 0; k < 3; k++) {
        Ring &r = s_r[k];
        if (getenv("V9_RING_REPORT") && r.made) V9_LOG("anillo %s: marca de agua %u KB de %u KB por frame", r.name, r.hi / 1024, r.sector / 1024);
        if (r.made) { vmaDestroyBuffer(g.vma, r.buf, r.alloc); v9b::Add(r.cat, -(int64_t)r.sector * s_F, -1, r.name); }
        r = Ring();
    }
    s_up = false;
}

void RingBeginFrame(int slot) {
    s_slot = slot;
    for (int k = 0; k < 3; k++) s_r[k].off = 0;     // el sector del slot esta libre: FrameBegin espero el timeline del frame que lo uso
}

bool RingAlloc_(RingKind k, uint32_t size, uint32_t align, RingAlloc *out) {
    if (!s_up || (int)k < 0 || (int)k > 2 || !out) return false;
    Ring &r = s_r[k];
    if (!r.made && r.lazy && !Make(r)) return false;
    if (!r.made) return false;
    if (align < r.minAlign) align = r.minAlign;
    uint32_t a = AlignUp(r.off, align);
    if ((uint64_t)a + size > r.sector) {
        if (size > r.sector) { V9_LOG("anillo %s: peticion de %u B > sector de %u B", r.name, size, r.sector); return false; }
        if (r.off != 0) {   // stall: la GPU termina todo lo enviado (incluye el submit parcial) y se reutiliza el sector
            PassFlush(); uint64_t v = FrameSubmitPartial(); WaitTimeline(v);
            v9b::S().ring_stalls++; r.off = 0;
        }
        a = 0;
        if (size > r.sector) return false;
    }
    r.off = a + size; if (r.off > r.hi) r.hi = r.off;
    uint32_t base = (uint32_t)s_slot * r.sector;
    out->buffer = r.buf; out->offset = base + a; out->size = size; out->ptr = r.map + base + a;
    if (k == RING_UPLOAD) v9b::S().upload_bytes += size;
    return true;
}
}  // namespace v9
