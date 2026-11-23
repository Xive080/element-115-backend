// t_texcache.cpp [T04] -- prueba del lector del paquete (vk_texcache.cpp) y del grabador V9_TEXREC. No necesita Vulkan.
//   t_texcache <paquete.pkg> <dir de una SEGUNDA ejecucion grabada> [N repeticiones de medida]
//   1. TexCacheOpen: rechaza ficheros que no existen / cabecera corrupta.
//   2. Acierto: para cada llamada de <dir>/order.log lee el .lvl, recalcula xxh64 (no se fia del log) y consulta TexCacheLookup.
//      Comprueba que el tamano devuelto == bloques x 16 B y que el VkFormat es el esperado (ASTC_4x4 = 157 salvo que el paquete use otro).
//   3. Lectura (T04-5): lotes de 100 TEXTURAS (todas las consultas de order.log con el mismo texId, es decir todos sus mips / caras), no de 100 niveles.
//      Cada consulta copia el blob COMPLETO (sin tope) a un buffer; una barrera de memoria del compilador impide que el memcpy se elimine y tras
//      cada lote se verifica el contenido copiado contra el paquete. Se informa media, mediana, p99 y peor de la PRIMERA pasada (la que ocurre
//      en ejecucion: cada textura se sube una vez) y de las siguientes (en cache), mas la carga de la maquina (getloadavg).
//   4. Grabador: con V9_TEXREC=<tmp>, TexCacheRecord vuelca un nivel y no duplica el fichero al repetirlo.
//   Rechazo de paquetes hostiles (indice desordenado, off+size desbordado, blob desalineado): se prueban con paquetes sinteticos.
//   Sale con 0 solo si acierto >= 99 %, 0 incoherencias y lectura (primera pasada y siguientes) <= 2 ms de MEDIA por cada 100 texturas.
#include "../vk_internal.h"
#include "../vk_texcache_fmt.h"
#include <chrono>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>
#include <filesystem>
#include <fcntl.h>
using namespace v9;

