// P4: backend GLES 3.2 de la capa D3D9. Ver d3d9_gles.h. EGL pbuffer sin ventana; backbuffer = FBO RGBA8 + D24S8.
// Shaders: MojoShader (glsles3, FLIP_RENDERTARGET + DEPTH_CLIPPING + parche local: precision sampler3D/Cube, medio pixel, alpha test).
// Convenciones D3D9->GL: el backbuffer se rasteriza con y hacia arriba (vpFlip=+1) y se voltea al volcar el PNG; los render targets
// de textura usan vpFlip=-1 (la fila 0 de la textura es el "arriba" de D3D). Medio pixel: uniform vpHalf (se aplica al final del VS).
#include "d3d9_gles.h"
#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <GLES2/gl2ext.h>
#include <dlfcn.h>
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
static double g_coldCompile = 0, g_coldLink = 0, g_coldTex = 0; static int g_nCompile = 0, g_nLink = 0, g_nTex = 0;
static double ColdNow() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static GLuint g_bt[16], g_btg[16], g_bs[16]; static int g_actUnit = 0;   // cache de texturas/samplers por unidad; todo bind fuera del bucle de Prepare invalida la unidad activa
#include <algorithm>
extern "C" {
#include "mojoshader.h"
#include "gl_budget.h"
}
void d3dtrace_log(const char *fmt, ...);

#define LOGE(...) do { fprintf(stderr, "[gles] " __VA_ARGS__); fputc('\n', stderr); } while (0)
static bool g_glDebug = false;
static void GLCHK(const char *w) { if (!g_glDebug) return; GLenum e; while ((e = glGetError()) != GL_NO_ERROR) LOGE("glGetError 0x%x tras %s", e, w); }

namespace g9 {
// ============================================================ formatos
enum Conv { C_RAW, C_BGRA, C_BGRX, C_DXT1, C_DXT3, C_DXT5, C_A4R4G4B4, C_A1R5G5B5, C_NONE };
struct FmtInfo { GLenum internal, format, type; Conv conv; int bpp; GLint swz[4]; bool depth; bool stencil; bool comp; };
static const GLint SW_ID[4] = { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA };
static FmtInfo GetFmt(D3DFORMAT f)
{
    FmtInfo i = { GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, C_RAW, 4, { GL_RED, GL_GREEN, GL_BLUE, GL_ALPHA }, false, false, false };
    switch ((unsigned)f) {
    case 21: i.conv = C_BGRA; break;
    case 22: i.conv = C_BGRX; break;
    case 23: i.internal = GL_RGB565; i.format = GL_RGB; i.type = GL_UNSIGNED_SHORT_5_6_5; i.bpp = 2; break;
    case 25: i.conv = C_A1R5G5B5; i.bpp = 2; break;
    case 26: i.conv = C_A4R4G4B4; i.bpp = 2; break;
    case 28: i.internal = GL_R8; i.format = GL_RED; i.bpp = 1; i.swz[0] = i.swz[1] = i.swz[2] = GL_ZERO; i.swz[3] = GL_RED; break;                        // A8
    case 50: i.internal = GL_R8; i.format = GL_RED; i.bpp = 1; i.swz[0] = i.swz[1] = i.swz[2] = GL_RED; i.swz[3] = GL_ONE; break;                         // L8
    case 51: i.internal = GL_RG8; i.format = GL_RG; i.bpp = 2; i.swz[0] = i.swz[1] = i.swz[2] = GL_RED; i.swz[3] = GL_GREEN; break;                       // A8L8
    case 60: i.internal = GL_RG8; i.format = GL_RG; i.bpp = 2; break;                                                                                       // V8U8 (sin signo: aproximacion)
    case 63: break;                                                                                                                                         // Q8W8V8U8 (idem)
    case 111: i.internal = GL_R16F; i.format = GL_RED; i.type = GL_HALF_FLOAT; i.bpp = 2; break;
    case 112: i.internal = GL_RG16F; i.format = GL_RG; i.type = GL_HALF_FLOAT; i.bpp = 4; break;
    case 113: i.internal = GL_RGBA16F; i.type = GL_HALF_FLOAT; i.bpp = 8; break;
    case 114: i.internal = GL_R32F; i.format = GL_RED; i.type = GL_FLOAT; i.bpp = 4; break;
    case 115: i.internal = GL_RG32F; i.format = GL_RG; i.type = GL_FLOAT; i.bpp = 8; break;
    case 116: i.internal = GL_RGBA32F; i.type = GL_FLOAT; i.bpp = 16; break;
    case 0x31545844: i.conv = C_DXT1; i.comp = true; break;
    case 0x32545844: case 0x33545844: i.conv = C_DXT3; i.comp = true; break;
    case 0x34545844: case 0x35545844: i.conv = C_DXT5; i.comp = true; break;
    case 75: case 0x5A544E49: i.internal = GL_DEPTH24_STENCIL8; i.format = GL_DEPTH_STENCIL; i.type = GL_UNSIGNED_INT_24_8; i.depth = i.stencil = true; i.conv = C_NONE; break;
    case 77: i.internal = GL_DEPTH_COMPONENT24; i.format = GL_DEPTH_COMPONENT; i.type = GL_UNSIGNED_INT; i.depth = true; i.conv = C_NONE; break;
    case 80: i.internal = GL_DEPTH_COMPONENT16; i.format = GL_DEPTH_COMPONENT; i.type = GL_UNSIGNED_SHORT; i.depth = true; i.conv = C_NONE; break;
    case 71: i.internal = GL_DEPTH_COMPONENT32F; i.format = GL_DEPTH_COMPONENT; i.type = GL_FLOAT; i.depth = true; i.conv = C_NONE; break;
    }
    return i;
}
static unsigned BlockBytes(D3DFORMAT f) { switch ((unsigned)f) { case 0x31545844: return 8; case 0x32545844: case 0x33545844: case 0x34545844: case 0x35545844: return 16; } return 0; }
static size_t LevelSize(D3DFORMAT f, UINT w, UINT h)
{
    w = w ? w : 1; h = h ? h : 1; unsigned blk = BlockBytes(f);
    if (blk) return (size_t)((w + 3) / 4) * ((h + 3) / 4) * blk;
    return (size_t)w * h * GetFmt(f).bpp;
}

// ---- decodificacion DXT -> RGBA8 (bloques 4x4; recorta a w x h)
static void Rgb565(unsigned c, uint8_t *o) { unsigned r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31; o[0] = (r << 3) | (r >> 2); o[1] = (g << 2) | (g >> 4); o[2] = (b << 3) | (b >> 2); }
static void DecodeDXT(Conv kind, const uint8_t *src, UINT w, UINT h, uint8_t *dst)
{
    unsigned bw = (w + 3) / 4, bh = (h + 3) / 4, bs = kind == C_DXT1 ? 8 : 16;
    for (unsigned by = 0; by < bh; ++by) for (unsigned bx = 0; bx < bw; ++bx) {
        const uint8_t *b = src + (size_t)(by * bw + bx) * bs, *cb = b + (kind == C_DXT1 ? 0 : 8);
        unsigned c0 = cb[0] | (cb[1] << 8), c1 = cb[2] | (cb[3] << 8); uint8_t p[4][4];
        Rgb565(c0, p[0]); Rgb565(c1, p[1]); p[0][3] = p[1][3] = 255;
        if (c0 > c1 || kind != C_DXT1) { for (int k = 0; k < 3; ++k) { p[2][k] = (2 * p[0][k] + p[1][k]) / 3; p[3][k] = (p[0][k] + 2 * p[1][k]) / 3; } p[2][3] = p[3][3] = 255; }
        else { for (int k = 0; k < 3; ++k) { p[2][k] = (p[0][k] + p[1][k]) / 2; p[3][k] = 0; } p[2][3] = 255; p[3][3] = 0; }
        unsigned idx = cb[4] | (cb[5] << 8) | (cb[6] << 16) | ((unsigned)cb[7] << 24);
        uint8_t al[16];
        if (kind == C_DXT3) { for (int i = 0; i < 16; ++i) { unsigned v = (b[i >> 1] >> ((i & 1) * 4)) & 15; al[i] = v * 17; } }
        else if (kind == C_DXT5) {
            uint8_t a[8]; a[0] = b[0]; a[1] = b[1];
            if (a[0] > a[1]) for (int k = 1; k < 7; ++k) a[k + 1] = ((7 - k) * a[0] + k * a[1]) / 7;
            else { for (int k = 1; k < 5; ++k) a[k + 1] = ((5 - k) * a[0] + k * a[1]) / 5; a[6] = 0; a[7] = 255; }
            uint64_t bits = 0; for (int k = 0; k < 6; ++k) bits |= (uint64_t)b[2 + k] << (8 * k);
            for (int i = 0; i < 16; ++i) al[i] = a[(bits >> (3 * i)) & 7];
        }
        for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) {
            unsigned px = bx * 4 + x, py = by * 4 + y; if (px >= w || py >= h) continue;
            const uint8_t *c = p[(idx >> (2 * (y * 4 + x))) & 3]; uint8_t *o = dst + ((size_t)py * w + px) * 4;
            o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = kind == C_DXT1 ? c[3] : al[y * 4 + x];
        }
    }
}

