// t_budget.cpp [T09] -- pruebas del presupuesto (sin Vulkan): topes, ritmo MB/s, CSV, coste por Add. Analogo de gles/test_budget.cpp.
#include "vk_budget.h"
#include <assert.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <stdlib.h>
#include <string.h>
using namespace v9b;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FALLO %s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
static int count_char(const char *s, char c) { int n = 0; for (; *s; ++s) n += *s == c; return n; }
int main() {
    unsetenv("V9_MAX_MB"); unsetenv("V9_RESMAX_MB"); unsetenv("V9_DYN_MAX_MB"); unsetenv("V9_UPLOAD_MB_S"); unsetenv("V9_CSV");
    Reset(); Cfg().abortOnLimit = false;
    // 0. valores por defecto
    CHECK(Cfg().maxBytes == (400ull << 20) && Cfg().resBytes == (32ull << 20) && Cfg().dynBytes == (64ull << 20) && Cfg().uploadFrame == (16ull << 20));
    // 1. tope por recurso: rechazado, no suma
    CHECK(Add(C_TEXTURE, 10 << 20, 1, "tex ok") == 0);
    CHECK(Add(C_BUF_STATIC, 33ll << 20, 1, "vb enorme") == 1);
    CHECK(S().bytes_total == (10u << 20) && S().n_buf_static == 0 && S().bytes_buf_static == 0);
    CHECK(Add(C_RING_UPLOAD, 48ll << 20, 1, "anillo") == 0);            // los anillos no son "recurso": sin tope por recurso
    CHECK(Add(C_RING_UPLOAD, -(48ll << 20), -1, "anillo") == 0);
    // 2. tope total (400 MB)
    for (int i = 0; i < 11; ++i) CHECK(Add(C_TEXTURE, 32 << 20, 1, "tex") == 0);   // 10 + 352 = 362
    CHECK(Add(C_TEXTURE, 32 << 20, 1, "tex") == 0);                                 // 394
    CHECK(Add(C_TEXTURE, 8 << 20, 1, "tex") == 2);                                  // 402 > 400
    CHECK(S().bytes_total == (402ull << 20) && Peak() == (402ull << 20));
    // 3. bajas: nunca fallan, no desbordan
    CHECK(Add(C_TEXTURE, -(8ll << 20), -1, "baja") == 0 && S().bytes_total == (394ull << 20));
    CHECK(Add(C_STAGING, -(5ll << 20), -1, "baja de mas") == 0 && S().bytes_staging == 0 && S().bytes_total == (394ull << 20));
    CHECK(Peak() == (402ull << 20));
    // 4. tope del pool dinamico (64 MB)
    Reset(); Cfg().abortOnLimit = false;
    for (int i = 0; i < 32; ++i) CHECK(Add(C_DYN_POOL, 2 << 20, 1, "blk") == 0);    // 64 MB justos
    CHECK(Add(C_DYN_POOL, 2 << 20, 1, "blk") == 4);
    // 5. ritmo sostenido: 300 MB/s durante >1 s con tope 200 -> 3 ; 100 MB/s -> 0
    Reset(); Cfg().abortOnLimit = false; int rc = 0; double t = 0;
    for (int f = 0; f < 70; ++f) { t += 1.0 / 60; S().upload_bytes = (5ull << 20); S().frame++; rc |= EndFrame(t); }   // 5 MB * 60 = 300 MB/s, 1 ventana
    CHECK(rc == 0);   // OLA 15A: una sola ventana alta (rafaga de carga) solo avisa
    for (int f = 0; f < 180; ++f) { t += 1.0 / 60; S().upload_bytes = (5ull << 20); S().frame++; rc |= EndFrame(t); }   // 3+ ventanas seguidas
    CHECK(rc == 3);
    Reset(); Cfg().abortOnLimit = false; rc = 0; t = 0;   // rafaga de 2 s y luego calma: no aborta
    for (int f = 0; f < 600; ++f) { t += 1.0 / 60; S().upload_bytes = f < 125 ? (5ull << 20) : (1ull << 20); S().frame++; rc |= EndFrame(t); }
    CHECK(rc == 0);
    Reset(); Cfg().abortOnLimit = false; rc = 0; t = 0;
    for (int f = 0; f < 200; ++f) { t += 1.0 / 60; S().upload_bytes = (1ull << 20) + (1ull << 19); S().frame++; rc |= EndFrame(t); }   // 90 MB/s
    CHECK(rc == 0);
    // 6. entorno
    setenv("V9_MAX_MB", "123", 1); setenv("V9_RESMAX_MB", "7", 1); setenv("V9_UPLOAD_MB_S", "50", 1); Reset();
    CHECK(Cfg().maxBytes == (123ull << 20) && Cfg().resBytes == (7ull << 20) && Cfg().uploadPerSec == 50.0 * 1048576.0);
    unsetenv("V9_MAX_MB"); unsetenv("V9_RESMAX_MB"); unsetenv("V9_UPLOAD_MB_S"); Reset(); Cfg().abortOnLimit = false;
    // 7. CSV: columnas documentadas
    const char *path = getenv("T9_CSV_OUT") ? getenv("T9_CSV_OUT") : "t_budget.csv";
    setenv("V9_CSV", path, 1); Reset(); Cfg().abortOnLimit = false;
    Add(C_TEXTURE, 4 << 20, 1, "t"); Add(C_PIPELINE, 0, 1, "p");
    for (int f = 1; f <= 3; ++f) { S().frame = f; S().draws = 10 * f; S().upload_bytes = 1000 * f; EndFrame(f / 60.0); g9::ResetFrameStats(); }
    CsvClose();
    FILE *fp = fopen(path, "r"); CHECK(fp);
    char l0[1024], l1[1024], l3[1024]; CHECK(fgets(l0, sizeof l0, fp) && fgets(l1, sizeof l1, fp) && fgets(l1, sizeof l1, fp) && fgets(l3, sizeof l3, fp)); fclose(fp);
    l0[strcspn(l0, "\n")] = 0; l3[strcspn(l3, "\n")] = 0;
    CHECK(strcmp(l0, CsvHeader()) == 0);
    int cols = count_char(CsvHeader(), ',') + 1; CHECK(cols == 32);
    CHECK(count_char(l3, ',') + 1 == cols);
    CHECK(strncmp(l3, "3,3000,0,0,0,0,30,0,", 20) == 0);   // frame 3, upload 3000, draws 30
    printf("CSV: %d columnas; cabecera: %s\n      fila frame 3: %s\n", cols, l0, l3);
    unsetenv("V9_CSV");
    // 8. coste por Add (alta y baja alternas, dos categorias)
    Reset(); Cfg().abortOnLimit = false;
    const int N = 4000000; auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) { Add((i & 1) ? C_BUF_STATIC : C_TEXTURE, (i & 2) ? -4096 : 4096, (i & 2) ? -1 : 1, "x"); }
    auto t1 = std::chrono::steady_clock::now();
    double ns = std::chrono::duration<double, std::nano>(t1 - t0).count() / N;
    printf("coste por Add: %.2f ns (N=%d)\n", ns, N);
    CHECK(ns < 50.0);
    // 9. T09b: contadores en bajas
    Reset(); Cfg().abortOnLimit = false;
    Add(C_SHADER_MODULE, 100, 2, "sh"); CHECK(S().n_shader_module == 2);
    Add(C_SHADER_MODULE, 0, -2, "sh"); CHECK(S().n_shader_module == 0);
    Add(C_SHADER_MODULE, 0, -2, "sh de mas"); CHECK(S().n_shader_module == 0);          // sin desbordar
    Add(C_TEXTURE, 4096, 1, "t"); Add(C_TEXTURE, 4096, 1, "t"); CHECK(S().n_texture == 2);
    Add(C_TEXTURE, -4096, 1, "baja n por defecto"); CHECK(S().n_texture == 1 && S().bytes_texture == 4096);
    Add(C_TEXTURE, -4096, -1, "baja"); Add(C_TEXTURE, -4096, 1, "baja de mas"); CHECK(S().n_texture == 0 && S().bytes_texture == 0 && S().bytes_total == 0);
    // 10. T09b: politica de tope por recurso
    CHECK(WouldReject(C_TEXTURE, 33ll << 20) && !WouldReject(C_TEXTURE, 32ll << 20) && !WouldReject(C_RING_UPLOAD, 99ll << 20));
    CHECK(Add(C_TEXTURE, 33ll << 20, 1, "gorda") == 1 && Rejected() == 1 && S().n_texture == 0 && S().bytes_total == 0);
    CHECK(Add(C_RT, 40ll << 20, 1, "rt gordo") == 1 && Rejected() == 2);
    { Cfg().resBytes = 0; CHECK(!WouldReject(C_TEXTURE, 99ll << 20)); Cfg().resBytes = 32ull << 20; }
    // con abortOnLimit (defecto) el rechazo aborta: se verifica en un hijo
    fflush(0); pid_t pid = fork();
    if (pid == 0) { freopen("/dev/null", "w", stderr); Cfg().abortOnLimit = true; Add(C_TEXTURE, 33ll << 20, 1, "gorda"); _exit(0); }
    int st = 0; waitpid(pid, &st, 0); CHECK(WIFSIGNALED(st) && WTERMSIG(st) == SIGABRT);
    puts("T09b: rechazo con abortOnLimit => SIGABRT verificado");
    puts("OK t_budget"); return 0;
}
