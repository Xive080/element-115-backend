#pragma once
#include <stdint.h>
// H0: vacio. Si se necesitan intrinsecos reales usar sse2neon.
#include <xmmintrin.h>
static inline uint64_t __rdtsc() { uint64_t v; __asm__ volatile("mrs %0, cntvct_el0" : "=r"(v)); return v; }
#define IL_(T) static inline T
// MSVC LONG es de 32 bits: las variantes de 32 bits devuelven int. Con long (64 bits en LP64) "_InterlockedDecrement(&refStr->data) << 16"
// (SL_RemoveRefToStringOfSize) no descarta los bits altos y las cadenas de script con refCount 0 nunca se liberaban.
IL_(int) _InterlockedExchangeAdd(volatile long *p, long v) { return __atomic_fetch_add((volatile int*)p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedExchangeAdd(volatile unsigned long *p, long v) { return __atomic_fetch_add((volatile int*)p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedExchangeAdd(volatile int *p, long v) { return __atomic_fetch_add(p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedExchangeAdd(volatile unsigned *p, long v) { return __atomic_fetch_add((volatile int*)p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedIncrement(volatile int *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedIncrement(volatile unsigned *p) { return __atomic_add_fetch((volatile int*)p, 1, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedDecrement(volatile int *p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedDecrement(volatile unsigned *p) { return __atomic_sub_fetch((volatile int*)p, 1, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedExchange(volatile int *p, long v) { return __atomic_exchange_n(p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedExchange(volatile unsigned *p, long v) { return __atomic_exchange_n((volatile int*)p, (int)v, __ATOMIC_SEQ_CST); }
IL_(int) _InterlockedCompareExchange(volatile int *p, long x, long c) { int cc=(int)c; __atomic_compare_exchange_n(p,&cc,(int)x,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); return cc; }
IL_(int) _InterlockedCompareExchange(volatile unsigned *p, long x, long c) { return _InterlockedCompareExchange((volatile int*)p,x,c); }
IL_(long long) _InterlockedCompareExchange64(volatile long long *p, long long x, long long c) { __atomic_compare_exchange_n(p,&c,x,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); return c; }
IL_(long long) _InterlockedCompareExchange64(volatile unsigned long long *p, long long x, long long c) { return _InterlockedCompareExchange64((volatile long long*)p,x,c); }
#define _ReadWriteBarrier() __atomic_signal_fence(__ATOMIC_SEQ_CST)
#define MemoryBarrier() __atomic_thread_fence(__ATOMIC_SEQ_CST)
static inline unsigned long __readfsdword(unsigned long off) { return 0; }
IL_(long) _InterlockedIncrement(volatile long *p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
IL_(long) _InterlockedDecrement(volatile long *p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
IL_(long) _InterlockedExchange(volatile long *p, long v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
IL_(long) _InterlockedCompareExchange(volatile long *p, long x, long c) { __atomic_compare_exchange_n(p,&c,x,0,__ATOMIC_SEQ_CST,__ATOMIC_SEQ_CST); return c; }

static inline unsigned char _BitScanReverse(unsigned long *i, unsigned long m) { if (!(m & 0xFFFFFFFFul)) return 0; *i = 31 - __builtin_clz((unsigned)m); return 1; }
static inline unsigned char _BitScanReverse(unsigned int *i, unsigned int m) { if (!m) return 0; *i = 31 - __builtin_clz(m); return 1; }
static inline unsigned char _BitScanForward(unsigned long *i, unsigned long m) { if (!(m & 0xFFFFFFFFul)) return 0; *i = __builtin_ctz((unsigned)m); return 1; }
static inline unsigned char _BitScanForward(unsigned int *i, unsigned int m) { if (!m) return 0; *i = __builtin_ctz(m); return 1; }
