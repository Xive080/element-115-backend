// vk_buffer.cpp [T02] -- VB/IB estaticos y dinamicos (pool con renombrado), Lock/Unlock. Ver DISENO_BACKEND.md §2.3.
//
// Estaticos: un VkBuffer VMA host-visible+coherente (prefiere DEVICE_LOCAL), mapeado persistente; Lock = puntero mapeado.
//   Lock sin NOOVERWRITE/READONLY (incluso el primero, p.ej. buffer creado con datos y ya dibujado): SOLO si el buffer esta en vuelo (BufMarkUsed lo marco con el valor del
//   submit que lo usara y TimelineDone() < marca) se renombra (buffer nuevo, copia salvo DISCARD, destruccion diferida) y se cuenta
//   static_relock_inflight. Si nunca se uso o su submit ya termino, se escribe en sitio. [T02b] Contrato: vk_draw (T11) DEBE llamar a
//   BufMarkUsed por cada VB/IB ligado; sin esa llamada el buffer se considera no usado (y el relock escribiria sobre uno en vuelo).
// Dinamicos: cada Buf apunta a un Bloque de un pool por tamano (len redondeado a 256 B), cada bloque es un VkBuffer propio.
//   NOOVERWRITE: respaldo actual. DISCARD: otro bloque; el viejo se retira con done = LastSubmitValue()+1 (el submit que contiene
//   los draws ya grabados) y vuelve al pool cuando TimelineDone() >= done. Sin flags tras un Unlock: como DISCARD + copia de todo
//   el buffer (sync_locks++) SOLO si el buffer esta en vuelo; si no, se escribe en sitio (sin renombrar, sin contar). Tope V9_DYN_MAX_MB (64): si no cabe, se espera al bloque retirado mas antiguo (ring_stalls++), nunca
//   se crece sin tope salvo que todos los bloques esten vivos en Bufs (entonces se avisa y se asigna).
// Contadores: dyn_bytes_written (bytes de locks de escritura en dinamicos, contados en BufUnlock), readonly_locks, sync_locks,
//   static_relock_inflight, ring_stalls; categorias C_DYN_POOL / C_BUF_STATIC.
// BufDirty: sin copia CPU no hay nada que re-subir (memoria mapeada coherente): solo es un flush de rango (no-op en coherente).
#include "vk_internal.h"
#include <string.h>
#include <unordered_set>

