// vk_texcache.cpp [T04] -- lector mmap del paquete de texturas transcodificadas (formato en vk_texcache_fmt.h) y grabador V9_TEXREC.
// Politica de respaldo: TexCacheLookup devuelve false => el llamante (vk_texture, T03) decodifica a RGBA8 y cuenta tex_fallback_bytes.
#include "vk_internal.h"
#include "vk_texcache_fmt.h"
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <algorithm>
extern "C" __attribute__((weak)) volatile int g_mgPressure;
namespace v9 {
namespace {
struct Pkg { void *map = nullptr; size_t len = 0; const v9tc::Entry *ent = nullptr; uint32_t n = 0; int fd = -1; bool touched = false; };
Pkg gPkg;
}
bool TexCacheOpen(const char *path) {
    TexCacheClose();
    if (!path) return false;
    int fd = open(path, O_RDONLY); if (fd < 0) return false;
    struct stat st; if (fstat(fd, &st) != 0 || (size_t)st.st_size < sizeof(v9tc::PkgHeader)) { close(fd); return false; }
    void *m = mmap(nullptr, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (m == MAP_FAILED) { close(fd); return false; }
    const v9tc::PkgHeader *h = (const v9tc::PkgHeader *)m; const uint64_t len = (uint64_t)st.st_size;
    // Validacion sin desbordes aunque el fichero sea hostil: todas las comparaciones se hacen restando, nunca sumando.
    bool ok = !memcmp(h->magic, v9tc::kMagic, 8) && h->version == v9tc::kVersion &&
              h->indexOff >= sizeof(v9tc::PkgHeader) && h->indexOff <= len &&
              (uint64_t)h->count <= (len - h->indexOff) / sizeof(v9tc::Entry) && h->dataOff <= len;
    if (ok) {
        const v9tc::Entry *ix = (const v9tc::Entry *)((const char *)m + h->indexOff);
        for (uint32_t i = 0; i < h->count && ok; ++i) {
            const v9tc::Entry &e = ix[i];
            ok = e.off <= len && (uint64_t)e.size <= len - e.off && (e.off & 15) == 0 &&     // blob dentro del fichero y alineado a 16 B
                 (i == 0 || v9tc::EntryLess(ix[i - 1], e));                                    // indice estrictamente ordenado (lower_bound lo exige)
        }
    }
    if (!ok) { munmap(m, (size_t)st.st_size); close(fd); return false; }
    gPkg.fd = fd; gPkg.map = m; gPkg.len = (size_t)st.st_size; gPkg.n = h->count; gPkg.ent = (const v9tc::Entry *)((const char *)m + h->indexOff);
    madvise(m, gPkg.len, MADV_WILLNEED);      // pista de lectura anticipada: las subidas recorren el paquete casi en orden de carga
    return true;
}
void TexCacheClose() { if (gPkg.map) munmap(gPkg.map, gPkg.len); if (gPkg.fd >= 0) close(gPkg.fd); gPkg = Pkg(); }
// OLA 15A: el paquete (226 MB en el Fold) es de solo lectura y cada nivel se COPIA a staging al subirlo (UploadRaw): una vez subido, sus
// paginas solo inflan el RSS (en Linux/Android cuentan en VmRSS como RssFile, y la guarda de 1500 MB mide VmRSS). Cada ~2 s, si hubo
// lecturas, se vuelve a mapear el fichero ENCIMA de si mismo (MAP_FIXED, mismo contenido): las paginas salen del proceso y quedan en la
// cache de paginas del sistema (recuperables; si se vuelve a leer un nivel, fallo menor sin E/S). Portable (Linux, Android, Mac), a
// diferencia de MADV_DONTNEED, que en el Mac no suelta paginas de fichero. Solo en el hilo de render (el mismo que lee el paquete).
// V9_TEXPKG_TRIM=0 lo desactiva.
void TexCacheTrim() {
    static const bool on = !getenv("V9_TEXPKG_TRIM") || atoi(getenv("V9_TEXPKG_TRIM"));
    if (!on || !gPkg.map || gPkg.fd < 0 || !gPkg.touched) return;
    void *m = mmap(gPkg.map, gPkg.len, PROT_READ, MAP_PRIVATE | MAP_FIXED, gPkg.fd, 0);
    if (m != gPkg.map) { V9_LOG("TexCacheTrim: mmap MAP_FIXED fallo; el paquete queda como estaba"); return; }
    gPkg.touched = false;
}
// OLA 18: presion de memoria que marca memguard (h0/harness2/memguard.cpp, g_mgPressure). Referencia debil: sin memguard (tests de vk) vale 0.
bool MemPressure() { return &g_mgPressure && __atomic_load_n(&g_mgPressure, __ATOMIC_RELAXED) != 0; }
bool TexCacheLookup(uint64_t hash, D3DFORMAT srcFmt, uint32_t w, uint32_t h, TexCacheHit *out) {
    if (!gPkg.ent) return false;
    v9tc::Entry key = {}; key.hash = hash; key.srcFmt = (uint32_t)srcFmt; key.w = (uint16_t)w; key.h = (uint16_t)h;
    const v9tc::Entry *b = gPkg.ent, *e = b + gPkg.n;
    const v9tc::Entry *it = std::lower_bound(b, e, key, v9tc::EntryLess);
    if (it == e || it->hash != hash || it->srcFmt != key.srcFmt || it->w != key.w || it->h != key.h) return false;
    if (out) { out->fmt = (VkFormat)it->vkFmt; out->data = (const char *)gPkg.map + it->off; out->size = it->size; gPkg.touched = true; }
    return true;
}
// V9_TEXREC=dir: vuelca cada nivel DXT unico (ver v9tc::RecordLevel). Sin la variable, no hace nada.
void TexCacheRecord(const void *dxtBytes, uint64_t size, D3DFORMAT srcFmt, uint32_t w, uint32_t h, uint32_t texId, uint32_t level) {
    static const char *dir = getenv("V9_TEXREC");
    if (dir && *dir) v9tc::RecordLevel(dir, dxtBytes, size, (uint32_t)srcFmt, w, h, texId, level);
}
}