// ============================================================ objetos
struct Tex {
    int kind; UINT w, h, d, levels; DWORD usage; D3DFORMAT fmt; FmtInfo fi; GLuint id; GLenum target; bool storage, rt; int skip = 0;   // skip: niveles superiores descartados (limite de memoria, G9_MAXTEX)
    std::vector<std::vector<uint8_t>> *mem; std::vector<uint8_t> dirty;
};
struct Buf { bool index; UINT len; DWORD usage; GLuint id; const uint8_t *mem; D3DFORMAT ifmt; UINT dlo, dhi; bool storage; DWORD lflags; };
struct Shader { bool vs; std::vector<DWORD> code; std::map<std::string, MOJOSHADER_glShader *> variants; bool bad; };
struct Decl { std::vector<D3DVERTEXELEMENT9> el; std::string colorKey; std::vector<MOJOSHADER_swizzle> swz; };
struct Surf { int kind; /*0 backbuffer color 1 backbuffer depth 2 nivel de textura 3 renderbuffer*/ Tex *tex; int face, level; GLuint rb; UINT w, h; D3DFORMAT fmt; bool depth; };

struct SamplerSt { DWORD addr[3] = { 1, 1, 1 }, border = 0, mag = 1, min = 1, mip = 0, lodbias = 0, maxmip = 0, aniso = 1, srgb = 0; };
struct G {
    bool ok = false; bool win = false; int W = 0, H = 0; char info[512] = "";
    EGLDisplay dpy; EGLSurface sf; EGLContext cx; EGLConfig cfg;
    GLuint mainFbo = 0, mainColor = 0, mainDepth = 0;
    MOJOSHADER_glContext *mj = nullptr;
    Surf *bbColor = nullptr, *bbDepth = nullptr;
    // estado D3D
    DWORD rs[256]; SamplerSt ss[16]; Tex *tex[16] = {}; Shader *vs = nullptr, *ps = nullptr; Decl *decl = nullptr;
    Buf *vb[4] = {}; UINT vbOff[4] = {}, vbStride[4] = {}; Buf *ib = nullptr;
    Surf *curColor = nullptr, *curDepth = nullptr; D3DVIEWPORT9 vp; RECT scissor; int tw = 0, th = 0; bool flip = false;
    std::map<uint64_t, GLuint> samplers; std::map<std::string, GLuint> fbos;
    std::map<std::pair<MOJOSHADER_glShader *, MOJOSHADER_glShader *>, MOJOSHADER_glProgram *> progs;
    struct ProgLoc { GLint half = -2, at = -2; float hv[2] = { 1e30f, 1e30f }, av[2] = { -1, -1 }; };
    std::unordered_map<GLuint, ProgLoc> locs;
    GLuint upVB = 0, upIB = 0; GLuint defTex2D = 0;
    int draws = 0, skipped = 0; std::set<std::string> warned; const char *dumpDir = nullptr;
} S;

bool Active() { return S.ok; }
const char *Info() { return S.info; }
static void Warn(const std::string &s) { if (S.warned.insert(s).second) LOGE("%s", s.c_str()); }

