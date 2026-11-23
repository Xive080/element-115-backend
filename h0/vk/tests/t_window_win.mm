// t_window_win.mm [T08a] -- ayudante de ventana para los tests de WSI del Mac (Cocoa). Va aparte porque Cocoa y compat/Windows.h
// (que fuerza build_vk.sh con -include prelude.h) chocan (in_addr, BOOL): este fichero se compila SIN el prelude y SIN cabeceras Vulkan.
// Interfaz C en t_window_win.h.
#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>
#include "t_window_win.h"

@interface MetalView : NSView @end
@implementation MetalView
- (CALayer *)makeBackingLayer { return [CAMetalLayer layer]; }
- (BOOL)wantsUpdateLayer { return YES; }
@end

static NSWindow *s_win = nil; static CAMetalLayer *s_layer = nil;
void *WinOpen(int w, int h, int withWindow) {
    @autoreleasepool {
        [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        if (withWindow) {
            s_win = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, w, h) styleMask:(NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable) backing:NSBackingStoreBuffered defer:NO];
            MetalView *v = [[MetalView alloc] initWithFrame:NSMakeRect(0, 0, w, h)]; v.wantsLayer = YES; [s_win setContentView:v]; [s_win setTitle:@"T08a t_window"];
            s_layer = (CAMetalLayer *)v.layer; CGFloat sc = s_win.backingScaleFactor; s_layer.contentsScale = sc; s_layer.drawableSize = CGSizeMake(w * sc, h * sc);
            // P4_NOACTIVATE=1 (pruebas automaticas con alguien usando el Mac): la ventana va detras y no roba el foco del teclado
            if (getenv("P4_NOACTIVATE")) [s_win orderBack:nil]; else { [s_win makeKeyAndOrderFront:nil]; [NSApp activateIgnoringOtherApps:YES]; }
            [NSApp finishLaunching]; WinPump();
        } else { s_layer = [CAMetalLayer layer]; s_layer.contentsScale = 1.0; s_layer.bounds = CGRectMake(0, 0, w, h); s_layer.drawableSize = CGSizeMake(w, h); }
    }
    return (__bridge void *)s_layer;
}
void WinPump(void) { @autoreleasepool { for (;;) { NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate distantPast] inMode:NSDefaultRunLoopMode dequeue:YES]; if (!e) break; [NSApp sendEvent:e]; } } }
void WinResize(int w, int h) { @autoreleasepool { if (s_win) { [s_win setContentSize:NSMakeSize(w, h)]; WinPump(); } else { s_layer.bounds = CGRectMake(0, 0, w, h); s_layer.drawableSize = CGSizeMake(w, h); } } }
double WinScale(void) { return s_win ? s_win.backingScaleFactor : 1.0; }
void WinDrawable(int *w, int *h) { *w = (int)s_layer.drawableSize.width; *h = (int)s_layer.drawableSize.height; }
void WinClose(void) { if (s_win) [s_win close]; s_win = nil; s_layer = nil; }