namespace v9 {
namespace {
struct Block { VkBuffer buf = VK_NULL_HANDLE; VmaAllocation alloc = nullptr; uint8_t *map = nullptr; uint32_t size = 0; uint64_t done = 0; };
std::vector<Block *> s_ret;          // bloques retirados esperando a la GPU (o ya libres si done <= TimelineDone())
uint64_t s_poolBytes = 0; bool s_warned = false;
std::unordered_set<g9::Buf *> s_live;

uint64_t CapBytes() { static uint64_t c = 0; if (!c) { const char *e = getenv("V9_DYN_MAX_MB"); long v = e ? atol(e) : 64; c = (uint64_t)(v > 0 ? v : 64) * 1024 * 1024; } return c; }
uint32_t Round(uint32_t n) { return (n + 255u) & ~255u; }

bool MakeBuffer(uint32_t size, VkBuffer *b, VmaAllocation *a, uint8_t **map) {
    VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bci.size = size; bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    bci.usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo aci{}; aci.usage = VMA_MEMORY_USAGE_AUTO; aci.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    aci.requiredFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT; aci.preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    VmaAllocationInfo ai{}; VkResult r = vmaCreateBuffer(g.vma, &bci, &aci, b, a, &ai);
    if (r != VK_SUCCESS || !ai.pMappedData) { V9_LOG("BufCreate: vmaCreateBuffer(%u B) -> %d", size, (int)r); return false; }
    *map = (uint8_t *)ai.pMappedData; return true;
}
Block *NewBlock(uint32_t size) {
    Block *b = new Block; b->size = size;
    if (!MakeBuffer(size, &b->buf, &b->alloc, &b->map)) { delete b; return nullptr; }
    s_poolBytes += size; v9b::Add(v9b::C_DYN_POOL, size, 1, "dyn block"); return b;
}
void DestroyBlock(Block *b) { vmaDestroyBuffer(g.vma, b->buf, b->alloc); s_poolBytes -= b->size; v9b::Add(v9b::C_DYN_POOL, -(int64_t)b->size, -1, "dyn block"); delete b; }
void Retire(Block *b) { b->done = LastSubmitValue() + 1; s_ret.push_back(b); }
void StallUntil(uint64_t v) {
    if (v > LastSubmitValue()) { PassFlush(); FrameSubmitPartial(); }
    WaitTimeline(v); v9b::S().ring_stalls++;
}
Block *Acquire(uint32_t size) {
    for (;;) {
        uint64_t done = TimelineDone();
        for (size_t i = 0; i < s_ret.size(); i++) if (s_ret[i]->size == size && s_ret[i]->done <= done) { Block *b = s_ret[i]; s_ret.erase(s_ret.begin() + i); return b; }
        if (s_poolBytes + size <= CapBytes()) return NewBlock(size);
        bool freed = false;
        for (size_t i = 0; i < s_ret.size();) if (s_ret[i]->done <= done) { DestroyBlock(s_ret[i]); s_ret.erase(s_ret.begin() + i); freed = true; } else i++;
        if (freed) continue;
        if (s_ret.empty()) {
            if (!s_warned) { s_warned = true; V9_LOG("pool dinamico: tope V9_DYN_MAX_MB superado con todos los bloques vivos (%llu B)", (unsigned long long)s_poolBytes); }
            return NewBlock(size);
        }
        uint64_t mn = s_ret[0]->done; for (Block *b : s_ret) if (b->done < mn) mn = b->done;
        StallUntil(mn);
    }
}
struct BufImpl {
    Block *blk = nullptr;              // dinamico: bloque actual
    uint64_t usedVal = 0;              // [T02b] valor de timeline del submit que usa el respaldo actual (0 = no usado)
    bool locked = false; UINT lOff = 0, lLen = 0; DWORD lFlags = 0;
};
bool InFlight(const BufImpl *I) { return I->usedVal && I->usedVal > TimelineDone(); }
}  // namespace
void BufMarkUsed(g9::Buf *b) { if (b && b->impl) ((BufImpl *)b->impl)->usedVal = LastSubmitValue() + 1; }
void BufPoolShutdown() {      // lo llama RingShutdown (tras WaitIdle y tras ejecutar la cola diferida)
    for (Block *b : s_ret) DestroyBlock(b);
    s_ret.clear();
    std::vector<g9::Buf *> live(s_live.begin(), s_live.end());
    for (g9::Buf *b : live) {
        BufImpl *I = (BufImpl *)b->impl;
        if (b->dynamic) { if (I && I->blk) DestroyBlock(I->blk); }
        else if (b->buffer) { vmaDestroyBuffer(g.vma, b->buffer, b->alloc); v9b::Add(v9b::C_BUF_STATIC, -(int64_t)b->len, -1, "static buf"); }
        delete I; delete b;
    }
    s_live.clear();
}
}  // namespace v9

