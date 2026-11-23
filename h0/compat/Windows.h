#pragma once
#include <stdint.h>
#include <stddef.h>
typedef uint32_t DWORD; typedef uint16_t WORD; typedef uint8_t BYTE;
typedef int32_t LONG; typedef uint32_t ULONG; typedef int BOOL;
typedef void *HANDLE, *HWND, *HINSTANCE, *HMODULE, *HDC, *HGLRC, *LPVOID, *PVOID;
typedef const void *LPCVOID; typedef char *LPSTR; typedef const char *LPCSTR;
typedef wchar_t *LPWSTR; typedef const wchar_t *LPCWSTR;
typedef DWORD *LPDWORD; typedef BYTE *LPBYTE; typedef long long LONGLONG;
typedef unsigned long long ULONGLONG; typedef uintptr_t UINT_PTR, WPARAM; typedef intptr_t LONG_PTR, LPARAM, LRESULT;
typedef unsigned int UINT; typedef int INT; typedef short SHORT; typedef unsigned short USHORT;
typedef HANDLE HRESULT_unused;
typedef long HRESULT;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define MAX_PATH 260
#define WINAPI
#define CALLBACK
#define APIENTRY
#define INFINITE 0xFFFFFFFF
typedef union _LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; LONGLONG QuadPart; } LARGE_INTEGER;
typedef struct _CRITICAL_SECTION { void *p[6]; } CRITICAL_SECTION;
typedef struct _OVERLAPPED { uintptr_t Internal, InternalHigh; DWORD Offset, OffsetHigh; HANDLE hEvent; } OVERLAPPED;
typedef struct _FILETIME { DWORD dwLowDateTime, dwHighDateTime; } FILETIME;
typedef struct _SYSTEMTIME { WORD wYear,wMonth,wDayOfWeek,wDay,wHour,wMinute,wSecond,wMilliseconds; } SYSTEMTIME;
#include <intrin.h>
#ifndef S_OK
#define S_OK 0
#endif
struct GUID { uint32_t Data1; uint16_t Data2, Data3; uint8_t Data4[8]; };
typedef const GUID &REFIID; typedef GUID IID; typedef uint32_t UINT32; typedef uint64_t UINT64; typedef int32_t INT32;
// H3/P1: IUnknown concreto NO virtual (las interfaces D3D9 del shim lo heredan; RB_Resource_Release(IUnknown*) las acepta)
// [T12] Con D3D9_TRACE el harness puede enganchar AddRef/Release (ganchos de harness2/trace.cpp; nullptr = comportamiento anterior) para que
// la liberacion del motor llegue al backend (g9::Release); IUnknown sigue sin ser virtual, asi que el gancho identifica el objeto por registro.
#ifdef D3D9_TRACE
extern ULONG (*g_comAddRefHook)(void *); extern ULONG (*g_comReleaseHook)(void *);
struct IUnknown { HRESULT QueryInterface(REFIID, void **) { return 0; } ULONG AddRef() { return g_comAddRefHook ? g_comAddRefHook(this) : 1; } ULONG Release() { return g_comReleaseHook ? g_comReleaseHook(this) : 0; } };
#else
struct IUnknown { HRESULT QueryInterface(REFIID, void **) { return 0; } ULONG AddRef() { return 1; } ULONG Release() { return 0; } };
#endif
static inline bool operator==(const GUID &a, const GUID &b) { return !memcmp(&a, &b, sizeof(GUID)); }
#ifndef H0_HARNESS
#define ReadFileEx(...) 0
#endif

typedef long long LONG64; typedef void VOID; typedef OVERLAPPED *LPOVERLAPPED;
struct HWND__; struct HFONT__; struct HINSTANCE__; struct HDC__; struct HMONITOR__;  struct tagRECT { LONG left, top, right, bottom; };
struct _EXCEPTION_POINTERS;
   

