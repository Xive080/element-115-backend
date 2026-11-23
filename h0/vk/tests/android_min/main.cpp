// android_min [T08b] -- APK minimo (NativeActivity, sin Java): presenta un patron ESTATICO y verificable con el backend Vulkan.
// Patron (backbuffer 1280x720, igual en todos los frames, por eso cualquier screencap es comparable):
//   fondo gris (64,64,64); cuadrantes: arriba-izq ROJO, arriba-der VERDE, abajo-izq AZUL, abajo-der AMARILLO; cuadro central BLANCO.
//   Sus rectangulos son asimetricos a proposito (una rotacion/espejo mal hecha se nota). Ver tests/android_min/verify_android.py.
// Presenta SIN PARAR a ~60 fps (no se detiene en el frame 300): asi una rotacion posterior pasa por WsiAcquire y recrea la swapchain.
// Marcas en logcat (etiqueta v9min): "FRAMES300 ..." al llegar al frame 300 (sirve de disparador del screencap) y cada 300 frames
// "frame N surface=WxH". swapchains_recreadas NO lo imprime la app (g9_api no lo expone): se obtiene del log de la WSI
// ("wsi: swapchain ... (recreaciones=K)", etiqueta v9 de logcat) y run_emulator.sh lo cuenta y lo informa.
#include <android_native_app_glue.h>
#include <android/log.h>
#include "../../g9_api.h"
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "v9min", __VA_ARGS__)
static bool s_init = false; static int s_frame = 0;
static void Pattern() {
    g9::Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(64, 64, 64), 1.f, 0);
    struct Q { D3DRECT r; D3DCOLOR c; } qs[] = {
        {{0, 0, 640, 360}, D3DCOLOR_XRGB(255, 0, 0)},
        {{640, 0, 1280, 360}, D3DCOLOR_XRGB(0, 255, 0)},
        {{0, 360, 640, 720}, D3DCOLOR_XRGB(0, 0, 255)},
        {{640, 360, 1280, 720}, D3DCOLOR_XRGB(255, 255, 0)},
        {{560, 300, 720, 420}, D3DCOLOR_XRGB(255, 255, 255)},
    };
    for (auto &q : qs) g9::Clear(1, &q.r, D3DCLEAR_TARGET, q.c, 1.f, 0);
}
static void OnCmd(android_app *app, int32_t cmd) {
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (!app->window) break;
        if (!s_init) { g9::InitDesc d; d.w = 1280; d.h = 720; d.wsi = g9::WSI_ANDROID; d.window = app->window; s_init = g9::InitEx(d); LOG("InitEx=%d %s", (int)s_init, s_init ? g9::Info() : ""); }
        else { g9::SetWindow(app->window); LOG("INIT_WINDOW (re) surface=%dx%d", g9::SurfaceWidth(), g9::SurfaceHeight()); }
        break;
    case APP_CMD_TERM_WINDOW: if (s_init) g9::SetWindow(nullptr); LOG("TERM_WINDOW"); break;
    case APP_CMD_CONFIG_CHANGED: LOG("CONFIG_CHANGED surface=%dx%d", g9::SurfaceWidth(), g9::SurfaceHeight()); break;
    case APP_CMD_WINDOW_RESIZED: LOG("WINDOW_RESIZED surface=%dx%d", g9::SurfaceWidth(), g9::SurfaceHeight()); break;
    }
}
void android_main(android_app *app) {
    app->onAppCmd = OnCmd;
    int lastW = -1, lastH = -1;
    while (!app->destroyRequested) {
        int ev; android_poll_source *src;
        while (ALooper_pollOnce(s_init ? 0 : 100, nullptr, &ev, (void **)&src) >= 0) if (src) src->process(app, src);
        if (!s_init) continue;
        int f = ++s_frame;
        Pattern();
        g9::Present();    // FIFO: bloquea a la frecuencia de la pantalla; si no hay ventana (TERM_WINDOW) no bloquea: no girar en vacio
        int sw = g9::SurfaceWidth(), sh = g9::SurfaceHeight();
        if (sw != lastW || sh != lastH) { LOG("frame %d surface=%dx%d (cambio)", f, sw, sh); lastW = sw; lastH = sh; }
        if (f == 300) LOG("FRAMES300 surface=%dx%d", sw, sh);
        if (f % 300 == 0) LOG("frame %d surface=%dx%d", f, sw, sh);
        if (sw == 0) { struct timespec ts{0, 16000000}; nanosleep(&ts, nullptr); }
    }
    if (s_init) g9::Shutdown();
}
