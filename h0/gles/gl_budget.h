#pragma once
// Contabilidad y topes de memoria GL (buffers + texturas + render targets). Solo cabecera, sin dependencias de GL: se prueba en el Mac
// con gles/test_budget.cpp. Limites por entorno: G9_GLMAX_MB (total, 600) y G9_RESMAX_MB (por recurso, 64). G9_GLMAX_MB=0 desactiva el tope total.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace g9b {
struct Budget {
    size_t total = 0, limit = 600u << 20, perRes = 64u << 20, byKind[4] = {0, 0, 0, 0}, nKind[4] = {0, 0, 0, 0}, biggest = 0; size_t nextLog = 64u << 20;
    bool abortOnLimit = true; char biggestDesc[96] = "";   // abortOnLimit=false: los tests comprueban el retorno
    static const char *KindName(int k) { static const char *n[] = {"textura", "buffer", "render-target", "otro"}; return n[k & 3]; }
    void Configure() { const char *a = getenv("G9_GLMAX_MB"), *b = getenv("G9_RESMAX_MB"); if (a) limit = (size_t)atoll(a) << 20; if (b) perRes = (size_t)atoll(b) << 20; }
    // 0 = ok; 1 = recurso rechazado (excede el tope por recurso, no se reserva); 2 = tope total superado (se aborta si abortOnLimit)
    int Add(int kind, size_t bytes, const char *what) {
        if (perRes && bytes > perRes) { fprintf(stderr, "[glbudget] RECHAZADO %s de %zu MB (> tope por recurso %zu MB): %s\n", KindName(kind), bytes >> 20, perRes >> 20, what); return 1; }
        total += bytes; byKind[kind & 3] += bytes; ++nKind[kind & 3];
        if (bytes > biggest) { biggest = bytes; snprintf(biggestDesc, sizeof biggestDesc, "%s %s", KindName(kind), what); }
        if (total >= nextLog) { nextLog += 64u << 20; Report("progreso"); }
        if (limit && total > limit) { fprintf(stderr, "[glbudget] TOPE TOTAL SUPERADO (%zu MB > %zu MB) al reservar %s de %zu MB: %s\n", total >> 20, limit >> 20, KindName(kind), bytes >> 20, what); Report("tope"); if (abortOnLimit) abort(); return 2; }
        return 0;
    }
    void Report(const char *why) const { fprintf(stderr, "[glbudget] (%s) total=%zu MB tex=%zu MB (%zu) buf=%zu MB (%zu) rt=%zu MB (%zu) mayor=%zu MB [%s]\n", why, total >> 20, byKind[0] >> 20, nKind[0], byKind[1] >> 20, nKind[1], byKind[2] >> 20, nKind[2], biggest >> 20, biggestDesc); }
};
inline Budget &B() { static Budget b; static bool init = false; if (!init) { init = true; b.Configure(); } return b; }
}
