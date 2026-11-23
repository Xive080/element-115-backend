#pragma once
// ============================================================================================================
// g9_api.h  --  CONTRATO PUBLICO del backend Vulkan (T00, oleada 0). SUPERCONJUNTO de gles/d3d9_gles.h.
//
// Dueno: T00. Las tareas de la oleada 1+ NO editan este fichero: si hace falta un cambio, se pide a T00/coordinador.
// El motor llama a IDirect3DDevice9 (harness2/trace.cpp), que reenvia a g9:: cuando g9::Active(). Con -DD3D9_VK el
// backend es vk/*.cpp (libv9.a); con -DD3D9_GLES es gles/d3d9_gles.cpp (que NO se toca).
//
// REPARTO DE FUNCIONES POR MODULO (quien implementa cada simbolo; el stub inicial esta en ese fichero):
//   vk_device.cpp   : Init, InitEx, SetWindow, SurfaceWidth, SurfaceHeight, Active, Info, Shutdown
//   vk_frame.cpp    : Present, QueryCreate/QueryIssue/QueryDone/Release(Query)
//   vk_budget.cpp   : GetStats, ResetFrameStats (T09; T00 deja una version provisional que solo guarda los contadores)
//   vk_buffer.cpp   : BufCreate, BufDirty, BufLock, BufUnlock, Release(Buf)
//   vk_texture.cpp  : TexCreate, TexDirty, TexLock, TexUnlock, Release(Tex)
//   vk_shader.cpp   : ShaderCreate, Release(Shader)
//   vk_state.cpp    : SetRS, SetSampler, SetViewport, SetScissor
//   vk_pass.cpp     : SurfFromTex, SurfCreate, SurfBackbuffer, SetRenderTarget, SetDepthStencil, Clear, StretchRect,
//                     GetRenderTargetData, UpdateSurface, ReadbackPNG, ReadbackRGBA, Release(Surf)
//   vk_draw.cpp     : DeclCreate, Release(Decl), SetTexture, SetVS, SetPS, SetDecl, SetStream, SetIndices,
//                     Set{VS,PS}Const{F,I,B}, DrawIndexed, Draw, DrawUP, DrawIndexedUP
//
// SEMANTICA D3D9 que debe respetarse (la API es la del motor, no se reinterpreta):
//  - Hilo: TODAS las funciones se llaman desde el hilo de render del motor (uno solo). El backend no es thread-safe.
//  - Los punteros opacos (Tex*, Buf*...) los posee el backend; el motor los libera con Release(). Release es DIFERIDO:
//    el objeto se destruye cuando el frame que pudo usarlo ha terminado en la GPU (cola de destruccion de vk_frame).
//  - Coordenadas: D3D9 (+Y arriba en NDC, z en [0,1], fila 0 = arriba en texturas/backbuffer). ReadbackPNG/RGBA
//    devuelven filas arriba->abajo, RGBA8.
//  - Errores: las funciones que pueden fallar devuelven false/nullptr y dejan el motivo en g9::Info()/stderr. Los fallos
//    de Vulkan irrecuperables (DEVICE_LOST) abortan con mensaje [v9] FATAL.
//  - Modo "mem": si TexCreate/BufCreate reciben mem==nullptr el backend gestiona la memoria (camino Vulkan nuevo, sin
//    copias CPU en trace.cpp); si mem!=nullptr es el camino GLES-compatible (datos iniciales ya en CPU).
// ============================================================================================================
#include <string.h>   // compat/Windows.h usa memcmp/snprintf sin incluirlos
#include <stdio.h>
#include <d3d9.h>
#include <stdint.h>
#include <vector>

