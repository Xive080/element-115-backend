#pragma once
// vk_budget.h [T09] -- contabilidad de memoria, topes, ritmo de subida y contadores por frame (sustituye a gles/gl_budget.h).
// Compatible con la interfaz provisional de T00: v9b::Add(Cat,bytes,n,what) y v9b::S() conservan firma. AMPLIADA con Config/Reset/EndFrame/Csv.
//
// Topes (env, iguales en Mac y Fold; 0 desactiva el tope):
//   V9_MAX_MB (400) total vivo | V9_RESMAX_MB (32) por recurso: SOLO C_TEXTURE, C_BUF_STATIC, C_RT, C_DEPTH
//   (anillos y pool dinamico no cuentan como "recurso") | V9_DYN_MAX_MB (64) pool dinamico (C_DYN_POOL) |
//   V9_UPLOAD_MB_FRAME (16) ritmo de subida por frame: solo se EXPONE (UploadFrameCap) para que vk_texture lo use como ritmo, no aborta |
//   V9_UPLOAD_MB_S (200) subida sostenida (ventana ~1 s, ver EndFrame): aborta si se supera V9_UPLOAD_SUSTAIN (3) ventanas seguidas (la rafaga de carga solo avisa).
// Codigos de retorno de Add: 0 ok | 1 recurso rechazado (> tope por recurso; NO se contabiliza, el llamador no debe crearlo) |
//   2 tope total superado | 4 tope del pool dinamico superado.   (2 y 4 se contabilizan; abortan si cfg.abortOnLimit)
// Bajas (bytes<0) nunca fallan; se recortan a 0 por categoria (no hay desbordamiento).
// EndFrame(nowSeconds) devuelve 0 ok | 3 ritmo sostenido superado.
#include "g9_api.h"
namespace v9b {
enum Cat { C_TEXTURE, C_BUF_STATIC, C_DYN_POOL, C_RING_UPLOAD, C_RING_UBO, C_RT, C_DEPTH, C_TRANSIENT, C_STAGING, C_PIPELINE, C_SHADER_MODULE, C_COUNT };
struct Config {
    uint64_t maxBytes = 400ull << 20, resBytes = 32ull << 20, dynBytes = 64ull << 20, uploadFrame = 16ull << 20;
    double uploadPerSec = 200.0 * 1048576.0;
    int uploadSustain = 3;         // OLA 15A: ventanas de 1 s seguidas por encima de uploadPerSec antes de abortar (V9_UPLOAD_SUSTAIN)
    bool abortOnLimit = true;      // los tests lo ponen a false
};
Config &Cfg();                     // la primera llamada lee el entorno
void Reset();                      // pone contadores/pico/ventana a 0 y vuelve a leer el entorno (tests)
// Politica al superar topes (T09b): rc 1 (> tope por recurso) con abortOnLimit => informe + abort() (diseno 2.8); sin abortOnLimit devuelve 1,
// NO contabiliza y cuenta en Rejected(). WouldReject() permite comprobar ANTES de crear el recurso para degradar (p.ej. textura 1x1) en vez de abortar.
// Baja de contador: n<0, o bytes<0 (con cualquier signo de n: baja |n|); bytes==0 con n<0 tambien baja. Nunca desborda (recorta a 0).
bool WouldReject(Cat c, int64_t bytes);
uint32_t Rejected();
int Add(Cat c, int64_t bytes, int n = 1, const char *what = "");
g9::Stats &S();                    // contadores vivos (los mismos que devuelve g9::GetStats)
uint64_t Peak();                   // maximo de bytes_total
uint64_t UploadFrameCap();         // V9_UPLOAD_MB_FRAME en bytes
int EndFrame(double nowSeconds);   // llamar una vez por frame (vk_frame, antes de ResetFrameStats): ventana MB/s, linea [v9] cada 60 frames, CSV
void Report(const char *why);      // resumen por categoria a stderr
const char *CsvHeader();           // cabecera documentada (columnas separadas por coma)
int CsvLine(char *buf, size_t n);  // fila con los valores del frame actual (mismo orden que la cabecera); devuelve longitud
bool CsvOpen(const char *path);    // V9_CSV=ruta lo abre solo en el primer EndFrame
void CsvClose();
}