// ============================================================ init
static void *LookupGL(const char *fn, void *) { void *p = (void *)eglGetProcAddress(fn); if (!p) p = dlsym(RTLD_DEFAULT, fn); return p; }
static void InitRS()
{
    memset(S.rs, 0, sizeof S.rs);
    S.rs[D3DRS_ZENABLE] = 1; S.rs[D3DRS_ZWRITEENABLE] = 1; S.rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL; S.rs[D3DRS_CULLMODE] = D3DCULL_CCW; S.rs[D3DRS_COLORWRITEENABLE] = 0xF;
    S.rs[D3DRS_SRCBLEND] = D3DBLEND_ONE; S.rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO; S.rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD; S.rs[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;
    S.rs[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE; S.rs[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO; S.rs[D3DRS_BLENDFACTOR] = 0xFFFFFFFF;
    S.rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS; S.rs[D3DRS_CCW_STENCILFUNC] = D3DCMP_ALWAYS; S.rs[D3DRS_STENCILMASK] = S.rs[D3DRS_STENCILWRITEMASK] = 0xFFFFFFFF;
    S.rs[D3DRS_STENCILFAIL] = S.rs[D3DRS_STENCILZFAIL] = S.rs[D3DRS_STENCILPASS] = D3DSTENCILOP_KEEP;
    S.rs[D3DRS_CCW_STENCILFAIL] = S.rs[D3DRS_CCW_STENCILZFAIL] = S.rs[D3DRS_CCW_STENCILPASS] = D3DSTENCILOP_KEEP;
    S.rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
}
bool Init(int w, int h, void *nativeWindow)
{
    LOGE("Init %dx%d", w, h);
    S.W = w; S.H = h; S.dumpDir = getenv("P4_DUMP_GLSL"); g_glDebug = getenv("P4_GLDEBUG") != nullptr;
    S.dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY); EGLint maj, min;
    LOGE("dpy=%p", S.dpy);
    if (!eglInitialize(S.dpy, &maj, &min)) { LOGE("eglInitialize fallo"); return false; }
    EGLint ca[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, nativeWindow ? EGL_WINDOW_BIT : EGL_PBUFFER_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
    EGLConfig cfg; EGLint nc; if (!eglChooseConfig(S.dpy, ca, &cfg, 1, &nc) || !nc) { LOGE("sin config EGL"); return false; }
    S.cfg = cfg;
    EGLint pa[] = { EGL_WIDTH, w, EGL_HEIGHT, h, EGL_NONE };
    if (nativeWindow) { S.sf = eglCreateWindowSurface(S.dpy, cfg, (EGLNativeWindowType)nativeWindow, nullptr); S.win = true; }
    else S.sf = eglCreatePbufferSurface(S.dpy, cfg, pa);
    if (S.sf == EGL_NO_SURFACE) { LOGE("eglCreate*Surface 0x%x", eglGetError()); return false; }
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint xa[] = { 0x3098 /*MAJOR*/, 3, 0x30FB /*MINOR*/, 2, EGL_NONE }; S.cx = eglCreateContext(S.dpy, cfg, EGL_NO_CONTEXT, xa);
    if (S.cx == EGL_NO_CONTEXT) { EGLint xb[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE }; S.cx = eglCreateContext(S.dpy, cfg, EGL_NO_CONTEXT, xb); }
    if (S.cx == EGL_NO_CONTEXT || !eglMakeCurrent(S.dpy, S.sf, S.sf, S.cx)) { LOGE("contexto EGL 0x%x", eglGetError()); return false; }
    if (getenv("P6_NOVSYNC")) eglSwapInterval(S.dpy, 0);
    snprintf(S.info, sizeof S.info, "%s | %s | %s", (const char *)glGetString(GL_VENDOR), (const char *)glGetString(GL_RENDERER), (const char *)glGetString(GL_VERSION));
    LOGE("%s", S.info);
    // MojoShader
    S.mj = MOJOSHADER_glCreateContext("glsles3", LookupGL, nullptr, nullptr, nullptr, nullptr);
    if (!S.mj) { LOGE("MojoShader glCreateContext: %s", MOJOSHADER_glGetError()); return false; }
    MOJOSHADER_glMakeContextCurrent(S.mj);
    // backbuffer
    g9b::B().Add(2, (size_t)w * h * 8, "backbuffer color+depth");
    glGenTextures(1, &S.mainColor); glBindTexture(GL_TEXTURE_2D, S.mainColor); g_bt[g_actUnit] = 0; glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glGenRenderbuffers(1, &S.mainDepth); glBindRenderbuffer(GL_RENDERBUFFER, S.mainDepth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glGenFramebuffers(1, &S.mainFbo); glBindFramebuffer(GL_FRAMEBUFFER, S.mainFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, S.mainColor, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, S.mainDepth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { LOGE("FBO principal incompleto"); return false; }
    glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glDepthMask(1); glStencilMask(0xFF); glClearColor(0, 0, 0, 1); glClearDepthf(1); glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glGenBuffers(1, &S.upVB); glGenBuffers(1, &S.upIB);
    InitRS();
    S.bbColor = SurfBackbuffer(false); S.bbDepth = SurfBackbuffer(true); S.curColor = S.bbColor; S.curDepth = S.bbDepth; S.tw = w; S.th = h; S.flip = false;
    S.vp.X = S.vp.Y = 0; S.vp.Width = w; S.vp.Height = h; S.vp.MinZ = 0; S.vp.MaxZ = 1; S.scissor = { 0, 0, w, h };
    S.ok = true; GLCHK("init"); return true;
}

// ============================================================ texturas
static void EnsureStorage(Tex *t)
{
    if (t->storage) return; t->storage = true; glGenTextures(1, &t->id); glBindTexture(t->target, t->id); g_bt[g_actUnit] = 0;
    if (t->kind == 0 && !t->rt && !t->fi.depth && !(t->usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL))) {
        static unsigned maxdim = getenv("G9_MAXTEX") ? (unsigned)atoi(getenv("G9_MAXTEX")) : 512;
        while (std::max(t->w, t->h) >> t->skip > maxdim && (UINT)t->skip + 1 < t->levels) ++t->skip;
    }
    { size_t sz = 0; int bpp = t->fi.comp ? 4 : t->fi.bpp; if (bpp <= 0) bpp = 4;   // DXT se guarda decodificado a RGBA8
      for (int l = t->skip; l < (int)t->levels; ++l) sz += (size_t)std::max(1u, t->w >> l) * std::max(1u, t->h >> l) * (t->kind == 1 ? std::max(1u, t->d >> l) : 1) * (t->kind == 2 ? 6 : 1) * bpp;
      char d[96]; snprintf(d, sizeof d, "tex k%d %ux%ux%u lv=%u skip=%d fmt=%d rt=%d", t->kind, t->w, t->h, t->d, t->levels, t->skip, (int)t->fmt, (int)t->rt);
      if (g9b::B().Add(t->rt ? 2 : 0, sz, d)) { t->levels = 1 + t->skip; t->w = t->h = 1 << t->skip; t->d = 1; } }   // rechazada: 1x1 para no romper el resto
    if (t->kind == 0) glTexStorage2D(GL_TEXTURE_2D, t->levels - t->skip, t->fi.internal, t->w >> t->skip ? t->w >> t->skip : 1, t->h >> t->skip ? t->h >> t->skip : 1);
    else if (t->kind == 1) glTexStorage3D(GL_TEXTURE_3D, t->levels, t->fi.internal, t->w, t->h, t->d);
    else glTexStorage2D(GL_TEXTURE_CUBE_MAP, t->levels, t->fi.internal, t->w, t->h);
    if (!t->fi.depth) for (int k = 0; k < 4; ++k) if (t->fi.swz[k] != SW_ID[k]) glTexParameteri(t->target, GL_TEXTURE_SWIZZLE_R + k, t->fi.swz[k]);
    GLCHK("TexStorage");
}
static void UploadLevel(Tex *t, int face, int L)
{
    if (t->fi.depth || t->rt) return;
    if (t->kind == 0 && L < t->skip) return;
    size_t idx = (size_t)(t->kind == 2 ? face * t->levels + L : L); if (!t->mem || idx >= t->mem->size()) return;
    const std::vector<uint8_t> &m = (*t->mem)[idx]; UINT lw = std::max(1u, t->w >> L), lh = std::max(1u, t->h >> L), ld = std::max(1u, t->d >> L);
    if (m.size() < LevelSize(t->fmt, lw, lh) * (t->kind == 1 ? ld : 1)) return;
    std::vector<uint8_t> tmp; const void *src = m.data(); GLenum fmt = t->fi.format, type = t->fi.type;
    size_t slice = LevelSize(t->fmt, lw, lh); UINT slices = t->kind == 1 ? ld : 1;
    switch (t->fi.conv) {
    case C_DXT1: case C_DXT3: case C_DXT5: tmp.resize((size_t)lw * lh * 4 * slices); for (UINT s = 0; s < slices; ++s) DecodeDXT(t->fi.conv, m.data() + s * slice, lw, lh, tmp.data() + (size_t)s * lw * lh * 4); src = tmp.data(); fmt = GL_RGBA; type = GL_UNSIGNED_BYTE; break;
    case C_BGRA: case C_BGRX: { size_t n = (size_t)lw * lh * slices; tmp.resize(n * 4); const uint8_t *p = m.data(); for (size_t i = 0; i < n; ++i) { tmp[i * 4] = p[i * 4 + 2]; tmp[i * 4 + 1] = p[i * 4 + 1]; tmp[i * 4 + 2] = p[i * 4]; tmp[i * 4 + 3] = t->fi.conv == C_BGRX ? 255 : p[i * 4 + 3]; } src = tmp.data(); break; }
    case C_A4R4G4B4: { size_t n = (size_t)lw * lh * slices; tmp.resize(n * 4); const uint16_t *p = (const uint16_t *)m.data(); for (size_t i = 0; i < n; ++i) { unsigned v = p[i]; tmp[i * 4] = ((v >> 8) & 15) * 17; tmp[i * 4 + 1] = ((v >> 4) & 15) * 17; tmp[i * 4 + 2] = (v & 15) * 17; tmp[i * 4 + 3] = ((v >> 12) & 15) * 17; } src = tmp.data(); break; }
    case C_A1R5G5B5: { size_t n = (size_t)lw * lh * slices; tmp.resize(n * 4); const uint16_t *p = (const uint16_t *)m.data(); for (size_t i = 0; i < n; ++i) { unsigned v = p[i]; unsigned r = (v >> 10) & 31, g = (v >> 5) & 31, b = v & 31; tmp[i * 4] = (r << 3) | (r >> 2); tmp[i * 4 + 1] = (g << 3) | (g >> 2); tmp[i * 4 + 2] = (b << 3) | (b >> 2); tmp[i * 4 + 3] = (v & 0x8000) ? 255 : 0; } src = tmp.data(); break; }
    default: break;
    }
    { static size_t up = 0; static int nu = 0; up += (size_t)lw * lh * 4 * slices; if (++nu % 300 == 0) LOGE("[glbudget] subidas de nivel=%d decodificado acumulado=%zu MB", nu, up >> 20); }
    glBindTexture(t->target, t->id); g_bt[g_actUnit] = 0;
    if (t->kind == 0) glTexSubImage2D(GL_TEXTURE_2D, L - t->skip, 0, 0, lw, lh, fmt, type, src);
    else if (t->kind == 2) glTexSubImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, L, 0, 0, lw, lh, fmt, type, src);
    else glTexSubImage3D(GL_TEXTURE_3D, L, 0, 0, 0, lw, lh, ld, fmt, type, src);
    GLCHK("TexSubImage");
}
static void EnsureTex(Tex *t)
{
    double et0_ = ColdNow(); struct TG { double t0; Tex *t; ~TG() { double d = ColdNow() - t0; if (d > 0.05) { g_coldTex += d; ++g_nTex; } } } tg_{ et0_, t };
    EnsureStorage(t);
    for (size_t i = 0; i < t->dirty.size(); ++i) if (t->dirty[i]) { t->dirty[i] = 0; int face = t->kind == 2 ? (int)(i / t->levels) : 0, L = (int)(i % t->levels); UploadLevel(t, face, L); }
}
Tex *TexCreate(int kind, UINT w, UINT h, UINT d, UINT levels, DWORD usage, D3DFORMAT fmt, std::vector<std::vector<uint8_t>> *mem)
{
    if (!S.ok) return nullptr;
    Tex *t = new Tex(); t->kind = kind; t->w = w; t->h = kind == 2 ? w : h; t->d = d; t->levels = levels ? levels : 1; t->usage = usage; t->fmt = fmt; t->fi = GetFmt(fmt); t->id = 0; t->storage = false;
    t->target = kind == 0 ? GL_TEXTURE_2D : kind == 1 ? GL_TEXTURE_3D : GL_TEXTURE_CUBE_MAP; t->rt = (usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)) != 0; t->mem = mem;
    t->dirty.assign((kind == 2 ? 6 : 1) * t->levels, 0);
    if (t->fi.conv == C_NONE && !t->fi.depth) Warn("formato de textura sin soporte " + std::to_string((unsigned)fmt));
    return t;
}
void TexDirty(Tex *t, int face, int level) { if (!t) return; size_t i = (size_t)(t->kind == 2 ? face * t->levels + level : level); if (i < t->dirty.size()) t->dirty[i] = 1; }

// ============================================================ superficies
Surf *SurfBackbuffer(bool depth) { Surf *s = new Surf(); memset((void *)s, 0, sizeof *s); s->kind = depth ? 1 : 0; s->w = S.W; s->h = S.H; s->depth = depth; return s; }
Surf *SurfFromTex(Tex *t, int face, int level, UINT w, UINT h) { Surf *s = new Surf(); memset((void *)s, 0, sizeof *s); s->kind = 2; s->tex = t; s->face = face; s->level = level; s->w = w; s->h = h; s->fmt = t->fmt; s->depth = t->fi.depth; return s; }
Surf *SurfCreate(UINT w, UINT h, D3DFORMAT fmt, bool depth)
{
    Surf *s = new Surf(); memset((void *)s, 0, sizeof *s); s->kind = 3; s->w = w; s->h = h; s->fmt = fmt; s->depth = depth; FmtInfo fi = GetFmt(fmt);
    if (!S.ok) return s;
    { char d[64]; snprintf(d, sizeof d, "RB %ux%u fmt=%d depth=%d", w, h, (int)fmt, (int)depth); if (g9b::B().Add(2, (size_t)w * h * (fi.bpp > 0 ? fi.bpp : 4), d)) return s; }
    glGenRenderbuffers(1, &s->rb); glBindRenderbuffer(GL_RENDERBUFFER, s->rb); glRenderbufferStorage(GL_RENDERBUFFER, depth ? (fi.depth ? fi.internal : GL_DEPTH24_STENCIL8) : fi.internal, w, h); return s;
}
static std::string SurfKey(Surf *s)
{
    if (!s) return "-"; char b[64];
    if (s->kind == 3) snprintf(b, sizeof b, "rb%u", s->rb); else if (s->kind == 2) snprintf(b, sizeof b, "t%p.%d.%d", (void *)s->tex, s->face, s->level); else snprintf(b, sizeof b, "bb%d", s->kind);
    return b;
}
static void AttachSurf(Surf *s, GLenum att)
{
    if (s->kind == 3) glFramebufferRenderbuffer(GL_FRAMEBUFFER, att, GL_RENDERBUFFER, s->rb);
    else { EnsureStorage(s->tex); GLenum tg = s->tex->kind == 2 ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + s->face : GL_TEXTURE_2D; glFramebufferTexture2D(GL_FRAMEBUFFER, att, tg, s->tex->id, s->level); }
}
static bool g_stDirty = true;   // true tras tocar el estado GL fuera de ApplyRenderState (Clear, BindTarget, Present, init)
static void BindTarget()
{
    g_stDirty = true;
    Surf *c = S.curColor, *d = S.curDepth; bool bbc = !c || c->kind == 0, bbd = !d || d->kind == 1;
    if (bbc && bbd) { glBindFramebuffer(GL_FRAMEBUFFER, S.mainFbo); }
    else {
        std::string key = SurfKey(c) + "|" + SurfKey(d); auto it = S.fbos.find(key); GLuint f;
        if (it == S.fbos.end()) {
            glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
            if (c && !bbc) AttachSurf(c, GL_COLOR_ATTACHMENT0); else if (bbc) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, S.mainColor, 0);
            if (d && !bbd) { bool st = d->kind == 3 ? true : d->tex->fi.stencil; AttachSurf(d, st ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT); }
            if (!c) { GLenum none = GL_NONE; glDrawBuffers(1, &none); }
            GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER); if (st != GL_FRAMEBUFFER_COMPLETE) Warn("FBO incompleto " + key + " 0x" + std::to_string(st));
            S.fbos[key] = f;
        } else { f = it->second; glBindFramebuffer(GL_FRAMEBUFFER, f); }
    }
    if (c) { S.tw = c->w; S.th = c->h; } else if (d) { S.tw = d->w; S.th = d->h; }
    S.flip = c && c->kind != 0;
}
static void ResetViewport() { S.vp.X = S.vp.Y = 0; S.vp.Width = S.tw; S.vp.Height = S.th; S.vp.MinZ = 0; S.vp.MaxZ = 1; S.scissor = { 0, 0, S.tw, S.th }; }
void SetRenderTarget(DWORD i, Surf *s) { if (i != 0 || !S.ok) return; S.curColor = s; BindTarget(); ResetViewport(); }
void SetDepthStencil(Surf *s) { if (!S.ok) return; S.curDepth = s; BindTarget(); }

