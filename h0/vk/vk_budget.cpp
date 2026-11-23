// vk_budget.cpp [T09] -- ver vk_budget.h
#include "vk_internal.h"
#include <stdlib.h>
#include <string.h>
namespace v9b {
static g9::Stats s_st; static Config s_cfg; static bool s_init = false;
static uint64_t s_cat[C_COUNT], s_peak = 0, s_biggest = 0; static char s_bigDesc[96] = "";
static uint32_t s_rejected = 0;
static int s_overWins = 0; static uint64_t s_winBytes = 0; static double s_winStart = -1; static uint64_t s_lastLog = 0; static FILE *s_csv = nullptr; static bool s_csvTried = false;
static const char *kName[C_COUNT] = {"textura", "buf_estatico", "pool_dinamico", "anillo_subida", "anillo_ubo", "rt", "depth", "transitorio", "staging", "pipeline", "shader_module"};

static void ReadEnv() {
    const char *e; s_cfg = Config();
    if ((e = getenv("V9_MAX_MB"))) s_cfg.maxBytes = (uint64_t)atoll(e) << 20;
    if ((e = getenv("V9_RESMAX_MB"))) s_cfg.resBytes = (uint64_t)atoll(e) << 20;
    if ((e = getenv("V9_DYN_MAX_MB"))) s_cfg.dynBytes = (uint64_t)atoll(e) << 20;
    if ((e = getenv("V9_UPLOAD_MB_FRAME"))) s_cfg.uploadFrame = (uint64_t)atoll(e) << 20;
    if ((e = getenv("V9_UPLOAD_MB_S"))) s_cfg.uploadPerSec = atof(e) * 1048576.0;
    if ((e = getenv("V9_UPLOAD_SUSTAIN"))) s_cfg.uploadSustain = atoi(e) > 0 ? atoi(e) : 1;
    s_init = true;
}
uint32_t Rejected() { return s_rejected; }
bool WouldReject(Cat c, int64_t bytes) { if (!s_init) ReadEnv(); bool isRes = c == C_TEXTURE || c == C_BUF_STATIC || c == C_RT || c == C_DEPTH; return isRes && bytes > 0 && s_cfg.resBytes && (uint64_t)bytes > s_cfg.resBytes; }
Config &Cfg() { if (!s_init) ReadEnv(); return s_cfg; }
g9::Stats &S() { return s_st; }
uint64_t Peak() { return s_peak; }
uint64_t UploadFrameCap() { return Cfg().uploadFrame; }
void Reset() { CsvClose(); s_st = g9::Stats(); memset(s_cat, 0, sizeof s_cat); s_peak = s_biggest = 0; s_rejected = 0; s_bigDesc[0] = 0; s_winBytes = 0; s_winStart = -1; s_overWins = 0; s_lastLog = 0; s_csvTried = false; ReadEnv(); }

void Report(const char *why) {
    fprintf(stderr, "[v9budget] (%s) total=%llu MB pico=%llu MB", why, (unsigned long long)(s_st.bytes_total >> 20), (unsigned long long)(s_peak >> 20));
    for (int i = 0; i < C_COUNT; ++i) if (s_cat[i]) fprintf(stderr, " %s=%llu MB", kName[i], (unsigned long long)(s_cat[i] >> 20));
    fprintf(stderr, " tex=%u buf=%u pipe=%u mod=%u mayor=%llu MB [%s]\n", s_st.n_texture, s_st.n_buf_static, s_st.n_pipeline, s_st.n_shader_module, (unsigned long long)(s_biggest >> 20), s_bigDesc);
}

int Add(Cat c, int64_t bytes, int n, const char *what) {
    if (!s_init) ReadEnv();
    uint64_t *B = nullptr; uint32_t *N = nullptr; bool isRes = false;
    switch (c) {
        case C_TEXTURE: B = &s_st.bytes_texture; N = &s_st.n_texture; isRes = true; break;
        case C_BUF_STATIC: B = &s_st.bytes_buf_static; N = &s_st.n_buf_static; isRes = true; break;
        case C_DYN_POOL: B = &s_st.bytes_dyn_pool; break; case C_RING_UPLOAD: B = &s_st.bytes_ring_upload; break; case C_RING_UBO: B = &s_st.bytes_ring_ubo; break;
        case C_RT: B = &s_st.bytes_rt; isRes = true; break; case C_DEPTH: B = &s_st.bytes_depth; isRes = true; break;
        case C_TRANSIENT: B = &s_st.bytes_transient; break; case C_STAGING: B = &s_st.bytes_staging; break;
        case C_PIPELINE: N = &s_st.n_pipeline; break; case C_SHADER_MODULE: N = &s_st.n_shader_module; break; default: break; }
    if (bytes >= 0) {
        uint64_t ub = (uint64_t)bytes;
        if (isRes && s_cfg.resBytes && ub > s_cfg.resBytes) {
            fprintf(stderr, "[v9budget] RECHAZADO %s de %llu MB (> tope por recurso %llu MB): %s\n", kName[c], (unsigned long long)(ub >> 20), (unsigned long long)(s_cfg.resBytes >> 20), what);
            ++s_rejected; Report("rechazo");
            if (s_cfg.abortOnLimit) abort();   // politica: informe y abort ordenado (diseno 2.8); en tests, retorno 1 sin contabilizar
            return 1;
        }
        if (B) { *B += ub; s_cat[c] += ub; s_st.bytes_total += ub; if (s_st.bytes_total > s_peak) s_peak = s_st.bytes_total; if (ub > s_biggest) { s_biggest = ub; snprintf(s_bigDesc, sizeof s_bigDesc, "%s %s", kName[c], what); } }
        if (N) { if (n >= 0) *N += (uint32_t)n; else { uint32_t d = (uint32_t)(-(int64_t)n); *N = (*N > d) ? *N - d : 0; } }   // bytes==0 con n<0 = baja de contador (ShaderShutdown)
        int rc = 0;
        if (c == C_DYN_POOL && s_cfg.dynBytes && s_st.bytes_dyn_pool > s_cfg.dynBytes) {
            fprintf(stderr, "[v9budget] TOPE POOL DINAMICO SUPERADO (%llu MB > %llu MB): %s\n", (unsigned long long)(s_st.bytes_dyn_pool >> 20), (unsigned long long)(s_cfg.dynBytes >> 20), what);
            Report("tope dyn"); rc = 4; if (s_cfg.abortOnLimit) abort();
        }
        if (s_cfg.maxBytes && s_st.bytes_total > s_cfg.maxBytes) {
            fprintf(stderr, "[v9budget] TOPE TOTAL SUPERADO (%llu MB > %llu MB) al reservar %s de %llu MB: %s\n", (unsigned long long)(s_st.bytes_total >> 20), (unsigned long long)(s_cfg.maxBytes >> 20), kName[c], (unsigned long long)(ub >> 20), what);
            Report("tope"); rc = 2; if (s_cfg.abortOnLimit) abort();
        }
        return rc;
    }
    uint64_t ub = (uint64_t)(-bytes);   // baja: recortada a lo que hay
    if (B) { if (ub > s_cat[c]) ub = s_cat[c]; *B -= ub; s_cat[c] -= ub; s_st.bytes_total -= ub; }
    if (N) { uint32_t d = (uint32_t)(n < 0 ? -(int64_t)n : (int64_t)n); *N = (*N > d) ? *N - d : 0; }   // baja de bytes: el contador siempre baja, con n>0 o n<0
    return 0;
}

const char *CsvHeader() {
    return "frame,upload_bytes,dyn_bytes_written,ring_stalls,passes,loads,draws,pipelines_created,tex_fallback_bytes,readonly_locks,sync_locks,static_relock_inflight,sync_readbacks,"
           "border_nonpreset,lodbias_ignored,cpu_ms_record,gpu_ms,bytes_total,bytes_texture,bytes_buf_static,bytes_dyn_pool,bytes_ring_upload,bytes_ring_ubo,bytes_rt,bytes_depth,"
           "bytes_transient,bytes_staging,n_texture,n_buf_static,n_pipeline,n_shader_module,peak_total";
}
int CsvLine(char *buf, size_t n) {
    const g9::Stats &s = s_st; typedef unsigned long long U;
    return snprintf(buf, n, "%llu,%llu,%llu,%u,%u,%u,%u,%u,%llu,%u,%u,%u,%u,%u,%u,%.3f,%.3f,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%u,%u,%u,%u,%llu",
        (U)s.frame, (U)s.upload_bytes, (U)s.dyn_bytes_written, s.ring_stalls, s.passes, s.loads, s.draws, s.pipelines_created, (U)s.tex_fallback_bytes, s.readonly_locks, s.sync_locks,
        s.static_relock_inflight, s.sync_readbacks, s.border_nonpreset, s.lodbias_ignored, s.cpu_ms_record, s.gpu_ms, (U)s.bytes_total, (U)s.bytes_texture, (U)s.bytes_buf_static,
        (U)s.bytes_dyn_pool, (U)s.bytes_ring_upload, (U)s.bytes_ring_ubo, (U)s.bytes_rt, (U)s.bytes_depth, (U)s.bytes_transient, (U)s.bytes_staging, s.n_texture, s.n_buf_static,
        s.n_pipeline, s.n_shader_module, (U)s_peak);
}
bool CsvOpen(const char *path) { CsvClose(); s_csv = fopen(path, "w"); if (s_csv) fprintf(s_csv, "%s\n", CsvHeader()); return s_csv != nullptr; }
void CsvClose() { if (s_csv) { fclose(s_csv); s_csv = nullptr; } }

int EndFrame(double now) {
    if (!s_init) ReadEnv();
    if (!s_csvTried) { s_csvTried = true; const char *p = getenv("V9_CSV"); if (p && *p) CsvOpen(p); }
    if (s_csv) { char b[768]; CsvLine(b, sizeof b); fprintf(s_csv, "%s\n", b); }
    if (s_st.frame >= s_lastLog + 60) {
        s_lastLog = s_st.frame;
        { static const bool mr = getenv("V9_MEMREPORT") != nullptr; if (mr) { Report("memreport"); v9::MemReport(); } }
        fprintf(stderr, "[v9] f=%llu up=%llu dyn=%llu tot=%llu stalls=%u passes=%u draws=%u pipes=%u ms=%.2f\n", (unsigned long long)s_st.frame, (unsigned long long)s_st.upload_bytes,
                (unsigned long long)s_st.dyn_bytes_written, (unsigned long long)s_st.bytes_total, s_st.ring_stalls, s_st.passes, s_st.draws, s_st.pipelines_created, s_st.cpu_ms_record);
    }
    int rc = 0;   // ritmo sostenido: ventana >= 1 s
    if (s_winStart < 0) { s_winStart = now; s_winBytes = 0; }
    s_winBytes += s_st.upload_bytes;
    double dt = now - s_winStart;
    if (dt >= 1.0) {
        double rate = (double)s_winBytes / dt;
        // OLA 15A: "sostenido" de verdad. La carga (texturas perezosas de la escena + mips altos de la ola 7g) sube ~250 MB en el primer
        // segundo y es una rafaga legitima: en el Fold abortaba a los 247 MB/s. Solo es fallo si el ritmo supera el tope en
        // V9_UPLOAD_SUSTAIN (3) ventanas SEGUIDAS (una fuga de subida por frame no para; una carga si). Cada ventana alta se avisa.
        if (s_cfg.uploadPerSec > 0 && rate > s_cfg.uploadPerSec) {
            ++s_overWins;
            fprintf(stderr, "[v9budget] ritmo de subida alto (%.1f MB/s > %.1f MB/s), ventana %d/%d\n", rate / 1048576.0, s_cfg.uploadPerSec / 1048576.0, s_overWins, s_cfg.uploadSustain);
            if (s_overWins >= s_cfg.uploadSustain) {
                fprintf(stderr, "[v9budget] RITMO DE SUBIDA SUPERADO (%.1f MB/s > %.1f MB/s durante %d s seguidos)\n", rate / 1048576.0, s_cfg.uploadPerSec / 1048576.0, s_overWins);
                Report("ritmo"); rc = 3; if (s_cfg.abortOnLimit) abort();
            }
        } else s_overWins = 0;
        s_winStart = now; s_winBytes = 0;
    }
    return rc;
}
}
namespace g9 {
const Stats &GetStats() { return v9b::S(); }
void ResetFrameStats() {   // solo los campos "por frame"
    Stats &s = v9b::S(); s.upload_bytes = s.dyn_bytes_written = 0; s.ring_stalls = s.passes = s.loads = s.draws = s.pipelines_created = 0; s.tex_fallback_bytes = 0;
    s.readonly_locks = s.sync_locks = s.static_relock_inflight = s.sync_readbacks = s.border_nonpreset = s.lodbias_ignored = 0; s.cpu_ms_record = s.gpu_ms = 0;
}
}
