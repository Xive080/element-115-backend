#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#define random random_libc_unused
#include <stdlib.h>
#undef random
#include <stdio.h>
#include <math.h>
#define __cdecl
#define __stdcall
#define __fastcall
#define __thiscall
#define __vectorcall
#define __forceinline inline __attribute__((always_inline))
#define __declspec(x)
#define __int8 char
#define __int16 short
#define __int32 int
#define __int64 long long
typedef unsigned long DWORD_PTR_unused;
#define __debugbreak() __builtin_trap()
#define _declspec(x)
#define __uuidof(x) (*(const GUID*)0)
#define STDMETHODCALLTYPE
#define S_OK 0
#define E_POINTER ((HRESULT)0x80004003L)
#define E_FAIL ((HRESULT)0x80004005L)
// --- H3/P1: Bink (radbase.h no reconoce arm64/android): se declara plataforma Linux generica de 32 bits
#define __RADLINUX__
#define __RAD32__
#define __RADLITTLEENDIAN__
// --- CRT de MSVC que usa gfx_d3d
#define _TRUNCATE ((size_t)-1)
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#ifdef __cplusplus
// argumentos de las formas de plantilla: un Ptr32<T> (o cualquier clase con get()) se pasa como su puntero nativo
template <class T> static inline auto h0_varg(T v, int) -> decltype(v.get()) { return v.get(); }
template <class T> static inline T h0_varg(T v, long) { return v; }
// sprintf_s de MSVC: (buf, n, fmt, ...) y la forma de plantilla (array, fmt, ...)
template <class... A> static inline int sprintf_s(char *b, size_t n, const char *f, A... a) { return snprintf(b, n, f, h0_varg(a, 0)...); }
template <size_t N, class... A> static inline int sprintf_s(char (&b)[N], const char *f, A... a) { return snprintf(b, N, f, h0_varg(a, 0)...); }
#else
#define sprintf_s(b, n, ...) snprintf(b, n, __VA_ARGS__)
#endif
static inline int strcpy_s(char *d, size_t n, const char *s) { if (!d || !n) return 22; size_t l = strlen(s); if (l >= n) { d[0] = 0; return 34; } memcpy(d, s, l + 1); return 0; }
static inline int strcat_s(char *d, size_t n, const char *s) { size_t dl = strlen(d), l = strlen(s); if (dl + l >= n) return 34; memcpy(d + dl, s, l + 1); return 0; }
// _s con plantilla de tamano (C++ de MSVC: strcpy_s(array, src), _snprintf_s(array, _TRUNCATE, fmt, ...))
template <size_t N> static inline int strcpy_s(char (&d)[N], const char *s) { return strcpy_s(d, N, s); }
template <size_t N> static inline int strcat_s(char (&d)[N], const char *s) { return strcat_s(d, N, s); }
#ifdef __cplusplus
// _snprintf_s de MSVC: (array, cuenta, fmt, ...) y (buf, tamano, cuenta, fmt, ...); -1 si trunca (forma de 4 argumentos)
template <size_t N, class... A> static inline int _snprintf_s(char (&b)[N], size_t, const char *f, A... a) { return snprintf(b, N, f, h0_varg(a, 0)...); }
template <class... A> static inline int _snprintf_s(char *b, size_t n, size_t c, const char *f, A... a) { size_t m = (c == (size_t)-1 || c + 1 > n) ? n : c + 1; int r = snprintf(b, m, f, h0_varg(a, 0)...); return (r < 0 || (size_t)r >= m) ? -1 : r; }
#else
#define _snprintf_s(b, n, ...) snprintf((b), sizeof(b), __VA_ARGS__)
#endif
#include <float.h>
#include <stdlib.h>
#define _atoi64 atoll
#define _strtoui64 strtoull
static inline void *_aligned_malloc(size_t n, size_t a) { void *p = 0; if (a < sizeof(void *)) a = sizeof(void *); return posix_memalign(&p, a, n ? n : 1) ? 0 : p; }
static inline void _aligned_free(void *p) { free(p); }
// _ui64toa de MSVC (base 2..36, minusculas)
static inline char *_ui64toa(unsigned long long v, char *b, int radix) { char t[72]; int n = 0; do { int d = (int)(v % (unsigned)radix); t[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= (unsigned)radix; } while (v); for (int i = 0; i < n; ++i) b[i] = t[n - 1 - i]; b[n] = 0; return b; }
#include <time.h>
#ifndef __cplusplus_time64
#define __cplusplus_time64
static inline struct tm *_localtime64(const long long *t) { time_t x = (time_t)*t; return localtime(&x); }
static inline struct tm *_gmtime64(const long long *t) { time_t x = (time_t)*t; return gmtime(&x); }
static inline long long _time64(long long *t) { long long v = (long long)time(0); if (t) *t = v; return v; }
#endif

// P4/NDK: en arm64 Android va_list es struct (en Mac es char*); el motor hace va_copy(char* ap, va) para una copia muerta.
#if defined(__ANDROID__) && defined(__cplusplus)
#include <stdarg.h>
#undef va_copy
static inline void h0_va_copy(va_list &d, va_list s) { __builtin_va_copy(d, s); }
static inline void h0_va_copy(char *&d, va_list) { d = 0; }
#define va_copy(d, s) h0_va_copy(d, s)
#endif

// --- H5a (capa de juego): mas CRT de MSVC
#define sscanf_s sscanf                       // solo se usa con %d/%f (sin %s/%c con tamano)
#define strtok_s strtok_r
#define _strlwr(s) ({ char *_p = (s); for (char *_q = _p; *_q; ++_q) if (*_q >= 'A' && *_q <= 'Z') *_q += 32; _p; })
static inline int fopen_s(FILE **f, const char *n, const char *m) { *f = fopen(n, m); return *f ? 0 : 2; }
static inline int localtime_s(struct tm *o, const time_t *t) { return localtime_r(t, o) ? 0 : 22; }
static inline int strncpy_s(char *d, size_t n, const char *s, size_t c) { if (!d || !n) return 22; size_t l = strnlen(s, c == _TRUNCATE ? n - 1 : c); if (l >= n) l = n - 1; memcpy(d, s, l); d[l] = 0; return 0; }
#ifdef __cplusplus
template <size_t N> static inline int strncpy_s(char (&d)[N], const char *s, size_t c) { return strncpy_s(d, N, s, c); }
#endif
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif
#ifndef ARRAYSIZE
#define ARRAYSIZE(a) (sizeof(a) / sizeof((a)[0]))
#endif