// ============================================================ buffers
Buf *BufCreate(bool index, UINT len, DWORD usage, const uint8_t *mem, D3DFORMAT ifmt)
{
    if (!S.ok) return nullptr; Buf *b = new Buf(); b->index = index; b->len = len; b->usage = usage; b->mem = mem; b->ifmt = ifmt; b->id = 0; b->dlo = 0; b->dhi = 0; b->storage = false; b->lflags = 0; return b;
}
void BufDirty(Buf *b, UINT off, UINT len, DWORD fl)
{
    if (!b) return; if (b->dhi == 0) b->lflags = fl; else b->lflags |= fl; if (len == 0 || off + len > b->len) len = b->len - off;
    if (b->dhi == 0) { b->dlo = off; b->dhi = off + len; } else { b->dlo = std::min(b->dlo, off); b->dhi = std::max(b->dhi, off + len); }
}
static GLuint BufGL(Buf *b)
{
    GLenum tg = b->index ? GL_ELEMENT_ARRAY_BUFFER : GL_ARRAY_BUFFER;
    if (!b->storage) { b->storage = true; glGenBuffers(1, &b->id); glBindBuffer(tg, b->id); { char d[64]; snprintf(d, sizeof d, "%s len=%u", b->index ? "IB" : "VB", b->len); if (g9b::B().Add(1, b->len, d)) { b->dhi = 0; return 0; } } glBufferData(tg, b->len, b->mem, (b->usage & D3DUSAGE_DYNAMIC) ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW); b->dhi = 0; }
    else if (b->dhi) {
        glBindBuffer(tg, b->id); static const bool noUnsync = getenv("G9_NOUNSYNC") != nullptr; UINT n = b->dhi - b->dlo;
        if (!noUnsync && (b->usage & D3DUSAGE_DYNAMIC)) {   // H1: sin esto el driver copia el buffer entero (2 MB) por cada subida sobre un IB aun en uso
            if (b->lflags & D3DLOCK_DISCARD) glBufferData(tg, b->len, nullptr, GL_DYNAMIC_DRAW);   // orphaning
            void *m = (b->lflags & (D3DLOCK_NOOVERWRITE | D3DLOCK_DISCARD)) ? glMapBufferRange(tg, b->dlo, n, GL_MAP_WRITE_BIT | GL_MAP_UNSYNCHRONIZED_BIT | GL_MAP_INVALIDATE_RANGE_BIT) : nullptr;
            if (m) { memcpy(m, b->mem + b->dlo, n); glUnmapBuffer(tg); } else glBufferSubData(tg, b->dlo, n, b->mem + b->dlo);
        } else glBufferSubData(tg, b->dlo, n, b->mem + b->dlo);
        b->dhi = 0; }
    return b->id;
}

// ============================================================ shaders y decl
Shader *ShaderCreate(bool vs, const DWORD *code, unsigned dwords) { Shader *s = new Shader(); s->vs = vs; s->bad = false; if (code) s->code.assign(code, code + dwords); return s; }
Decl *DeclCreate(const D3DVERTEXELEMENT9 *el, unsigned n)
{
    Decl *d = new Decl(); d->el.assign(el, el + n); std::vector<std::pair<int, int>> cols;
    for (auto &e : d->el) if (e.Type == D3DDECLTYPE_D3DCOLOR) cols.push_back({ e.Usage, e.UsageIndex });
    std::sort(cols.begin(), cols.end()); cols.erase(std::unique(cols.begin(), cols.end()), cols.end());
    for (auto &c : cols) { char b[16]; snprintf(b, sizeof b, "%d.%d;", c.first, c.second); d->colorKey += b; MOJOSHADER_swizzle sw; sw.usage = (MOJOSHADER_usage)c.first; sw.index = c.second; sw.swizzles[0] = 2; sw.swizzles[1] = 1; sw.swizzles[2] = 0; sw.swizzles[3] = 3; d->swz.push_back(sw); }
    return d;
}
static MOJOSHADER_glShader *Compile(Shader *s, Decl *d)
{
    std::string key = (s->vs && d) ? d->colorKey : "";
    auto it = s->variants.find(key); if (it != s->variants.end()) return it->second;
    const MOJOSHADER_swizzle *sw = (s->vs && d && !d->swz.empty()) ? d->swz.data() : nullptr; unsigned nsw = sw ? (unsigned)d->swz.size() : 0;
    double cc0_ = ColdNow(); ++g_nCompile;
    MOJOSHADER_glShader *m = MOJOSHADER_glCompileShader((const unsigned char *)s->code.data(), (unsigned)s->code.size() * 4, sw, nsw, nullptr, 0);
    g_coldCompile += ColdNow() - cc0_;
    if (!m) Warn(std::string(s->vs ? "VS" : "PS") + " no compila: " + MOJOSHADER_glGetError());
    else if (S.dumpDir) { const MOJOSHADER_parseData *pd = MOJOSHADER_glGetShaderParseData(m); char p[512]; snprintf(p, sizeof p, "%s/%s_%p_%s.glsl", S.dumpDir, s->vs ? "vs" : "ps", (void *)s, key.c_str()); FILE *f = fopen(p, "wb"); if (f) { fwrite(pd->output, 1, pd->output_len, f); fclose(f); } }
    s->variants[key] = m; return m;
}

