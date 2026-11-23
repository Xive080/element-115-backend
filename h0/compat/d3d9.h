#pragma once
// H3/P1: cabecera D3D9 para el port arm64. Interfaces como clases CONCRETAS NO virtuales con metodos stub (D3D_OK).
// Tipos/enums/structs: d3d9types.h y d3d9caps.h (copias de mingw-w64/Wine, LGPL, solo uso local). Las clases se
// generan con gen_d3d9.py desde las firmas de d3d9.h. El backend GLES (P4) reemplaza estos stubs por implementacion real.
#include <Windows.h>
#include <string.h>
#ifndef DIRECT3D_VERSION
#define DIRECT3D_VERSION 0x0900
#endif
#define __MSABI_LONG(x) x##L
#define WINBOOL BOOL
#define DECLSPEC_ALIGN(x) alignas(x)
#define MAKE_HRESULT(sev,fac,code) ((HRESULT)(((unsigned long)(sev)<<31)|((unsigned long)(fac)<<16)|((unsigned long)(code))))
#ifndef DEFINE_GUID
#define DEFINE_GUID(n,a,b,c,d,e,f,g,h,i,j,k) static const GUID n={a,b,c,{d,e,f,g,h,i,j,k}}
#endif
typedef struct tagRECT RECT, *LPRECT; typedef const RECT *LPCRECT; typedef struct tagPOINT POINT;
typedef const GUID &REFGUID;
typedef struct tagPALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; } PALETTEENTRY;
typedef struct _RGNDATAHEADER { DWORD dwSize, iType, nCount, nRgnSize; RECT rcBound; } RGNDATAHEADER;
typedef struct _RGNDATA { RGNDATAHEADER rdh; char Buffer[1]; } RGNDATA;
typedef struct HMONITOR__ *HMONITOR;
/*****************************************************************************
 * #defines and error codes
 */
#define D3D_SDK_VERSION                         32
#define D3DADAPTER_DEFAULT                      0
#define D3DENUM_WHQL_LEVEL                      __MSABI_LONG(0x00000002)
#define D3DPRESENT_DONOTWAIT                    __MSABI_LONG(1)
#define D3DPRESENT_LINEAR_CONTENT               __MSABI_LONG(2)
#define D3DPRESENT_BACK_BUFFERS_MAX             __MSABI_LONG(3)
#define D3DPRESENT_BACK_BUFFERS_MAX_EX          __MSABI_LONG(30)
#define D3DSGR_NO_CALIBRATION                   __MSABI_LONG(0x00000000)
#define D3DSGR_CALIBRATE                        __MSABI_LONG(0x00000001)
#define D3DCURSOR_IMMEDIATE_UPDATE              __MSABI_LONG(0x00000001)

#define _FACD3D  0x876
#define MAKE_D3DHRESULT( code )                 MAKE_HRESULT( 1, _FACD3D, code )
#define MAKE_D3DSTATUS( code )                  MAKE_HRESULT( 0, _FACD3D, code )

/*****************************************************************************
 * Direct3D Errors
 */
#define D3D_OK                                  S_OK
#define D3DERR_WRONGTEXTUREFORMAT               MAKE_D3DHRESULT(2072)
#define D3DERR_UNSUPPORTEDCOLOROPERATION        MAKE_D3DHRESULT(2073)
#define D3DERR_UNSUPPORTEDCOLORARG              MAKE_D3DHRESULT(2074)
#define D3DERR_UNSUPPORTEDALPHAOPERATION        MAKE_D3DHRESULT(2075)
#define D3DERR_UNSUPPORTEDALPHAARG              MAKE_D3DHRESULT(2076)
#define D3DERR_TOOMANYOPERATIONS                MAKE_D3DHRESULT(2077)
#define D3DERR_CONFLICTINGTEXTUREFILTER         MAKE_D3DHRESULT(2078)
#define D3DERR_UNSUPPORTEDFACTORVALUE           MAKE_D3DHRESULT(2079)
#define D3DERR_CONFLICTINGRENDERSTATE           MAKE_D3DHRESULT(2081)
#define D3DERR_UNSUPPORTEDTEXTUREFILTER         MAKE_D3DHRESULT(2082)
#define D3DERR_CONFLICTINGTEXTUREPALETTE        MAKE_D3DHRESULT(2086)
#define D3DERR_DRIVERINTERNALERROR              MAKE_D3DHRESULT(2087)
#define D3DERR_NOTFOUND                         MAKE_D3DHRESULT(2150)
#define D3DERR_MOREDATA                         MAKE_D3DHRESULT(2151)
#define D3DERR_DEVICELOST                       MAKE_D3DHRESULT(2152)
#define D3DERR_DEVICENOTRESET                   MAKE_D3DHRESULT(2153)
#define D3DERR_NOTAVAILABLE                     MAKE_D3DHRESULT(2154)
#define D3DERR_OUTOFVIDEOMEMORY                 MAKE_D3DHRESULT(380)
#define D3DERR_INVALIDDEVICE                    MAKE_D3DHRESULT(2155)
#define D3DERR_INVALIDCALL                      MAKE_D3DHRESULT(2156)
#define D3DERR_DRIVERINVALIDCALL                MAKE_D3DHRESULT(2157)
#define D3DERR_WASSTILLDRAWING                  MAKE_D3DHRESULT(540)
#define D3DOK_NOAUTOGEN                         MAKE_D3DSTATUS(2159)

