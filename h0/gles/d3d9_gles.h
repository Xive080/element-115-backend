#pragma once
// P4: backend GLES 3.2 para la capa D3D9 del port (Android arm64). Modulo independiente: no conoce los objetos TRACE; recibe
// datos planos (formatos, bytes, estados D3D) y los traduce a GL. harness2/trace.cpp lo invoca desde los metodos del device
// cuando g9::Active() (variable P3_BACKEND=trace lo desactiva y deja solo la traza).
#include <d3d9.h>
#include <stdint.h>
#include <vector>

namespace g9 {
struct Tex; struct Buf; struct Shader; struct Decl; struct Surf;

bool Init(int w, int h, void *nativeWindow = nullptr);   // w,h = backbuffer del motor; nativeWindow (ANativeWindow*) => superficie de ventana + blit con letterbox en Present
void SetWindow(void *nativeWindow);   // nullptr = soltar la superficie (APP_CMD_TERM_WINDOW)
int SurfaceWidth(); int SurfaceHeight();          // EGL pbuffer + FBO de backbuffer + MojoShader; false si falla
bool Active();
const char *Info();               // GL_RENDERER etc.
bool ReadbackPNG(const char *path, int *w, int *h);   // glReadPixels del backbuffer -> PNG (arriba->abajo, RGBA)
bool ReadbackRGBA(std::vector<uint8_t> &out, int *w, int *h);

// ---- recursos
Tex *TexCreate(int kind /*0=2D 1=3D 2=cube*/, UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT fmt, std::vector<std::vector<uint8_t>> *mem);
void TexDirty(Tex *t, int face, int level);
Surf *SurfFromTex(Tex *t, int face, int level, UINT w, UINT h);
Surf *SurfCreate(UINT w, UINT h, D3DFORMAT fmt, bool depth);
Surf *SurfBackbuffer(bool depth);
Buf *BufCreate(bool index, UINT len, DWORD usage, const uint8_t *mem, D3DFORMAT ifmt);
void BufDirty(Buf *b, UINT off, UINT len, DWORD lockFlags = 0);   // lockFlags: D3DLOCK_NOOVERWRITE -> subida sin sincronizar (glMapBufferRange UNSYNCHRONIZED); D3DLOCK_DISCARD -> orphaning
Shader *ShaderCreate(bool vs, const DWORD *code, unsigned dwords);
Decl *DeclCreate(const D3DVERTEXELEMENT9 *el, unsigned n);

// ---- estado
void SetRS(D3DRENDERSTATETYPE s, DWORD v);
void SetSampler(DWORD s, D3DSAMPLERSTATETYPE t, DWORD v);
void SetViewport(const D3DVIEWPORT9 *v);
void SetScissor(const RECT *r);
void SetTexture(DWORD s, Tex *t);
void SetVS(Shader *s); void SetPS(Shader *s); void SetDecl(Decl *d);
void SetStream(UINT n, Buf *b, UINT off, UINT stride);
void SetIndices(Buf *b);
void SetVSConstF(UINT r, const float *d, UINT n); void SetPSConstF(UINT r, const float *d, UINT n);
void SetVSConstI(UINT r, const int *d, UINT n); void SetPSConstI(UINT r, const int *d, UINT n);
void SetVSConstB(UINT r, const int *d, UINT n); void SetPSConstB(UINT r, const int *d, UINT n);
void SetRenderTarget(DWORD i, Surf *s);
void SetDepthStencil(Surf *s);
void Clear(DWORD n, const D3DRECT *rects, DWORD flags, D3DCOLOR c, float z, DWORD st);
void DrawIndexed(D3DPRIMITIVETYPE t, INT baseVertex, UINT minv, UINT nv, UINT start, UINT prims);
void Draw(D3DPRIMITIVETYPE t, UINT startVertex, UINT prims);
void DrawUP(D3DPRIMITIVETYPE t, UINT prims, const void *verts, UINT stride);
void DrawIndexedUP(D3DPRIMITIVETYPE t, UINT minv, UINT nv, UINT prims, const void *idx, D3DFORMAT ifmt, const void *verts, UINT stride);
void Present();
}
