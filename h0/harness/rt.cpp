// Runtime minimo del harness H0: lo imprescindible que db_*.cpp espera del resto del motor.
#include <universal/q_shared.h>
#include <universal/dvar.h>
#include <universal/com_memory.h>
#include <universal/physicalmemory.h>
#include <universal/ptr32.h>
#include <qcommon/common.h>
#include <qcommon/threads.h>
#include <win32/win_shared.h>
#include <win32/win_common.h>
#include <clientscript/cscr_stringlist.h>
#include <Windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <set>

// ---- hooks de los stubs autogenerados
extern "C" void h0_stub_abort(const char *name) { fprintf(stderr, "[STUB] %s llamado -> abort\n", name); fflush(stderr); abort(); }
extern "C" void h0_stub_log(const char *name)
{
    static std::set<std::string> seen;
    if (seen.insert(name).second) fprintf(stderr, "[stub0] %s (devuelve 0)\n", name);
}

// ---- E/S de fichero (ReadFileEx overlapped simulado, sincrono)
static DWORD g_lastErr = 0;
DWORD GetLastError() { return g_lastErr; }
BOOL CloseHandle(HANDLE h) { if (h && h != INVALID_HANDLE_VALUE) close((int)(intptr_t)h - 1000); return 1; }
DWORD GetFileSize(HANDLE h, DWORD *) { struct stat st; fstat((int)(intptr_t)h - 1000, &st); return (DWORD)st.st_size; }
void SleepEx(DWORD, BOOL) {}
BOOL ReadFileEx(HANDLE h, void *buf, DWORD n, OVERLAPPED *ov, void (*)(DWORD, DWORD, OVERLAPPED *))
{
    off_t off = ((off_t)ov->OffsetHigh << 32) | ov->Offset;
    ssize_t r = pread((int)(intptr_t)h - 1000, buf, n, off);
    if (r <= 0) { g_lastErr = 38; return 0; }      // ERROR_HANDLE_EOF
    if ((DWORD)r < n) memset((char *)buf + r, 0, n - r);
    return 1;
}
HANDLE h0_open(const char *path) { int fd = open(path, O_RDONLY); return fd < 0 ? INVALID_HANDLE_VALUE : (HANDLE)(intptr_t)(fd + 1000); }

// ---- mensajes / errores
static void vout(const char *tag, const char *fmt, va_list ap) { fputs(tag, stderr); vfprintf(stderr, fmt, ap); }
void Com_Printf(int ch, const char *fmt, ...) { va_list ap; va_start(ap, fmt); if (getenv("H0_VERBOSE") || ch == 10) vout("", fmt, ap); va_end(ap); }
void Com_PrintError(int, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vout("[ERROR] ", fmt, ap); va_end(ap); }
void Com_PrintWarning(int, const char *fmt, ...) { va_list ap; va_start(ap, fmt); if (getenv("H0_VERBOSE")) vout("[WARN] ", fmt, ap); va_end(ap); }
void Com_Error(errorParm_t code, const char *fmt, ...) { va_list ap; va_start(ap, fmt); vout("[Com_Error] ", fmt, ap); va_end(ap); fputc('\n', stderr); exit(3); }
void Sys_Error(char *fmt, ...) { va_list ap; va_start(ap, fmt); vout("[Sys_Error] ", fmt, ap); va_end(ap); fputc('\n', stderr); exit(4); }
void tlPrintf(const char *, ...) {}
bool Assert_MyHandler(const char *file, int line, int, const char *fmt, ...)
{
    fprintf(stderr, "[ASSERT] %s:%d: ", file, line); va_list ap; va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap); fputc('\n', stderr);
    fflush(stderr); abort();
}
char *va(const char *fmt, ...) { static char b[8][4096]; static int i; char *p = b[i++ & 7]; va_list ap; va_start(ap, fmt); vsnprintf(p, 4096, fmt, ap); va_end(ap); return p; }
int Com_sprintf(char *d, unsigned int n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(d, n, fmt, ap); va_end(ap); return r; }
void I_strncpyz(char *d, const char *s, int n) { strncpy(d, s, n); d[n - 1] = 0; }
void I_strncat(char *d, int n, const char *s) { strncat(d, s, n - strlen(d) - 1); }
int I_stricmp(const char *a, const char *b) { return strcasecmp(a, b); }
int I_strnicmp(const char *a, const char *b, int n) { return strncasecmp(a, b, n); }
int I_strcmp(const char *a, const char *b) { return strcmp(a, b); }
int I_strncmp(const char *a, const char *b, int n) { return strncmp(a, b, n); }
const char *I_stristr(const char *a, const char *b) { return strcasestr(a, b); }
unsigned int Sys_Milliseconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }

// ---- memoria: Z_Malloc / Com_Live* / PMem dentro de la arena (algunos destinos se guardan en Ptr32)
unsigned int *Z_Malloc(int size, const char *, int) { return (unsigned int *)Ptr32_ArenaAlloc(size, 64); }
void Z_Free(char *p, int) { Ptr32_ArenaFree(p); }
void *Com_LiveAllocate(unsigned int n) { return Ptr32_ArenaAlloc(n, 64); }
void Com_LiveDeallocate(void *p) { Ptr32_ArenaFree(p); }
unsigned char *Com_LiveCalloc(unsigned int n, unsigned int s) { return (unsigned char *)Ptr32_ArenaAlloc((size_t)n * s, 64); }
unsigned char *Com_LiveRealloc(unsigned char *p, unsigned int n) { unsigned char *q = (unsigned char *)Ptr32_ArenaAlloc(n, 64); if (p) { memcpy(q, p, n); Ptr32_ArenaFree(p); } return q; }
void PMem_BeginAlloc(const char *, unsigned int, EMemTrack) {}
void PMem_EndAlloc(const char *, unsigned int) {}
void PMem_Free(const char *) {}
int PMem_GetOverAllocatedSize() { return 0; }
unsigned char *_PMem_AllocNamed(unsigned int size, unsigned int align, int, unsigned int, const char *, EMemTrack) { return (unsigned char *)Ptr32_ArenaAlloc(size, align); }

// ---- hilos / sincronizacion: un solo hilo
bool Sys_IsMainThread() { return true; }
bool Sys_IsDatabaseThread() { return true; }
bool Sys_IsRenderThread() { return true; }
void Sys_EnterCriticalSection(CriticalSection) {}
void Sys_LeaveCriticalSection(CriticalSection) {}
void Sys_WaitDiscReads() {}
void Sys_SuspendDiscReads(ThreadOwner) {}
void Sys_ResumeDiscReads(ThreadOwner) {}
bool Sys_HaveSuspendedDiscReads(ThreadOwner) { return false; }
void Sys_SyncDatabase() {}
void Sys_NotifyDatabase() {}
void Sys_WakeDatabase() {}
void Sys_WakeDatabase2() {}
void Sys_DatabaseCompleted() {}
void Sys_DatabaseCompleted2() {}
void Sys_WaitStartDatabase() {}
bool Sys_IsDatabaseReady() { return true; }
bool Sys_IsDatabaseReady2() { return true; }
int Sys_WaitRenderer() { return 0; }
void R_SyncRenderThread() {}
bool Sys_IsHeadless() { return true; }
void Com_SyncThreads() {}

// ---- dvars: objetos vacios (current.* = 0); useFastFile = 1
static dvar_s *DvarGet(const char *n) { static std::unordered_map<std::string, dvar_s *> g_dvars; auto &p = g_dvars[n]; if (!p) p = (dvar_s *)calloc(1, 1024); return p; }
const dvar_s *_Dvar_RegisterBool(const char *n, bool v, unsigned short, const char *) { dvar_s *d = DvarGet(n); *(bool *)&d->current = v; return d; }
const dvar_s *_Dvar_RegisterInt(const char *n, int v, int, int, unsigned short, const char *) { dvar_s *d = DvarGet(n); d->current.integer = v; return d; }
const dvar_s *_Dvar_RegisterString(const char *n, const char *v, unsigned short, const char *) { dvar_s *d = DvarGet(n); d->current.string = strdup(v); return d; }
const char *Dvar_GetString(const char *) { return ""; }
void Dvar_SetStringByName(const char *, char *) {}
const dvar_s *useFastFile; const dvar_s *com_developer; const dvar_s *loc_language; const dvar_s *loc_warnings; const dvar_s *loc_warningsAsErrors;
bool skipShaderCreationHack; const dvar_s *bo1_zombies;
__attribute__((constructor(200))) static void H0_InitDvars() { bo1_zombies = DvarGet("bo1_zombies"); com_developer = DvarGet("developer"); loc_language = DvarGet("loc_language"); loc_warnings = DvarGet("loc_warnings"); loc_warningsAsErrors = DvarGet("loc_warningsAsErrors"); }