static inline DWORD GetCurrentThreadId() { return 0; }
static inline BOOL SwitchToThread() { return 1; }
#ifdef H0_HARNESS  /* harness/rt.cpp: E/S real sobre ficheros POSIX */
DWORD GetLastError(); BOOL CloseHandle(HANDLE); DWORD GetFileSize(HANDLE, DWORD*); void SleepEx(DWORD, BOOL);
BOOL ReadFileEx(HANDLE, void*, DWORD, OVERLAPPED*, void (*)(DWORD, DWORD, OVERLAPPED*));
#else
static inline DWORD GetLastError() { return 0; }
static inline BOOL CloseHandle(HANDLE) { return 1; }
static inline DWORD GetFileSize(HANDLE, DWORD*) { return 0; }
static inline void SleepEx(DWORD, BOOL) {}
#endif
static inline void Sleep(DWORD) {}
#define InterlockedExchange _InterlockedExchange
#define InterlockedIncrement _InterlockedIncrement
#define InterlockedDecrement _InterlockedDecrement
#define InterlockedExchangeAdd _InterlockedExchangeAdd
#define InterlockedCompareExchange _InterlockedCompareExchange
#include <new>
#include <setjmp.h>
#include <strings.h>
#include <string.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define stricmp strcasecmp
#define _strdup strdup
#define _setjmp(x) 0 /* H0: no semantico */
static inline char *_itoa(int v, char *b, int r) { snprintf(b, 34, r == 16 ? "%x" : "%d", v); return b; }
struct tagPOINT { LONG x, y; };
struct in_addr { uint32_t s_addr; };
static inline uint32_t inet_addr(const char *) { return 0; }
typedef struct _SECURITY_ATTRIBUTES SECURITY_ATTRIBUTES;
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_FLAG_OVERLAPPED 0x40000000
#define FILE_FLAG_SEQUENTIAL_SCAN 0x08000000
#define FILE_FLAG_NO_BUFFERING 0x20000000
static inline HANDLE CreateFileA(const char*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE) { return INVALID_HANDLE_VALUE; }
static inline BOOL WriteFile(HANDLE, const void*, DWORD, DWORD*, void*) { return 0; }
static inline BOOL ReadFile(HANDLE, void*, DWORD, DWORD*, void*) { return 0; }
static inline BOOL DeleteFileA(const char*) { return 0; }
static inline DWORD GetFileAttributesA(const char*) { return 0; }
static inline char *GetCommandLineA() { return (char*)""; }

// ---- H3/P1: extras Win32 que usa gfx_d3d (stubs sin semantica; el backend GLES/NativeActivity los sustituira)
typedef GUID _GUID;
struct NVDX_ObjectHandle__;
#define WM_CLOSE 0x10
#define WM_ACTIVATE 0x6
#define WM_SETFOCUS 0x7
#define WM_KILLFOCUS 0x8
#define WM_ACTIVATEAPP 0x1C
#define WA_INACTIVE 0
#define WA_ACTIVE 1
#define MONITOR_DEFAULTTONEAREST 2
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define THREAD_QUERY_INFORMATION 0x40
#define THREAD_QUERY_LIMITED_INFORMATION 0x800
typedef struct _devicemodeA { BYTE dmDeviceName[32]; WORD dmSpecVersion, dmDriverVersion, dmSize, dmDriverExtra; DWORD dmFields;
  LONG dmPositionX, dmPositionY; DWORD dmDisplayOrientation, dmDisplayFixedOutput; short dmColor, dmDuplex, dmYResolution, dmTTOption, dmCollate;
  BYTE dmFormName[32]; WORD dmLogPixels; DWORD dmBitsPerPel, dmPelsWidth, dmPelsHeight, dmDisplayFlags, dmDisplayFrequency; } DEVMODEA;
