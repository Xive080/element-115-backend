// vk_texcache_fmt.h [T04] -- formato del paquete de texturas transcodificadas + utilidades compartidas entre el lector
// (vk_texcache.cpp), la herramienta (tools/texcache_build) y el grabador V9_TEXREC. Sin dependencias de Vulkan.
//
// Paquete (little-endian, mmap-able):
//   Header(32 B) | Entry[count] ordenadas por (hash, srcFmt, w, h) | blobs alineados a 16 B
//   Entry(32 B): hash(xxh64 de los bytes DXT del nivel) off size srcFmt vkFmt w h
// Clave de busqueda = (hash, srcFmt, w, h): "xxh64 de los bytes DXT del nivel + formato + tamano" (DISENO_BACKEND T04).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <mutex>
#include <unordered_set>
#ifndef XXH_INLINE_ALL
#define XXH_INLINE_ALL
#endif
#include "../../third_party/xxhash/xxhash.h"

namespace v9tc {
constexpr uint8_t kMagic[8] = {'B', 'O', '1', 'T', 'C', 'P', 'K', '1'};
constexpr uint32_t kVersion = 1;
// Valores numericos de VkFormat (iguales en toda version de Vulkan) para no depender de las cabeceras.
enum : uint32_t { VKF_R8G8B8A8_UNORM = 37, VKF_ETC2_RGB = 147, VKF_ETC2_RGBA = 151, VKF_EAC_RG11 = 155, VKF_ASTC_4x4 = 157 };
// D3DFORMAT FourCC
enum : uint32_t { FCC_DXT1 = 0x31545844, FCC_DXT3 = 0x33545844, FCC_DXT5 = 0x35545844 };
#pragma pack(push, 1)
struct PkgHeader { uint8_t magic[8]; uint32_t version, count; uint64_t indexOff, dataOff; };       // 32 B
struct Entry { uint64_t hash, off; uint32_t size, srcFmt, vkFmt; uint16_t w, h; };               // 32 B
#pragma pack(pop)
static_assert(sizeof(PkgHeader) == 32, "PkgHeader");
static_assert(sizeof(Entry) == 32, "Entry");

inline uint64_t HashLevel(const void *p, size_t n) { return XXH64(p, n, 0); }
inline bool EntryLess(const Entry &a, const Entry &b) {
    if (a.hash != b.hash) return a.hash < b.hash;
    if (a.srcFmt != b.srcFmt) return a.srcFmt < b.srcFmt;
    if (a.w != b.w) return a.w < b.w;
    return a.h < b.h;
}
inline uint32_t DxtBlockBytes(uint32_t fcc) { return fcc == FCC_DXT1 ? 8 : 16; }
inline uint32_t DxtLevelBytes(uint32_t fcc, uint32_t w, uint32_t h) {
    uint32_t bw = (w + 3) / 4, bh = (h + 3) / 4; return bw * bh * DxtBlockBytes(fcc);
}

// ---- grabador: un fichero por nivel DXT unico: <dir>/<hash16>_<fmt8>_<w>x<h>.lvl (bytes crudos) y una linea en <dir>/order.log
//      "texId level hash fmt w h" (texId=0 => el llamante no sabe a que textura pertenece). Seguro entre hilos.
inline bool RecordLevel(const char *dir, const void *bytes, uint64_t size, uint32_t srcFmt, uint32_t w, uint32_t h,
                        uint32_t texId = 0, uint32_t level = 0) {
    static std::mutex mu; static std::unordered_set<std::string> seen;
    if (!dir || !*dir || !bytes || !size) return false;
    uint64_t hv = HashLevel(bytes, (size_t)size);
    char name[160]; snprintf(name, sizeof name, "%016llx_%08x_%ux%u.lvl", (unsigned long long)hv, srcFmt, w, h);
    std::lock_guard<std::mutex> lk(mu);
    std::string base(dir);
    FILE *lg = fopen((base + "/order.log").c_str(), "a");
    if (lg) { fprintf(lg, "%u %u %016llx %08x %u %u\n", texId, level, (unsigned long long)hv, srcFmt, w, h); fclose(lg); }
    if (!seen.insert(name).second) return true;
    FILE *f = fopen((base + "/" + name).c_str(), "wb"); if (!f) return false;
    bool ok = fwrite(bytes, 1, (size_t)size, f) == size; fclose(f); return ok;
}
}  // namespace v9tc
