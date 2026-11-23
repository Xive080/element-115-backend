#pragma once
// H0: shim minimo de SSE para arm64 (solo tipos + lo que usan las cabeceras). Sin semantica real.
#include <stdint.h>
typedef float __m128 __attribute__((vector_size(16), aligned(16)));
typedef long long __m128i __attribute__((vector_size(16), aligned(16)));
typedef double __m128d __attribute__((vector_size(16), aligned(16)));
typedef long long __m64 __attribute__((vector_size(8)));
#define _MM_HINT_T0 3
#define _MM_HINT_T1 2
#define _MM_HINT_T2 1
#define _MM_HINT_NTA 0
#define _mm_prefetch(p, h) __builtin_prefetch((const void*)(p))
#define _MM_SHUFFLE(z,y,x,w) (((z)<<6)|((y)<<4)|((x)<<2)|(w))
static inline __m128 _mm_set_ss(float x) { return (__m128){x,0,0,0}; }
static inline int _mm_cvtss_si32(__m128 a) { return (int)__builtin_roundf(a[0]); }
static inline int _mm_cvttss_si32(__m128 a) { return (int)a[0]; }
