#pragma once
#include <Windows.h>
// H3/P1: tlhelp32.h stub (no semantico; rb_backend.cpp solo lo usa para estadisticas de hilos)
#define TH32CS_SNAPTHREAD 0x4
typedef struct tagTHREADENTRY32 { DWORD dwSize, cntUsage, th32ThreadID, th32OwnerProcessID; LONG tpBasePri, tpDeltaPri; DWORD dwFlags; } THREADENTRY32;
static inline HANDLE CreateToolhelp32Snapshot(DWORD, DWORD) { return INVALID_HANDLE_VALUE; }
static inline BOOL Thread32First(HANDLE, THREADENTRY32 *) { return 0; }
static inline BOOL Thread32Next(HANDLE, THREADENTRY32 *) { return 0; }