namespace g9 {
using namespace v9;
static void Bind(Buf *b, Block *k) { b->buffer = k->buf; b->alloc = k->alloc; b->mapped = k->map; b->baseOffset = 0; }

Buf *BufCreate(bool index, UINT len, DWORD usage, const uint8_t *mem, D3DFORMAT ifmt) {
    if (len == 0) len = 4;
    Buf *b = new Buf; BufImpl *I = new BufImpl; b->impl = I; b->index = index; b->len = len; b->usage = usage; b->ifmt = ifmt;
    b->indexType = ifmt == D3DFMT_INDEX32 ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16;
    b->dynamic = (usage & D3DUSAGE_DYNAMIC) != 0;
    if (b->dynamic) {
        Block *k = Acquire(Round(len)); if (!k) { delete I; delete b; return nullptr; }
        I->blk = k; Bind(b, k);
    } else {
        if (!MakeBuffer(len, &b->buffer, &b->alloc, &b->mapped)) { delete I; delete b; return nullptr; }
        v9b::Add(v9b::C_BUF_STATIC, len, 1, "static buf");
    }
    if (mem) memcpy(b->mapped, mem, len);
    s_live.insert(b); return b;
}

void BufDirty(Buf *b, UINT off, UINT len, DWORD) {
    if (!b || !b->alloc || off >= b->len) return; if (!len || off + len > b->len) len = b->len - off;
    vmaFlushAllocation(g.vma, b->alloc, b->baseOffset + off, len);
}

// Cambia el respaldo de un dinamico: bloque nuevo (copia el contenido entero si copy) y retira el viejo.
static bool RenameDyn(Buf *b, bool copy) {
    BufImpl *I = (BufImpl *)b->impl; Block *nb = Acquire(Round(b->len)); if (!nb) return false;   // Acquire puede hacer submit parcial: retirar DESPUES
    if (copy) memcpy(nb->map, I->blk->map, b->len);
    Retire(I->blk); I->blk = nb; I->usedVal = 0; Bind(b, nb); return true;
}
static bool RenameStatic(Buf *b, bool copy) {
    VkBuffer nbuf; VmaAllocation na; uint8_t *nm; if (!MakeBuffer(b->len, &nbuf, &na, &nm)) return false;
    if (copy) memcpy(nm, b->mapped, b->len);
    VkBuffer ob = b->buffer; VmaAllocation oa = b->alloc;
    DeferDestroy([ob, oa] { vmaDestroyBuffer(g.vma, ob, oa); });
    b->buffer = nbuf; b->alloc = na; b->mapped = nm; b->baseOffset = 0; ((BufImpl *)b->impl)->usedVal = 0; return true;
}

void *BufLock(Buf *b, UINT off, UINT len, DWORD fl) {
    if (!b || !b->mapped) return nullptr; BufImpl *I = (BufImpl *)b->impl;
    if (off > b->len) { V9_LOG("BufLock: off %u > len %u", off, b->len); return nullptr; }
    if (!len || (uint64_t)off + len > b->len) len = b->len - off;
    Stats &S = v9b::S();
    if (fl & D3DLOCK_READONLY) S.readonly_locks++;
    else if (b->dynamic) {
        if (fl & D3DLOCK_DISCARD) { if (!RenameDyn(b, false)) return nullptr; }
        else if (!(fl & D3DLOCK_NOOVERWRITE) && InFlight(I)) { S.sync_locks++; if (!RenameDyn(b, true)) return nullptr; }
    } else if (!(fl & D3DLOCK_NOOVERWRITE) && InFlight(I)) {
        S.static_relock_inflight++; if (!RenameStatic(b, !(fl & D3DLOCK_DISCARD))) return nullptr;
    }
    I->locked = true; I->lOff = off; I->lLen = len; I->lFlags = fl;
    return b->mapped + off;
}

void BufUnlock(Buf *b) {
    if (!b) return; BufImpl *I = (BufImpl *)b->impl; if (!I->locked) return;
    I->locked = false;
    if (I->lFlags & D3DLOCK_READONLY) return;
    vmaFlushAllocation(g.vma, b->alloc, b->baseOffset + I->lOff, I->lLen);
    if (b->dynamic) v9b::S().dyn_bytes_written += I->lLen;
}

void Release(Buf *b) {
    if (!b) return; BufImpl *I = (BufImpl *)b->impl; s_live.erase(b);
    if (b->dynamic) { if (I->blk) Retire(I->blk); DeferDestroy([b, I] { delete I; delete b; }); }
    else {
        VkBuffer ob = b->buffer; VmaAllocation oa = b->alloc; uint32_t l = b->len;
        DeferDestroy([b, I, ob, oa, l] { vmaDestroyBuffer(g.vma, ob, oa); v9b::Add(v9b::C_BUF_STATIC, -(int64_t)l, -1, "static buf"); delete I; delete b; });
    }
}
}  // namespace g9