// ---- cadenas de script (SL_*): tabla interna, ids estables
static std::vector<std::string> g_sl(1, "");
static std::unordered_map<std::string, unsigned> g_slMap;
unsigned int SL_GetString(char *s, unsigned int, scriptInstance_t)
{
    auto it = g_slMap.find(s); if (it != g_slMap.end()) return it->second;
    g_sl.push_back(s); return g_slMap[s] = (unsigned)g_sl.size() - 1;
}
char *SL_ConvertToString(unsigned int id, scriptInstance_t) { return id < g_sl.size() ? (char *)g_sl[id].c_str() : (char *)""; }
void SL_AddUser(unsigned int, unsigned int, scriptInstance_t) {}
void SL_TransferSystem(unsigned int, unsigned int, scriptInstance_t) {}
void SL_ShutdownSystem(scriptInstance_t, unsigned int) {}

// ---- DB_EnumXAssets generico (vive en otro modulo del motor): en modo fastfile = el de la tabla hash
#include <database/db_registry.h>
void DB_EnumXAssets(XAssetType type, void (*func)(XAssetHeader, void *), void *in, bool ov) { DB_EnumXAssets_FastFile(type, func, in, ov); }
int g_h0DelayedImages = 0;
void R_DelayLoadImage(XAssetHeader, void *) { ++g_h0DelayedImages; }
int XAnimTreeSize() { return 8; }  // xanim.cpp:23 (sizeof XAnimTree_s == 8, valor del ejecutable; solo contabilidad de tamaños)

// ---- singletons de assets (en el motor viven en cm_load/com_bsp/g_bsp/r_bsp.cpp; aqui se definen igual, dentro de la arena)
#include <qcommon/cm_load.h>
#include <qcommon/com_bsp.h>
#include <game/g_bsp.h>
#include <gfx_d3d/r_bsp.h>
clipMap_t &cm = *new (Ptr32_ArenaAlloc(sizeof(clipMap_t), 64)) clipMap_t;
ComWorld &comWorld = *new (Ptr32_ArenaAlloc(sizeof(ComWorld), 64)) ComWorld;
GameWorldMp &gameWorldMp = *new (Ptr32_ArenaAlloc(sizeof(GameWorldMp), 64)) GameWorldMp;
GfxWorld &s_world = *new (Ptr32_ArenaAlloc(sizeof(GfxWorld), 64)) GfxWorld;

// ---- H2: volcado de shaders D3D9 (H0_SHADER_DIR=dir) -> dir/<n>_<nombre>.vs|ps
#include <gfx_d3d/r_material.h>
static void h0_dump_shader(const char *ext, const char *name, const DWORD *prog, unsigned dwords)
{
    static const char *dir = getenv("H0_SHADER_DIR");
    static std::set<std::string> seen;
    if (!dir || !prog || !name) return;
    std::string key = std::string(ext) + name;
    if (!seen.insert(key).second) return;
    std::string safe = name; for (auto &c : safe) if (!isalnum((unsigned char)c) && c != '_' && c != '.') c = '_';
    std::string path = std::string(dir) + "/" + safe + "." + ext;
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return;
    fwrite(prog, 4, dwords, f); fclose(f);
}
void __cdecl Load_CreateMaterialPixelShader(GfxPixelShaderLoadDef *l, MaterialPixelShader *m)
{ h0_dump_shader("ps", m->name.get(), l->program.get(), l->programSize); }
void __cdecl Load_CreateMaterialVertexShader(GfxVertexShaderLoadDef *l, MaterialVertexShader *m)
{ h0_dump_shader("vs", m->name.get(), l->program.get(), l->programSize); }

// ---- P0: volcado por imagen (H0_IMG_DUMP=fichero.tsv): zona-actual, nombre, formato D3D, resourceSize, categoria, mapType, w x h, niveles, flags
extern unsigned int g_zoneIndex; extern XZoneName g_zoneNames[33];
void __cdecl Load_Texture(GfxTexture *tex, GfxImage *img)
{
    static FILE *f = nullptr; static bool init = false;
    if (!init) { init = true; const char *p = getenv("H0_IMG_DUMP"); if (p) { f = fopen(p, "w");
        if (f) fprintf(f, "zone\tname\tformat\tresourceSize\tcategory\tmapType\tw\th\td\tlevels\tldFlags\tldLevels\tdelayLoadPixels\tstreaming\tsemantic\n"); } }
    GfxImageLoadDef *ld = tex->loadDef.get();
    if (!f || !ld || !img) return;
    fprintf(f, "%s\t%s\t0x%x\t%d\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n", g_zoneNames[g_zoneIndex].name,
        img->name.get() ? img->name.get() : "(null)", (unsigned)ld->format, ld->resourceSize, img->category, img->mapType,
        img->width, img->height, img->depth, img->levelCount, ld->flags, ld->levelCount, img->delayLoadPixels, img->streaming, img->semantic);
}