// ============================================================ estado
void SetRS(D3DRENDERSTATETYPE s, DWORD v) { if (S.ok && s < 256) S.rs[s] = v; }
void SetSampler(DWORD s, D3DSAMPLERSTATETYPE t, DWORD v)
{
    if (!S.ok || s >= 16) return; SamplerSt &x = S.ss[s];
    switch (t) { case D3DSAMP_ADDRESSU: x.addr[0] = v; break; case D3DSAMP_ADDRESSV: x.addr[1] = v; break; case D3DSAMP_ADDRESSW: x.addr[2] = v; break; case D3DSAMP_BORDERCOLOR: x.border = v; break;
    case D3DSAMP_MAGFILTER: x.mag = v; break; case D3DSAMP_MINFILTER: x.min = v; break; case D3DSAMP_MIPFILTER: x.mip = v; break; case D3DSAMP_MIPMAPLODBIAS: x.lodbias = v; break;
    case D3DSAMP_MAXMIPLEVEL: x.maxmip = v; break; case D3DSAMP_MAXANISOTROPY: x.aniso = v; break; case D3DSAMP_SRGBTEXTURE: x.srgb = v; break; default: break; }
}
void SetViewport(const D3DVIEWPORT9 *v) { if (S.ok) S.vp = *v; }
void SetScissor(const RECT *r) { if (S.ok) S.scissor = *r; }
void SetTexture(DWORD s, Tex *t) { if (S.ok && s < 16) S.tex[s] = t; }
void SetVS(Shader *s) { S.vs = s; } void SetPS(Shader *s) { S.ps = s; } void SetDecl(Decl *d) { S.decl = d; }
void SetStream(UINT n, Buf *b, UINT off, UINT stride) { if (n < 4) { S.vb[n] = b; S.vbOff[n] = off; S.vbStride[n] = stride; } }
void SetIndices(Buf *b) { S.ib = b; }
void SetVSConstF(UINT r, const float *d, UINT n) { if (getenv("P4_LOGCONST")) LOGE("VSC r=%u n=%u %g %g %g %g", r, n, d[0], d[1], d[2], d[3]); if (S.ok) MOJOSHADER_glSetVertexShaderUniformF(r, d, n); }
void SetPSConstF(UINT r, const float *d, UINT n) { if (S.ok) MOJOSHADER_glSetPixelShaderUniformF(r, d, n); }
void SetVSConstI(UINT r, const int *d, UINT n) { if (S.ok) MOJOSHADER_glSetVertexShaderUniformI(r, d, n); }
void SetPSConstI(UINT r, const int *d, UINT n) { if (S.ok) MOJOSHADER_glSetPixelShaderUniformI(r, d, n); }
void SetVSConstB(UINT r, const int *d, UINT n) { if (S.ok) MOJOSHADER_glSetVertexShaderUniformB(r, d, n); }
void SetPSConstB(UINT r, const int *d, UINT n) { if (S.ok) MOJOSHADER_glSetPixelShaderUniformB(r, d, n); }

// ---- traduccion de enums
static GLenum CmpFunc(DWORD c) { switch (c) { case D3DCMP_NEVER: return GL_NEVER; case D3DCMP_LESS: return GL_LESS; case D3DCMP_EQUAL: return GL_EQUAL; case D3DCMP_LESSEQUAL: return GL_LEQUAL; case D3DCMP_GREATER: return GL_GREATER; case D3DCMP_NOTEQUAL: return GL_NOTEQUAL; case D3DCMP_GREATEREQUAL: return GL_GEQUAL; default: return GL_ALWAYS; } }
static GLenum BlendFac(DWORD b) { switch (b) { case D3DBLEND_ZERO: return GL_ZERO; case D3DBLEND_ONE: return GL_ONE; case D3DBLEND_SRCCOLOR: return GL_SRC_COLOR; case D3DBLEND_INVSRCCOLOR: return GL_ONE_MINUS_SRC_COLOR; case D3DBLEND_SRCALPHA: return GL_SRC_ALPHA; case D3DBLEND_INVSRCALPHA: return GL_ONE_MINUS_SRC_ALPHA; case D3DBLEND_DESTALPHA: return GL_DST_ALPHA; case D3DBLEND_INVDESTALPHA: return GL_ONE_MINUS_DST_ALPHA; case D3DBLEND_DESTCOLOR: return GL_DST_COLOR; case D3DBLEND_INVDESTCOLOR: return GL_ONE_MINUS_DST_COLOR; case D3DBLEND_SRCALPHASAT: return GL_SRC_ALPHA_SATURATE; case D3DBLEND_BLENDFACTOR: return GL_CONSTANT_COLOR; case D3DBLEND_INVBLENDFACTOR: return GL_ONE_MINUS_CONSTANT_COLOR; default: return GL_ONE; } }
static GLenum BlendOp(DWORD o) { switch (o) { case D3DBLENDOP_SUBTRACT: return GL_FUNC_SUBTRACT; case D3DBLENDOP_REVSUBTRACT: return GL_FUNC_REVERSE_SUBTRACT; case D3DBLENDOP_MIN: return GL_MIN; case D3DBLENDOP_MAX: return GL_MAX; default: return GL_FUNC_ADD; } }
static GLenum StOp(DWORD o) { switch (o) { case D3DSTENCILOP_ZERO: return GL_ZERO; case D3DSTENCILOP_REPLACE: return GL_REPLACE; case D3DSTENCILOP_INCRSAT: return GL_INCR; case D3DSTENCILOP_DECRSAT: return GL_DECR; case D3DSTENCILOP_INVERT: return GL_INVERT; case D3DSTENCILOP_INCR: return GL_INCR_WRAP; case D3DSTENCILOP_DECR: return GL_DECR_WRAP; default: return GL_KEEP; } }
static GLenum Addr(DWORD a) { switch (a) { case D3DTADDRESS_MIRROR: case D3DTADDRESS_MIRRORONCE: return GL_MIRRORED_REPEAT; case D3DTADDRESS_CLAMP: return GL_CLAMP_TO_EDGE; case D3DTADDRESS_BORDER: return GL_CLAMP_TO_BORDER; default: return GL_REPEAT; } }

static void ApplyRenderState()
{
    const DWORD *r = S.rs;
    {   // sin cambios desde el ultimo draw: no se reenvia nada (G9_NOSTATECACHE=1 lo desactiva)
        static DWORD lrs[256]; static decltype(S.vp) lvp; static decltype(S.scissor) lsc; static bool lflip, lhd; static int ltw, lth; static const bool off = getenv("G9_NOSTATECACHE") != nullptr;
        bool hd0 = S.curDepth != nullptr;
        if (!off && !g_stDirty && !memcmp(lrs, r, sizeof lrs) && !memcmp(&lvp, &S.vp, sizeof lvp) && !memcmp(&lsc, &S.scissor, sizeof lsc) && lflip == S.flip && lhd == hd0 && ltw == S.tw && lth == S.th) return;
        memcpy(lrs, r, sizeof lrs); memcpy(&lvp, &S.vp, sizeof lvp); memcpy(&lsc, &S.scissor, sizeof lsc); lflip = S.flip; lhd = hd0; ltw = S.tw; lth = S.th; g_stDirty = false;
    }
    // viewport / scissor (D3D arriba->abajo; backbuffer: GL abajo->arriba)
    auto Y = [&](int y, int h) { return S.flip ? y : S.th - y - h; };
    glViewport(S.vp.X, Y(S.vp.Y, S.vp.Height), S.vp.Width, S.vp.Height); glDepthRangef(S.vp.MinZ, S.vp.MaxZ);
    if (r[D3DRS_SCISSORTESTENABLE]) { glEnable(GL_SCISSOR_TEST); glScissor(S.scissor.left, Y(S.scissor.top, S.scissor.bottom - S.scissor.top), S.scissor.right - S.scissor.left, S.scissor.bottom - S.scissor.top); } else glDisable(GL_SCISSOR_TEST);
    // blend
    if (r[D3DRS_ALPHABLENDENABLE]) {
        glEnable(GL_BLEND); DWORD sa = r[D3DRS_SEPARATEALPHABLENDENABLE] ? r[D3DRS_SRCBLENDALPHA] : r[D3DRS_SRCBLEND], da = r[D3DRS_SEPARATEALPHABLENDENABLE] ? r[D3DRS_DESTBLENDALPHA] : r[D3DRS_DESTBLEND];
        DWORD oa = r[D3DRS_SEPARATEALPHABLENDENABLE] ? r[D3DRS_BLENDOPALPHA] : r[D3DRS_BLENDOP];
        DWORD sc = r[D3DRS_SRCBLEND], dc = r[D3DRS_DESTBLEND]; if (sc == D3DBLEND_BOTHSRCALPHA) { sc = D3DBLEND_SRCALPHA; dc = D3DBLEND_INVSRCALPHA; } if (sa == D3DBLEND_BOTHSRCALPHA) { sa = D3DBLEND_SRCALPHA; da = D3DBLEND_INVSRCALPHA; }
        glBlendEquationSeparate(BlendOp(r[D3DRS_BLENDOP]), BlendOp(oa)); glBlendFuncSeparate(BlendFac(sc), BlendFac(dc), BlendFac(sa), BlendFac(da));
        DWORD bf = r[D3DRS_BLENDFACTOR]; glBlendColor(((bf >> 16) & 255) / 255.f, ((bf >> 8) & 255) / 255.f, (bf & 255) / 255.f, ((bf >> 24) & 255) / 255.f);
    } else glDisable(GL_BLEND);
    // depth
    bool hasDepth = S.curDepth != nullptr;
    if (r[D3DRS_ZENABLE] && hasDepth) { glEnable(GL_DEPTH_TEST); glDepthFunc(CmpFunc(r[D3DRS_ZFUNC])); } else glDisable(GL_DEPTH_TEST);
    glDepthMask(r[D3DRS_ZWRITEENABLE] && hasDepth ? GL_TRUE : GL_FALSE);
    float slope, bias; memcpy(&slope, &r[D3DRS_SLOPESCALEDEPTHBIAS], 4); memcpy(&bias, &r[D3DRS_DEPTHBIAS], 4);
    if (slope != 0 || bias != 0) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(slope, bias * 16777216.0f); } else glDisable(GL_POLYGON_OFFSET_FILL);
    // cull: D3DCULL_CW descarta las caras en sentido horario (GL front=CCW => cull BACK); con target volteado se invierte
    glFrontFace(GL_CCW);
    if (r[D3DRS_CULLMODE] == D3DCULL_NONE) glDisable(GL_CULL_FACE);
    else { glEnable(GL_CULL_FACE); bool cw = r[D3DRS_CULLMODE] == D3DCULL_CW; if (S.flip) cw = !cw; glCullFace(cw ? GL_BACK : GL_FRONT); }
    DWORD cm = r[D3DRS_COLORWRITEENABLE]; glColorMask(cm & 1, cm & 2, cm & 4, cm & 8);
    // stencil
    if (r[D3DRS_STENCILENABLE] && hasDepth) {
        glEnable(GL_STENCIL_TEST); GLenum cwFace = S.flip ? GL_FRONT : GL_BACK, ccwFace = S.flip ? GL_BACK : GL_FRONT; bool two = r[D3DRS_TWOSIDEDSTENCILMODE] != 0;
        glStencilFuncSeparate(cwFace, CmpFunc(r[D3DRS_STENCILFUNC]), r[D3DRS_STENCILREF], r[D3DRS_STENCILMASK]); glStencilOpSeparate(cwFace, StOp(r[D3DRS_STENCILFAIL]), StOp(r[D3DRS_STENCILZFAIL]), StOp(r[D3DRS_STENCILPASS]));
        if (two) { glStencilFuncSeparate(ccwFace, CmpFunc(r[D3DRS_CCW_STENCILFUNC]), r[D3DRS_STENCILREF], r[D3DRS_STENCILMASK]); glStencilOpSeparate(ccwFace, StOp(r[D3DRS_CCW_STENCILFAIL]), StOp(r[D3DRS_CCW_STENCILZFAIL]), StOp(r[D3DRS_CCW_STENCILPASS])); }
        else { glStencilFuncSeparate(ccwFace, CmpFunc(r[D3DRS_STENCILFUNC]), r[D3DRS_STENCILREF], r[D3DRS_STENCILMASK]); glStencilOpSeparate(ccwFace, StOp(r[D3DRS_STENCILFAIL]), StOp(r[D3DRS_STENCILZFAIL]), StOp(r[D3DRS_STENCILPASS])); }
        glStencilMask(r[D3DRS_STENCILWRITEMASK]);
    } else glDisable(GL_STENCIL_TEST);
}

