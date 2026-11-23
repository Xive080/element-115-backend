// H3/P2: layout del bufer de comandos de render en LP64. Replica el algoritmo de R_GetCommandBuffer (GfxCmd_RoundBytes,
// el mismo inline que usa el motor) con los tamanos EXACTOS de R_AddCmdDrawStretchPic / R_AddCmdDrawTextInternal,
// y recorre el bufer como RB_ExecuteRenderCommandsLoop (avanza por header->byteCount): debe consumir usedTotal exacto
// y cada cabecera debe caer alineada. No enlaza el motor (R_GetCommandBuffer depende de rg/s_cmdList/UI3D).
// Uso: tests/run_cmdbuf.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include <gfx_d3d/rb_backend.h>   // GfxCmdStretchPic y demas comandos
#include <gfx_d3d/r_rendercmds.h> // GfxCmdHeader, GfxCmdDrawText2D, GFXCMD_ALIGN

#if defined(__LP64__)
static_assert(sizeof(GfxCmdHeader) == 4);
static_assert(sizeof(GfxCmdStretchPic) == 56, "Material* de 8 bytes");
static_assert(alignof(GfxCmdStretchPic) == 8 && alignof(GfxCmdDrawText2D) == 8);
static_assert(GFXCMD_ALIGN == 8);
static_assert(sizeof(GfxCmdStretchPic) % GFXCMD_ALIGN == 0);
static_assert(sizeof(GfxCmdDrawQuadList2D) % GFXCMD_ALIGN == 0);
#else
static_assert(sizeof(GfxCmdStretchPic) == 48 && GFXCMD_ALIGN == 4);
static_assert(offsetof(GfxCmdDrawText2D, text) + 1 + 3 == 96 && ((offsetof(GfxCmdDrawText2D, text) + 1 + 3) & ~3u) == 96);
#endif
// todos los tamanos usados por R_GetCommandBuffer son multiplo de 4 con su sizeof (como en x86)
static_assert(sizeof(GfxCmdSetScissor) % 4 == 0 && sizeof(GfxCmdClearScreen) % 4 == 0 && sizeof(GfxCmdProjectionSet) % 4 == 0);

#define CHECK(c) do { if (!(c)) { printf("FALLO %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main()
{
    const int cap = 4 << 20;
    uint8_t *cmds = (uint8_t *)aligned_alloc(16, cap);
    int used = 0, nStretch = 0, nText = 0;
    unsigned seed = 1;
    for (int i = 0; i < 1000; ++i) {
        int bytes, id;
        if (i & 1) { bytes = (int)sizeof(GfxCmdStretchPic); id = RC_FIRST_NONCRITICAL; ++nStretch; }
        else {
            seed = seed * 1103515245u + 12345u;
            unsigned len = (seed >> 16) % 200;
            bytes = (int)((offsetof(GfxCmdDrawText2D, text) + len + 1 + 3) & ~3u);
            id = RC_DRAW_TEXT_2D; ++nText;
        }
        bytes = GfxCmd_RoundBytes(bytes); // lo que hace R_GetCommandBuffer
        CHECK((bytes & 3) == 0 && bytes == (unsigned short)bytes);
        GfxCmdHeader *h = (GfxCmdHeader *)&cmds[used];
        CHECK(((uintptr_t)h & (GFXCMD_ALIGN - 1)) == 0);
        used += bytes;
        h->id = id; h->ui3d = 0; h->byteCount = bytes;
        if (id == RC_FIRST_NONCRITICAL) { // los campos con puntero caen dentro de bytes
            GfxCmdStretchPic *c = (GfxCmdStretchPic *)h;
            CHECK(offsetof(GfxCmdStretchPic, color) + sizeof(c->color) <= (size_t)bytes);
        } else {
            GfxCmdDrawText2D *c = (GfxCmdDrawText2D *)h;
            CHECK(offsetof(GfxCmdDrawText2D, text) + 1 <= (size_t)bytes);
        }
    }
    GfxCmdHeader *end = (GfxCmdHeader *)&cmds[used];
    end->id = RC_END_OF_LIST; end->ui3d = 0; end->byteCount = GfxCmd_RoundBytes(sizeof(GfxCmdHeader));
    used += end->byteCount;
    // recorrido tipo RB_ExecuteRenderCommandsLoop
    const uint8_t *p = cmds; int seen = 0, st = 0, tx = 0;
    while (1) {
        CHECK(((uintptr_t)p & (GFXCMD_ALIGN - 1)) == 0);
        const GfxCmdHeader *h = (const GfxCmdHeader *)p;
        if (!h->id) break;
        if (h->id == RC_FIRST_NONCRITICAL) ++st; else if (h->id == RC_DRAW_TEXT_2D) ++tx; else CHECK(0);
        p += h->byteCount; ++seen;
        CHECK(p - cmds < used);
    }
    p += ((const GfxCmdHeader *)p)->byteCount;
    CHECK(seen == 1000 && st == nStretch && tx == nText);
    CHECK((int)(p - cmds) == used);
    printf("OK: 1000 comandos (%d StretchPic + %d DrawText2D), usedTotal=%d == recorrido, sizeof(StretchPic)=%zu, ALIGN=%d\n", nStretch, nText, used, sizeof(GfxCmdStretchPic), (int)GFXCMD_ALIGN);
    return 0;
}