#define D3DERR_DEVICEREMOVED                    MAKE_D3DHRESULT(2160)
#define D3DERR_DEVICEHUNG                       MAKE_D3DHRESULT(2164)
#define S_NOT_RESIDENT                          MAKE_D3DSTATUS(2165)
#define S_RESIDENT_IN_SHARED_MEMORY             MAKE_D3DSTATUS(2166)
#define S_PRESENT_MODE_CHANGED                  MAKE_D3DSTATUS(2167)
#define S_PRESENT_OCCLUDED                      MAKE_D3DSTATUS(2168)
#define D3DERR_UNSUPPORTEDOVERLAY               MAKE_D3DHRESULT(2171)
#define D3DERR_UNSUPPORTEDOVERLAYFORMAT         MAKE_D3DHRESULT(2172)
#define D3DERR_CANNOTPROTECTCONTENT             MAKE_D3DHRESULT(2173)
#define D3DERR_UNSUPPORTEDCRYPTO                MAKE_D3DHRESULT(2174)
#define D3DERR_PRESENT_STATISTICS_DISJOINT      MAKE_D3DHRESULT(2180)


/*****************************************************************************
 * Predeclare the interfaces
 */










typedef IUnknown D3D9Unknown;
typedef struct IDirect3D9 *LPDIRECT3D9; typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;
typedef struct IDirect3DResource9 *LPDIRECT3DRESOURCE9; typedef struct IDirect3DVertexBuffer9 *LPDIRECT3DVERTEXBUFFER9;
typedef struct IDirect3DIndexBuffer9 *LPDIRECT3DINDEXBUFFER9; typedef struct IDirect3DSurface9 *LPDIRECT3DSURFACE9;
typedef struct IDirect3DBaseTexture9 *LPDIRECT3DBASETEXTURE9; typedef struct IDirect3DTexture9 *LPDIRECT3DTEXTURE9;
typedef struct IDirect3DCubeTexture9 *LPDIRECT3DCUBETEXTURE9; typedef struct IDirect3DVolumeTexture9 *LPDIRECT3DVOLUMETEXTURE9;
typedef struct IDirect3DVertexDeclaration9 *LPDIRECT3DVERTEXDECLARATION9; typedef struct IDirect3DVertexShader9 *LPDIRECT3DVERTEXSHADER9;
typedef struct IDirect3DPixelShader9 *LPDIRECT3DPIXELSHADER9; typedef struct IDirect3DQuery9 *LPDIRECT3DQUERY9;
typedef struct IDirect3DSwapChain9 *LPDIRECT3DSWAPCHAIN9; typedef struct IDirect3DVolume9 *LPDIRECT3DVOLUME9;
typedef struct IDirect3DStateBlock9 *LPDIRECT3DSTATEBLOCK9;
struct ID3DXBuffer;
#include "d3d9types.h"
#include "d3d9caps.h"
#if defined(__LP64__)
#include <universal/ptr32.h>   // PtrRt32<T> para las sobrecargas Create* (campo de 4 bytes del asset)
#endif
#ifdef D3D9_TRACE
#include "d3d9_ifaces_trace.inc"   // harness2: metodos declarados, definidos en harness2/trace.cpp (+ d3d9_trace_defaults.inc weak)
void d3dtrace_default(const char *name);
#else
#include "d3d9_ifaces.inc"
#endif
inline IDirect3D9 *Direct3DCreate9(UINT) { static IDirect3D9 d; return &d; }

// --- P3 (harness2): 9Ex y constantes de CreateDevice que usa r_init.cpp (el camino 9Ex no se ejecuta)
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x40
#define D3DCREATE_MULTITHREADED 0x4
struct IDirect3DDevice9Ex : IDirect3DDevice9 {};
struct IDirect3D9Ex : IDirect3D9 { HRESULT CreateDeviceEx(UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *, void *, IDirect3DDevice9Ex **) { return D3DERR_NOTAVAILABLE; } };
inline HRESULT Direct3DCreate9Ex(UINT, IDirect3D9Ex **pp) { *pp = 0; return D3DERR_NOTAVAILABLE; }
int NvAPI_Stereo_CreateHandleFromIUnknown(IDirect3DDevice9 *, void **);

// --- P4: macros/funciones de Windows que usa rb_draw3d.cpp
#ifndef FAILED
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#endif
inline int D3DPERF_BeginEvent(D3DCOLOR, const wchar_t *) { return 0; }
inline int D3DPERF_EndEvent() { return 0; }
inline void D3DPERF_SetMarker(D3DCOLOR, const wchar_t *) {}