static GLuint GetSampler(const SamplerSt &s, bool mipmapped)
{
    uint64_t k = 0; auto put = [&](uint64_t v, int bits) { k = (k << bits) | (v & ((1ull << bits) - 1)); };
    put(s.addr[0], 3); put(s.addr[1], 3); put(s.addr[2], 3); put(s.mag, 3); put(s.min, 3); put(s.mip, 3); put(s.maxmip, 5); put(s.aniso, 5); put(mipmapped, 1); uint64_t key = k;
    if (s.addr[0] == D3DTADDRESS_BORDER || s.addr[1] == D3DTADDRESS_BORDER || s.addr[2] == D3DTADDRESS_BORDER) key ^= (uint64_t)s.border << 32;
    auto it = S.samplers.find(key); if (it != S.samplers.end()) return it->second;
    GLuint o; glGenSamplers(1, &o);
    glSamplerParameteri(o, GL_TEXTURE_WRAP_S, Addr(s.addr[0])); glSamplerParameteri(o, GL_TEXTURE_WRAP_T, Addr(s.addr[1])); glSamplerParameteri(o, GL_TEXTURE_WRAP_R, Addr(s.addr[2]));
    bool minLin = s.min != D3DTEXF_POINT && s.min != D3DTEXF_NONE, mipOn = s.mip != D3DTEXF_NONE && mipmapped, mipLin = s.mip == D3DTEXF_LINEAR || s.mip > D3DTEXF_LINEAR;
    GLenum mn = minLin ? (mipOn ? (mipLin ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST) : GL_LINEAR) : (mipOn ? (mipLin ? GL_NEAREST_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_NEAREST) : GL_NEAREST);
    glSamplerParameteri(o, GL_TEXTURE_MIN_FILTER, mn); glSamplerParameteri(o, GL_TEXTURE_MAG_FILTER, (s.mag == D3DTEXF_POINT || s.mag == D3DTEXF_NONE) ? GL_NEAREST : GL_LINEAR);
    glSamplerParameterf(o, GL_TEXTURE_MIN_LOD, (float)s.maxmip);
    if (s.min == D3DTEXF_ANISOTROPIC || s.mag == D3DTEXF_ANISOTROPIC) { glSamplerParameterf(o, 0x84FE /*GL_TEXTURE_MAX_ANISOTROPY_EXT*/, (float)std::max<DWORD>(1, s.aniso)); glGetError(); }
    float bc[4] = { ((s.border >> 16) & 255) / 255.f, ((s.border >> 8) & 255) / 255.f, (s.border & 255) / 255.f, ((s.border >> 24) & 255) / 255.f }; glSamplerParameterfv(o, GL_TEXTURE_BORDER_COLOR, bc);
    S.samplers[key] = o; return o;
}

// ---- atributos
static bool SetAttr(const D3DVERTEXELEMENT9 &e, UINT stride, size_t base)
{
    unsigned n = 4; MOJOSHADER_attributeType ty = MOJOSHADER_ATTRIBUTE_FLOAT; int norm = 0;
    switch (e.Type) {
    case D3DDECLTYPE_FLOAT1: n = 1; break; case D3DDECLTYPE_FLOAT2: n = 2; break; case D3DDECLTYPE_FLOAT3: n = 3; break; case D3DDECLTYPE_FLOAT4: n = 4; break;
    case D3DDECLTYPE_D3DCOLOR: ty = MOJOSHADER_ATTRIBUTE_UBYTE; norm = 1; break;     // BGRA: el VS se compila con swizzle zyxw
    case D3DDECLTYPE_UBYTE4: ty = MOJOSHADER_ATTRIBUTE_UBYTE; break; case D3DDECLTYPE_UBYTE4N: ty = MOJOSHADER_ATTRIBUTE_UBYTE; norm = 1; break;
    case D3DDECLTYPE_SHORT2: n = 2; ty = MOJOSHADER_ATTRIBUTE_SHORT; break; case D3DDECLTYPE_SHORT4: ty = MOJOSHADER_ATTRIBUTE_SHORT; break;
    case D3DDECLTYPE_SHORT2N: n = 2; ty = MOJOSHADER_ATTRIBUTE_SHORT; norm = 1; break; case D3DDECLTYPE_SHORT4N: ty = MOJOSHADER_ATTRIBUTE_SHORT; norm = 1; break;
    case D3DDECLTYPE_USHORT2N: n = 2; ty = MOJOSHADER_ATTRIBUTE_USHORT; norm = 1; break; case D3DDECLTYPE_USHORT4N: ty = MOJOSHADER_ATTRIBUTE_USHORT; norm = 1; break;
    case D3DDECLTYPE_FLOAT16_2: n = 2; ty = MOJOSHADER_ATTRIBUTE_HALF_FLOAT; break; case D3DDECLTYPE_FLOAT16_4: ty = MOJOSHADER_ATTRIBUTE_HALF_FLOAT; break;
    default: Warn("tipo de vertice sin soporte " + std::to_string((int)e.Type)); return false;
    }
    MOJOSHADER_glSetVertexAttribute((MOJOSHADER_usage)e.Usage, e.UsageIndex, n, ty, norm, stride, (const void *)(base + e.Offset)); return true;
}

static GLenum PrimMode(D3DPRIMITIVETYPE t, UINT prims, UINT *count)
{
    switch (t) { case D3DPT_POINTLIST: *count = prims; return GL_POINTS; case D3DPT_LINELIST: *count = prims * 2; return GL_LINES; case D3DPT_LINESTRIP: *count = prims + 1; return GL_LINE_STRIP;
    case D3DPT_TRIANGLESTRIP: *count = prims + 2; return GL_TRIANGLE_STRIP; case D3DPT_TRIANGLEFAN: *count = prims + 2; return GL_TRIANGLE_FAN; default: *count = prims * 3; return GL_TRIANGLES; }
}