struct Call { uint64_t hash; uint32_t fmt, w, h, tex; };
static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s paquete.pkg dir_segunda_ejecucion [reps]\n", argv[0]); return 2; }
    int reps = argc > 3 ? atoi(argv[3]) : 20; int fails = 0;
    // 1. aperturas invalidas (ficheros temporales bajo el directorio temporal del sistema, calculado en ejecucion)
    std::error_code ec; std::string tdir = (std::filesystem::temp_directory_path(ec) / "t_texcache_XXXXXX").string(); if (ec || !mkdtemp(tdir.data())) { printf("FALLO: sin directorio temporal\n"); return 1; }
    if (TexCacheOpen("/nonexistent/x.pkg")) { printf("FALLO: abrio un paquete inexistente\n"); ++fails; }
    auto writePkg = [&](const char *name, std::vector<v9tc::Entry> ents, uint64_t indexOff, uint32_t countOverride, size_t blobBytes) {
        std::string path = tdir + "/" + name; FILE *f = fopen(path.c_str(), "wb"); v9tc::PkgHeader hd; memcpy(hd.magic, v9tc::kMagic, 8); hd.version = v9tc::kVersion; hd.count = countOverride; hd.indexOff = indexOff; hd.dataOff = 32 + ents.size() * 32;
        fwrite(&hd, sizeof hd, 1, f); fwrite(ents.data(), sizeof(v9tc::Entry), ents.size(), f); std::vector<char> z(blobBytes, 0); fwrite(z.data(), 1, z.size(), f); fclose(f); return path; };
    auto ent = [](uint64_t hash, uint64_t off, uint32_t size) { v9tc::Entry e = {}; e.hash = hash; e.off = off; e.size = size; e.srcFmt = v9tc::FCC_DXT5; e.vkFmt = v9tc::VKF_ASTC_4x4; e.w = 4; e.h = 4; return e; };
    { std::string junk = tdir + "/junk.pkg"; FILE *f = fopen(junk.c_str(), "wb"); char j[64] = "no soy un paquete"; fwrite(j, 1, sizeof j, f); fclose(f); if (TexCacheOpen(junk.c_str())) { printf("FALLO: abrio basura\n"); ++fails; } }
    { std::string ok = writePkg("ok.pkg", {ent(1, 64, 16), ent(2, 80, 16)}, 32, 2, 48); if (!TexCacheOpen(ok.c_str())) { printf("FALLO: no abre un paquete sintetico valido\n"); ++fails; } TexCacheClose();
      struct { const char *n; std::string p; } bad[] = {
          {"indice desordenado", writePkg("unsorted.pkg", {ent(2, 64, 16), ent(1, 80, 16)}, 32, 2, 48)},
          {"indice con clave repetida", writePkg("dup.pkg", {ent(1, 64, 16), ent(1, 80, 16)}, 32, 2, 48)},
          {"off+size desborda uint64", writePkg("ovf.pkg", {ent(1, 0xFFFFFFFFFFFFFFF0ull, 32)}, 32, 1, 48)},
          {"blob fuera del fichero", writePkg("oob.pkg", {ent(1, 64, 4096)}, 32, 1, 48)},
          {"blob desalineado a 16 B", writePkg("misal.pkg", {ent(1, 65, 16)}, 32, 1, 48)},
          {"count enorme", writePkg("count.pkg", {ent(1, 64, 16)}, 32, 0xFFFFFFFFu, 48)},
          {"indexOff desbordado", writePkg("ioff.pkg", {ent(1, 64, 16)}, 0xFFFFFFFFFFFFFFF8ull, 1, 48)}};
      int rej = 0; for (auto &b : bad) { if (TexCacheOpen(b.p.c_str())) { printf("FALLO: acepto un paquete hostil (%s)\n", b.n); ++fails; TexCacheClose(); } else ++rej; }
      printf("    paquetes hostiles rechazados: %d/%zu\n", rej, sizeof bad / sizeof bad[0]); }
    std::filesystem::remove_all(tdir, ec);
    if (!TexCacheOpen(argv[1])) { printf("FALLO: no abre %s\n", argv[1]); return 1; }
    printf("[1] aperturas invalidas rechazadas, paquete abierto: OK\n");
    // 2. acierto
    std::string dir = argv[2]; std::vector<Call> calls; size_t lines = 0;
    { FILE *f = fopen((dir + "/order.log").c_str(), "r"); char line[256]; if (!f) { printf("FALLO: sin %s/order.log\n", dir.c_str()); return 1; }
      while (fgets(line, sizeof line, f)) { unsigned t, l, fm, w, h; unsigned long long hv; if (sscanf(line, "%u %u %llx %x %u %u", &t, &l, &hv, &fm, &w, &h) != 6) continue; ++lines;
          char name[160]; snprintf(name, sizeof name, "%s/%016llx_%08x_%ux%u.lvl", dir.c_str(), hv, fm, w, h);
          FILE *lf = fopen(name, "rb"); if (!lf) { ++fails; continue; } std::vector<uint8_t> b(v9tc::DxtLevelBytes(fm, w, h)); size_t n = fread(b.data(), 1, b.size(), lf); fclose(lf);
          if (n != b.size()) { ++fails; continue; }
          uint64_t hh = v9tc::HashLevel(b.data(), b.size()); if (hh != hv) { printf("FALLO: hash del .lvl != order.log (%016llx)\n", hv); ++fails; continue; }
          calls.push_back({hh, fm, w, h, t}); }
      fclose(f); }
    size_t hits = 0, incoh = 0; std::vector<TexCacheHit> hv(calls.size());
    for (size_t i = 0; i < calls.size(); ++i) { TexCacheHit h; if (!TexCacheLookup(calls[i].hash, (D3DFORMAT)calls[i].fmt, calls[i].w, calls[i].h, &h)) continue; ++hits; hv[i] = h;
        uint64_t blocks = (uint64_t)((calls[i].w + 3) / 4) * ((calls[i].h + 3) / 4); uint64_t bpb = (h.fmt == VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK) ? 8 : 16;
        bool rgba8 = h.fmt == VK_FORMAT_R8G8B8A8_UNORM; if (rgba8) bpb = 0;
        bool okFmt = rgba8 || h.fmt == VK_FORMAT_ASTC_4x4_UNORM_BLOCK || h.fmt == VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK || h.fmt == VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK || h.fmt == VK_FORMAT_EAC_R11G11_UNORM_BLOCK;
        if (!okFmt || h.size != (rgba8 ? (uint64_t)calls[i].w * calls[i].h * 4 : blocks * bpb) || !h.data || ((uintptr_t)h.data & 15)) ++incoh; }
    // consulta que NO debe acertar: mismo hash con otro tamano
    { TexCacheHit h; if (!calls.empty() && TexCacheLookup(calls[0].hash, (D3DFORMAT)calls[0].fmt, calls[0].w + 4096, calls[0].h, &h)) { printf("FALLO: acierto con tamano distinto\n"); ++fails; } }
    double rate = calls.empty() ? 0 : 100.0 * hits / calls.size();
    printf("[2] llamadas=%zu (lineas order.log=%zu) aciertos=%zu tasa=%.3f %%  incoherencias de tamano/formato=%zu\n", calls.size(), lines, hits, rate, incoh);
    // 3. lectura: lotes de 100 texturas distintas (por texId, en orden de primera aparicion). texId 0 = desconocida: cada llamada cuenta como una textura.
    std::vector<std::vector<size_t>> texCalls; { std::vector<uint32_t> order; std::vector<std::vector<size_t>> g; std::unordered_map<uint32_t, size_t> pos;
        for (size_t i = 0; i < calls.size(); ++i) { if (calls[i].tex == 0) { g.push_back({i}); continue; } auto it = pos.find(calls[i].tex); if (it == pos.end()) { pos[calls[i].tex] = g.size(); g.push_back({i}); } else g[it->second].push_back(i); }
        texCalls = std::move(g); }
    size_t maxBlob = 0; for (auto &h : hv) maxBlob = std::max<size_t>(maxBlob, h.size);
    std::vector<uint8_t> sink(maxBlob + 64); std::vector<double> cold, warm; uint64_t bytesCopied = 0; size_t mism = 0; const size_t perBatch = 100;
    for (int r = 0; r < std::max(2, reps); ++r) for (size_t b = 0; b + perBatch <= texCalls.size(); b += perBatch) {
        double t0 = Now(); uint64_t by = 0;
        for (size_t t = b; t < b + perBatch; ++t) for (size_t i : texCalls[t]) { TexCacheHit h; if (!TexCacheLookup(calls[i].hash, (D3DFORMAT)calls[i].fmt, calls[i].w, calls[i].h, &h)) continue;
            memcpy(sink.data(), h.data, h.size); by += h.size; asm volatile("" : : "r"(sink.data()) : "memory"); }     // la barrera obliga a materializar la copia
        double dt = (Now() - t0) * 1000.0; bytesCopied += by;
        { size_t last = texCalls[b + perBatch - 1].back(); TexCacheHit h; if (TexCacheLookup(calls[last].hash, (D3DFORMAT)calls[last].fmt, calls[last].w, calls[last].h, &h) && memcmp(sink.data(), h.data, h.size)) ++mism; }   // fuera del cronometro
        (r == 0 ? cold : warm).push_back(dt); }
    auto stats = [](std::vector<double> v, double *mean, double *med, double *p99, double *mx) { std::sort(v.begin(), v.end()); double s = 0; for (double x : v) s += x; *mean = s / v.size(); *med = v[v.size() / 2]; *p99 = v[(size_t)(v.size() * 0.99)]; *mx = v.back(); };
    double cm, cd, cp, cx, wm, wd, wp, wx; if (cold.empty() || warm.empty()) { printf("FALLO: sin lotes de 100 texturas\n"); return 1; } stats(cold, &cm, &cd, &cp, &cx); stats(warm, &wm, &wd, &wp, &wx);
    double la[3] = {0, 0, 0}; getloadavg(la, 3);
    printf("[3] lectura por lotes de 100 TEXTURAS (%zu texturas, %zu consultas; consulta + copia completa de todos sus niveles), %zu lotes por pasada; carga de la maquina %.1f/%.1f/%.1f; copiados %.1f MB, copias distintas del paquete: %zu\n"
           "    primera pasada (la de ejecucion: una vez por textura): media %.4f ms  mediana %.4f  p99 %.4f  peor %.4f\n"
           "    pasadas siguientes (en cache):                          media %.4f ms  mediana %.4f  p99 %.4f  peor %.4f      criterio: media <= 2 ms por 100 texturas\n",
           texCalls.size(), calls.size(), cold.size(), la[0], la[1], la[2], bytesCopied / 1048576.0, mism, cm, cd, cp, cx, wm, wd, wp, wx);
    if (mism) { printf("FALLO: la copia no coincide con el paquete\n"); ++fails; }
    if (cm > 2.0 || wm > 2.0) { printf("FALLO: lectura media > 2 ms por 100 texturas\n"); ++fails; }
    // 4. grabador
    { std::string tmps = (std::filesystem::temp_directory_path(ec) / "t_texcache_rec_XXXXXX").string(); if (!mkdtemp(tmps.data())) return 1; const char *tmp = tmps.c_str(); setenv("V9_TEXREC", tmp, 1);
      uint8_t blk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}; TexCacheRecord(blk, 16, (D3DFORMAT)v9tc::FCC_DXT5, 4, 4); TexCacheRecord(blk, 16, (D3DFORMAT)v9tc::FCC_DXT5, 4, 4);
      char name[300]; snprintf(name, sizeof name, "%s/%016llx_%08x_4x4.lvl", tmp, (unsigned long long)v9tc::HashLevel(blk, 16), v9tc::FCC_DXT5); struct stat st; bool ok = stat(name, &st) == 0 && st.st_size == 16;
      FILE *lg = fopen((std::string(tmp) + "/order.log").c_str(), "r"); int ln = 0; char l[200]; while (lg && fgets(l, sizeof l, lg)) ++ln; if (lg) fclose(lg);
      printf("[4] V9_TEXREC: fichero de nivel creado=%d (16 B), lineas en order.log=%d (2 llamadas, 1 fichero)\n", ok, ln); if (!ok || ln != 2) ++fails;
      unlink(name); unlink((std::string(tmp) + "/order.log").c_str()); rmdir(tmp); }
    TexCacheClose();
    if (rate < 99.0) { printf("FALLO: tasa de acierto < 99 %%\n"); ++fails; }
    if (incoh) ++fails;
    printf(fails ? "RESULTADO: FALLO (%d)\n" : "RESULTADO: OK (%d fallos)\n", fails);
    return fails ? 1 : 0;
}