typedef struct tagMONITORINFOEXA { DWORD cbSize; tagRECT rcMonitor, rcWork; DWORD dwFlags; char szDevice[32]; } MONITORINFOEXA;
static inline BOOL QueryPerformanceCounter(LARGE_INTEGER *p) { p->QuadPart = 0; return 1; }
static inline BOOL QueryPerformanceFrequency(LARGE_INTEGER *p) { p->QuadPart = 1000000000LL; return 1; }
static inline BOOL QueryThreadCycleTime(HANDLE, unsigned long long *c) { *c = 0; return 1; }
static inline HANDLE GetCurrentThread() { return (HANDLE)(intptr_t)-2; }
static inline HANDLE GetCurrentProcess() { return (HANDLE)(intptr_t)-1; }
static inline DWORD GetCurrentProcessId() { return 0; }
static inline BOOL GetWindowRect(HWND, tagRECT *r) { r->left = r->top = r->right = r->bottom = 0; return 1; }
static inline int ShowCursor(BOOL s) { static int c = 0; return s ? ++c : --c; }
static inline HMONITOR__ *MonitorFromWindow(HWND, DWORD) { return 0; }
static inline BOOL GetMonitorInfoA(HMONITOR__ *, MONITORINFOEXA *) { return 0; }
static inline BOOL EnumDisplaySettingsA(const char *, DWORD, DEVMODEA *) { return 0; }
typedef ULONG *PULONG;
static inline HINSTANCE__ *GetModuleHandleA(const char *) { return 0; }
static inline BOOL GetModuleHandleExA(DWORD, const char *, HMODULE *m) { *m = 0; return 0; }
static inline DWORD GetModuleFileNameA(HMODULE, char *, DWORD) { return 0; }
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT 2
static inline BOOL QueryProcessCycleTime(HANDLE, unsigned long long *c) { *c = 0; return 1; }
static inline BOOL PostMessageA(HWND, UINT, WPARAM, LPARAM) { return 1; }
static inline BOOL IsIconic(HWND) { return 0; }
static inline BOOL EqualRect(const tagRECT *a, const tagRECT *b) { return !memcmp(a, b, sizeof(tagRECT)); }
typedef struct tagMSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; tagPOINT pt; } tagMSG; typedef tagMSG MSG;
static inline void *GetProcAddress(HMODULE, const char *) { return 0; }
static inline BOOL PeekMessageA(tagMSG *, HWND, UINT, UINT, UINT) { return 0; }
static inline BOOL GetMessageA(tagMSG *, HWND, UINT, UINT) { return 0; }
static inline BOOL TranslateMessage(const tagMSG *) { return 0; }
static inline LRESULT DispatchMessageA(const tagMSG *) { return 0; }

// --- P3 (harness2): ventanas/monitores minimos para compilar r_init.cpp (no se ejecutan)
typedef tagMONITORINFOEXA MONITORINFO; typedef tagMONITORINFOEXA tagMONITORINFO;
typedef int (*MONITORENUMPROC)(HMONITOR__ *, HDC, tagRECT *, LPARAM);
#define MONITOR_DEFAULTTOPRIMARY 1
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define HWND_NOTOPMOST ((HWND)(intptr_t)-2)
static inline int GetSystemMetrics(int) { return 0; }
static inline HMONITOR__ *MonitorFromPoint(tagPOINT, DWORD) { return 0; }
static inline BOOL IsProcessDPIAware() { return 1; }
static inline BOOL GetClientRect(HWND, tagRECT *r) { r->left = r->top = r->right = r->bottom = 0; return 1; }
static inline BOOL ClientToScreen(HWND, tagPOINT *) { return 1; }
static inline HWND GetForegroundWindow() { return 0; }
static inline BOOL AdjustWindowRectEx(tagRECT *, DWORD, BOOL, DWORD) { return 1; }
static inline LONG SetWindowLongA(HWND, int, LONG) { return 0; }
static inline LONG GetWindowLongA(HWND, int) { return 0; }
static inline BOOL EnumDisplayMonitors(HDC, tagRECT *, MONITORENUMPROC, LPARAM) { return 0; }
static inline BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return 1; }
static inline BOOL ShowWindow(HWND, int) { return 1; }
static inline HWND SetFocus(HWND) { return 0; }
static inline BOOL IsWindow(HWND) { return 0; }
static inline BOOL DestroyWindow(HWND) { return 1; }
static inline HWND__ *CreateWindowExA(DWORD, const char *, const char *, DWORD, int, int, int, int, HWND, void *, HINSTANCE, void *) { return 0; }