// Prepara programa, uniforms, atributos, texturas y estado. vbOverride: stream 0 desde un VBO propio (UP).
static long RssKB() { static const bool on = getenv("G9_PHASES") != nullptr; if (!on) return 0; long a = 0, r = 0; if (FILE *f = fopen("/proc/self/statm", "r")) { if (fscanf(f, "%ld %ld", &a, &r) != 2) r = 0; fclose(f); } return r * 4; }
static long g_ph[7], g_last = 0; static const char *g_phn[7] = { "compilar+enlazar", "atributos/buffers", "uniformes", "texturas", "estado", "draw", "FUERA(motor/trace)" };
static void PhaseLog() { static int n = 0; if (++n % 50) return; LOGE("[glbudget] RSS acumulada por fase (MB): %s=%ld %s=%ld %s=%ld %s=%ld %s=%ld %s=%ld %s=%ld RSS=%ldMB draws=%d", g_phn[0], g_ph[0] >> 10, g_phn[1], g_ph[1] >> 10, g_phn[2], g_ph[2] >> 10, g_phn[3], g_ph[3] >> 10, g_phn[4], g_ph[4] >> 10, g_phn[5], g_ph[5] >> 10, g_phn[6], g_ph[6] >> 10, RssKB() >> 10, S.draws); }
static double g_pt[7]; static bool g_prof = getenv("G9_PROF") != nullptr;
static inline double NowMs() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
#define PT(i) do { if (g_prof) { double n_ = NowMs(); g_pt[i] += n_ - pt0_; pt0_ = n_; } } while (0)
static bool Prepare(GLuint upVBO, UINT upStride)
{
    double pt0_ = g_prof ? NowMs() : 0;
    if (!S.vs || !S.ps || !S.decl) { ++S.skipped; return false; }
    long r0 = RssKB(); if (g_last) g_ph[6] += r0 - g_last;
    MOJOSHADER_glShader *vm = Compile(S.vs, S.decl), *pm = Compile(S.ps, nullptr);
    if (!vm || !pm) { ++S.skipped; return false; }
    auto key = std::make_pair(vm, pm); auto pit = S.progs.find(key); MOJOSHADER_glProgram *pg;
    if (pit == S.progs.end()) { double ll0_ = ColdNow(); pg = MOJOSHADER_glLinkProgram(vm, pm); g_coldLink += ColdNow() - ll0_; ++g_nLink; { static int np = 0; if (getenv("G9_PHASES") && (++np % 25 == 0 || np < 4)) { long rs = 0; if (FILE *f = fopen("/proc/self/statm", "r")) { long a; if (fscanf(f, "%ld %ld", &a, &rs) != 2) rs = 0; fclose(f); } LOGE("[glbudget] programas enlazados=%d RSS=%ld MB (glbudget total=%zu MB)", np, rs * 4 / 1024, g9b::B().total >> 20); } } if (!pg) Warn(std::string("enlace falla: ") + MOJOSHADER_glGetError()); S.progs[key] = pg; } else pg = pit->second;
    if (!pg) { ++S.skipped; return false; }
    PT(0);
    MOJOSHADER_glBindProgram(pg); { long r = RssKB(); g_ph[0] += r - r0; r0 = r; }
    // atributos
    for (auto &e : S.decl->el) {
        if (e.Stream >= 4) continue; GLuint buf; UINT stride; size_t base;
        if (upVBO && e.Stream == 0) { buf = upVBO; stride = upStride; base = 0; }
        else { Buf *b = S.vb[e.Stream]; if (!b) continue; buf = BufGL(b); stride = S.vbStride[e.Stream]; base = S.vbOff[e.Stream]; }
        glBindBuffer(GL_ARRAY_BUFFER, buf); SetAttr(e, stride, base);
    }
    { long r = RssKB(); g_ph[1] += r - r0; r0 = r; }
    PT(1);
    MOJOSHADER_glProgramReady(); PT(2);
    bool rtb = S.flip; MOJOSHADER_glProgramViewportInfo(S.vp.Width, S.vp.Height, S.tw, S.th, rtb ? 1 : 0);
    // uniforms propios del parche (vpHalf, alphaTest)
    static std::unordered_map<MOJOSHADER_glProgram *, GLint> curOf; GLint cur; { auto ci = curOf.find(pg); if (ci != curOf.end()) cur = ci->second; else { cur = 0; glGetIntegerv(GL_CURRENT_PROGRAM, &cur); curOf[pg] = cur; } }
    G::ProgLoc &pl = S.locs[cur];
    if (pl.half == -2) { pl.half = glGetUniformLocation(cur, "vpHalf"); pl.at = glGetUniformLocation(cur, "alphaTest"); }
    if (pl.half >= 0) { float hv[2] = { 1.0f / S.vp.Width, (rtb ? 1.0f : -1.0f) / S.vp.Height }; if (hv[0] != pl.hv[0] || hv[1] != pl.hv[1]) { glUniform2f(pl.half, hv[0], hv[1]); pl.hv[0] = hv[0]; pl.hv[1] = hv[1]; } }
    if (pl.at >= 0) { float av[2] = { S.rs[D3DRS_ALPHATESTENABLE] ? (float)S.rs[D3DRS_ALPHAFUNC] : 0.f, (float)(S.rs[D3DRS_ALPHAREF] & 255) }; if (av[0] != pl.av[0] || av[1] != pl.av[1]) { glUniform2f(pl.at, av[0], av[1]); pl.av[0] = av[0]; pl.av[1] = av[1]; } }
    { long r = RssKB(); g_ph[2] += r - r0; r0 = r; }
    PT(3);
    // texturas + samplers
    for (int u = 0; u < 16; ++u) {
        Tex *t = S.tex[u]; if (!t) continue; EnsureTex(t);
        static const bool nocache = getenv("G9_NOTEXCACHE") != nullptr; GLuint sm = GetSampler(S.ss[u], t->levels > 1);
        if (nocache || g_bt[u] != t->id || g_btg[u] != (GLuint)t->target) { if (g_actUnit != u) { glActiveTexture(GL_TEXTURE0 + u); g_actUnit = u; } glBindTexture(t->target, t->id); g_bt[u] = t->id; g_btg[u] = t->target; }
        if (nocache || g_bs[u] != sm) { glBindSampler(u, sm); g_bs[u] = sm; }
    }
    { long r = RssKB(); g_ph[3] += r - r0; r0 = r; }
    PT(4);
    ApplyRenderState(); PT(5);
    { long r = RssKB(); g_ph[4] += r - r0; g_last = r; } PhaseLog();
    GLCHK("Prepare"); return true;
}

