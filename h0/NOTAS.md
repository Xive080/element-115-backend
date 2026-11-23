# H0: syntax-only de src/database/db_*.cpp en arm64 (NDK 28)

Resultado: **0/9 ok** (check.sh). Todos los errores restantes son del motor (no shimeables); los shims de compat/ ya resuelven intrin/Windows/D3D9/XAudio2/SSE/Interlocked.
Flags extra en check.sh: `-include compat/prelude.h -Wno-c++11-narrowing -ferror-limit=0` (el narrowing `ITEMGROUP_INVALID = 0xFFFFFFFF` en ui_shared.h:55 es error en clang).
Logs por fichero en out/*.log; lista unica en out/all.txt.

## Shims en compat/
prelude.h (__cdecl/__stdcall/__declspec/_declspec vacios, __int64..., __debugbreak, random() de libc renombrado), intrin.h (Interlocked* con overloads, __rdtsc, MemoryBarrier),
xmmintrin.h y hermanos (solo tipos __m128 + _mm_set_ss/_mm_cvtss_si32/_mm_prefetch; NO hay sse2neon, sin semantica real), Windows.h (tipos, GUID/IUnknown, stubs de CreateFileA etc., _stricmp, _itoa, `_setjmp(x)` -> 0 NO SEMANTICO),
d3d9.h (stubs de interfaces/enums), XAudio2.h y XAPOBase.h (stubs CXAPOBase/IXAPOParameters).

## Errores restantes por causa
1. **static_assert sizeof (punteros 64 bits)**, esperados. Lista en el engine (cabeceras, una vez cada una):
   - src/bgame/bg_local.h:345:15 -> 'sizeof(centity_s) == 808'
   - src/bgame/bg_local.h:735:15 -> 'sizeof(playerState_s) == 9892'
   - src/cgame/cg_weapons.h:37:15 -> 'sizeof(weaponInfo_s) == 36'
   - src/client_mp/cl_main_mp.h:373:15 -> 'sizeof(clientActive_t) <= 1728768 + ((8192 - 2048) * (int)sizeof(entityState_s))': clientActive_t outgrew its allocation
   - src/gfx_d3d/r_font.h:28:15 -> 'sizeof(Font_s) == 24'
   - src/gfx_d3d/r_gfx.h:261:15 -> 'sizeof(GfxLight) == 368': GfxLight must match the exe (zone stream, 368-stride copies)
   - src/gfx_d3d/r_material.h:235:15 -> 'sizeof(MaterialTechniqueSet) == 528'
   - src/gfx_d3d/r_material.h:397:15 -> 'sizeof(Material) == 192'
   - src/glass/glass_shard.h:105:15 -> 'sizeof(ShardGroup) == 84'
   - src/glass/glass_shard.h:360:15 -> 'sizeof(GlassShard) == 144'
   - src/physics/phys_broad_phase.h:224:15 -> 'sizeof(broad_phase_memory) == 3288'
   - src/physics/phys_broad_phase.h:327:15 -> 'sizeof(axis_aligned_sweep_and_prune) == 40'
   - src/physics/phys_colgeom.h:256:15 -> 'sizeof(gjk_aabb_t) == 128'
   - src/physics/phys_colgeom.h:341:15 -> 'sizeof(gjk_obb_t) == 160'
   - src/physics/phys_colgeom.h:400:15 -> 'sizeof(gjk_brush_t) == 96'
   - src/physics/phys_colgeom.h:495:15 -> 'sizeof(gjk_partition_t) == 112'
   - src/physics/phys_colgeom.h:553:15 -> 'sizeof(gjk_double_sphere_t) == 144'
   - src/physics/phys_colgeom.h:616:15 -> 'sizeof(gjk_cylinder_t) == 160'
   - src/physics/phys_colgeom.h:738:15 -> 'sizeof(gjk_polygon_cylinder_t) == 128'
   - src/physics/phys_gjk_collision_detection.h:46:15 -> 'sizeof(destructible_ent_aa) == 12'
   - src/physics/phys_gjk.h:240:19 -> 'sizeof(phys_heap_gjk_cache_system_avl_tree::phys_gjk_cache_info_internal) == 144'
   - src/physics/phys_local.h:250:15 -> 'sizeof(chull_t) == 32'
   - src/physics/phys_mem_new.h:49:15 -> 'sizeof(phys_slot_pool) == 24'
   - src/physics/phys_mem_new.h:78:15 -> 'sizeof(phys_memory_manager) == 976'
   - src/physics/rigid_body.h:545:15 -> 'sizeof(phys_collision_pair) == 20'
   - src/physics/rigid_body.h:639:15 -> 'sizeof(rigid_body_constraint_contact) == 44'
   - src/server_mp/sv_main_mp.h:451:15 -> 'sizeof(server_t) == 377548 + ((2048) - (1024)) * sizeof(svEntity_s)'
   - src/server/server.h:163:15 -> 'sizeof(client_t) == 544120': client_t size changed
   - src/sound/snd.h:485:15 -> 'sizeof(SndDriverGlobals) == 52'
   - src/universal/com_stringtable.h:17:15 -> 'sizeof(StringTable) == 20'
   - src/vehicle/nitrous_vehicle.h:485:15 -> 'sizeof(NitrousVehicle) == 1088'
   - tl/jobqueue/jobqueue_all.h:201:15 -> 'sizeof(jqBatch) == 124'
   En los db_*.cpp mismos:
   - src/database/db_assetnames.cpp:161:15 -> 'sizeof(RawFile) == 12'
   - src/database/db_assetnames.cpp:167:15 -> 'sizeof(PhysPreset) == 84'
   - src/database/db_assetnames.cpp:173:15 -> 'sizeof(PhysConstraints) == 2696'
   - src/database/db_assetnames.cpp:179:15 -> 'sizeof(DestructibleDef) == 24'
   - src/database/db_assetnames.cpp:186:15 -> 'sizeof(Font_s) == 24'
   - src/database/db_assetnames.cpp:192:15 -> 'sizeof(XAnimParts) == 104'
   - src/database/db_assetnames.cpp:199:15 -> 'sizeof(XModel) == 252'
   - src/database/db_assetnames.cpp:211:15 -> 'sizeof(MaterialTechniqueSet) == 528'
   - src/database/db_assetnames.cpp:217:15 -> 'sizeof(SndDriverGlobals) == 52'
   - src/database/db_assetnames.cpp:223:15 -> 'sizeof(XGlobals) == 40'
   - src/database/db_assetnames.cpp:229:15 -> 'sizeof(StringTable) == 20'
   - src/database/db_assetnames.cpp:235:15 -> 'sizeof(clipMap_t) == 332'
   - src/database/db_assetnames.cpp:241:15 -> 'sizeof(ComWorld) == 64'
   - src/database/db_assetnames.cpp:247:15 -> 'sizeof(EmblemSet) == 44'
   - src/database/db_assetnames.cpp:253:15 -> 'sizeof(GfxWorld) == 1084'
   - src/database/db_assetnames.cpp:259:15 -> 'sizeof(GfxLightDef) == 16'
   - src/database/db_assetnames.cpp:265:15 -> 'sizeof(menuDef_t) == 400'
   - src/database/db_assetnames.cpp:271:15 -> 'sizeof(XAnimTree_s) == 8'
   - src/database/db_assetnames.cpp:277:15 -> 'sizeof(WeaponVariantDef) == 228'
   - src/database/db_assetnames.cpp:283:15 -> 'sizeof(FxEffectDef) == 60'
   - src/database/db_assetnames.cpp:289:15 -> 'sizeof(PackIndex) == 28'
   - src/database/db_assetnames.cpp:295:15 -> 'sizeof(Glasses) == 56'
   - src/database/db_load.cpp:2411:19 -> 'sizeof(MaterialTechniqueSet) == 528'
2. **Cast puntero -> entero menor** (`(unsigned int)ptr`, formato de fichero de 32 bits). Es el grueso real de port (H1+):
   - src/database/db_assetnames.cpp:371
   - src/database/db_file_load.cpp:547
   - src/database/db_load.cpp:1081
   - src/database/db_load.cpp:1246
   - src/database/db_load.cpp:1297
   - src/database/db_load.cpp:1600
   - src/database/db_load.cpp:1659
   - src/database/db_load.cpp:1913
   - src/database/db_load.cpp:1987
   - src/database/db_load.cpp:2184
   - src/database/db_load.cpp:2430
   - src/database/db_load.cpp:2512
   - src/database/db_load.cpp:2659
   - src/database/db_load.cpp:2828
   - src/database/db_load.cpp:2911
   - src/database/db_load.cpp:3310
   - src/database/db_load.cpp:3723
   - src/database/db_load.cpp:3754
   - src/database/db_load.cpp:3826
   - src/database/db_load.cpp:4306
   - src/database/db_load.cpp:4839
   - src/database/db_load.cpp:5011
   - src/database/db_load.cpp:5790
   - src/database/db_load.cpp:5851
   - src/database/db_load.cpp:6102
   - src/database/db_load.cpp:6181
   - src/database/db_load.cpp:6338
   - src/database/db_load.cpp:6973
   - src/database/db_load.cpp:7260
   - src/database/db_load.cpp:7370
   - src/database/db_load.cpp:7419
   - src/database/db_load.cpp:7502
   - src/database/db_load.cpp:7665
   - src/database/db_load.cpp:8759
   - src/database/db_load.cpp:8911
   - src/database/db_load.cpp:9037
   - src/database/db_registry.cpp:3093
   - src/database/db_registry.cpp:3112
   - src/database/db_stream_load.cpp:84
   - src/database/db_stream_load.cpp:92
   - src/database/db_stream.cpp:87
   - src/database/db_stringtable_load.cpp:7
   - DemonWare//bdCore/bdContainers/bdArray.h:124
   - DemonWare//bdCore/bdContainers/bdArray.h:58
3. **`iassert(a, "file", line, "txt")` con 4 args** en src/physics/phys_local.h (12 sitios, p.ej. :1225, :1237, :1267). iassert es macro de 1 arg si no hay `_DEBUG` (universal/assertive.h:63). Provoca ~48 "use of undeclared identifier 'iassert'". Causa en el motor; probar -D_DEBUG o corregir esas llamadas.
4. `src/qcommon/bitarray.h:25` `va_copy(char* argList, va_list)`: en arm64 va_list es struct; hay que reescribir.
5. `src/clientscript/cscr_debugger.h:171` `operator new(unsigned int)` debe ser size_t.
6. Otros: `_setjmp(Value)` en db_registry.cpp:4027 (setjmp de hilo, a rediseñar), `__declspec(align(N))` perdido por el shim (r_stream.h:85, XAudio dsp `align(32)`), `long` es 64 bits en LP64 (p.ej. `volatile long writeCount` win_common.h:89 cambia de tamaño: usar int32_t).

## harness/ (H0 completo: carga real de .ff en arm64)
- `harness/build.sh` (Mac arm64; `TARGET=ndk` para Android) compila db_*.cpp + rt.cpp + main.cpp y genera stubs (`genstubs.py`, asm) para los simbolos indefinidos. `safe0.txt` = stubs que devuelven 0 (con log); el resto abortan imprimiendo el nombre. `iter.sh` los va añadiendo solo. `dbg.sh` = lldb. `probe_sizes.cpp` = static_assert de todos los `// sizeof=0x..` (falla en structs aun sin PTR32).
- Uso: `harness/out/ffload a.ff b.ff ...` (orden: code_pre_gfx_mp, en_, code_post_gfx_mp, en_, common_zombie, en_). Datos en ../gamedata (fuera de git). Fold: /data/local/tmp/h0 (ffload NDK estatico + zone/).
- Cambios de motor hechos: Ptr32_ArenaAlloc/Free/Strdup (db_arena.cpp, auto-init con constructor(101)); pools g_*Pool y XBlocks dentro de la arena; XAssetEntry free list con `->next`; DB_CreateDefaultEntry copia el nombre a la arena; PTR32 en la familia XSurface; LocalizeEntry name via PTR32; fastfile IWffr100.
- Quedan sin PTR32 (probe_sizes): ver la lista de `static assertion` (no afectan a los 6 .ff probados; si a mapas: GameWorld/pathnode, etc.).

## H2: shaders D3D9 -> GLSL ES 3.00 (MojoShader glsles3) y prueba en Fold
- H0_SHADER_DIR=dir ./harness/run.sh vuelca los programas (stubs Load_CreateMaterial{Vertex,Pixel}Shader en harness/rt.cpp); programSize = DWORDs.
- shaders/build_ms.sh + ms2glsl <dir> <pack> [dir_glsl]; shaders/build_probe.sh + glprobe <pack> [n] [fix] (Fold: /data/local/tmp/h2).
- Resultado: 6159 extraidos (745 vs, 5414 ps), 6159 traducidos, Fold Mali-G710: 745/745 vs, 3138/5414 ps; con `precision mediump sampler3D/samplerCube` inyectada 5414/5414. MojoShader en ../third_party/mojoshader (fuera de zdec).

## H3/P1 (gfx_d3d syntax-only): check_gfx.sh
d3d9.h reescrito: d3d9types.h/d3d9caps.h (copia mingw-w64/Wine) + d3d9_ifaces.inc generado por gen_d3d9.py (clases concretas NO virtuales, stubs D3D_OK). IUnknown de Windows.h ahora es concreto no virtual.
prelude.h: __RADLINUX__ (Bink), _snprintf/sprintf_s/strcpy_s. Windows.h: extras Win32. tlhelp32.h y ddraw.h stub. 893 -> 43 errores en 19 ficheros; los restantes son del motor (P2).

## H3/P2: check_gfx.sh a 0 errores (19 ficheros)
Ptr->entero con uintptr_t; T** sobre campos de 4 bytes -> PtrRt32<T>* (shim d3d9: gen_d3d9.py emite sobrecargas Create{Texture,VolumeTexture,CubeTexture,VertexBuffer,IndexBuffer,VertexShader,PixelShader,VertexDeclaration}(..., PtrRt32<T>*) solo en LP64; r_buffers: R_AllocStatic{Vertex,Index}Buffer y Load_VertexBuffer con PtrRt32<T>*; cola rb_resource guarda el slot PtrRt32).
R_GetCommandBuffer: tamanos por sizeof/offsetof y redondeo a GFXCMD_ALIGN (8 en LP64, 4 en 32 bits). Test: tests/run_cmdbuf.sh.
Pendiente: handlers de rb_backend con offsets x86 crudos (RB_DrawFullScreenColoredQuadCmd, RB_StretchRawCmd, ~1779, DrawPoints/Lines 1841/2218, 2247) sin emisor en el motor; revisar si se usan. R_AllocGlobalVariable no esta definida en el arbol (se asserta alineacion 8 del bufer de comandos).

## P5: menu real (popup_restart_warning)
- `gles/run_menu_fold.sh [menu] [--no-build]` compila (TARGET=ndk), ejecuta en la Fold y deja el PNG en gles/out_fold/menu_<menu>.png.
- Ruta: R_AddCmdProjectionSet2D -> Menu_PaintAll (ui_p5.cpp: P5_SetupUi/P5_PaintMenu). Env: P5_LIST=1, P5_DUMP=<menu>, P5_MENU=<menu>.
- Ficheros UI enlazados: ui_shared, ui_main, ui_atoms, ui_localvars, ui_feeders, ui_utils, com_expressions(+_eval), com_loadutils. ui_shared_obj (parser) excluido.
- Correcciones LP64: Ptr32.get(), UiStr (cadenas de operandos en arena), RPN sin cachear, UI_RunMenuScript con punteros nativos, Item_ListBox_MaxScroll devuelve int, UILocalVar &table[hash], Glyph x0/y0 signed char (en arm64 char es unsigned: texto desplazado).
- Stubs: abort con nombre salvo safe0.txt (CL_/CG_/Com_LocalClient/SND_/R_UI3DStack). Owner draws, feeders y scripts de UI_RunMenuScript no ejercitados.

## H4: mapa 3D estatico (zombie_pentagon) con camara libre
- Codigo: harness2/world_h4.cpp/.h (H4_Setup/H4_Update/H4_Frame, lotes por material, DrawBatch con R_SetupPass + R_DrawBspDrawSurfs[Lit]); main2.cpp (P4_MAP=<mapa>); nativeapp/src/android_main.cpp (joystick izq., mirar der., volumen = subir/bajar; BO1App_PreFrame3D). Cambios en zdec: commit 7c98922 (worldVb/layerVb PTRRT32).
- Verificado en el Fold con PNG (gles/out_fold/): h4_unlit_spawn.png (sin luz), h4_expo_0.0625.png (lightmaps, correcta); 0.25 y 0.5 sobreexpuestas. Constantes puestas a mano: HDRCONTROL_0=0.0625 (H4_EXPO), niebla, SUN_*. Cielo omitido (H4_SKY lo activa).
- Env: H4_CAM, H4_TECH (10 lit, 4 unlit), H4_FOV, H4_SPEED, H4_FRAMES, H4_SHOTS, H4_MAXBATCH/H4_SKIPBATCH (diagnostico).
### Pico de ~2 GB de GPU en el primer frame 3D (causa)
- NO eran texturas ni buffers: la contabilidad (gles/gl_budget.h) da ~31 MB de texturas+buffers en todo el frame (3634 texturas creadas = 266 MB RGBA8 como maximo; VB 29 MB; IB 6 MB). Descartados: G9_MAXTEX (mip-drop), subida perezosa, programas (~20 KB de GLSL cada uno).
- Medido en el Fold: la RSS crece ~2 MB por glDrawElements, fuera de Prepare/DrawIndexed en el hilo CPU (fases en G9_PHASES). Con G9_NODRAW=1 no crece; con glFinish tras cada draw (G9_FINISH=1) no crece; glFlush cada 10 draws NO ayuda. Conclusion: la cola de comandos de la GPU (Mali, memoria unificada) retiene memoria de trabajo por draw en vuelo y la CPU encola ~490 draws de mapa completo sin tope.
- Correccion: glFinish cada G9_FINISH_EVERY draws (defecto 8, 0 lo desactiva). Resultado Fold, 170 s, memguard+topes activos: pico Graphics 98 MB, pico RSS 560 MB, pico Gpu 461 MB (base 264), estable (CSV gles/out_fold/mem_series.csv). Antes: Graphics 2 GB / RSS 2,6 GB en 3 s.
- SIN VERIFICAR: fps real en regimen (la ultima ejecucion de 300 frames no dejo log fiable: el adb se desconecto al final; el unico dato es 4,4 s para el primer frame, que incluye compilar ~50+ programas y subir texturas), ajuste fino de N, coste del glFinish, APK -O2 en el Fold, controles tactiles.
### Topes y guardianes
- harness2/memguard.cpp: hilo que lee VmRSS/MemAvailable; abort() si RSS>MG_RSS_MAX_MB (1500) o MemAvailable<MG_AVAIL_MIN_MB (2500); log cada 2 s.
- gles/gl_budget.h (probado en Mac con gles/test_budget.cpp): total G9_GLMAX_MB (600; aborta con informe) y por recurso G9_RESMAX_MB (64; rechaza buffer/textura/DrawUP). Texturas, buffers, render targets y backbuffer pasan por g9b::B().Add.
- Fold: gles/run_h4_safe.sh [--no-build] (GLMAX=300 por defecto en run_h4_fold.sh; SECS, H4ENV) + gles/mon_kill_fold.sh (mata p3 si Graphics>800 MB, Gpu>base+800 MB o MemAvailable<3 GB; CSV t,gpu,total_gpu_mem,avail,rss,pss,graphics).
### Pendiente H4
Modelos estaticos/dinamicos (8138 smodels), FX, cielo, decals/transparencias, sombras, culling (hoy se dibuja todo el mapa), ETC2/ASTC, contornos verdes de materiales tool en unlit, 68 materiales sin tecnica LIT, MIN_LOD del sampler tras mip-drop, no hay glDelete ni Release (recursos GL nunca se liberan), medicion de fps multiframe.
### H1 (analista): IB dinamico reescrito en cada draw
- Mac, backend trace (harness2/trace.cpp, linea [H1] por frame): 1948 draws/frame, 1948 locks del IB dinamico de 2 MB, 1947 sobre el IB aun en vuelo => "ghost potencial" 3894 MB/frame (= draws x 2 MB). Los datos reales marcados son solo 1,0 MB/frame. Esto explica el ~2 MB/draw medido en el Fold y que glFinish lo tape.
- Arreglo escrito, SIN probar en el Fold: BufDirty recibe las flags del Lock; en buffers DYNAMIC con NOOVERWRITE/DISCARD la subida va por glMapBufferRange(WRITE|UNSYNCHRONIZED|INVALIDATE_RANGE) (DISCARD hace antes orphaning). G9_NOUNSYNC=1 vuelve a glBufferSubData. El glFinish cada 8 draws (G9_FINISH_EVERY) se mantiene hasta medirlo en el Fold.
- Pendiente de la lista del analista: IB estatico del mundo (R_DrawBspTris), liberar copias CPU de recursos estaticos, guardian sincrono con total_gpu_mem/Gpu cada 64 draws, topes 16 MB/textura y 32 MB buffers, ritmo y aborto por +200 MB/s.