namespace g9 {
struct Tex; struct Buf; struct Shader; struct Decl; struct Surf; struct Query;

// ---------------------------------------------------------------------------------------------- inicio / ventana
enum Wsi { WSI_NONE = 0 /*offscreen, sin ventana: pruebas y capturas*/, WSI_METAL_LAYER = 1 /*CAMetalLayer* (Mac)*/, WSI_ANDROID = 2 /*ANativeWindow**/ };
struct InitDesc {
    int w = 1280, h = 720;      // backbuffer del motor (fijo; la ventana hace letterbox)
    int wsi = WSI_NONE;         // ver Wsi
    void *window = nullptr;     // CAMetalLayer* o ANativeWindow* segun wsi; nullptr con WSI_NONE
    int framesInFlight = 0;     // 0 => env V9_FRAMES o 2. Rango 1..3
    bool validate = false;      // true => capas de validacion (tambien se activan con V9_VALIDATE=1)
};
bool InitEx(const InitDesc &);
// Compatibilidad con el contrato GLES: nativeWindow!=nullptr => WSI_ANDROID (o WSI_METAL_LAYER en __APPLE__), si no WSI_NONE.
bool Init(int w, int h, void *nativeWindow = nullptr);
void Shutdown();                         // espera la GPU, libera todo (los tests lo llaman antes de salir). Llamarlo TAMBIEN en las salidas
                                         // por error del motor/harness: guarda VkPipelineCache + pipelines.keys (T06). InitEx fallido ya limpia solo.
void SetWindow(void *nativeWindow);      // nullptr = soltar la superficie (APP_CMD_TERM_WINDOW); no-nullptr = recrearla
int SurfaceWidth(); int SurfaceHeight(); // tamano actual de la superficie de presentacion (0 en offscreen)
bool Active();
void SetDsMode(bool on);                          // modo DS: el motor ocupa la mitad de arriba (SurfaceHeight/2) y la app dibuja los controles abajo
void OverlayCommit();                             // publica lo escrito en OverlayPixels (doble bufer)
uint8_t *OverlayPixels(int w, int h, int *pitch); // capa RGBA8 de la mitad de abajo (se crea al pedirla); nullptr si falla
const char *Info();                      // "Vulkan 1.4.x <deviceName> <driverName> (profile=common)"
bool ReadbackPNG(const char *path, int *w, int *h);          // backbuffer -> PNG (arriba->abajo, RGBA). Espera a la GPU.
bool ReadbackRGBA(std::vector<uint8_t> &out, int *w, int *h);

// ---------------------------------------------------------------------------------------------- recursos
// kind: 0=2D 1=3D 2=cubo. mem: ver "Modo mem". levels: niveles de mip del D3D (el backend aplica V9_MAXTEX).
Tex *TexCreate(int kind, UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT fmt, std::vector<std::vector<uint8_t>> *mem);
void TexDirty(Tex *t, int face, int level);              // camino GLES-compatible (mem!=nullptr): re-sube el nivel desde mem
Surf *SurfFromTex(Tex *t, int face, int level, UINT w, UINT h);
Surf *SurfCreate(UINT w, UINT h, D3DFORMAT fmt, bool depth);
Surf *SurfBackbuffer(bool depth);
Buf *BufCreate(bool index, UINT len, DWORD usage, const uint8_t *mem, D3DFORMAT ifmt);
void BufDirty(Buf *b, UINT off, UINT len, DWORD lockFlags = 0);   // camino GLES-compatible
Shader *ShaderCreate(bool vs, const DWORD *code, unsigned dwords);
Decl *DeclCreate(const D3DVERTEXELEMENT9 *el, unsigned n);

// NUEVO: memoria propiedad del backend (adios a las copias CPU de trace.cpp).
//  BufLock: devuelve puntero escribible a [off, off+len) (len==0 => hasta el final). d3dLockFlags = D3DLOCK_*
//    (NOOVERWRITE/DISCARD/READONLY). Valido hasta BufUnlock. Para buffers DYNAMIC sigue el modelo de renombrado de §2.3.
//  TexLock: puntero a staging del nivel (face=0 salvo cubo; level D3D). *rowPitch/*slicePitch en bytes del formato D3D
//    (para DXT, rowPitch = bytes por fila de bloques). TexUnlock: aqui se transcodifica/sube.
void *BufLock(Buf *, UINT off, UINT len, DWORD d3dLockFlags);
void  BufUnlock(Buf *);
void *TexLock(Tex *, int face, int level, UINT *rowPitch, UINT *slicePitch, DWORD d3dLockFlags);
void  TexUnlock(Tex *, int face, int level);
void  Release(Tex *); void Release(Buf *); void Release(Surf *); void Release(Shader *); void Release(Decl *); void Release(Query *);

// ---------------------------------------------------------------------------------------------- estado
void SetRS(D3DRENDERSTATETYPE s, DWORD v);
void SetSampler(DWORD s, D3DSAMPLERSTATETYPE t, DWORD v);    // s: 0..15 PS, 256..259 (D3DVERTEXTEXTURESAMPLER0..3) VS
void SetViewport(const D3DVIEWPORT9 *v);
void SetScissor(const RECT *r);
void SetTexture(DWORD s, Tex *t);
void SetVS(Shader *s); void SetPS(Shader *s); void SetDecl(Decl *d);
void SetStream(UINT n, Buf *b, UINT off, UINT stride);
void SetIndices(Buf *b);
void SetVSConstF(UINT r, const float *d, UINT n); void SetPSConstF(UINT r, const float *d, UINT n);   // n = registros float4
void SetVSConstI(UINT r, const int *d, UINT n); void SetPSConstI(UINT r, const int *d, UINT n);       // n = registros int4
void SetVSConstB(UINT r, const int *d, UINT n); void SetPSConstB(UINT r, const int *d, UINT n);       // n = bools (1 int cada uno)
void SetRenderTarget(DWORD i, Surf *s);   // i==0 solo (el motor no usa MRT); s==nullptr => ignorado (pass solo de depth: v9::PassSetDepthOnly)
void SetDepthStencil(Surf *s);            // nullptr => sin depth
void Clear(DWORD n, const D3DRECT *rects, DWORD flags, D3DCOLOR c, float z, DWORD st);
void DrawIndexed(D3DPRIMITIVETYPE t, INT baseVertex, UINT minv, UINT nv, UINT start, UINT prims);
void Draw(D3DPRIMITIVETYPE t, UINT startVertex, UINT prims);
void DrawUP(D3DPRIMITIVETYPE t, UINT prims, const void *verts, UINT stride);
void DrawIndexedUP(D3DPRIMITIVETYPE t, UINT minv, UINT nv, UINT prims, const void *idx, D3DFORMAT ifmt, const void *verts, UINT stride);
void Present();                           // cierra el frame: submit + blit/present (en offscreen solo submit) + BeginFrame siguiente

// ---------------------------------------------------------------------------------------------- NUEVO: hoy stubs en la traza
// (el motor las usa: StretchRect x15, GetRenderTargetData x6, UpdateSurface x1, CreateQuery x10)
void StretchRect(Surf *src, const RECT *sr, Surf *dst, const RECT *dr, DWORD d3dTexf /*D3DTEXF_POINT/LINEAR*/);
bool GetRenderTargetData(Surf *rt, void *dst, UINT pitch);   // SINCRONO (espera la GPU); cuenta en Stats.sync_readbacks
void UpdateSurface(Surf *src, const RECT *sr, Surf *dst, const POINT *dp);
// Queries tipo EVENT (D3DQUERYTYPE_EVENT=8): Issue marca el punto del timeline; Done = la GPU ya paso ese punto.
Query *QueryCreate(int d3dQueryType);
void QueryIssue(Query *);
bool QueryDone(Query *, bool flush);      // flush=true => submit parcial para que pueda completarse

// ---------------------------------------------------------------------------------------------- contadores (ver §2.8)
// Los llena vk_budget (T09); aqui solo se FIJA la forma para que todos los modulos puedan escribir en ella.
struct Stats {
    // --- por frame (ResetFrameStats() los pone a 0 al empezar cada frame)
    uint64_t upload_bytes = 0, dyn_bytes_written = 0;
    uint32_t ring_stalls = 0, passes = 0, loads = 0, draws = 0, pipelines_created = 0;
    uint64_t tex_fallback_bytes = 0;
    uint32_t readonly_locks = 0, sync_locks = 0, static_relock_inflight = 0, sync_readbacks = 0, border_nonpreset = 0, lodbias_ignored = 0;
    double cpu_ms_record = 0, gpu_ms = 0;
    // --- acumulados (bytes y numero de objetos vivos por categoria)
    uint64_t bytes_texture = 0, bytes_buf_static = 0, bytes_dyn_pool = 0, bytes_ring_upload = 0, bytes_ring_ubo = 0,
             bytes_rt = 0, bytes_depth = 0, bytes_transient = 0, bytes_staging = 0, bytes_total = 0;
    uint32_t n_texture = 0, n_buf_static = 0, n_pipeline = 0, n_shader_module = 0;
    uint64_t frame = 0;                   // numero de frame (Present) actual
};
const Stats &GetStats();
void ResetFrameStats();
}
