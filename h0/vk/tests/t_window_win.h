// t_window_win.h [T08a] -- interfaz C del ayudante de ventana (t_window_win.mm). Sin Cocoa ni Vulkan.
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
void *WinOpen(int w, int h, int withWindow);   // devuelve el CAMetalLayer* (de la NSView si withWindow=1, o suelto si 0). w,h en puntos
void WinPump(void);                            // procesa eventos pendientes
void WinResize(int w, int h);                  // ventana: setContentSize; layer suelto: drawableSize = w x h
double WinScale(void);
void WinDrawable(int *w, int *h);              // drawableSize actual del layer, en pixeles
void WinClose(void);
#ifdef __cplusplus
}
#endif