// --- H5a (capa de juego): sincronizacion de Win32 como no-op (el servidor del harness corre en un solo hilo)
typedef struct _SRWLOCK { void *p; } SRWLOCK;
#define SRWLOCK_INIT { 0 }
static inline void InitializeSRWLock(SRWLOCK *) {}
static inline void AcquireSRWLockExclusive(SRWLOCK *) {}
static inline void ReleaseSRWLockExclusive(SRWLOCK *) {}
static inline void AcquireSRWLockShared(SRWLOCK *) {}
static inline void ReleaseSRWLockShared(SRWLOCK *) {}
static inline void InitializeCriticalSection(CRITICAL_SECTION *) {}
static inline void EnterCriticalSection(CRITICAL_SECTION *) {}
static inline void LeaveCriticalSection(CRITICAL_SECTION *) {}
static inline void DeleteCriticalSection(CRITICAL_SECTION *) {}
#include <sys/stat.h>
static inline BOOL CreateDirectoryA(const char *p, void *) { return mkdir(p, 0755) == 0; }
// --- H5a: APIs de perfilado/diagnostico de Win32 que usa el servidor (bo1_mod_svprof, g_sp_measure): fallan/no-op fuera de Windows
typedef const char *PCSTR; typedef uint64_t DWORD64, *PDWORD64;
#define THREAD_SUSPEND_RESUME 0x2
#define THREAD_GET_CONTEXT 0x8
#define CONTEXT_CONTROL 0x1
typedef struct _CONTEXT { DWORD ContextFlags; DWORD Eip; } CONTEXT;
static inline DWORD SuspendThread(HANDLE) { return (DWORD)-1; }
static inline DWORD ResumeThread(HANDLE) { return (DWORD)-1; }
static inline BOOL GetThreadContext(HANDLE, CONTEXT *) { return 0; }
static inline HANDLE CreateThread(void *, size_t, DWORD (*)(void *), void *, DWORD, DWORD *) { return 0; }
typedef struct _MEMORYSTATUSEX { DWORD dwLength, dwMemoryLoad; ULONGLONG ullTotalPhys, ullAvailPhys, ullTotalPageFile, ullAvailPageFile, ullTotalVirtual, ullAvailVirtual, ullAvailExtendedVirtual; } MEMORYSTATUSEX;
static inline BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX *m) { DWORD l = m->dwLength; memset(m, 0, sizeof *m); m->dwLength = l; return 0; }
static inline HMODULE LoadLibraryA(const char *) { return 0; }
typedef struct _SYMBOL_INFO { DWORD SizeOfStruct, TypeIndex; ULONGLONG Reserved[2]; DWORD Index, Size; ULONGLONG ModBase; DWORD Flags; ULONGLONG Value, Address; DWORD Register, Scope, Tag, NameLen, MaxNameLen; char Name[1]; } SYMBOL_INFO;
typedef struct _PROCESS_MEMORY_COUNTERS { DWORD cb, PageFaultCount; size_t PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage, QuotaPagedPoolUsage, QuotaPeakNonPagedPoolUsage, QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage; } PROCESS_MEMORY_COUNTERS;
typedef struct _PROCESS_MEMORY_COUNTERS_EX { DWORD cb, PageFaultCount; size_t PeakWorkingSetSize, WorkingSetSize, QuotaPeakPagedPoolUsage, QuotaPagedPoolUsage, QuotaPeakNonPagedPoolUsage, QuotaNonPagedPoolUsage, PagefileUsage, PeakPagefileUsage, PrivateUsage; } PROCESS_MEMORY_COUNTERS_EX;
static inline BOOL K32GetProcessMemoryInfo(HANDLE, PROCESS_MEMORY_COUNTERS *, DWORD) { return 0; }
static inline BOOL GetProcessHandleCount(HANDLE, DWORD *n) { if (n) *n = 0; return 0; }
static inline BOOL GetThreadTimes(HANDLE, FILETIME *a, FILETIME *b, FILETIME *c, FILETIME *d) { memset(a, 0, sizeof *a); memset(b, 0, sizeof *b); memset(c, 0, sizeof *c); memset(d, 0, sizeof *d); return 0; }
static inline BOOL GetProcessTimes(HANDLE, FILETIME *a, FILETIME *b, FILETIME *c, FILETIME *d) { return GetThreadTimes(0, a, b, c, d); }
static inline BOOL GetSystemTimes(FILETIME *a, FILETIME *b, FILETIME *c) { memset(a, 0, sizeof *a); memset(b, 0, sizeof *b); memset(c, 0, sizeof *c); return 0; }
static inline HANDLE OpenThread(DWORD, BOOL, unsigned long) { return 0; }
