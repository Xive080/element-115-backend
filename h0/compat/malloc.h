#pragma once
// shim: malloc.h de MSVC (alloca). Bionic (Android) incluye <malloc.h> desde su propio stdlib.h: si el shim volviera a
// incluir stdlib.h, con #pragma once quedaria a medias y "free" sin declarar (rompia libv9.a en NDK). Se delega en el
// malloc.h del sistema cuando existe (Android/Linux) y se anade solo alloca.
#if defined(__has_include_next)
#if __has_include_next(<malloc.h>)
#include_next <malloc.h>
#endif
#endif
#include <alloca.h>
#ifndef _alloca
#define _alloca alloca
#endif