// ============================================================ dibujo
void Clear(DWORD n, const D3DRECT *rects, DWORD flags, D3DCOLOR c, float z, DWORD st)
{
    if (!S.ok) return; GLbitfield m = 0; g_stDirty = true;
    glColorMask(1, 1, 1, 1); glDepthMask(1); glStencilMask(0xFFFFFFFF);
    if (flags & D3DCLEAR_TARGET) { glClearColor(((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f, ((c >> 24) & 255) / 255.f); m |= GL_COLOR_BUFFER_BIT; }
    if ((flags & D3DCLEAR_ZBUFFER) && S.curDepth) { glClearDepthf(z); m |= GL_DEPTH_BUFFER_BIT; }
    if ((flags & D3DCLEAR_STENCIL) && S.curDepth) { glClearStencil(st); m |= GL_STENCIL_BUFFER_BIT; }
    if (!m) return;
    auto Y = [&](int y, int h) { return S.flip ? y : S.th - y - h; };
    glDisable(GL_SCISSOR_TEST); glViewport(0, 0, S.tw, S.th);
    if (n && rects) { glEnable(GL_SCISSOR_TEST); for (DWORD i = 0; i < n; ++i) { glScissor(rects[i].x1, Y(rects[i].y1, rects[i].y2 - rects[i].y1), rects[i].x2 - rects[i].x1, rects[i].y2 - rects[i].y1); glClear(m); } glDisable(GL_SCISSOR_TEST); }
    else if (S.rs[D3DRS_SCISSORTESTENABLE]) { glEnable(GL_SCISSOR_TEST); glScissor(S.scissor.left, Y(S.scissor.top, S.scissor.bottom - S.scissor.top), S.scissor.right - S.scissor.left, S.scissor.bottom - S.scissor.top); glClear(m); glDisable(GL_SCISSOR_TEST); }
    else glClear(m);
    GLCHK("Clear");
}
void DrawIndexed(D3DPRIMITIVETYPE t, INT baseVertex, UINT minv, UINT nv, UINT start, UINT prims)
{
    if (!S.ok || !S.ib) return;
    static const bool logv = getenv("P4_LOGVERTS") != nullptr; if (logv && S.vb[0]) {   // depuracion: posiciones/colores de los primeros vertices del stream 0
        const uint8_t *m = S.vb[0]->mem + S.vbOff[0] + (size_t)baseVertex * S.vbStride[0]; const uint16_t *ix = (const uint16_t *)S.ib->mem + start;
        for (UINT i = 0; i < nv && i < 4; ++i) { const float *f = (const float *)(m + (size_t)(minv + i) * S.vbStride[0]); LOGE("  v%u pos=(%g %g %g %g) col=%08x tc=(%g %g)", i, f[0], f[1], f[2], f[3], *(const uint32_t *)&f[4], f[5], f[6]); }
        (void)ix;
    }
    if (!Prepare(0, 0)) return; UINT cnt; GLenum mode = PrimMode(t, prims, &cnt); bool i16 = S.ib->ifmt != D3DFMT_INDEX32;
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, BufGL(S.ib));
    { static int nod = getenv("G9_NODRAW") != nullptr, fin = getenv("G9_FINISH") != nullptr; long r0 = RssKB(); if (!nod) glDrawElementsBaseVertex(mode, cnt, i16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, (const void *)(uintptr_t)(start * (i16 ? 2 : 4)), baseVertex); { static int fe2 = getenv("G9_FINISH_EVERY") ? atoi(getenv("G9_FINISH_EVERY")) : 8;   /* causa de los ~2 GB: cola GPU sin tope; ver NOTAS H4 */ if (fin || (fe2 > 0 && S.draws % fe2 == 0)) glFinish(); } g_ph[5] += RssKB() - r0; } ++S.draws; { static int fe = getenv("G9_FLUSH_EVERY") ? atoi(getenv("G9_FLUSH_EVERY")) : 0; if (fe > 0 && S.draws % fe == 0) glFlush(); } GLCHK("DrawIndexed");
}
void Draw(D3DPRIMITIVETYPE t, UINT startVertex, UINT prims)
{
    if (!S.ok) return; if (!Prepare(0, 0)) return; UINT cnt; GLenum mode = PrimMode(t, prims, &cnt); glDrawArrays(mode, startVertex, cnt); ++S.draws; GLCHK("Draw");
}
static bool UpTooBig(size_t n) { if (n <= g9b::B().perRes) return false; static int w = 0; if (w++ < 5) LOGE("[glbudget] DrawUP rechazado: %zu MB > tope por recurso", n >> 20); return true; }
void DrawUP(D3DPRIMITIVETYPE t, UINT prims, const void *verts, UINT stride)
{
    if (!S.ok) return; UINT cnt; GLenum mode = PrimMode(t, prims, &cnt);
    if (UpTooBig((size_t)cnt * stride)) return;
    glBindBuffer(GL_ARRAY_BUFFER, S.upVB); glBufferData(GL_ARRAY_BUFFER, (size_t)cnt * stride, verts, GL_STREAM_DRAW);
    if (!Prepare(S.upVB, stride)) return; glDrawArrays(mode, 0, cnt); ++S.draws; GLCHK("DrawUP");
}
void DrawIndexedUP(D3DPRIMITIVETYPE t, UINT minv, UINT nv, UINT prims, const void *idx, D3DFORMAT ifmt, const void *verts, UINT stride)
{
    if (!S.ok) return; UINT cnt; GLenum mode = PrimMode(t, prims, &cnt); bool i16 = ifmt != D3DFMT_INDEX32;
    if (UpTooBig((size_t)(minv + nv) * stride) || UpTooBig((size_t)cnt * 4)) return;
    glBindBuffer(GL_ARRAY_BUFFER, S.upVB); glBufferData(GL_ARRAY_BUFFER, (size_t)(minv + nv) * stride, verts, GL_STREAM_DRAW);
    if (!Prepare(S.upVB, stride)) return;
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, S.upIB); glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)cnt * (i16 ? 2 : 4), idx, GL_STREAM_DRAW);
    glDrawElements(mode, cnt, i16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, nullptr); ++S.draws; GLCHK("DrawIndexedUP");
}
void Present()
{
    if (!S.ok) return;
    if (S.win && S.sf == EGL_NO_SURFACE) { glFlush(); return; }   // ventana perdida (app en segundo plano)
    { static int nfr = 0; if (getenv("G9_PROF") && ++nfr <= 3) { glFinish(); fprintf(stderr, "[COLD] tras frame %d: compilar shaders=%.0f ms (%d) | enlazar programas=%.0f ms (%d) | subir texturas (>0.05ms)=%.0f ms (%d texturas) | t=%.0f ms\n", nfr, g_coldCompile, g_nCompile, g_coldLink, g_nLink, g_coldTex, g_nTex, ColdNow()); } }
    { static int ff = getenv("G9_FINISH_FRAME") != nullptr, prof = getenv("G9_PROF") != nullptr;
      static double tPrev = 0, aCpu = 0, aFin = 0; static int nF = 0, dr0 = 0;
      auto nowMs = []() { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; };
      if (prof) { double t0 = nowMs(); if (tPrev > 0) { aCpu += t0 - tPrev; } glFinish(); double t1 = nowMs(); aFin += t1 - t0; tPrev = t1;
        if (++nF == 60) { fprintf(stderr, "[PROF] 60 frames: CPU(emision)=%.2f ms  espera GPU(glFinish)=%.2f ms  total=%.2f ms  draws/frame=%d | Prepare: prog=%.2f attr=%.2f ProgramReady(uniformes)=%.2f tex=%.2f estado=%.2f ms/frame\n", aCpu / 60, aFin / 60, (aCpu + aFin) / 60, (S.draws - dr0) / 60, g_pt[0] / 60, g_pt[1] / 60, g_pt[2] / 60, g_pt[4] / 60, g_pt[5] / 60); memset(g_pt, 0, sizeof g_pt); nF = 0; aCpu = aFin = 0; dr0 = S.draws; } }
      else if (ff) glFinish(); }   // sincronizacion por frame (alternativa a FINISH_EVERY)
    if (!S.win) { glFlush(); if (g_glDebug) LOGE("Present: draws=%d omitidos=%d", S.draws, S.skipped); return; }
    // ventana real: backbuffer (FBO, fijo al arrancar) -> superficie EGL con letterbox (el tamano de la superficie puede cambiar)
    EGLint sw = 0, sh = 0; eglQuerySurface(S.dpy, S.sf, EGL_WIDTH, &sw); eglQuerySurface(S.dpy, S.sf, EGL_HEIGHT, &sh);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0); glBindFramebuffer(GL_READ_FRAMEBUFFER, S.mainFbo);
    glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1); glViewport(0, 0, sw, sh);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    float sc = std::min((float)sw / S.W, (float)sh / S.H); int dw = (int)(S.W * sc), dh = (int)(S.H * sc), dx = (sw - dw) / 2, dy = (sh - dh) / 2;
    glBlitFramebuffer(0, 0, S.W, S.H, dx, dy, dx + dw, dy + dh, GL_COLOR_BUFFER_BIT, GL_LINEAR);   // mismo convenio de origen GL en FBO y ventana: sin volteo
    eglSwapBuffers(S.dpy, S.sf);
    BindTarget();
}
void SetWindow(void *w)
{
    if (!S.ok || !S.win) return;
    if (!w) { if (S.sf != EGL_NO_SURFACE) { eglMakeCurrent(S.dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, S.cx); eglDestroySurface(S.dpy, S.sf); S.sf = EGL_NO_SURFACE; } return; }
    if (S.sf != EGL_NO_SURFACE) eglDestroySurface(S.dpy, S.sf);
    S.sf = eglCreateWindowSurface(S.dpy, S.cfg, (EGLNativeWindowType)w, nullptr); eglMakeCurrent(S.dpy, S.sf, S.sf, S.cx);
}
int SurfaceWidth() { EGLint v = 0; if (S.ok && S.sf != EGL_NO_SURFACE) eglQuerySurface(S.dpy, S.sf, EGL_WIDTH, &v); return v; }
int SurfaceHeight() { EGLint v = 0; if (S.ok && S.sf != EGL_NO_SURFACE) eglQuerySurface(S.dpy, S.sf, EGL_HEIGHT, &v); return v; }

// ============================================================ volcado
bool ReadbackRGBA(std::vector<uint8_t> &out, int *w, int *h)
{
    if (!S.ok) return false; glFinish(); glBindFramebuffer(GL_FRAMEBUFFER, S.mainFbo); std::vector<uint8_t> raw((size_t)S.W * S.H * 4);
    glReadBuffer(GL_COLOR_ATTACHMENT0); glReadPixels(0, 0, S.W, S.H, GL_RGBA, GL_UNSIGNED_BYTE, raw.data()); GLCHK("ReadPixels");
    out.resize(raw.size()); for (int y = 0; y < S.H; ++y) memcpy(&out[(size_t)y * S.W * 4], &raw[(size_t)(S.H - 1 - y) * S.W * 4], (size_t)S.W * 4);
    *w = S.W; *h = S.H; return true;
}
static void PutBE(std::vector<uint8_t> &v, uint32_t x) { v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x); }
static void Chunk(FILE *f, const char *tag, const std::vector<uint8_t> &d)
{
    std::vector<uint8_t> h; PutBE(h, (uint32_t)d.size()); fwrite(h.data(), 1, 4, f); fwrite(tag, 1, 4, f); if (!d.empty()) fwrite(d.data(), 1, d.size(), f);
    uLong c = crc32(0, (const Bytef *)tag, 4); if (!d.empty()) c = crc32(c, d.data(), d.size()); std::vector<uint8_t> t; PutBE(t, (uint32_t)c); fwrite(t.data(), 1, 4, f);
}
bool ReadbackPNG(const char *path, int *w, int *h)
{
    std::vector<uint8_t> px; if (!ReadbackRGBA(px, w, h)) return false;
    if (getenv("P4_KEEPALPHA") == nullptr) for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;   // la captura es de depuracion: alfa del backbuffer ignorado (los visores lo componen sobre blanco)
    std::vector<uint8_t> rows; rows.reserve((size_t)(*w * 4 + 1) * *h); for (int y = 0; y < *h; ++y) { rows.push_back(0); rows.insert(rows.end(), &px[(size_t)y * *w * 4], &px[(size_t)y * *w * 4] + *w * 4); }
    uLongf cl = compressBound(rows.size()); std::vector<uint8_t> z(cl); if (compress2(z.data(), &cl, rows.data(), rows.size(), 6) != Z_OK) return false; z.resize(cl);
    FILE *f = fopen(path, "wb"); if (!f) return false; static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 }; fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ih; PutBE(ih, *w); PutBE(ih, *h); ih.push_back(8); ih.push_back(6); ih.push_back(0); ih.push_back(0); ih.push_back(0);
    Chunk(f, "IHDR", ih); Chunk(f, "IDAT", z); Chunk(f, "IEND", {}); fclose(f); return true;
}
}  // namespace g9
