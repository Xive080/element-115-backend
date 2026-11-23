// H0 harness: carga uno o varios .ff reales con las Load_* de database/ y lista los assets por tipo.
#include <database/db_registry.h>
#include <database/db_file_load.h>
#include <database/db_assetnames.h>
#include <universal/ptr32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <unistd.h>
#include <libgen.h>

extern XAssetList g_varXAssetList;
HANDLE h0_open(const char *path);
extern const dvar_s *useFastFile;
const dvar_s *_Dvar_RegisterBool(const char *n, bool v, unsigned short, const char *);
void DB_Init();
extern const char *g_assetNames[];
extern XZoneName g_zoneNames[33];
extern unsigned char *g_streamPos; extern unsigned int g_streamPosIndex; extern unsigned char *g_streamPosArray[7];
extern XBlock *g_streamBlocks;
static int g_enumType; static int g_enumN; static int g_enumShow;
static void EnumCB(XAssetHeader h, void *) {
    ++g_enumN;
    if (g_enumShow-- > 0) { const char *n = DB_GetXAssetHeaderName(g_enumType, &h); printf("      '%s'\n", n ? n : "(null)"); }
}
extern unsigned int g_zoneIndex;
extern int g_zoneCount;
// flags de zona del motor (solo importan para la prioridad de override, DB_GetZonePriority): crecientes por orden de carga
static const int kZonePrio[] = { 0x800000, 0x20000, 0x2000000, 0x10000000, 0x1000000, 0x4000, 0x40000, 0x80000 };

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "uso: %s a.ff [b.ff ...]\n", argv[0]); return 1; }
    Ptr32_InitArena();
    useFastFile = _Dvar_RegisterBool("useFastFile", true, 0, "");
    fprintf(stderr, "arena base=%p size=%llu MB\n", (void *)g_ptr32Base, (unsigned long long)(g_ptr32Size >> 20));
    DB_Init();
    static unsigned char *cbuf = (unsigned char *)Ptr32_ArenaAlloc(0x80000, 4096);   // compressBuffer 512 KB
    std::map<std::string, int> total;
    for (int a = 1; a < argc; ++a)
    {
        const char *path = argv[a];
        HANDLE h = h0_open(path);
        if (h == INVALID_HANDLE_VALUE) { fprintf(stderr, "no abre %s\n", path); return 1; }
        static XBlock blocks[7]; memset(blocks, 0, sizeof(blocks));
        char *name = strdup(path); std::string zn = basename(name);
        if (zn.size() > 3) zn.resize(zn.size() - 3);
        g_zoneIndex = a;                                   // como DB_TryLoadXFileInternal: indice de zona 1..32 + nombre + flags
        I_strncpyz(g_zoneNames[a].name, zn.c_str(), 64);
        g_zoneNames[a].flags = kZonePrio[(a - 1) % 8];
        ++g_zoneCount;
        fprintf(stderr, "== %s\n", path);
        DB_LoadXFile(path, h, strdup(zn.c_str()), blocks, 0, cbuf, 0, 0);
        std::map<int, int> byType;
        XAsset *as = g_varXAssetList.assets;
        for (int i = 0; i < g_varXAssetList.assetCount; ++i) byType[as[i].type]++;
        printf("%s: %d assets, %d scriptstrings\n", zn.c_str(), g_varXAssetList.assetCount, g_varXAssetList.stringList.count);
        for (auto &kv : byType) { printf("  %2d %-22s %d\n", kv.first, DB_GetXAssetTypeName(kv.first), kv.second); total[DB_GetXAssetTypeName(kv.first)] += kv.second; }
        for (int b = 0; b < 7; ++b) if (blocks[b].size) {
            unsigned char *pos = (b == (int)g_streamPosIndex) ? g_streamPos : g_streamPosArray[b];
            fprintf(stderr, "  bloque %d: size=%u usado=%lld%s\n", b, blocks[b].size, pos ? (long long)(pos - blocks[b].data) : -1LL,
                    (pos && (unsigned)(pos - blocks[b].data) > blocks[b].size) ? "  <-- DESBORDE" : "");
        }
        CloseHandle(h);
    }
    printf("\n== TOTAL por tipo (tabla hash del registro, incluye overrides=0) ==\n");
    for (int t = 0; t < 43; ++t) {
        g_enumType = t; g_enumN = 0; g_enumShow = getenv("H0_NAMES") ? atoi(getenv("H0_NAMES")) : 0;
        DB_EnumXAssets_FastFile((XAssetType)t, EnumCB, 0, false);
        if (g_enumN) printf("  %2d %-22s %d\n", t, DB_GetXAssetTypeName(t), g_enumN);
    }
    extern int g_h0DelayedImages; printf("imagenes diferidas (R_DelayLoadImage): %d\n", g_h0DelayedImages);
    printf("arena usada: %.1f MB\n", Ptr32_ArenaUsed() / 1048576.0);
    return 0;
}
