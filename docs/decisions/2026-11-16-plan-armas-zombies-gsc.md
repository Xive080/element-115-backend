# Plan: armas y zombies con el intérprete GSC original (2026-11-16)

Investigación de solo lectura (no se compiló ni se tocó el móvil). Cifras sacadas de native/zdec/src (rama android-arm64),
native/h0/harness2 y native/gamedata. Las líneas marcadas «estimación» son juicio, no medida.

## Contexto
- Decisión del usuario: añadir armas y zombies a la vez, con la lógica del modo Zombies ejecutada por la VM GSC original
  del motor decompilado y los scripts reales del mapa, lo más fiel posible.
- Punto de partida: H4 (zombie_pentagon estático, Vulkan en Mac y Fold). world_h4.cpp tiene un bucle propio: no usa el
  front-end del renderer (dpvs, R_AddWorldSurfaces) ni dibuja modelos (8138 smodels sin dibujar). Movimiento del jugador
  con el PmoveSingle original (bg_pmove + 6 TUs de bgame, pegamento en pmove_h4.cpp).
- El harness compila 89 objetos en out_vk / 91 en out_app_vk (75 en out y out_ndk_vk): gfx_d3d parcial, database,
  universal, cm_*, bgame/pmove, UI. out_vk/stubs.txt lista 1399 símbolos de stub que abortan con su nombre (genstubs.py;
  1327 en out); verificado contando líneas, no por tipo de símbolo. El motor completo son 723 .cpp / 885.186 líneas.
- Clave: native/zdec NO es un decompilado a medias. Es BO1Zombies.exe, un ejecutable Windows x86 que ya juega
  zombie_pentagon (tools/headless.ps1: `-Zombies +devmap zombie_pentagon`, servidor dedicado o listen server con
  cliente, capturas, rondas de prueba headless en game_sp/g_sp_headless_*). Es el ejecutable MP (BO1_MP, game_mp,
  server_mp, cgame_mp) con las zonas de código SP y tablas de builtins SP añadidas. El problema no es «implementar»
  zombies, sino llevar a arm64/64 bits un juego que ya funciona en x86-32.

## Hallazgos

### 1. VM de scripts (src/clientscript, 17 .cpp, 39.611 líneas)
- Está entera: lexer/parser yacc (cscr_yacc.cpp, cscr_parser.cpp), árbol (cscr_parsetree), compilador
  (cscr_compiler.cpp, 5499 l.), evaluador de constantes, variables/objetos (cscr_variable.cpp, 7806 l.), cadenas
  (cscr_stringlist), VM (cscr_vm.cpp, 6351 l.), animtrees (cscr_animtree), depurador.
- Entradas: Scr_LoadScript (cscr_main.cpp:504) -> Scr_LoadScriptInternal -> Scr_AddSourceBuffer
  (cscr_parser.cpp:903) -> Scr_ReadFile_FastFile (RawFile de zona); Scr_ExecThread (cscr_vm.cpp:1893);
  VM_Execute (cscr_vm.cpp:1959). Carga de nivel: GScr_LoadScripts (game_mp/g_scr_main_mp.cpp:277),
  Scr_LoadLevel (:155), GScr_LoadGameTypeScript (:186), llamados desde G_InitGame (g_main_mp.cpp:724, :994).
- Los scripts se COMPILAN AL CARGAR desde código fuente: no hay bytecode en las zonas.
- Builtins: el builtin se llama por índice de 16 bits en una tabla (OP_CallBuiltin, cscr_vm.cpp:5420-5440): no hay
  punteros a función en el bytecode. Filas contadas (`{ "nombre", ...}`):
  - No existe Scr_AddFunction/Scr_AddMethod en el árbol (0 apariciones): las tablas son estáticas y Scr_GetFunction /
    Scr_GetMethod (g_scr_main_mp.cpp:16719 / :17146) las buscan por nombre al compilar.
  - servidor, tablas propias: g_scr_main_mp.cpp ~625 (functions + methods_3, de ellas 35 FUNCTION/METHOD_NULLSUB a
    propósito: host migration, qos, etc.), jugador g_client_script_cmd_mp.cpp 162, actor actor_script_cmd.cpp 79,
    vehículo 89, hudelem 40, helicóptero 27, mover 18;
  - servidor, carriles SP para zombies (game_sp/scr_sp_tables.h): players 72, anim 31, entity 89, ai 55;
  - no portados (game_sp/g_scr_sp_notported.cpp, generado): 33 funciones + 20 métodos que lanzan Scr_Error
    (bullettracer, haspath, magicgrenade, pickupgrenade, badplace_delete, getdate, curvas...). No he comprobado
    cuáles llama pentagon; el exe Windows ya juega el mapa con ellos así.
  - cliente (CSC): cg_scr_main.cpp 275 + cg_scr_sp_client.cpp 51.
  - En zombiemode spawn/spawnfx/playloopedfx/spawnvehicle/spawnturret se desvían a maps/_utility (comentario en
    Scr_GetFunction, g_scr_main_mp.cpp:16719).
- Problema de 64 bits (VERIFICADO en el código): EmitCodepos (cscr_compiler.cpp:1785) escribe
  `*(unsigned int *)codePos = (unsigned int)pos`: las posiciones de código (llamadas a funciones de script, saltos
  de hilos) se guardan como punteros de 32 bits en el bytecode, y Scr_ReadCodePos / `*(const char **)` las leen.
  El compilador recorre el árbol con aritmética de 4 bytes (`*(sval_u **)(*(unsigned int *)val.stringValue + 4)`).
  VariableUnion (cscr_variable.h:87) mezcla int/float con punteros (codePosValue, vectorValue, stackValue): en
  arm64 pasa de 4 a 8 bytes y cambian VariableValue (8 -> 16) y VariableValueInternal (0x1C).
  Recuento grosero de modismos de puntero de 32 bits (`_DWORD`, `*(unsigned int *)`, `(int)&`...):
  clientscript 247 líneas (compiler 159, evaluate 96, vm 46); game 60, game_mp 34, bgame 24, xanim 62,
  physics 142, gfx_d3d 341. No es una lista exacta de bugs; da el orden de magnitud.
- Vía de arreglo coherente con lo ya hecho: programBuffer, pilas de hilos y cadenas SL_* dentro de la arena Ptr32
  (universal/ptr32.h, 4 GB mmap) y codepos = desplazamiento de 32 bits sobre g_ptr32Base. El ADR ya apunta «hunk y
  SL_* fuera de la arena» como pendiente.

### 2. Scripts de zombie_pentagon en native/gamedata (leídos en memoria, nada copiado)
- Están como FUENTE de texto: RawFile = nombre, longitud, longitud comprimida y bloque zlib (`#include maps\_anim;`
  ... `main()`, comprobado descomprimiendo maps/_zombiemode.gsc de common_zombie_patch.ff en memoria).
- zombie_pentagon.ff va como IWffr100 (sin comprimir); common_zombie*.ff, code_post_gfx.ff y patch.ff son IWffu100
  (zlib). Recuento de RawFiles tras inflar en memoria: 267 .gsc y 49 .csc únicos, ~8 MB de fuente (incluye
  duplicados de los _patch). Reparto: code_post_gfx 158 gsc/30 csc (maps/_utility, _anim, _spawner, common_scripts),
  common_zombie 73/7 (_zombiemode_utility, _weapons, _perks, _powerups, _spawner, _zone_manager, ...),
  common_zombie_patch 56/16 (sustituye _zombiemode, _utility, _zombiemode_spawner, _score, _blockers...),
  zombie_pentagon 29/9 (maps/zombie_pentagon*.gsc, aitype/zombie_*, character/c_usa_pent_*, traversals,
  _zombiemode_ai_quad/_thief), zombie_pentagon_patch 5/1 (ffotd). Hay 43 scripts maps/_zombiemode*.
- Armas: además de las WeaponVariantDef de zona, los iwd traen weapons/sp (756 ficheros) y weapons/mp (409).
- Sonido: los iwd traen 504 .wav (english/sound 407, sound/mus 22...). No he verificado dónde están los bancos
  (SndBank de zona / streams) ni si falta algún fichero de sonido en gamedata.

### 3. Módulo de juego (game 55 .cpp/71.764 l., game_mp 17/51.841, game_sp 31/20.892)
- Actores completos: actor_spawner.cpp (SpawnActor :93), actor_navigation, actor_zombie_exposed,
  actor_zombie_dog_exposed, actor_pain/death/corpse, actor_physics, sentient, pathnode(.cpp/_load_obj),
  bullet.cpp, g_weapon.cpp, g_combat_mp, g_trigger_mp, player_use_mp, g_missile.
- G_InitGame encadena GScr_LoadScripts -> Path_Init (:1040) -> G_InitSentients (:1044) -> Path_PreSpawnInitPaths
  -> G_SpawnEntitiesFromString (:1073); G_RunFrame en g_main_mp.cpp:3219; servidor SV_SpawnServer
  (server_mp/sv_init_mp.cpp:513) y SV_Frame (sv_main_mp.cpp:1507); Com_Frame (qcommon/common.cpp:3270).
- Colisión de entidades: server/sv_world.cpp (SV_LinkEntity :37, SV_UnlinkEntity :28, SV_ClipHandleForEntity :20,
  SV_TraceCapsuleToEntity :316, SV_TracePointToEntity :455, SV_LocationalTraceDObj :682 = impacto por hueso sobre el
  DObj, SV_SightTrace* :693/:797, SV_TraceCapsule :1111, SV_PointContents :1404). Es lo que sustituye al
  G_TraceCapsule = CM_BoxTrace sin entidades de pmove_h4.cpp. Usado por bullet.cpp, g_weapon.cpp, g_missile.cpp.
- Navegación: game/pathnode.cpp (Path_Init :979, Path_NodesInRadius :1181, Path_IsDynamicBlockingEntity :1186,
  Path_InitNodeDynamic :1295) + pathnode_load_obj (nodos de zona, PTR32). Actores zombie: actor_zombie_exposed.cpp y
  actor_zombie_dog_exposed.cpp; en game_sp hay g_scr_sp_ai*.cpp, g_anim_commands_sp.cpp, g_actor_model_state.cpp.
- Ver zombies moverse y recibir disparos exige, como mínimo: G_InitGame completo (scripts + paths + entidades del
  mapa), G_RunFrame (actores, think, triggers), XAnim/DObj de servidor (xanim 11 .cpp/18.190 l.: los zombies se
  mueven por animación y notetracks), CM de entidades (trazas contra cápsulas de actores) y bullet/g_weapon.
- Tamaños que romperán en 64 bits: static_assert de layout de partida guardada en game_sp/g_sp_save_*.inl
  (gclient_s == 0x29E0, etc.), animScriptData_t (g_main_mp.cpp:983), bg_local.h (centity_s 808, playerState 9892),
  server.h (client_t), sv_main_mp.h (server_t). Las de guardado se pueden desactivar en zombies (no hay save).
  pathnode.h ya tiene 6 PTR32; dobj.h ninguno (DObj es de runtime, no de zona: no hace falta).

### 4. Armas
- bgame: bg_weapons.cpp, _def, _ammo, _attachment, _view, _util, _load_obj; cgame: cg_weapons.cpp,
  cg_weapon_options, offhandweapons, cg_ammocounter; servidor: g_weapon.cpp, bullet.cpp. WeaponDef está en
  database/database.h con PTR32 (cargada de zona).
- En el harness: NADA de esto se compila. Tampoco XModel animado: H4 no compila r_model, r_dobj_skin,
  r_model_skin, r_model_pose, r_draw_xmodel, r_dpvs*, xanim/*. Sin DObj, sin esqueleto, sin viewmodel.
- El viewmodel (brazos + arma) y su animación son del cliente (cgame: CG_AddViewWeapon...). Disparo/recarga y
  munición son de bgame (PM_Weapon en el mismo Pmove que ya corre en H4). Impacto: bullet trace de servidor.
  Fogonazo/impactos: EffectsCore (20 .cpp/22.069 l.), sin portar.

### 5. Dependencias previas
- Renderer de modelos: hay que portar el front-end (r_scene, r_dpvs*, r_add_*, r_model*, r_dobj_skin,
  r_xsurface, r_draw_xmodel; ~40 TUs de gfx_d3d) o dibujar los DObj desde world_h4 con pose propia.
  r_model_skin_sse.cpp usa SSE: el shim xmmintrin.h solo tiene tipos (sin sse2neon); hay que usar la ruta C o NEON.
- Sonido: driver XAudio2 (sound/snd_driver_xaudio2*.cpp, 1620 l.) con XAudio2.h de stubs. No hay audio real; hace
  falta un driver nuevo (AAudio/Oboe en Android, CoreAudio o miniaudio en Mac). No bloquea jugabilidad.
- Red: el original corre servidor y cliente en el mismo proceso por loopback (listen server). No he verificado
  hilos (jobqueue jqBatch, hilo de servidor) en el camino zombies.
- Bucle original frente a integrar a mano:
  - Integrar a mano (G_RunFrame llamado desde world_h4 sin SV/CL): parece menos, pero G_InitGame depende de
    svs/sv (SV_LinkEntity, SV_SetConfigstring, snapshots, clientes) y los scripts tocan jugador, HUD, configstrings
    y cliente constantemente. Acabaría reimplementando server_mp a trozos, lejos del original.
  - Bucle original (SV_SpawnServer + SV_Frame dentro del harness, luego Com_Frame): más TUs, pero cada abort de
    stub nombra exactamente lo que falta y hay una referencia funcionando (el exe x86) para comparar logs.
  - Recomendación: servidor ORIGINAL completo (modo dedicado sin render, como `headless.ps1 -Zombies`), y cliente
    original (cl/cgame) en una segunda fase. Hasta entonces, un puente mínimo que dibuje desde los gentity del
    servidor con el renderer de H4, solo para los hitos visuales H5b-H5c.

## Plan por olas (estimaciones en agentes y días-agente; Opus razona, Sonnet bajo ejecuta)

Ola 0 — base común (2 agentes, 3-5 días, riesgo medio)
- Arena: programBuffer, Hunk y SL_* en la arena Ptr32; codepos de 32 bits relativos (EmitCodepos,
  Scr_ReadCodePos, `*(const char **)` de cscr_vm). Revisar VariableUnion y los 159+96+46 sitios crudos de
  compiler/evaluate/vm. Desactivar los static_assert de guardado en zombies.
- Hito H5a0: VM aislada en un ejecutable de prueba (Mac): compila un .gsc de prueba y ejecuta `main()` con wait/notify.

Ola 1 — scripts del mapa (2-3 agentes, 5-8 días, riesgo ALTO)
- Compilar clientscript + game + game_mp + game_sp + server + server_mp + xanim + resto de bgame (~180 TUs,
  ~300.000 líneas) en Mac arm64, con stubs que abortan.
- Hito H5a: SV_SpawnServer("zombie_pentagon") dedicado en Mac compila los ~267 .gsc y ejecuta
  maps/zombie_pentagon::main + _zombiemode init sin Scr_Error ni abort, con 0 errores de compilación de script.
  Verificación: el log de script/consola igual (orden de prints, nº de funciones) que el exe x86 de headless.ps1.
- Hito H5a': 600 frames de SV_Frame sin abortar; ronda 1 arranca (notify de ronda, spawners activados).

Ola 2 — zombie visible (2 agentes, 4-7 días, riesgo alto)
- Puente de dibujo: XModel + DObj + pose (xanim) + skinning (ruta C/NEON) con el renderer Vulkan de H4.
- Hito H5b: un zombie de spawner del mapa visible, en pose de reposo, en su sitio (captura Mac y Fold).
- Hito H5c: animado (ciclo de andar por XAnim del servidor), 24 zombies sin bajar de 30 fps en el Fold.

Ola 3 — IA (1-2 agentes, 3-6 días, riesgo medio)
- Pathnodes de zona, Actor_Think/navegación, colisión de actores con el mundo y entre ellos.
- Hito H5d: los zombies salen de las ventanas (barricadas por script) y persiguen al jugador por los pathnodes.

Ola 4 — armas (2-3 agentes, 6-10 días, riesgo alto). Va EN PARALELO a las olas 2-3 tras H5a (decisión «a la vez»):
las dos pistas comparten XAnim/DObj/skinning (Ola 2), así que la pista de armas empieza por PM_Weapon y bullet
trace (sin dibujo) y monta el viewmodel cuando el skinning de H5b esté.
- Cliente original: cl/cgame (cgame 45 + cgame_mp 22 + client 16 + client_mp 13 TUs) por loopback, CG_AddViewWeapon,
  viewmodel con animaciones (XAnim de brazos), PM_Weapon con el botón fuego/recarga/arma de los controles DS.
  Si el cliente completo se atasca: viewmodel dibujado por el puente con el estado de playerState.
- Hito H5e: M1911 inicial visible, dispara (bullet trace, munición baja, recarga con animación).

Ola 5 — partida (2 agentes, 4-8 días, riesgo medio)
- Daño/muerte por script (_zombiemode_spawner, _score), puntos, rondas, compras de pared, caja, HUD (hudelem/menús).
- Hito H5f: matar zombies suma puntos y la ronda 2 empieza sola; muerte del jugador y fin de partida.

Después (en el orden del usuario; estimación gruesa, sin investigar a fondo):
- Ola 6 — mecánicas (puertas, barricadas, Mystery Box, perks, Pack-a-Punch, trampas/ascensores de pentagon): son
  GSC (_zombiemode_blockers, _weapons, _perks...) más triggers/use (g_trigger_mp, player_use_mp). Si H5f funciona,
  es sobre todo cerrar builtins/stubs que vayan saliendo. 1-2 agentes, 4-8 días, riesgo medio.
- Ola 7 — sonido: driver nuevo debajo de snd_* (AAudio/Oboe en Fold, CoreAudio o miniaudio en Mac) en lugar de
  snd_driver_xaudio2*; falta verificar dónde están los bancos (SndBank de zona / streams). 1-2 agentes, 4-7 días.
- Ola 8 — efectos: EffectsCore (20 .cpp) + render de sprites/partículas en Vulkan. 2 agentes, 5-10 días, riesgo alto.
- Ola 9 — interfaz: HUD (hudelem, menús UI ya parcialmente en el harness) adaptado a los controles DS. 1-2 agentes.
- Ola 10 — más mapas (otras zonas zombie: carga de .ff + scripts del mapa), co-op (loopback ya existe; red real
  después), guardado (los static_assert de g_sp_save_* son el punto de partida; no verificado si el modo zombies original guarda algo).

Total estimación hasta H5f: 26-44 días-agente, de 6 a 10 semanas a ritmo de 1-2 agentes en paralelo. La incertidumbre mayor
está en la Ola 1: el número de bugs de 64 bits fuera de clientscript no se conoce hasta ejecutar.

## Riesgos
1. Bugs de 64 bits silenciosos en VM y juego (truncar punteros no siempre aborta: corrompe). Mitigación: Ptr32 con
   aserción de arena, ASan/UBSan en Mac, comparación de logs contra el exe x86 en cada hito.
2. Tamaño de lo que hay que compilar: H4 compila 88 objetos; el servidor solo son ~180 TUs más y el cliente otros
   ~175. El generador de stubs ayuda, pero un stub mudo en mitad del juego cambia el comportamiento.
3. Rendimiento en el Fold: compilar ~8 MB de GSC al cargar (no medido; estimación: segundos en -O2) y la VM +
   actores + skinning en CPU con 24 zombies. Sin medir.
4. Plataforma de referencia: no hay Windows en este Mac para correr headless.ps1. Comparar contra el original
   requiere el PC Studio (Windows). Sin eso la fidelidad se juzga a ojo.
5. Dependencias implícitas no verificadas: hilos (jobqueue, servidor), timers Win32, Sys_*, carga de iwd/FS,
   ragdoll/física (physics 142 modismos crudos) al morir zombies.
6. Inviabilidad parcial: si la VM no se estabiliza en 64 bits en ~2 semanas, alternativas por orden:
   a) compilar juego+VM en 32 bits: descartado, el Fold (Tensor G2) solo ejecuta arm64 (ADR); b) VM con valores de 32 bits forzados (todos los punteros de script como desplazamientos de
      arena, incluido VariableUnion): es la misma vía, más estricta; c) último recurso: lógica zombies reescrita en
      C++ a mano (rondas, spawners, IA simple) usando el motor para render/colisión: rompe el objetivo de fidelidad.

## Preguntas abiertas para el usuario
1. ¿Hay acceso al PC Studio (Windows) para correr BO1Zombies.exe headless como referencia de logs y capturas?
2. ¿Aceptas una fase intermedia con un puente de dibujo propio (zombies y arma dibujados desde el servidor) antes
   de tener cgame original, o prefieres esperar al cliente original aunque tarde más?
3. Sonido: ¿entra en este bloque (sin él la partida es muda) o va después de H5f?
4. ¿Prioridad Mac primero (depuración con ASan) y Fold solo en hitos, con las guardas habituales?
5. Los 33+20 builtins no portados: ¿se portan solo los que pentagon llame en la práctica (medido en H5a)?

## Resultados OLA 0 + H5a0 (2026-11-17)

VM GSC original (zdec/src/clientscript, 17 TUs + scr_const) compilada y ejecutada en arm64 dentro del harness
(`BACKEND=vk OPT=-O2 ./build.sh`, `H5_VM=1` prueba propia, `H5_VM=2` además los `maps/_zombiemode*` reales, `H5_VM=3` todos los GSC de las zonas, `H5_DEV=1` modo developer).
Commits en zdec/android-arm64: `1cc4d04` (VM en LP64) y `053dda8` (DB_SwapXAsset sin alloca).

- **Port LP64**: los punteros de script de 4 bytes (codepos, vectores, pilas de hilos, nodos de parseo) son desplazamientos
  de 32 bits sobre la arena Ptr32 (`cscr_ptr32.h`); ~409 reescrituras en el compilador, g_EndPos y el árbol de memoria en
  la arena. Bugs reales encontrados al ejecutar: tamaños fijos 12/24/8 en cscr_parser/cscr_evaluate (structs con punteros,
  ahora `sizeof`) y `alloca` en DB_SwapXAsset (fuera de la arena).
- **Prueba propia** (maps/h5test en memoria): 20/20 OK en retail y developer; aritmética int/float, cadenas, structs
  anidados, arrays indexados y por clave, copia de arrays, vectores, recursión, switch, waittill/notify con 2 hilos y con
  parámetros, waittillframeend, wait en bucle, endon (también sobre struct) y error de ejecución no terminal (avisa con
  archivo:línea y pila de llamadas, y el hilo sigue, como en el juego). main() termina en 21 frames de 50 ms.
- **GSC reales** (extraídos en memoria de los RawFiles de common_zombie, common_zombie_patch, zombie_pentagon y su
  parche; nada escrito a disco): **34/34 `maps/_zombiemode*` compilan**; 251/262 en total (igual en retail y developer).
  Los 11 que fallan son scripts que zombies no usa y fallan por contenido, no por el port: aitype/zombie_dog (falta
  character_sp_zombie_dog), _camera (build_deathmodel), _camsys (drawcurve/playerlinktocamera), _createcam (draw_point
  duplicado), _createpath (variable 'angle' sin inicializar), _drones (getcycleoriginoffset), _gib (falta
  maps\_weapons), _menus (sintaxis `if (menu = ...)`), _notetrack (playnotetrack), _rusher (falta animscripts/anims_table),
  _specialops (falta maps/_load).
- **Hallazgos para H5a**:
  - Las zonas parche solo cuentan si se respetan las banderas reales (common_zombie 256, common_zombie_patch 1024,
    nivel 0x4000, parche de nivel 0x40000) y se enlazan los duplicados de g_copyInfo con override (DB_PostLoadXZone).
    El harness H4/P4 usaba prioridades cíclicas y no enlazaba duplicados (466 solo en code_post_gfx): H5 lo hace ya para
    RAWFILE; el resto de tipos falta (al enlazarlos todos peta en DB_AllocMaterial).
  - Las tablas reales de builtins registran como `void()` funciones que reciben `inst` (p.ej. Scr_AddStruct): en arm64
    x0 llega con basura. Hay que envolverlas al portar las tablas.
  - debugger/evaluate compilan pero no están portados a fondo; los builtins del motor en H5 son nombres (Scr_Error al
    ejecutarse).
- **Lo que bloquea H5a** (ejecutar `maps/_zombiemode::main`): la capa de juego real (g_scr_main_mp.cpp y los carriles SP
  sin compilar), entidades (gentity, level, players), las firmas tipo Scr_AddStruct(inst) y el override completo de
  DB_PostLoadXZone para tipos que no son rawfile.

## Resultados OLA 1 = H5a (2026-11-17)

Servidor dedicado original en el harness de Mac (`BACKEND=vk OPT=-O2 H5G=1 ./build.sh`, ejecución `H5_GAME=1`, backend
trace, datos en native/gamedata): SV_Init → SV_SpawnServer("zombie_pentagon") → 600 × SV_Frame(0, 50).
Commit en zdec/android-arm64: `e2e52b7` (local, sin push; cm_trace.cpp ajeno fuera). El harness (h0) no es repo git.

- **Resultado** (stubs duros, sin `H0_STUB_SOFT`): `600 frames de servidor sin abortar (level.time=30000)`, G_RunFrame=600,
  rc=0. Compilan todos los GSC que carga pentagon; `maps/zombie_pentagon::main` → `_zombiemode::main` → `_zombiemode_load`
  corren enteros, se crean 955 entidades (487 script_brushmodel, 95 script_model, 42 actores de spawner...).
- **Builtins** (gancho `#ifdef H5G` en cscr_compiler/cscr_vm, informe `[H5G-BUILTIN*]` al salir): 635 referenciados por
  los scripts compilados, 95 llamados en 600 frames (isdefined 28.613, getdvarint 5.803, getplayers 3.327, gettime 2.729,
  getsubstr, distance, bullettrace, spawnstruct, getentarray, precache*, loadfx, setmodel, codespawn, moveto...).
  **Faltan 19** referenciados que siguen sin portar (`GScr_SpNotPorted_*`, lanzan Scr_Error), **ninguno llamado**:
  splitviewallowed, getdebugeye, shoot, recordenttext, recordline, updateprone, setsoundblend, record3dtext, magicgrenade,
  savegamenocommit, commitsave, issavesuccessful, updategamerprofile, setuinextlevel, prefetchlevel, recordent,
  setdebugangles, setdebugorigin, givegamerpicture. Ninguno cae en un stub generado.
- **Errores de script**: 0 (gancho en RuntimeErrorInternal). Avisos de carga: `shock/electrocution.shock` y
  `shock/zombie_death.shock` no están en las zonas cargadas: cae a `shock/default.shock` (code_post_gfx), como el código original.
- **Sin jugador**: con 0 clientes el script espera a los jugadores (getnumconnectedplayers/getnumexpectedplayers cada frame):
  la ronda 1 no arranca. Es el siguiente paso (H5a' / H5b).

Bugs de 64 bits reales encontrados al ejecutar (todos corregidos en zdec):
- `_Interlocked*` de 32 bits devolvían `long` (64 bits): `_InterlockedDecrement(...) << 16` no descartaba los bits altos y las
  cadenas de script con refCount 0 no se liberaban nunca (árbol de memoria lleno). compat/intrin.h devuelve `int`.
- Tamaños literales de x86: elementos de qsort 4u (debugger, huffman `nodeCmp` con `+12`, unlockables `+264`),
  gentity 760 / gclient 10720 en SV_LocateGameData, objBuf de DObj 31 palabras (36 en LP64), IKState 3680, cachedClient_s 10112.
- `jmp_buf` de los errores de script declarado `int[16]`: setjmp de arm64 desbordaba el hueco (bionic ni lo compilaba).
- ~125 llamadas varargs con `Ptr32` (Com_Printf/va con `.get()` que faltaba; detectadas con `-Wclass-varargs`) y la
  forma de plantilla de sprintf_s/_snprintf_s (h0_varg).
- `Scr_FindAnimTree` devolvía el codepos crudo (falta `.get()`); level_bgsAnim y el buffer de LargeLocal fuera de la arena.

Decisiones (lo más fiel al original):
- Hilo del servidor **cooperativo**: Sys_WakeServer ejecuta una vuelta de SV_ServerThread en el mismo orden y cierra el
  handshake del mod (`s_svFramesRun`, sin él SV_WaitServer espera 2 s por frame). Sin G_ClearVehicleInputs (sin vehículos
  Nitrous) ni G_SP_ProcessSaveQueue (sin guardado).
- Dvars de cliente que el script lee y en el original siempre existen (SP corre con cliente local): `cg_usingClientScripts`
  (CG_RegisterDvars, 1) y `con_typewriter*` (Con_Init). Sin el primero `_createfx.gsc` creaba en el servidor los 175
  efectos createfx y `G_Spawn: no free entities`; sin los segundos, SetSavedDvar fallaba en `_load_common.gsc`.
- PMM_ALLOC/FREE (gestor lock-free de física con punteros de 32 bits empaquetados) → memoria alineada en el harness.
  Funciones sueltas de TUs de cliente extraídas tal cual (h5_extract.py): RotatePoint, Com_IsRagdollTrajectory,
  XModelGetStaticBounds, SND_HashName, cdl_proftimer. TUs reales nuevas: destructible, ik, flame (system/damage/physics/clases),
  glass, DynEntity, dvar_cmds, com_stringtable_obj...
- Stubs que devuelven 0 a propósito, uno a uno con su motivo en harness2/safe0_h5.txt (Steam, Radiant, demo, StatMon,
  trazas de sonido del mod, cl_debugdata...). Pendiente conocido: `Phys_GetCurrentTime` (física Nitrous del servidor sin portar).
- El override de duplicados de DB_PostLoadXZone sigue solo para RAWFILE y solo con H5_VM/H5_GAME: no toca H4/P4.

Comprobado tras los cambios: H4 en Mac (Pmove original, pies z=16.1, 1 frame trace) y la librería de la app (NDK, vk).

## Resultados OLA 2 = H5b + H5c (2026-11-17)

Mac M1, `BACKEND=vk OPT=-O2 H5G=1 ./build.sh`. Servidor: `H5_GAME=1 H5_PLAYER=1` (backend trace o vk). Vista:
`H5_VIEW=1` con el entorno de MoltenVK (ver vk/run_vk.sh; las variables DYLD no pasan por perl ni por `env` del sistema).
Commits en zdec/android-arm64 (locales, sin push; cm_trace.cpp ajeno fuera): `cebcbeb` (jugador, zombies, LP64) y
`e9689d5` (r_model_skin en LP64).

**Hito H5b cumplido**: con el jugador conectado la ronda 1 arranca, aparecen zombies (actores con XModel real) y se ven en
el render Vulkan de H4 con textura, luz y animación. Capturas en `docs/evidencia/h5b/` (fuera de git):
`h5b_zombies_lit_t15000.png` (dos zombies lit a los 15 s), `h5c_anim_t21200.png` y `h5c_anim_t21600.png` (el mismo
zombie con dos poses de andar, 400 ms entre medias), `h5b_zombie_unlit_t15000.png` (técnica UNLIT, primera prueba) y
`h5b_camara_jugador_t12500.png` (ojo del jugador del servidor: los zombies quedan detrás de las paredes).

Cifras (600 frames de 50 ms, stubs duros):
- Jugador: el arnés headless original del mod (`bo1_testclient`, game_sp/g_sp_client.cpp) hace SV_AddTestClient en t=0,
  estado 5 (activo) en t=100 ms, `all_players_are_connected=1` y 500 puntos en t=150, equipo 2 y salud 100 en t=200.
- Ronda 1: `mus_zombie_round_start` en t=2200 ms. Primer actor en t≈11 s. En t=29 s hay 6 zombies vivos, 5 andando
  (ai_zombie_walk_v3/v6/v7/v9 e idle), salud 150, en el suelo a z=16,1 (la misma cota que H4) y el más cercano a 550,8 u.
- Render: 2 actores y 11 superficies en t=12,5 s, 6 actores y 33 superficies desde t=22,5 s, todas con la técnica lit (10).
- 600 frames sin abortar (rc=0), 0 errores de script, 164 builtins llamados de 635 referenciados. Los 19 sin portar
  siguen sin llamarse. Con `H0_STUB_SOFT=1` no queda ningún stub blando en el camino.

Bugs reales encontrados al ejecutar (corregidos en zdec):
- `GetMinBitCountForNum`: `_BitScanReverse` escribe 8 bytes (unsigned long) sobre un `int`. Devolvía 0 bits y saltaba el
  assert de MSG_WriteRangedFloat al enviar el primer snapshot.
- `XAnimTreeSize` devolvía 8 (el tamaño x86) en lugar de `sizeof(XAnimTree_s)` (16 en LP64): hijos basura y assert en
  XAnimResetAnimMap. El build x86 había plegado tres entradas de DB_GetXAssetSizeHandler en esa función, y LocalizeEntry
  copiaba 16 bytes. Se separan con `DB_SizeofXAsset_8Bytes_` (diagnóstico con watchpoints de lldb).
- A* (`actor_navigation`, `pathnode`): el nodo centinela `TopParent` vivía en la pila y se enlazaba con PTR32. Ahora sale
  de un pool en la arena (`Path_TopParentScope`, 8 niveles).
- r_model_skin.cpp: casts de puntero a byte, alignas y `_m_empty` (MMX) no compilaban en arm64.

Decisiones:
- **Jugador**: el arnés headless que ya trae el mod (lo mismo que `tools/headless.ps1 -Zombies +set bo1_testclient 1`):
  bot NA_BOT, SV_ClientEnterWorld retrasado un frame. Se descartó escribir un cliente propio. Corre el Pmove ORIGINAL del
  servidor (SV_UpdateBots → SV_ClientThink). La cámara de la vista se toma de su `ps` (origin + viewHeightCurrent,
  viewangles). **Pendiente H5d**: meter la entrada de H4 en el usercmd del bot (gancho en SV_UpdateBots, donde ya están
  G_SP_Headless{Replay,Move,Fight}Command). Hoy el jugador no se mueve y el pmove_h4 independiente sigue solo para H4.
- **Física GJK** (phys_gjk*, x87 y identificadores de 32 bits): no se porta. `phys_player_collision_mode=0` y
  `phys_ai_collision_mode=0`, que es la ruta CM_BoxTrace del propio motor. Los dvars se registran con los valores de
  Phys_Init. Con `#ifdef H0_HARNESS`, gjkcc_prolog/epilog no hacen nada en modo 0 y se salta PM_UpdatePush. Pendiente: el
  empuje jugador-actor.
- **Puente de render** (h5_game.cpp + world_h4.cpp): no es el front-end del cliente (CG_/R_AddDObjToScene sin portar).
  Por cada actor: G_DObjCalcPose (pose del servidor con su XAnim), DObjSkelMat = base inversa × hueso × entidad (como
  R_SkinXModelCmd; las DObjAnimMat del servidor son locales a la entidad, hueso raíz en 0). Después R_SkinXSurfaceSkinned
  en CPU (C portable, no la ruta SSE) y R_DrawXModelSkinnedUncached con colocación identidad. Se extrajeron tal cual
  ConvertQuatTo(Inverse)SkelMat (fx_marks.cpp) y R_TransformSkelMat (r_dobj_skin.cpp), y entra r_xsurface.cpp.
- **Luz de personaje**: la técnica lit lee el atlas de volumen de luz de modelo (r_model_lighting.cpp, que se rellena desde
  el lightgrid y no está portado). Mientras tanto se usa un volumen neutro 4x4x4 A8R8G8B8 (la misma imagen de programa 12,
  valor 0x80808080, `H4_MODELLIGHT`) y R_SetHeroLighting con valores neutros (sin ellos sale negro). Si falta el volumen, se
  usa la primera técnica sin ese muestreador (UNLIT, que sale blanco).
- Stubs que devuelven 0 a propósito, con su motivo en safe0_h5.txt: Friends_GetCount, Demo_*, *_WriteGameState,
  CG_QuickPrintFlush, Sys_IsLANAddress, trazas de sonido del mod, CG_IsShowingZombieMap, FX_GetSystemRemote,
  G_SP_SaveGame y SND_FindAlias (soundexists=false hasta la ola de sonido).

Pendiente: H5d (persecución con la entrada de H4 en el bot y el gancho de SV_UpdateBots), lightgrid real
(R_LightGridLookup → atlas de luz de modelo), LOD por distancia, ocultar partes (DObjGetHidePartBits) y gibs, y un render
continuo en ventana (hoy captura cada `H5_VIEW_EVERY` frames de servidor).

Comprobado tras los cambios: H4 en Mac (30 frames, 33 fps, PNG correcto) y la librería de la app
(`TARGET=ndk APP=1 BACKEND=vk`, libmain.so enlaza).

**Anexo H5b (prueba de rondas, 2026-11-17).** `H5_PLAYER=1 H5_SET="bo1_testclient_fight 1;bo1_testclient_god 1"`,
4000 frames (200 s), `H0_STUB_SOFT=1`: tres `mus_zombie_round_start`
(t=2,2 s, 69,5 s y 154 s), 27 zombies generados, puntos de 500 a 3650 por impactos y bajas, salud 100 todo el rato, rc=0,
0 errores de script, 208 builtins llamados, 0 stubs blandos. Sin god y con el jugador quieto cae a los 72 s y suena
`mus_zombie_game_over` a 73,8 s: es lo que hace el original con un jugador solo que no se mueve.

## Resultados OLA 3a = H5d (2026-11-17)

Mac M1, `BACKEND=vk OPT=-O2 H5G=1 OSUF=d ./build.sh` (H5e compila con OSUF=w). Ejecutar: `H5_GAME=1 H5_PLAY=1
[H5_PLAY_SECONDS=120] [H5_VIEW=1 H5_PLAY_CAM=chase|first H5_PLAY_SHOT=s P4_OUT=.../h5d.png]`. P4_OUT tiene que llevar
extensión: Shot inserta el sufijo antes del punto. Commits en zdec/android-arm64 (locales, sin push): `686b86d` (DObjCreate
LP64) y `00e780e` (gancho de SV_UpdateBots).

**Hito H5d cumplido** en el Mac: el jugador del servidor se mueve con la entrada guionizada de H4 (|v|=190 u/s andando,
giros, agacharse) y los zombies salen, rompen las barricadas, entran, lo persiguen hasta ~30 u y le pegan: `GOLPE 1 al
jugador: salud 100 -> 40` (t=62,4 s con trace, 52,7 s con vista). La salud se regenera a 100 en ~3 s. Si sigue rodeado,
`zombie_damage_failsafe` (script original contra exploits: 5 s tocando sin moverse) lo mata y llega el game over (sessionState 3,
cámara de intermedio). Logs `[H5D]` y capturas en `docs/evidencia/h5d/` (fuera de git): `h5d_trace_120s.log`; `chase/` (13
PNG, el jugador visto desde detrás con dos zombies encima en t=52700); `first/` (7 PNG, zombie a bocajarro en t=50200).

Arquitectura:
- `h5_play.cpp` (nuevo) tiene un bucle unificado a 60 Hz: entrada → H4_Update → SV_Frame(msec) → H4_Frame cada frame.
  `g_h0BotCmdHook` (sv_main_mp.cpp, `#ifdef H0_HARNESS`) arma el usercmd del bot desde la entrada de H4, con la semántica
  de CL_FinishMove (`angles = ANGLE2SHORT(view - delta_angles)`, bits de sprint/agachado/tumbado/salto). `g_h5pCmdExtra`
  queda libre para que H5e añada fuego, ADS y recarga.
- `g_h4PlayerSink` (world_h4.cpp): con servidor, PlayerMove no llama a pmove_h4. La cámara sale del `ps` del servidor,
  interpolado entre los dos últimos frames de servidor con `sv.timeResidual/frameMsec`, sin predicción. Las viewangles
  pedidas se aplican al instante y la postura forzada sale de EV_STANCE_FORCE_*. Sin servidor, H4 sigue con pmove_h4
  (H4_PHYS comprobado).
- Render: los actores se dibujan cada frame. Con la cámara chase también se dibuja al jugador (ET_PLAYER). En el render
  hay que poner `bgs = &level_bgs` alrededor de G_DObjCalcPose, porque G_PlayerController usa bgs y bgs es nulo fuera de
  G_RunFrame.

Bugs encontrados al ejecutar:
- **DObjCreate/DObjCreateExt (LP64)**: escribían por desplazamientos x86 (buf+6 entnum, +92 hidePartBits, +112...). El
  entnum caía dentro del puntero del árbol y quedaba a 0, así que XAnimProcessServerNotify no notificaba ningún notetrack
  ("board", "end") a los scripts. Por eso los zombies se quedaban golpeando la barricada sin entrar. Ahora se escriben los
  campos por nombre.
- **actorLocational{Mins,Maxs}{,Big}** (cg_world.cpp, no compilado): los stubs de datos los dejaban a cero, la AABB
  localizada de jugadores y actores salía vacía, y ni el melee de zombie ni las balas tocaban nada. Lo mismo con
  **controller_names** (cg_ents_mp.cpp). Los define H5e en h5_weapon.cpp junto con BG_Player_DoControllers y
  MatrixTransformVectorQuatTrans, extraídas.
- SV_UploadStats al acabar la ronda: `xblive_wagermatch`/`xblive_basictraining` eran nulos. Se registran en
  H5G_RegisterMissingDvars, y SV_DWWriteClientStats pasa a safe0.
- CS_DisplayName (Scr_PlayerDamage) era un stub que abortaba. Ahora se extrae de common.cpp.

Rendimiento (vista Vulkan, 1280x720, M1): skinning CPU de media 0,44-0,48 ms con 6-7 actores (~0,07 ms por actor, pico
1,7 ms), envío de actores 0,3-0,4 ms, H4_Frame 2,6-3,3 ms y SV_Frame 0,5 ms. No hace falta LOD en el Mac. Para el móvil, si
el factor es de 3-4x, 24 zombies (el máximo del juego) costarían unos 6-7 ms. Propuesta: tope de skinning por distancia (más
allá de ~1500 u, reutilizar los vértices del frame anterior o saltar actores fuera del frustum) y LOD de XModel por distancia
(el lodInfo del modelo) si el perfil del Pixel lo pide.

Pendiente para H5f: ritmo de melee (solo 2 llamadas a `melee` en 5 s con 2 zombies pegados; revisar los notetracks "fire"
de las animaciones de ataque y si los fallos vienen del rayo de 64 u contra la hitbox), last stand / solo revive en lugar
de game over directo, puntos por golpe y por muerte (con armas de H5e), avance de rondas y predicción del jugador en el
cliente (hoy la cámara va interpolada con 50 ms de retraso).

## Resultados OLA 3b = H5e (2026-11-17)

Mac M1, `BACKEND=vk OPT=-O2 H5G=1 OSUF=w ./build.sh`. Para disparar con la lógica original se usa el arnés de pelea del mod
(`H5_SET="bo1_testclient_fight 1"`, que llama a G_SP_HeadlessFightCommand: apunta, ADS, `BUTTON_ATTACK` bit 0, recarga
bit 5). `H5E_NEAR=300` coloca al jugador a 300 u de un zombie visible cada 2 s, porque el movimiento por su cuenta es cosa de
H5d. Ejecutar: `H5_GAME=1 H5_PLAYER=1 H5_FRAMES=1500 H5E_NEAR=300 H5_SET="bo1_testclient_fight 1"` (con trace tarda unos 3 s;
con Vulkan se añade `H5_VIEW=1 H5_VIEW_CAM=player H5_VIEW_EVERY=2 P4_OUT=.../vm.png`). El viewmodel también sale en el bucle
de H5d con `H5_PLAY=1 H5_PLAY_CAM=first`. Commits en zdec/android-arm64 (locales): `f36c6cd` bullet, `fd50deb` ik_import,
`c70ea34` xanim_clientnotify, `1ea71cf` cg_weapons.

**Hito H5e cumplido.** La M1911 dispara por la cadena original: Pmove → PM_Weapon → FireWeapon → Bullet_Fire →
Bullet_Trace (traza por hueso con DObjTraceline) → G_Damage. El cargador baja 8→0 con 96 ms entre tiros, ADS 1,00 y
recarga completa (estado 10, 1800 ms con el cargador vacío y 1630 con bala en recámara; 8/24 → 8/16 → 8/9 → 8/1). Los
zombies reciben daño por zona: 20 en el torso; en la cabeza el GSC lo sube a 70 (hitloc 1-2). Mueren:
`impacto ACTOR ent 853 ... salud 25 -> 0 MUERTO`. En 1500 frames: 20 disparos, 51 impactos (20 en actores, 450 de daño),
3 muertes y 2 recargas, sin abortar. Registro `[H5E]` en `docs/evidencia/h5e/h5e_trace_1500f_H5E.log`.

Viewmodel: el cgame original (`cgame/cg_weapons.cpp`, compilado entero en H5G) corre en `h5_weapon.cpp` sobre un cg_s propio:
- predictedPlayerState = ps del servidor; vista = ojo del jugador.
- CG_UpdateViewWeaponAnim (DObj de manos viewhands_usmc + t5_weapon_1911_viewmodel, XAnim según ps->weapAnim).
- Posición: la cadena de CG_AddViewWeapon (PositionToADS, BG_CalculateWeaponMovement, ClientSpecific con cg_fov 65,
  cg_gun_fovcomp_x -2 y cg_fovCompMax 85, las dvars originales) → viewModelAxis → CG_UpdateViewModelPose.
- Esqueleto: como CL_DObjCreateSkelForBones + DObjCalcSkel.
- Dibujo: se limpia la profundidad (en lugar del depth hack) y se deforma con el mismo puente de skinning que los actores.

Capturas en `docs/evidencia/h5e/`: entrando en ADS con un zombie delante, mira sobre el zombie, frame del tiro, recarga a
media animación (sale el cargador), fin de recarga y modo H5_PLAY en primera persona.

Bugs encontrados al ejecutar:
- **actorLocational{Mins,Maxs}{,Big}** a cero (stubs de datos): las balas atravesaban a los zombies. Única definición en
  h5_weapon.cpp; h5_play.cpp remite a ella. También **controller_names**, que hacía caer G_PlayerController.
- **ik_import.cpp (LP64)**: leía entnum, models, numModels, skel y localClientIndex por desplazamientos x86 del DObj. El
  viewmodel (handle 1536) entraba en IK con un entnum basura y caía en CG_GetEntity.
- **xanim_clientnotify (LP64)**: paso fijo de 24 bytes con XAnimClientNotify de 32. Las entradas se solapaban y la 64 pisaba
  m_numNotifies. Ahora la lista se indexa por tipo (64 × 32 bytes).
- **cg_weapons.cpp (LP64)**: szXAnims y cadenas por `.get()`, memset de cg_weaponsArray por sizeof y notifies por tipo.
- `ui_gv_reloadSpeedModifier` era nulo (TU de UI sin compilar) y daba SIGSEGV al empezar la recarga. Se registra con los
  valores originales (0, 0, 4).
- Notify "notetrack" a los client scripts: sin VM de CSC, el primer Scr_Add* acababa en Sys_Error ("Internal script stack
  overflow"). En H5G se salta si `cg_scr_data.levelnotify` es 0.
- Extraídas tal cual por build.sh, sin compilar sus TUs enteras: MatrixTransformVectorQuatTrans y BG_Player_DoControllers
  (cg_pose_mp.cpp); Hunk_AllocXAnimClient y CG_GetPredictedPlayerState (cg_main_mp.cpp). CG_GetWeaponIndexForName
  (cg_main.cpp) se copia en h5_weapon.cpp. CG_SetupWeaponDef deja de ser stub y corre la original desde G_InitGame.

Stubs que quedan (olas posteriores):
- Fogonazo y efectos de impacto: EffectsCore, FX_GetSystem.
- Sonidos de notetrack: `CG_PlayClientSoundNoteTracks` en safe0_h5.txt.
- Notify CSC de notetracks; láser; camuflaje (CG_SetupWeaponOptionsRender).
- Iluminación real del viewmodel: sale plana, sin lightgrid.
- CG_DoControllers del viewmodel.
- Bugs LP64 latentes no ejercitados: `*((unsigned int *)cent + 201)` (flags del centity) en CG_AddPlayerWeapon,
  CG_FireWeapon e ik_import, y los desplazamientos g_animRateOffsets de cg_weapons.

Pendiente para H5f:
- Puntos por golpe y por muerte. El GSC ya los da con el arnés (`score 600 -> 610`); hay que comprobarlos con
  maps/_zombiemode_score y el HUD.
- Avance de rondas: contar zombies muertos con el arma y comprobar que sale la ronda 2.
- Fuego desde el bucle H5_PLAY: `g_h5pCmdExtra` sigue libre y hoy en H5_PLAY solo hay viewmodel, sin disparo.
- El viewmodel usa el ps del servidor sin interpolar (la cámara de H5d sí interpola) y el XAnim avanza solo en los frames
  con render.

## Resultados OLA 4 = H5f (2026-11-17)

Mac M1, `BACKEND=vk OPT=-O2 H5G=1 OSUF=f ./harness2/build.sh` (salida `out_vk_f_h5`). Partida del hito:
`H5_VIEW=1 P4_OUT=.../h5f.png H5_PLAY_SHOT=20 H5_SET="bo1_testclient_plan qr,wall_m14,ammo_m14" H5_GAME=1 H5_PLAY=1
H5_PLAY_SCRIPT=2 H5_PLAY_SECONDS=420` con `vk/run_vk.sh` (sin vista: `P3_BACKEND=trace`). Commits en zdec/android-arm64
(locales): `b619591` ik_import LP64, `e959cab` gancho g_h0EndLoadScriptsHook.

**Hito H5f cumplido.** Partida de 7 minutos de juego simulado sin abortar (rc=0):
- Rondas 1 → 6: cambio de ronda en t = 89,4 / 151,9 / 197,4 / 273,9 / 347,4 s.
- 10.700 puntos y 86 zombies muertos con puntos.
- Compras hechas por los scripts: Quick Revive (500), M14 de pared y una tercera compra de 250. El plan tenía un tercer paso `ammo_m14`, pero el log no confirma qué se compró. También recogió un power-up Death Machine (minigun_zm).
- Un last stand en la ronda 4. Solo, con QR, el propio GSC hace la penalización de puntos, quita el QR y revive al jugador a los 10 s (REVIVIDO, salud 100).
- Ningún game over.

Log filtrado: `docs/evidencia/h5f/h5f_hito.log`. Las 34 capturas con HUD y viewmodel van cada 20 s y en cada evento (compra, ronda, abatido, revivido).

Qué hay en cada pieza:
- **Entrada (`h5_input.h`)**:
  - `struct H5PlayerInput { moveFwd, moveRight, lookYaw, lookPitch, buttons, weaponRequest }`.
  - Botones `H5IN_*`: FIRE, ADS, RELOAD, MELEE, USE, JUMP, STANCE, PRONE, SPRINT, NEXTWEAPON, FRAG y SMOKE.
  - Proveedor `g_h5pInputProvider`: es lo único que tienen que rellenar los controles táctiles.
  - h5_play.cpp lo convierte en el usercmd con los bits ORIGINALES de CL_CmdButtons: 0 ataque, 1 sprint, 2 melee, 3 usar, 5 recargar, 11 ADS, 14 y 15 granadas.
  - Movimiento, postura y salto pasan por la capa de H4 (cl_input).
  - Una pulsación queda retenida hasta el siguiente usercmd, como kbutton.wasPressed.
  - Cambio de arma por usercmd.weapon (siguiente primaria que lleva, como CycleWeapPrimary). Respeta el SwitchToWeapon del script (botInfos.weapon).
- **Piloto (`H5_PLAY_SCRIPT=2`)**: la política de pelea del mod (G_SP_HeadlessFightCommand y el plan bo1_testclient_plan) se traduce cada frame a H5PlayerInput. Así se prueba la misma API que usará la app. Ninguna lógica de juego está reescrita: puntos, rondas, compras, last stand y revive son el GSC original.
- **[H5F]**:
  - round_number y zombie_total se leen del nivel con identificadores canónicos (gancho al final de Scr_EndLoadScripts).
  - Puntos de `sess.cs.score`; last stand de `client->lastStand`; QR con G_SP_HasPerk.
  - Se registran ronda, vivos, por salir, puntos, arma/munición, salud, compras, abatido, revivido y un resumen FIN.
- **HUD**: se dibuja con la lista 2D original del renderer (R_BeginFrame, ProjectionSet2D, R_AddCmdDrawText/StretchPic, R_EndFrame, R_IssueRenderCommands). Muestra ronda (roja), puntos, munición y arma, salud/QR/zombies, ABATIDO y una cruz. `H5_HUD=0` lo quita.
- **Cámara y viewmodel**: el cgame corre por frame de RENDER con el tiempo de servidor interpolado y la cámara interpolada (g_h5wViewOverride/Org/Ang/Time). El XAnim del viewmodel avanza en todos los frames. En H5_PLAY el viewmodel está activo por defecto, salvo con `H5_PLAY_CAM=chase`.
- **Melee de zombie**: es el original. zombie_melee.gsc espera la nota "fire" y llama a `melee()` → Actor_Melee → Weapon_Melee → Melee_Trace contra el DObj del jugador. Antes caía en IK (ver bugs).

Bugs encontrados al ejecutar:
- `IK_Process` era stub: se compilan ik/ik_process e ik/ik_layers.
- **ik_import.cpp (LP64)**: GetBoneMatrixArrayLocalBones y CalcAnimatedIKBonesBits leían numBones, parentList, numRootBones y trans por los desplazamientos x86 de models[0] (+120), y partBits por +20. Daba SIGSEGV en la melee del zombie y en balas contra el jugador. Ahora van por nombre.
- `pmove_t::pmove_t(const pmove_t*)` era stub y abortaba en reviveplayer, el revive solo con QR. Se copia literal en pmove_h4.cpp porque cg_predict_mp.cpp no compila en LP64.
- `Material_Sort` era stub (r_material_load_obj) y lo llamaba R_BeginFrame al registrar las fuentes del HUD. En la ruta 2D se pone `rgp.needSortMaterials = 0`: H4 ordena el mundo a su manera.
- La penalización de last stand se registraba como compra. Ahora sale aparte.

Medidas en el Mac con vista: H4_Frame 17,5 ms y SV_Frame 0,6 ms de media. Skinning 0,9 ms de media con un pico de 259 ms (carga de modelos), hasta 18 actores.

H4 (`BACKEND=vk`) y `TARGET=ndk APP=1 BACKEND=vk` siguen enlazando.

Pendiente o conocido:
- El viewmodel en last stand no siempre muestra la pistola, y la cámara no baja a la altura de abatido.
- El ritmo de melee solo se ha comprobado por la nota; falta medir golpes por segundo.
- Sin sonido ni FX.
- Ojo con el disco: con `P3_BACKEND` por defecto el log de la vista vk crece unos 9 GB en 7 min (traza D3D). Hay que filtrarlo al vuelo.

Siguiente ola recomendada: INTEGRAR EN LA APP ANDROID.
- Servidor y juego en el proceso nativo de libmain.so: H5G en TARGET=ndk.
- Los controles táctiles DS rellenan H5PlayerInput mediante g_h5pInputProvider.
- Guardas de memoria y CPU en el Fold: memguard, V9_MAX_MB, mon_kill_fold, pruebas por pasos.

## Resultados OLA 5 = juego completo en la app del Fold (2026-11-17)

Compilar e instalar: `cd native/nativeapp && BACKEND=vk OPT=-O2 H5G=1 ./build.sh install` (salida del harness en
`harness2/out_app_vk_h5`; sin `H5G` sigue saliendo la app H4). Prueba con guardas: `nativeapp/run_h5_fold.sh FRAMES SEGUNDOS etiqueta`
(lanza `mon_kill_fold.sh` en segundo plano, filtra logcat por las etiquetas de la app, corta el log a 40 MB, capturas con `SHOT=s`).
Con adb por TLS el serial es el nombre mDNS: `FOLD=adb-<serie-adb>-...` (el corto ya no lo acepta adb).

**Hito OLA 5 cumplido** en el Fold (interior abierto, formato DS, Vulkan, -O2). `libmain.so` arranca el servidor original de
zombie_pentagon dentro del proceso y corre el bucle de H5f (`H5P_Run`) a tiempo real con la vista Vulkan. Partida de 160 s
(`out_fold/log_h5_play3.txt`) jugada SOLO con toques de pantalla: ronda 1 -> 2 en t=95,4 s, puntos 500 -> 1280 (4 zombies muertos
con la M1911), golpes de zombie (100 -> 40, regeneracion), y al segundo golpe sin Quick Revive el GSC da game over (sessionState 3).
Sin abortar y con las guardas sin saltar.

Medidas (partida de 160 s, 1840x1104 arriba + capa de controles abajo):
- 58,2-60,9 fps (frame medio 16,4-17,2 ms, peor 39-66 ms); CPU del hilo del juego 6,5-10,1 ms/frame.
- Por frame (H5D-PERF): skinning CPU 1,36 ms de media (max 4,7 ms, hasta 13 actores), envio de actores 0,42 ms, SV_Frame 2,3 ms;
  H4_Frame 14,3 ms de pared (incluye la espera de vsync en el Present).
- Memoria: VmRSS 917-938 MB y PLANO (dumpsys RSS max 1025 MB, PSS ~900 MB); Graphics 361-374 MB; Gpu 669 MB (base 389, +280);
  MemAvailable >= 4,29 GB. Arranque hasta el jugador activo: 1,4-2,7 s.
- Pasos previos: 1 frame (rc 0), 30 frames (rc 0), 600 frames (59 fps, rc 0), 600 frames a pantalla completa (debug.bo1.ds=0).

Prueba por toque: `nativeapp/pilot_touch.py` es un "pulgar automatico" en el Mac. Lee el log [H5D] (posicion, yaw, zombi mas
cercano) y contesta solo con `adb shell input motionevent/tap` sobre los controles DS: analogico derecho para girar hacia el zombi,
FUEGO, RECARGA, CUCHILLO y analogico izquierdo para andar o recular. Recorre la misma ruta que un dedo (OnInput -> H5App_Input ->
H5PlayerInput). El movil estaba bloqueado: la actividad lleva showWhenLocked/turnScreenOn y se ve encima del bloqueo sin desbloquearlo.

Que se cambio:
- **Build Android con juego**: `nativeapp/build.sh` admite `H5G=1` (sufijo `_h5`) y compila una copia parcheada de la glue
  (`sed` en la carpeta de salida, sin tocar el NDK) con 64 MB de pila para el hilo de android_main (bionic da ~1 MB; el motor se
  escribio para la pila del hilo principal). `aligned_alloc` (API 28) -> posix_memalign; `execinfo` (API 33) fuera en Android.
- **`-fsigned-char` en TARGET=ndk**: el codigo decompilado hace `(char)x` esperando signo. Primer fallo: `ps->movementDir = (char)moveyaw`
  daba 248 y saltaba el assert de BG_PlayerToEntitySetTrajectory. Asi Android usa la misma semantica que x86 y que el Mac.
- **Bug LP64 (zdec `9a16658`)**: CM_TestInTempBrush, CM_TraceThroughTempBrush y CM_SightTraceThroughTempBrush leian
  `PhysGeomInfo.brush` (PTR32) como un puntero de 64 bits. Daba SIGSEGV en G_DropPathnodesToFloor (G_InitGame) en el Fold.
- **Fuga de RSS resuelta** (la de ~5 MB/s de H4 y del ADR): `trace.cpp` metia en `g_ts.drawList` un TraceDraw con std::string por
  cada draw, sin tope y sin lector. Ademas `NameOf` (main2) re-enumeraba todos los assets cuando una textura no estaba en su mapa.
  Con `P3_TRACE=off` ya no se registra ni se buscan nombres. Mac, 60 s con vista: 934 -> 542 MB y plano. Fold: 917 -> 1356 MB en
  110 s antes; 924 MB plano despues.
- **h5_play.cpp**: con proveedor de entrada el bucle va a tiempo real (dt medido y recortado a [1/240, 1/15] s). Ganchos
  `g_h5pPostFrame` (fps/CPU de la app), `g_h5pPause` (pausa: no corre SV_Frame, se sigue dibujando) y `g_h5pDrawTouch`
  (botones sobre el juego en horizontal, con `H5P_DrawRect/H5P_DrawLabel` del renderer). `H5_PLAY_FRAMES` para las pruebas por
  pasos. Capturas por evento solo con P4_OUT. HUD: "FIN DE LA PARTIDA" con ronda y puntos, y "MENU: otra partida" en la app.
- **Tope de skinning** (h5_game.cpp): `H5_SKIN_MAXDIST` (la app pone 3000 u) y `H5_SKIN_CULL=1` (cono de cos 0,3, siempre a
  menos de 150 u). Solo afecta al dibujo. Con 13 actores no hizo falta LOD: el skinning cuesta 1,4 ms.
- **android_main.cpp**: nueve botones con nombre (FUEGO, APUNTAR, RECARGA, USAR, CUCHILLO, SALTO, AGACHAR, ARMA, MENU), letras 5x7
  en la capa DS. En horizontal van como recuadros translucidos sobre el juego (mitad izquierda = joystick flotante, derecha =
  arrastrar para mirar). El proveedor `H5App_Input` traduce a H5PlayerInput: analogico derecho con respuesta no lineal (170 grados/s
  a tope, x0,55 apuntando); AGACHAR = H5IN_STANCE (toque agacha, mantener tumba: maquina de cl_input); ARMA = H5IN_NEXTWEAPON;
  MENU = pausa, o reinicio del proceso tras el game over. El auto-sprint sigue saliendo de mantener el stick a tope. Propiedades:
  `debug.bo1.h5=0` (vuelve a H4), `debug.bo1.frames=N`, `debug.bo1.skin=0`, `debug.bo1.set="dvar valor;..."`, `debug.bo1.ds=0`.
- `mon_kill_fold.sh` hace ademas `am force-stop` si el proceso es un paquete: el shell no puede matar el uid de la app.

Pendiente o conocido:
- Horizontal real (exterior o interior girada) sin probar en el movil: se probo la capa de botones a pantalla completa en vertical.
  El multitoque real (mover y mirar a la vez) necesita la mano del usuario.
- Tras el game over, MENU reinicia el proceso (probado: `out_fold/shot_h5_over_fin.png` -> `shot_h5_over_nueva.png`, partida nueva en ~0,5 s); no hay map_restart del motor.
- La penalizacion de puntos al morir sin QR sale en el log [H5F] como "COMPRA" porque lastStand no llega a ponerse.
- Sin sonido (H6), FX ni fogonazo, sin lightgrid (los modelos salen planos), solo pentagon; co-op, guardado y la pantalla
  "Loading shaders" siguen pendientes.

## Resultados OLA 6b = parte visual: luz, FX y "Loading shaders" (2026-11-17)

Evidencia en `docs/evidencia/h6b/` (antes a la izquierda, despues a la derecha): `luz_viewmodel_antes_despues.png`,
`luz_m1911_antes_despues.png`, `luz_zombis_antes_despues.png`, `loading_shaders.png` y `fold_luz_m1911.png` (Fold).

**1. Lightgrid real para modelos dinamicos (HECHO, Mac y Fold).** `harness2/h5_light.cpp` (nuevo) rellena el atlas de luz de
modelos (volumen 256x4x4 A8R8G8B8, 64 entradas, imagen 12 del programa) con las funciones ORIGINALES: `R_GetNonSunPrimaryLightForBox`
-> `R_GetLightingAtPoint` (rb_light.cpp, con `GFX_MODELLIGHT_EXTRAPOLATE`) -> `R_ApplyLightGridColorsPatch` o la luz de suelo. Cada
entrada tiene cache por posicion (tolerancia `H5L_TOL`, 4 u por defecto) y el atlas solo se sube si cambia, en `g_h4PreFrame` (antes
de abrir el pass: TexUnlock con la textura en uso partiria el render pass). Coordenadas de la entrada en `BASE_LIGHTING_COORDS`.
Tecnica: luz primaria del punto -> `R_SetLightProperties` (r_draw_shadowablelight.cpp) y LIT_SPOT (13) / LIT_OMNI (15); sin primaria,
LIT (10). pentagon tiene 121 primarias (91 focos, 29 omni, 0 sol), asi que sin las primarias los modelos salian mas oscuros que el
mundo. Lo usan el viewmodel (clave -1, ojo de la camara), actores, cadaveres y el jugador en tercera persona.
- Coste (Mac, 70 s de partida): 125-236 calculos cada 600 frames, 0,002-0,004 ms/frame, maximo 0,13 ms por calculo. H4_Frame
  1,80 -> 2,10 ms y envio de actores 0,08 -> 0,23 ms en esa partida: son las tecnicas LIT_SPOT/OMNI nuevas compilandose al vuelo
  (pipelines.keys paso de 51 a 87 claves); con el precompilado del punto 3 desaparece en el siguiente arranque.
- Fold (60 s, `out_fold/log_h6b_luz.txt`): 58,8 fps de media (55-60), CPU 9,1-10,6 ms/frame, VmRSS 916-919 MB plano, Graphics
  <=363 MB, Gpu 658 MB (base 389); guardas sin saltar.
- Cambios en zdec (LP64): `68fdb24` rb_light (memset de cornerEntry con sizeof del puntero; `name.get()`), `9e3b9ff`
  r_draw_shadowablelight (aAbB[2] se copia como float). En build.sh (bloque H5G) se compilan rb_light, r_pointlights,
  r_primarylights, r_draw_shadowablelight y se extraen tal cual Com_GetPrimaryLight*, Com_CanPrimaryLightAffectPoint,
  R_RegisterLightDef* y R_InitPrimaryLights. `R_SetLightProperties` exige viewMode 3D: H4 no llama a R_Set3D, asi que se pone
  viewMode=3D solo alrededor de la llamada (R_Set3D cambiaria eyeOffset).
- Variables: `H5L_OFF=1` (luz neutra de antes), `H5L_PRIMARY=0` (solo lightgrid), `H5L_TOL`, `H5L_STATS=1`.

**2. FX: EVALUADO, NO PORTADO.** EffectsCore son 20 TUs y ~22.000 lineas. Compilando cada una con las banderas del harness salen 35
errores, todos LP64 y todos en el nucleo: el pool de FxEffect/FxElem lee punteros como enteros de 32 bits (`(int)effect[1].def &
0x3FFF` en fx_system/fx_update), `callbackContext[] = (unsigned int)material` en fx_marks, `(int)spriteInfo->indices` en fx_sprite,
visuales por `Ptr32` con desplazamientos crudos (+59) en fx_system, y `_InterlockedExchangeAdd` de 64 bits en fx_draw. Ademas H4
no tiene el camino de dibujo de FX (codemesh: R_AddCodeMeshDrawSurf + buffers dinamicos de rb_tess), y el fogonazo de la M1911,
los impactos y la sangre son efectos FX (`flashViewEffect`, tablas de impacto), no geometria aparte. Estimacion: 3-5 dias-agente
(auditar las estructuras del pool, pegamento de FX_Update/FX_Draw y un pase de codemesh en H4). Coste esperado en el Fold:
no medido (sin FX no hay nada que medir).

**3. Pantalla "Loading shaders" (HECHO en Mac; Fold a medias).** `harness2/h6_loading.cpp` (nuevo, solo con BACKEND=vk) se llama
justo despues de `g9::InitEx` (main2.cpp). Recorre `pipelines.keys` y crea cada VkPipeline con una barra y "n/N" reales, dibujados
con `g9::Clear` por rectangulos y una fuente 5x7 (sin shaders). Para poder precompilar, cada linea de pipelines.keys lleva ahora
`pk=<clave del programa en v9_shaders.spvc>` (`LinkedProgram::key`, `v9::ShaderProgramByKey`, `g9::PrewarmCount/PrewarmCold/
PrewarmStep` en vk_pipeline.cpp). Las lineas antiguas sin pk se completan solas la primera vez que el juego crea ese pipeline.
La pantalla solo aparece si el precompilado tarda mas de 150 ms. `H6_SHOW=1` la fuerza, `H6_SHOT=x.png` la captura a mitad y
`H6_NOPREWARM=1` la quita.
- Mac (MoltenVK, 50 claves): cache fria 213 ms con pantalla; cache caliente 13 ms sin pantalla; en partida no se crea ninguna clave nueva.
- Fold: el pipelines.keys que ya habia (68 claves) no tenia pk, asi que en esta prueba se saltaron todas (0 ms) y el juego las
  reescribio con pk. El primer arranque con precompilado real es el SIGUIENTE (no se lanzo: una sola prueba de 60 s).
  En una instalacion limpia la lista no existe hasta jugar una vez. Para eso haria falta llevar pipelines.keys y v9_shaders.spvc
  del Mac (son portables: tokens bb/dsg y SPIR-V); no esta hecho.

**4. Diferencias de fidelidad que quedan** (comparando con el original de memoria y con los volcados; no hay capturas de referencia):
- Sin FX: no hay fogonazo, casquillos, impactos, sangre, humo, polvo de las lamparas ni chispas.
- Sin sombras de luces primarias (`LIGHT_HAS_NO_SHADOWMAP`) ni luz del sol (pentagon es interior: no aplica). Sin sondas de
  reflexion en los modelos: el metal del arma sale mate.
- En los pasillos los zombis siguen algo mas oscuros que las paredes. El mundo usa lightmaps y los modelos solo la rejilla mas
  una primaria. Puede ser fiel; sin capturas de referencia no se puede afirmar.
- Una sola primaria por modelo, elegida para la caja (como el original). El original actualiza la luz por frame con suavizado
  (R_SetModelLightingCoords + historial). Aqui se recalcula al moverse 4 u, sin suavizado: puede saltar al cruzar entre dos luces.
- Los frames turbios en primera persona de t=8-65 s (zona de inicio) ya estaban antes y no son de la luz.

## Resultados OLA 7g = fidelidad gráfica del mundo, modelos y postproceso (2026-11-17)

Qué estaba mal (comparado con R_RenderScene/RB_* del original):
1. **Borroso**: `sys_sysMB` no existía (0) y R_SetPicmip con detalle automático ponía picmip 2 (texturas a 1/4). Además r_stream no
   corre en H4: las 1175 imágenes con streaming se quedaban sin sus 1-2 mips altos. Juntas, el mundo y el arma iban a 1/4-1/16 de resolución.
2. **Plano/oscuro**: los lotes del mundo se agrupaban solo por material, así que se perdían las técnicas de luz primaria (SPOT/OMNI/SUN por drawsurf)
   y el orden de los decals (primarySortKey).
3. **Sin postproceso**: el original ejecuta SIEMPRE RB_BloomLDR (bloom LDR + curva en S de película + corrección de color del vision set:
   saturación 0,79/0,64/0,59, tintes por rango). H4 arrancaba con R_AllocateMinimalResources, sin render targets de postproceso.
4. **Sin anisotrópico**: GetDeviceCaps de trace.cpp devolvía TextureFilterCaps=0, así que R_SetTexFilter nunca elegía filtro aniso.
5. Escala de luz primaria de personajes (r_primaryLightTweak* del vision file: 1,72/1,58) fija a 1.

Qué se arregló (harness2, sin tocar FX ni audio):
- main2.cpp: `sys_sysMB` = memoria física (H7_SYSMB lo fuerza) → picmip 0.
- h7_gfx.cpp `H7_LoadHighMips`: lo mismo que el camino de render de R_StreamUpdate_ProcessFileCallbacks, pero síncrono y al cargar el mapa:
  Image_LoadToBuffer(loadHighmip=1) → Image_Release → Image_LoadFromData. 1175/1175 imágenes, 115,8 MB leídos, de 20,4 a 109,9 Mtexeles,
  0,4-0,5 s (H7_HIGHMIP=0 lo desactiva).
- world_h4.cpp: lotes por (material, primaryLightIndex), ordenados por primarySortKey; la técnica se elige con R_GetTechType de h5_light
  (`g_h4WorldPrimaryTech`). H7_WORLDPRIM=0 y H7_SORT=0 lo desactivan. LIGHT_HERO_SCALE sale de los dvars del vision file.
- h7_gfx.cpp `H7_ApplyVision` + `H7_PostFX`: lee vision/<mapa>.vision (34 dvars r_primaryLight*/r_bloom*; 49 campos film/bloom a GfxViewInfo,
  como CG_VisionSetApplyToRefdef). Crea RESOLVED_SCENE, BLOOM_MIP1-3, PING/PONG y STREAK con las mismas llamadas que
  R_InitRenderTargets_PC, liga el depth del dispositivo a FRAME_BUFFER/SCENE y llama al **RB_BloomLDR original** (rb_postfx.cpp, ahora
  compilado) tras actores/arma/efectos y antes del HUD. Un shader de los materiales de postfx venía sin crear: se crea con
  Load_CreateMaterialVertex/PixelShader. H7_POSTFX=0 lo desactiva.
- trace.cpp: TextureFilterCaps = MIN|MAG ANISOTROPIC (H7_ANISO=0 vuelve atrás).
- zdec 61b0ca1: casts LP64 en RB_GenericFilterFX para compilar rb_postfx.cpp.
- Fold: paquete ASTC nuevo (rec7g en <disco-externo> 19868 niveles, `texcache_build --preset fast --min-psnr 0` → pkg_pent7g.pkg,
  226 MB) llevado como files/tex.pkg (el viejo queda en files/tex_ola6.pkg). android_main.cpp: V9_MAX_MB 400 → 640. Sin el paquete nuevo
  las texturas caían a RGBA8 (747 MB medidos en Mac).

Evidencia (docs/evidencia/gfx/): `mac_antes_despues_cam0-3.jpg` (izquierda antes, derecha después), `mac_techo_pasos.jpg` (techo:
base | picmip+mips | +luz primaria | final) y `fold_ola7g_55s.jpg`.

ms/frame de CPU en Mac (H4_Frame1, 1840x1104 offscreen, media de 60 frames, cámaras deterministas GFX_CAMS; draws entre paréntesis):

| paso | cam0 | cam1 suelo | cam2 | cam3 |
|---|---|---|---|---|
| base | 0,90 (479) | 0,91 (529) | 0,80 (199) | 0,64 (137) |
| picmip 0 | 0,95 | 1,04 | 0,85 | 0,71 |
| + mips altos | 0,97 | 0,95 | 0,82 | 0,69 |
| + luz primaria/orden | 1,33 (968) | 1,45 (933) | 1,01 (340) | 0,87 (247) |
| + postfx | 2,24 (979) | 2,30 | 2,04 | 2,01 |
| final (aniso + paquete) | 2,17 | 2,22 | 1,95 | 1,98 |

Fold (60 s con guardas, `run_h5_fold.sh 0 60 ola7g`, ronda 1 con 6 zombis): **59,5-60,8 fps**, CPU 10,4-11,3 ms/frame (antes 9-10,6),
un pico de 117 ms. RSS 1339-1343 MB (antes ~920; incluye las páginas mmap del paquete), GraphicsMB 585, Gpu base+400. MemAvailable
~3820. Sin TOPE, ASSERT ni STUB.

Diferencias que quedan:
- **Margen de RSS justo** (1343 de 1500 en memguard). En partidas largas con más texturas podría acercarse. Si hace falta: V9_MAXTEX 256
  para las texturas lejanas, o paquete con --dxt1 etc2.
- No se ha medido con 13 zombis (en 60 s solo llegan 6). La prueba larga queda pendiente.
- Modelos estáticos (smodels), cielo, niebla, sombras de focos (técnicas 14/16 sin shadowmap), sondas de reflexión por superficie,
  DOF/viñeta: sin portar.
- El muro curvo de pantallas de la sala inicial sale negro a los ~70 frames (a los 15 frames muestra los paneles): parece un material de
  cinemática/pantalla sin portar. No está verificado.
- Guantes y madera algo posterizados: viene de normales empaquetadas (R_SkinXSurfaceSkinned original) y del lightmap secundario R5G6B5.
  No se ha tocado.
- La escala de luz de personajes no cambia nada en las cámaras de prueba (el viewmodel no usa técnicas *_hero); se deja por fidelidad.
- El paquete solo cubre lo que se vio en la partida pilotada de 7 min. Lo que no está en él va a RGBA8 (más memoria).

## Resultados OLA 6a = sonido (2026-11-17)

**Que suena** (Mac, grabado a WAV con `H6A_WAV` y medido por tramos de 1 s; 75 s de pelea guionizada `bo1_testclient_fight 1`):
disparos (`wpn_colt45_fire_plr` + `bass_swt` + casquillo), muertes/ambiente/ataque de zombis, tablas y cristales de las
barreras, cuchillo (whoosh/hit), pasos/ropa/arma del jugador por superficie, recargas por notetrack con vista
(`fly_colt45_mag_out/in`, `slide_back/forward`, `fly_gear_reload_plr`), musica de ronda (`mus_zombie_round_start/over`),
`mus_pentagon_underscore` por musicCmd, tono de sala `amb_office_bg` + reverb `zmb_theater_main_room` del `_amb.csc`, maquinas de perks,
alarma del intro. Tramos con disparos a -15 dBFS frente a -35 dBFS entre ellos, sin muestras saturadas.

**Como**
- Sistema original entero (`snd*.cpp`: alias, SND_FindAlias, bancos, prioridades, limites, curvas, pitch/vol aleatorios,
  grupos, snapshots, radverb, compresor/EQ de master) sobre un driver propio `h5_audio.cpp` que sustituye a XAudio2 con el mismo grafo
  (voz -> seco/humedo -> radverb -> novoice -> master), quantum 480 frames a 48 kHz, mezcla en el hilo del dispositivo.
- Salida: miniaudio 0.11.21 (MIT-0) compilado aparte en C (`h5_audio_ma.c`); CoreAudio en Mac, AAudio/OpenSL en Android, `H6A_DEVICE=null` sin dispositivo.
- Cliente (`h5_audio_cl.cpp`): eventos de entidad/jugador del servidor -> CG_* de sonido (disparo por CG_WeaponFireSingle, recarga, pasos, aterrizajes,
  granadas, cuerpo a cuerpo), bucles por entidad, playsound/playloopsound reales, musica por el '9' (gancho `g_h0ServerCmdHook` en SV_AddServerCommand),
  ambiente leyendo `clientscripts/<mapa>_amb.csc` (no hay VM de cliente).
- **xWMA**: 8908 de los alias en RAM son formato 7 (WMAv2 por XAudio2). No hay decodificador WMA permisivo: se transcodifican **fuera de linea**
  a MS-ADPCM (bloque 256*canales) con la herramienta ffmpeg (proceso externo, no se enlaza). `H6A_SURVEY=1 H6A_DUMPWMA=<dir>` vuelca los xWMA con el
  WAVEFORMATEX de iSND_CreateVoice; `harness2/h6a_wma_pak.py <dir>` escribe `$P3_GAMEDATA/h6a/wma_adpcm.pak` (1702 sonidos de Five, 53,7 MB, mmap).
  Hay que copiarlo al Fold junto a `game/`. Sin el pak, esos sonidos no suenan (se avisa en el log).
- Activacion: `H6SND=1` en build.sh (con H5G). Por defecto apagado hasta que lo valide el coordinador. `H6A=0` lo desactiva en tiempo de ejecucion.
  Volumen: `H6A_VOL` o `debug.bo1.vol` en Android.

**Arreglos de zdec** (commits locales, rama android-arm64): Ptr32 en varargs y casts LP64 de sound; SND_RvFrame con contador entero
(UB a -O2); `random()` con el rango de MSVC (`rand() & 0x7FFF`): con libc devolvia hasta 65536 y la probabilidad de los alias fallaba siempre.
**Ojo, afecta a mas cosas:** hay mas usos directos de `rand()/32767` (FX, DynEntity, cg_view, cg_main, r_buffers) con el mismo problema de rango. No los toco.

**Coste (Mac)**: mezcla 100-150 us por quantum de 10 ms con trace (1-1,5 % de un nucleo), unos 375 us con vista. Hilo de juego 0,06-0,09 ms por frame.
Memoria: mezclador 875 KB, cache de streams 64 MB maximo (5,7 MB en uso en Five), pak 54 MB por mmap (paginas de fichero).

**Falta**
- Oclusion LOS: no hay hilo de oclusion; la traza de inicio CG_SightTracePoint si funciona.
- Cambio de sala de ambiente por triggers: solo la sala por defecto.
- Pasos de la IA (llegan por notetracks de animacion de cliente).
- cgMedia: sonidos por defecto de cuerpo a cuerpo y whizby.
- Stingers.
- Pak de otros mapas: hay que volcarlos y fusionarlos.
- Para el WAV sin vista: `H5_REALTIME=1 H6A_PACE=1`, porque trace va mas rapido que el tiempo real.

**Fold** (`OSUF=a6 BACKEND=vk OPT=-O2 H5G=1 H6SND=1 ./build.sh install`, pak copiado a `files/game/h6a/`, `debug.bo1.vol 0.1`, `run_h5_fold.sh 0 50 ola6a` con guardas): salida AAudio
48 kHz con periodo de 480 frames. 60 fps estables (9,6-10,5 ms de CPU por frame). Suenan disparos, zombis, barreras, pasos y aterrizaje, musica de ronda,
underscore y ambiente. Mezcla en su hilo: 1,27 ms de media por quantum de 10 ms (unos 13 % de un nucleo), maximo 3,5 ms. Hilo de juego: 0,1-0,5 ms por frame.
RSS de 1351 MB (con los mips altos de 7g), cerca del tope de memguard (1500 MB). Sin SIGNAL ni MATADO.

## Resultados OLA 6c (efectos) — 2026-11-17

**Hecho (Mac, `BACKEND=vk OPT=-O2 H5G=1 H5FX=1 OSUF=fx ./harness2/build.sh`)**
- EffectsCore original compilado entero (menos fx_convert/fx_load_obj/fx_profile) con arreglos LP64: tamaños de `FX_AllocateClientMemory_SizeRequired` por `sizeof`, comprobación de handles de `FX_EffectFromHandle` por `sizeof(FxEffectContainer)`, además de fx_update/fx_draw/fx_sprite/fx_marks y r_drawsurf/r_meshdata/r_sprite (commit zdec 80d11f1, local).
- `native/h0/harness2/h5_fx.cpp`: el frame de FX original (FX_BeginUpdate → UpdateNonDependent/Remaining → EndUpdate → FX_GenerateVerts → codemesh) en `g_h4PreFrame`, y el dibujo como `R_FinishDecalAndEmissiveDrawSurfs` (región 13, merge 10..15, bucle `R_RenderDrawSurfListMaterial` con la técnica emisiva 5) en `g_h4DrawExtra`.
- Eventos con el flujo mínimo original: EV_FIRE_WEAPON → `WeaponFlash` sobre el DObj del viewmodel (1536); EV_BULLET_HIT → `CG_ImpactEffectForWeapon` (con `sv_clientSideBullets=0` llegan también los del mundo); EV_PLAY_FX y EV_PLAY_FX_ON_TAG (GSC/_createfx).
- Texturas de código que faltan en el harness se rellenan en el dibujo: floatz con una imagen R32F "lejana" (no hay INTZ ni prepase), outdoor con la del BSP, y el resto en blanco/negro. `CG_IsMature` devuelve true; si no, la sangre se descarta.
- Funciona sin `H0_STUB_SOFT` (lista en `safe0_fx.txt`). Capturas en docs/evidencia/h6c/.
- Variables: `H5FX_OFF`, `H5FX_STATS`, `H5FX_SHOTS` (captura al dibujar un fogonazo, impacto o sangre), `H5FX_TEST=<efecto>`, `H5FX_NOLATE`, `H5FX_DUMP`.

**Se ve**: los impactos de bala sobre zombis y paredes (polvo y esquirlas), y los FX de GSC (cristal de ventana, luz del teléfono, marcador de la costa).

**Coste (Mac M1)**: actualización 0,01–0,04 ms/frame y dibujo 0,01–0,2 ms/frame; hasta 70 superficies. El primer registro de un efecto puede costar 25–80 ms; una vez llegó a 1,6 s, por la carga perezosa de `FX_Register`.

**Falta**
- **El fogonazo del M1911 no se ve.** Sus superficies se generan, se apartan y se dibujan tras el viewmodel (unas 250 por cada 600 frames), pero salen invisibles, incluso como prueba a 120 u delante de la cámara. Sospecha: el shader del material del fogonazo, por floatz o alguna constante de código. Siguiente paso: `H5FX_DUMP=1 H5FX_TEST=weapon/muzzleflashes/fx_pistol_flash_base` con 25 s para volcar sus argumentos.
- La sangre roja no se ha confirmado aún: falta mirar más de cerca tras el arreglo de `CG_IsMature`.
- Marcas y decals: r_marks tiene errores LP64 y `R_MarkFragments_*` son stubs.
- Efectos de modelo (`FX_AddNonSpriteDrawSurfs`), soft depth real y power-ups.
- **Fold sin hacer**: `TARGET=ndk APP=1`, que por env sería `BACKEND=vk H5G=1 H5FX=1 OSUF=fx OPT=-O2 native/nativeapp/build.sh`, y la prueba de 60 s con guardas (`run_h5_fold.sh 0 60`). Tampoco está medido el presupuesto de 55 fps.

## Resultados OLA 7b (fogonazo, sangre, tirones y Fold) — 2026-11-17

**Causa del fogonazo invisible: la floatz sustituta.** Las técnicas `zfeather` de las partículas (todo el fogonazo:
`gfx_fxt_fire_flame_vert_*`, `gfx_fxt_gas_flash`, `gfx_fxt_smk_puff`, la distorsión) muestrean `TEXTURE_SRC_CODE_FLOATZ` (sampler 19) y funden
la partícula según (profundidad de escena − profundidad de la partícula). En el original esa textura es `R_RENDERTARGET_FLOAT_Z`, que
rellena el prepase `TECHNIQUE_BUILD_FLOAT_Z` con la **profundidad de vista en unidades de mundo**, no 0..1. La 6c la rellenaba con 1,0, que equivale a
"una pulgada delante de la cámara". Así, toda partícula a más de 1 u quedaba fundida a alfa 0. Los impactos se veían porque muchos de sus
elementos usan `effect`/`effectsimple`, que no lleva zfeather. Se comprobó con `H5FX_DUMP=1` y el volcado de técnicas, y con la prueba
`H5FX_TEST=weapon/muzzleflashes/fx_pistol_flash_base` a 120 u: antes invisible, ahora visible.
- Arreglo (`h5_fx.cpp` Init): la imagen R32F lejana vale 1e5 u. `H5FX_FLOATZ=<u>` cambia el valor y `H5FX_FLOATZ=1` reproduce el fallo. Sin
  INTZ ni prepase sigue sin haber fundido suave contra la geometría (pendiente de un prepase floatz real).
- Evidencia Mac (docs/evidencia/h7b/): `mac_fogonazo_m1911.jpg`, `mac_fogonazo_zoom.jpg` (resplandor y humo en la boca del cañón) y
  `mac_prueba_120u_visible.jpg` (frente a h6c/`fogonazo_prueba_invisible.png`). El núcleo de fuego aditivo dura 1-2 frames y la captura
  (frame siguiente) casi nunca lo pilla.

**Sangre roja: confirmada.** `H5FX_TEST=impacts/fx_flesh_hit_body_nonfatal` delante de la cámara da un rocío rojo oscuro
(`mac_sangre_roja*.jpg`). Materiales `gfx_fxt_bio_blood*` (técnica effectsimple); colores de visState BGRA, por ejemplo 18,18,44 = rojo
oscuro. Lo blanco que se ve en las peleas son astillas y polvo de `impacts/fx_large_woodhit`, de los tablones de las barreras.

**Tirones.** `FX_Register` no era la causa: los 137 efectos del mapa se registran en 1-2 ms. Ahora se registran todos en Init
(`H5FX_PRELOAD=0` lo quita). El coste está en el primer dibujo de cada material nuevo, cuando se crean el pipeline y el módulo de shader en
Vulkan. En el Fold, con la caché fría (primera partida tras instalar), los primeros disparos bajaron a 43-49 fps durante 2 s, con frames de
187 y 345 ms. Con la caché caliente (`[H6] prewarm: 128/138 pipelines en 1672 ms`, la caché V9 `pipelines.keys`+spvc guarda las claves de FX de
la partida anterior) ese bajón desaparece. Siguen avisos de dibujo de 14-25 ms en los primeros frames de algún material: 1 frame perdido.
Los datos en Mac de esta ola no sirven para medir tiempos: Mac cargado (load 14-29, otro MTLCompilerService y codebase-memory al
100 %), con H4_Frame en 120-160 ms.
- Diagnóstico nuevo: con `H5FX_STATS` (encendido por defecto en Android) sale la línea de 600 frames y hasta 40 avisos `tiron` (eventos,
  registro, update, verts, dibujo). `H5FX_DUMP` vuelca el nombre y los materiales/colores de cada tipo de impacto.

**Fold** (`FOLD=<serie adb-tls> BACKEND=vk H5G=1 H5FX=1 OSUF=fx OPT=-O2 native/nativeapp/build.sh install`; `run_h5_fold.sh 0 60` con
guardas; disparos con toques de FUEGO, ver abajo):
- Arreglo: `H4_GetView` estaba dentro de `#ifndef BO1_APP` en world_h4.cpp, así que en la app era un stub y abortaba en el primer frame. Ahora queda fuera.
- **Aviso de build**: un `build.sh` generó stubs **de datos** para `__android_log_print`/`ANativeWindow_*`/`ALooper_*` (1681 stubs, 286 datos,
  .bss de 1,26 GB). La app murió en `call_constructors` (SIGSEGV ejecutando .bss). Al recompilar se arregló (1580/246). Hay que mirar siempre que
  `stubs.txt` no tenga símbolos de libandroid/liblog antes de instalar.
- Caché caliente (ola7b_4): **56,0-60,9 fps** (mínimo 56,0, con capturas de pantalla en marcha), CPU 8,5-10,8 ms/frame. FX: update
  0,07-0,10 ms/frame, dibujo 0,004-0,11 ms/frame, hasta 34 superficies. En 60 s: 20 fogonazos, 48 impactos, 93 FX de GSC.
- Caché fría (ola7b_3): 58-60 fps salvo el bajón de 2 s al primer disparo (43-49 fps).
- Memoria: memguard VmRSS **1374-1381 MB** (7g: 1343; +~35 MB), RSS de dumpsys 1465-1475 (contando las páginas mmap del paquete), Graphics
  626-634 MB, Gpu base+540, MemAvailable ≥ 3587. Por debajo del tope de 1500, pero solo quedan ~120 MB de margen. Si hiciera falta: `V9_MAXTEX` 256 para las texturas
  lejanas o el paquete con `--dxt1 etc2` (ver 7g). No se subió el tope.
- Capturas (pantalla interior): `fold_impacto_pared.jpg` (chispas en la pared), `fold_impacto_quemarropa.jpg` (polvo y astillas a
  bocajarro, que llenan la pantalla; no está cotejado con el original) y `fold_disparo.jpg`. El fogonazo se dibuja en el Fold (los contadores lo
  confirman: «fogonazo tras viewmodel» 16-222 superficies por cada 600 frames), pero el screencap no ha llegado a pillarlo.
- **Incidente con `pilot_touch.py`**: está escrito para el modo DS en vertical (1840x2208), pero la app va ahora en apaisado (2208x1840). Sus
  toques caían en el borde y en la barra de gestos: abrió el asistente («Preguntar sobre pantalla»), sacó la app a recientes, y la guarda la
  mató por Gpu (> base+800, culpa del overlay y no de los FX). Además seguía tocando con líneas de log atrasadas cuando la app ya había muerto. Se ha
  corregido: antes de cada acción comprueba que `mCurrentFocus` es la app (si no, para) e ignora las líneas atrasadas. **Las coordenadas
  siguen siendo las del modo DS**: no usarlo en apaisado hasta reescribirlas. Para las pruebas de 7b se usó un script aparte (en el
  scratchpad, fuera del repo) que solo pulsa FUEGO en (1938,1087), comprobando antes el foco en cada toque.

**Decals/marcas (solo estado, no empezado)**: r_marks sigue sin compilar en LP64 y `R_MarkFragments_*` son stubs, así que no salen agujeros de
bala, salpicaduras de sangre en paredes ni marcas de quemado. `CG_BulletHitEvent_Internal` del harness no llama a `FX_CreateImpactMark`.

**Ficheros tocados** (native/h0/harness2 no es git): `harness2/h5_fx.cpp` (floatz, precarga, StatsOn, volcado de impactos, avisos
de tirones) y `harness2/world_h4.cpp` (H4_GetView fuera de `#ifndef BO1_APP`); `nativeapp/pilot_touch.py` (guarda de foco y de líneas
atrasadas). zdec sin cambios (sin commit).

**Falta**: un prepase floatz real (fundido suave) y `FX_AddNonSpriteDrawSurfs`; marcas y decals (r_marks LP64 + FX_CreateImpactMark); precrear los
pipelines de FX ya en la primera partida (por ejemplo, empaquetar `pipelines.keys` de referencia con la app); rehacer pilot_touch para el modo apaisado; y
una prueba larga con 13 zombis vigilando el RSS.

## Resultados OLA 8 (puertas, escombros y cristales en Pentagon) — 2026-11-17

**Lógica de servidor/GSC: correcta desde el principio.** Las claves del mapa se leen bien (sin problema LP64). La puerta de conferencias
(`zombie_door`, 750, flag `conf1_hall1`, piezas `*385`/`*387` en modo `physics`) no abre con 500 puntos: se usa el trigger una y otra vez
y los puntos siguen en 500. Con recarga a 1000 se ve `COMPRA 1000 -> 250 (-750)` y se abre solo esa puerta (2 de 13 triggers apagados).
El resto de puertas (lab 1250, rotate/slide_apart) y de escombros (war_room 1000/1250, elev 1000) siguen cerradas.

**Causa de (b), puertas abiertas sin comprar.** Era un fallo visual. H4 dibujaba las 6591 superficies del mundo en la posición
identidad, también las de los brushmodels (`models[1..]`, en coordenadas locales). Por eso puertas y escombros no se veían en su sitio
y el hueco parecía abierto. 7c pinta ahora los brushmodels de cada entidad (`h7c_gfx.cpp`, `H7C_BMODEL`): las puertas salen cerradas.

**Fallo nuevo al comprar (lo encontré yo): el servidor abortaba.** La cadena era `physics_launch_door` → `PhysicsLaunch` → `TR_PHYSICS` →
`G_CreatePhysicsObject`. Nitrous no está portado, así que `Phys_ObjCreate` devolvía 0 y se llamaba a `DObjGetName(null)` para un
brushmodel, lo que daba `SIGNAL 6`. Además, en LP64 el handle se trataba como si fuera un puntero.

- zdec `19bd85d` (`g_mover.cpp`): usa `Phys_GetUserData(id)` y pone el nombre `"sbmodel"` cuando no hay DObj.
- Arnés `H8_PHYS` (por defecto 1): física de sustitución mínima solo para script movers. Es un cuerpo balístico: la velocidad inicial
  es la fuerza de `PhysicsLaunch`, la gravedad 800 y gira algo. Se detiene con `G_TraceCapsule` y pasa a dormido al tocar o a los 3 s.
  Con eso el GSC sigue su camino de siempre: `stationary` y, a los 60 s, `delete`.
- Con `H8_PHYS=0` la creación falla limpia: la pieza se queda quieta y el juego no aborta.
- Resultado: las dos hojas salen despedidas, caen 48 u y se apoyan en el suelo. A los 60 s se borran. La partida termina con rc 0.

**Causa de (a), cristales rotos desde el principio.** Los cristales de BO1 no son entidades: son brushmodels `Glass`
(`svGlasses`, 46 en Pentagon, todos `glass_dec_glass02`, salud 120). Se dibujaban en la posición identidad y por eso faltaban en las
ventanas. `H8_DrawGlass` (h8_doors.cpp, `H8_GLASS`) los dibuja como `GlassClient::Update`, en `glass->origin/angles`, con
`pristineMaterial` si el estado es 0 y `crackedMaterial` si es 1. Si el estado es 2 (roto) no se dibuja.
El plan `glass` dispara al cristal 0: pasa a agrietado en t≈5,3 s y a roto en t≈19–30 s (lo decide el decaimiento aleatorio, 0,4×).

**Interruptores:** `H8_DOORLOG` (registro `[H8D]`), `H8_GLASS`, `H8_GLASSLOG` (`[H8G]`), `H8_PHYS` (`[H8P]`), `H8_DIAG`, `H8_ENTS=<archivo>`.

**Evidencia en `docs/evidencia/h8/`:**

| Archivo | Qué muestra |
|---|---|
| `puerta_fisica_cam0/1.jpg` | H4 antiguo (hueco abierto) \| 500 puntos (puerta cerrada) \| comprada (hoja derribada en el suelo) |
| `puerta_cam0/1.jpg` | antiguo \| cerrada \| antes de comprar |
| `vidrio_cam0/1.jpg` | intacto \| agrietado t≈7 s \| roto t≈38 s |
| `g3_cam0..2.jpg` | antiguo \| solo 7c \| 7c y cristales |
| `ad_cam2.jpg` | ventana de la puerta (pista del usuario) |
| `puertas_antes_500pts.log`, `puertas_despues_compra.log`, `cristales.log` | registros filtrados |

**Archivos del arnés:** `h8_doors.cpp` (nuevo), `build.sh` (línea de fuentes H5G y `H8_XSRC`), `h5_game.cpp` y `h5_play.cpp`
(llamadas a `H8_Frame` y `H8_InstallDraw`). Las capturas usan `H8_XSRC=…/h7c_gfx.cpp` y `H7C_FOG=0`, porque la niebla de 7c todavía llama a
`R_SetFrameFog`, que sigue como stub.

**Falta:**
- 7c tiene que añadir `h7c_gfx.cpp` y `rb_fog` a build.sh, y conviene que filtre `SVF_NOCLIENT` en DrawBModels.
- No se pintan los fragmentos (`GlassShard`) ni los DynEntity de tipo brush.
- La física real (Nitrous) sigue sin portar. `H8_PHYS` es una aproximación sin choque entre piezas ni `PhysicsExplosionSphere`.
- No se probó en el Fold.

## Resultados OLA 7c (que el port se parezca a shot14) — 2026-11-17

Referencia: `shot14.png`, la sala de las 6 pantallas. La cámara de aparición (-498.1,2582.6,76.1, yaw -171.8) da el mismo encuadre.
Cada cambio está en `native/h0/harness2/h7c_gfx.cpp` y se apaga con su variable `H7C_*`.
Hay ganchos débiles de una línea en `world_h4.cpp`, `h5_weapon.cpp`, `h5_game.cpp` y `h5_play.cpp`, y una línea en `build.sh`, que compila h7c_gfx.cpp y `gfx_d3d/rb_fog.cpp` sin duplicarlos si ya vienen en `H8_XSRC` o `EXTRA`.
No hay cambios en zdec.

**Cada diferencia y su causa:**

1. **Muro de pantallas en negro.**
   - Las pantallas no son vídeo. Son las imágenes estáticas `wc/pent_art_tv_4x4_0X` del brushmodel *79 (ent 124). El *78, el ruido, lo oculta el GSC.
   - Causa: H4 metía en los lotes del mundo todas las superficies del GfxWorld. Las de `models[1..N]` están en coordenadas locales, así que salían en el sitio equivocado.
   - Ahora cada brushmodel se dibuja con su entidad, igual que el original (CG_ScriptMover → R_AddBrushModelToSceneFromAngles → R_TessBModel con R_ChangeObjectPlacementRemote): `H4_DrawSurfsPlaced` en world_h4.
   - Como en el snapshot, se saltan las entidades sin enlazar y las que tienen `SVF_NOCLIENT`.
   - Variables: `H7C_BMODEL=0`, `H7C_BMODEL_LOG`, `H7C_BMODEL_SKIP=,N,`.
2. **HUD.**
   - Se dibujan los mismos valores sobre el arte original de la zona:
     - puntos sobre `scorebar_zom_1`;
     - munición sobre `hud_dpad_blood` y el círculo `hud_dpad`;
     - ronda con `hud_chalk_1..5`, y número rojo a partir de la 6.
   - Las manchas van teñidas de rojo, como el forecolor de los menús.
   - La posición sale medida en shot14, en unidades de alto 720 ancladas a las esquinas.
   - La línea «salud/zombis» solo aparece con `H7C_HUD_DEBUG=1`. Los botones táctiles siguen igual. `H7C_HUD=0` vuelve al HUD de H5f.
   - El HUD real son menús con ownerdraws, que es la Ola 9.
3. **Viewmodel.**
   - Brazos: `CG_UpdateHandViewmodels` (configstring viewmodelIndex+1568, `viewmodel_usa_pow_arms`) → `ChangeViewmodelDobj`. Variable `H7C_HANDS=0`.
   - Silenciador: el bridge de skinning no aplicaba los hidePartBits del DObj. Ahora usa el algoritmo de R_SkinXModel, también en actores. Variable `H7C_HIDEPARTS=0`.
4. **Iluminación y contraste.**
   - Niebla: H4 dejaba FOG/FOG2 a 0. Ahora se lee el CS 10 (setVolFog de `zombie_pentagon_art.gsc`), se rellena el GfxFog igual que R_SetFogFromServer y se llama al **R_SetFrameFog original** (`rb_fog.cpp`). El efecto es leve. Variable `H7C_FOG=0`.
   - Modelos estáticos: hay 8138 y H4 no dibujaba ninguno (sillas, mesas, atriles NSA, jarras, teléfono).
     - Corte por cullDist, cono de visión y tope `H7C_SMODEL_DIST` (1200), porque H4 no tiene portales dpvs.
     - LOD con XModelGetLodForDist.
     - Vértices a mundo con el bridge de skinning y caché de hasta `H7C_SMODEL_MB` (8 MB).
     - Luz: lightgrid original (H5L) para los `H7C_SMODEL_LIT` (24) más cercanos.
     - Variable `H7C_SMODEL=0`.
5. **Campo de visión.**
   - El de CG_CalcFov: cg_fov 65 a 4:3 escalado al aspecto, que da 59,6° en el Fold. Antes era 90 fijo.
   - Variables: `H7C_FOV=0` / `=n`.

**Sigue distinto:**
- **Oscuridad.** En el original las paredes y el techo son negros puros, salvo el brillo de las pantallas; en el port la sala está iluminada. Hipótesis probadas que no lo explican:
  - luces primarias del mundo (`H7_WORLDPRIM=0`);
  - postfx encendido o apagado (el vision `zombie_pentagon` ya se aplica);
  - niebla.
  - Sospechas siguientes, sin probar: la escala HDR del lightmap secundario (secondaryB G16R16 /31.875) y el estado de luces sin corriente (`pentagon_brush_lights` y vision por planta).
- **Sillas en tono salmón y no amarillo.** El original ilumina los smodels con su luz estática horneada (`lightingHandle`, R_SetStaticModelLighting), no con el lightgrid.
- **Smodels de otras salas.** Se dibujan detrás de las paredes porque no hay portales. Solo cuesta CPU; el z-buffer los tapa.
- **Círculo del dpad.** Sale con la cruz del material; el original además pinta los textos [X] [5] [6].

**Evidencia** (`docs/evidencia/h7c/`, Mac, referencia a la izquierda):
- `mac_shot14_vs_port_cam0.jpg`: shot14 frente al port con HUD.
- `mac_shot14_antes_despues_cam0.jpg`: shot14, antes y después.
- `mac_antes_despues_cam1-3.jpg`: las demás cámaras GFX_CAMS.

**Coste en Mac** (ms/frame, 1104x920, media de 60, antes → después, draws entre paréntesis):

| cámara | antes | después |
|---|---|---|
| cam0 | 2,32 (1126) | 5,06 (2463) |
| cam1 | 2,61 | 5,76 |
| cam2 | 1,57 | 3,43 |
| cam3 | 2,81 | 3,25 |

Reparto aproximado del coste:
- unos 2 ms los smodels (unos 690 dentro de 1200 u y unas 830 superficies, una subida de vértices por draw);
- unos 1,5 ms los brushmodels;
- la niebla y el HUD no cuentan.

Memoria: caché de smodels de 6,8 MB (tope 8, ajustable con `H7C_SMODEL_MB`), grupos de brushmodels por debajo de 0,1 MB y un GfxViewInfo; en total menos de 9 MB.

**Para el Fold:** no se probó, porque es de 7b. Con RSS de 1343-1351 MB sobre 1500, conviene `H7C_SMODEL_MB=4` y quizá `H7C_SMODEL_DIST=800`.

**Build:** compila en Mac y en NDK. aligned_alloc no existe con la API 26, así que se usa posix_memalign. El enlace de la app con `nativeapp/build.sh` funciona.
Aviso: `H11_Install` (OLA 11) se llama desde h5_play, pero `h11_net.cpp` no está en build.sh. Queda como stub y aborta al empezar la partida.

## Resultados OLA 7e (luz de la sala frente a shot14, corriente y estado de cliente) — 2026-11-17

Todo en el Mac (sin Fold ni adb). Código en `native/h0/harness2`: `h7e_light.cpp` (nuevo), `h5_light.cpp`, `h7c_gfx.cpp`, `h7_gfx.cpp`, `world_h4.cpp` y una línea en `build.sh`. Fuera del harness, un registro de diagnóstico en `app/app/src/main/assets/shim-ext/shim.js`. No hay cambios en zdec, así que no hay commit.

**Causa raíz de la «sala negra» de shot14.**
- shot14 sale de vel.gg (WebGL2) dentro de GeckoView en el Fold (Mali-G710). Firefox no expone `EXT_texture_norm16` (bug 1735401). La alternativa en float necesita `OES_texture_float_linear`, que en Mali no es fiable. Por eso el lightmap HDR secundario (secondaryB, G16R16, luminancia ×31,875) se lee a 0 en esa captura.
- Hipótesis descartadas con medidas:
  - exposición: 0,0625 = sunParse 0,5/8, sin volúmenes, igual que el port;
  - luces primarias;
  - postfx y niebla;
  - `r_lightMap` (vale Unchanged).
- Prueba: con la luminancia de secondaryB a 0 (`H7E_LMTEST=0`), el port reproduce shot14. El error medio por bloque baja de 22,0 a 10,1. Por zonas (port/ref): techo 5/6, paredes 6/3, pantallas 76/69, mesa 29/22.
- Conclusión: el port con lightmap es fiel al motor de PC, y shot14 es un artefacto del navegador del móvil. **Por defecto el lightmap queda encendido**; `H7E_LMTEST=0` sirve como «modo referencia» de diagnóstico.
- Queda para el usuario decidir si quiere ese aspecto. Se confirma en el Fold con el registro de `shim.js` (norm16 / float_linear).

**Arreglos, todos activables:**
1. **Sillas salmón → amarillas** (`H7E_SMLIGHT`, por defecto 1).
   - Como R_SetStaticModelLighting: cada smodel visible lleva su luz (lightgrid en `lightingOrigin` + su primaria precalculada `GfxStaticModelDrawInst::primaryLightIndex`), en caché mientras siga visible.
   - El atlas pasa de 64 a 1024 entradas (256 KB; `H7E_ATLAS=n`) y se ajusta `R_SetModelLightingLookupScale`.
   - Antes solo los 24 más cercanos tenían luz; el resto usaba la luz neutra.
2. **Estado de cliente sin VM de CSC** (`H7E_CLIENT`). Reproduce `_lights.csc` y `zombie_pentagon.csc` con sus reglas y números.
   - **Luces de script** (`H7E_CLLIGHTS`):
     - `light_off` (las 5 luces giratorias de los portales del laboratorio) empieza a 0;
     - `fire_flicker` (8 luces) parpadea;
     - mezclador `por0-4`: tras la corriente pasa a `light_solid` con intensidad 32 y `script_light2_color` en 0,5 s;
     - giro `script_light_rotate_yaw`.
     - El color se escribe como CG_PrimaryLight (Byte4 × intensidad en color, diffuse y specular). R_SetLightProperties lee diffuse y specular, no color.
   - **Vision por planta** (`H7E_VISION`, VisionSetNaked en `h7_gfx.cpp`, con interpolación de film/bloom):
     - vis1 → zombie_pentagon, u offices_poweroff si ya hay corriente;
     - vis2 → warroom;
     - vis3 → lab;
     - vis4 → electrician.
   - **script_model de cliente** (`H7E_CLMODELS`, spawnflags&2; el servidor no los crea): 56 modelos (relojes, pantallas de la caja, lámparas de oficina, luces de portal), dibujados rígidos y con luz del lightgrid.
     - Con ZPO: ceiling_on → ceiling y tinhat_on → tinhat_off.
     - Luz de portal → modelo `_01` («on»).
   - Los levelNotify llegan por el `'9'` de setClientSysState, a través de `g_h0ServerCmdHook` encadenado con el del sonido.
   - Pruebas: `H7E_POWER=ms` pulsa `use_elec_switch` con el jugador; `H7E_NOTIFY="ms:vis3,..."` inyecta notificaciones.
3. **Diagnósticos:**
   - `H7E_DIAG=x,y,z,r`: materiales, técnicas, shaders, primarias, sol y smodels cercanos;
   - `H7E_ENTS=fichero`: entidades del mapa;
   - `H7E_RAWLIST=texto`: rawfiles;
   - `H7E_LMTEST=k`.

**Encendido de la corriente (comprobado):**
- `electric_switch` → flag `power_on` → exploders, `pentagon_brush_lights` (hide/show, que el port ya respeta), `change_pentagon_vision` (vis1) y `clientnotify("ZPO")`.
- vis1 llega ANTES que ZPO, así que la visión se queda en zombie_pentagon, como en el original.
- En pasillo, war room y laboratorio no sale nada negro ni ilegible. Tras la corriente cambian el muro de TV (GSC), las lámparas y la luz de portal del laboratorio.

**Sigue distinto o pendiente:**
- El brillo general frente a shot14: es el lightmap, y la decisión es del usuario.
- Las agujas de los relojes quedan en la pose del mapa: no se ha encontrado CSC que las mueva.
- Falta el modelo giratorio y el FX `test_spin_fx` de las luces de portal.
- Las pantallas de la caja se quedan en «off»: dependen de los client flags de la caja (otra ola).
- `R_AdjustLightColorSamples` (zdec r_pointlights.cpp, marcado «aislop») usa la intensidad como exponente. Es sospechoso, pero no se puede verificar sin el binario; afecta solo a la luz de héroe (brazos y zombis).
- El árbol real no enlaza en el Mac por un símbolo duplicado `ConvertQuatToInverseSkelMat` (fx_marks.o frente a h5_game.o), que viene del trabajo de 7d. Mis .o compilan en Mac y NDK; la build completa se probó en una copia aislada.
- En el Fold, el atlas de 256 KB se sube entero cuando cambia: queda pendiente subir solo las filas tocadas.

**Evidencia** (`docs/evidencia/h7e/`, referencia a la izquierda):
- `cam0_shot14_antes_despues.jpg`, `cam0_shot14_lmtest0_lightmap.jpg`, `sillas_shot14_antes_despues.jpg`;
- `camaras7c_antes_arriba_despues_abajo.jpg`, `cam2_modelos_cliente_relojes.jpg`;
- `cam0_corriente_antes_despues.jpg`, `corriente_pasillo_warroom_lab_antes_arriba_despues_abajo.jpg`;
- `lab_luz_portal_fija_apagada_encendida.jpg`, `lab_vision_mapa_vs_vis3.jpg`.

**Coste en el Mac:**
- El Mac estuvo muy cargado todo el rato (load 20-45, otras olas compilando), así que los ms/frame de GFX varían entre 4,8 y 9 ms con el mismo binario y no se pueden comparar con los 5,06 de 7c.
- Coste propio medido:
  - cálculo de luz de modelos 0,007 ms/frame (1022 cálculos en los primeros 600 frames, después casi 0);
  - estado de cliente: un bucle de 67 luces;
  - de 7 a 39 draws más por los modelos de cliente.
- Memoria: atlas de 256 KB (antes 16 KB) y la caché de vértices de los modelos de cliente (pocos KB).

## Resultados OLA 11 (co-op en red), PAUSADA

- Opción B (cliente ligero con el protocolo original) funciona en el Mac con dos procesos por loopback:
  - sala `H11_WAIT=2`; el remoto aparece en su punto de spawn, se mueve, dispara y recibe daño de los zombis;
  - delta a 20 snapshots/s, unos 1-3 KB/s, ping de 16-20 ms;
  - descubrimiento por broadcast y desconexión limpia.
- Arreglos en zdec:
  - desbordamiento de pila en `MSG_ReadDeltaPlayerstate`;
  - validación de fragmentos del netchan;
  - assert de `cmdCount`;
  - gancho `getnumexpectedplayers`.
- Pendiente: render del cliente (fase 2), yaw, colocación de los que entran tarde, interfaz, Tailscale/relé, Nearby y prueba Mac↔Fold.
- Traspaso completo en `docs/decisions/2026-11-17-coop-red.md`.

## Resultados OLA 7d (marcas, modelos de FX, prepase floatz y piloto apaisado), 2026-11-17

Todas las pruebas se hicieron en el Mac, con el mismo motor y las mismas texturas que el Fold (`V9_MAXTEX=512`). El Fold no estaba disponible (adb caído), así que no se ha probado en él. La prueba larga quedó aplazada por orden del coordinador y se lanzará más adelante: cómo hacerlo está en `docs/evidencia/h7d/LEEME.md`.

**Marcas y decals: funcionan.** Usan la ruta original completa:
- creación: `FX_CreateImpactMark` → `FX_ImpactMark_Generate` → `R_MarkFragments_Begin/Go` (r_marks.cpp, ahora compilado para LP64);
- generación de vértices: `FX_GenerateMarkVertsForWorld` → `R_AddMarkMeshDrawSurf` (regiones 6-8);
- dibujo: el orden de 7g, `R_MergeAndEmitDrawSurfLists(3,7)` con `TECHNIQUE_LIT` antes de la lista emisiva.

Evidencia (`docs/evidencia/h7d/mac_marcas_pared_*.jpg`): los agujeros de bala en la pared persisten y se acumulan. Cifras en combate:
- hasta 44 marcas del mundo vivas;
- de 16 a 28 superficies de decal por frame;
- entre 0,03 y 0,5 ms por frame, con el Mac cargado.

Para que funcionase hubo que:
- añadir `r_draw_method.cpp` y `r_char_tech_util.cpp` a build.sh. Con la tabla `litTechType` a cero, `R_AddMarkMeshDrawSurf` descartaba las marcas;
- llamar a `R_SetDefaultLitTechTypes` y a `R_UpdateDrawMethod`;
- convertir `GlassCl_AreaGlasses` en un stub seguro (0 cristales);
- añadir `.get()` en los avisos de r_marks y r_drawsurf.

En el suelo las marcas se crean (el log da z=16,1 y normal +Z), pero en la captura quedan fuera del encuadre o tapadas por las sillas.

Variables: `H7D_MARKS=0` las quita y `H7D_MARKS_MODELS=1` deja también las de smodels y entidades. `H7D_MARKTEST=1` es un banco de pruebas: hace un impacto cada 1,5 s, alternando la pared más cercana y el suelo de delante.

**Prepase floatz real: funciona, pero falta verlo con fotos.** Replica `R_DepthPrepass` (rb_depthprepass.cpp):
- render target R32F `FLOAT_Z` (imagen de programa 2), con clear blanco y quad shadowclear;
- el mundo se pinta con `TECHNIQUE_BUILD_FLOAT_Z` (1) y `DEPTH_FROM_CLIP` = (0,0,0,1). Lo tienen 412 de 494 materiales del mundo;
- solo entra el BSP: ni smodels ni actores.

| | Mac (1280x720) | Fold (1840x1104, estimado) |
|---|---|---|
| Memoria (el depth se comparte) | 3,5 MB | 7,8 MB |
| CPU | 1,2-2,5 ms/frame | sin medir |

En el Mac, `H4_Frame` va a 69-140 ms por la carga de la máquina.

Ganchos y variables:
- único cambio en world_h4.cpp: `DrawWorldOnly` y una llamada débil a `H7D_FloatZPrepass` antes del pase principal;
- `H7D_FLOATZ=0` vuelve a la imagen lejana de 1e5.

Falta comparar con y sin prepase en una captura para confirmar que el humo se funde con la geometría, y medir el coste en la GPU del Fold. También falta ver qué valor queda en el cielo, por si el quad shadowclear no escribe "lejos".

**Modelos de FX: funcionan pero son OPT-IN (`H7D_FXMODELS=1`) por su coste.** Ruta: `FX_AddNonSpriteDrawSurfs` → `FX_DrawElem_Model` → `R_FilterXModelIntoScene` (implementada en h5_fx.cpp, que guarda modelo y colocación). Se dibujan rígidos con `H4_DrawSkinnedSurf`, como los smodels de 7c.

Modelos vistos:
- `fx_pistol_shell_blur` (casquillo);
- `fx_wood_splinter01/02`;
- `fx_decal_character_blood`.

Los casquillos usan `CG_EjectWeaponBrass`: `viewShellEjectEffect` en `tag_brass` y el dvar `cg_brass`. `H7D_BRASS=0` los quita. Los elementos con física (`Phys_ObjCreate` = 0) no salen.

Coste en el Mac: de 30 a 74 ms por frame de media, con picos de 290-690 ms, para solo 7-12 superficies de unos 300 vértices. El deformado cuesta 0,01 ms; todo el tiempo está en `H4_DrawSkinnedSurf`. Sospecha: un pipeline o un estado nuevo por material de FX en cada dibujo. Pendiente de perfilar.

Las luces de FX (`FX_DrawElem_Light` → `R_AddOmniLightToScene`) se registran con `rg.inFrame` solo durante esa llamada: se cuentan, pero H4 no las aplica.

**pilot_touch.py en apaisado: hecho y probado en simulación (`SIM=1`).** No está probado en el Fold.
- Lee la geometría real (dumpsys display y ventana).
- Elige entre DS y apaisado con la misma regla que android_main.
- Comprueba el foco antes de cada toque y nunca toca los márgenes de gestos (120/110/170 px).
- Se para si la app muere o el log se atasca.

Resultado de la simulación, con 0 toques en los márgenes:
- apaisado: 85 toques;
- DS: 115 toques;
- exterior: 85 toques.

**Scripts de la prueba larga, preparados:**
- `native/h0/harness2/long_test_mac.sh`;
- `native/nativeapp/long_test_fold.sh`, con monitor de guardas y temperaturas.

Toman una muestra cada 10 s en un CSV pequeño y sacan una tabla de mínimo, media y máximo.

**Commits en zdec (android-arm64, locales):**
- c7c2b9c: r_marks en LP64;
- 00c9175: avisos de r_drawsurf.

**Ficheros tocados fuera de git:**
- en harness2: `h5_fx.cpp`, `build.sh` (r_marks, r_draw_method, r_char_tech_util), `safe0_fx.txt`, `world_h4.cpp` (gancho del prepase) y `long_test_mac.sh`;
- en nativeapp: `pilot_touch.py` y `long_test_fold.sh`.

Mientras build.sh no incluya `h7e_light.cpp` (ola 7e), hay que compilar con `EXTRA=.../h7e_light.cpp`.

### Arreglo del prepase floatz (OLA 7d, 2026-11-17)
Aviso de la ola 12: con floatz activo desaparecían paredes (ventana 13 de Pentagon). Causa: el FRAME_BUFFER tiene depthStencil
nulo con R_AllocateMinimalResources y, al volver del RT FLOAT_Z (que llevaba el depth del dispositivo), R_HW_SetRenderTarget
desligaba el depth del pase principal. Arreglo en h5_fx.cpp: FRAME_BUFFER, SCENE y FLOAT_Z reciben el depth del dispositivo.
Captura con floatz idéntica a la de H7D_FLOATZ=0 (docs/evidencia/h7d/mac_floatz_*_ventana13.jpg). Floatz sigue activo por defecto.

## Resultados OLA 13 (HUD original de zombies), 2026-11-17

Todo se probó en el Mac, sin adb ni Fold. Los menús y las texturas son los originales. El HUD ya no es texto de depuración: es el del juego.

**Cómo se dibuja.** Se llama al dibujo 2D original del cliente, `CG_Draw2D` (cg_draw_mp.cpp), que recorre:
- `CG_Draw2dHudElems`: hudelems del GSC;
- `Menu_PaintAll(cgDC)`: menús `ui/hud.txt` y `hud_zombie` con sus itemDefs y ownerdraws;
- el punto de mira y los indicadores de daño.

Al cliente se le da lo mismo que recibiría por la red:
- configstrings en `cls.gameState`;
- un snapshot con el `ps` y los `clientState` de cada jugador;
- el anillo de usercmds para `CG_CheckForPlayerInput`;
- las transiciones de snapshot: `CG_DamageFeedback` y `CG_MenuShowNotify` originales (extraídos por build.sh), cambio de arma y de granada.

Código:
- harness: `h13_hud.cpp`, más `h13/h13w_*.cpp`, que compilan enteras las TUs de cgame (cg_main_mp, cg_draw_mp, cg_newDraw_mp, cg_hudelem, cg_ammocounter, offhandweapons, cg_draw_indicators, cg_draw_reticles, cg_drawtools, cg_sp_hud, cg_snapshot_mp);
- arreglos LP64 en zdec: commit `674513b`, solo local (cg_hudelem ordenaba punteros truncados a 32 bits, más 5 casts).

**Funciona, con evidencia.** Las capturas están en `docs/evidencia/h13/`, con el original a la izquierda:
- puntos con mancha de sangre, en texto blanco;
- munición `8 / 24` con icono de granada;
- dpad circular;
- tiza de ronda: `I`, y `II` en la ronda 2;
- «Round» de la intro centrado y del tamaño del vídeo;
- cargador bajo en rojo (`2 / 24`, `0 / 0`);
- `+10` y `+70` amarillos junto a los puntos;
- pista centrada «Hold USE to Rebuild Barrier» al reponer un tablón de la ventana 13 (h13_7, h13_8; con `H12_REPAIR=13,30000`, `+10` por tablón);
- destello rojo y flecha de dirección del daño, y borde rojo de poca vida (h13_5);
- vista abatida y «GAME OVER / You Survived 1 Round» (h13_6).

La munición y el dpad se desvanecen tras 8 s sin disparar (`hud_fade_ammodisplay`, valor por defecto de SP en zombies) y reaparecen al disparar o cambiar de arma, como en el original.

**Causas raíz encontradas, en lugar de parches:**
- El tamaño de los textos GSC viene de la red. `fontScale` viaja como campo -86 (`MSG_FIELD_FONTSCALE`: 6 bits de round((fs-1)*10)), y el cliente ve 16 → 3,2 y 32 → 6,4. Sin esa cuantización, «Round» ocupaba media pantalla. Se aplica al copiar el snapshot (`H13_NETFS`).
- `cls.vidConfig.aspectRatioDisplayPixel` estaba a 0. Los textos de los hudelems medían `inf` de ancho y los centrados se iban a x=0.
- Los puntos salían en negro. Sus colores (`cg_ScoresColor_Gamertag_0` = blanco, etc.) los pone `coop_arcademode.cfg` vía `Com_ExecStartupConfigs`, que el harness no ejecuta. Se aplican los mismos valores (`H13_SCORECFG`).
- Los menús tenían alfa 0 porque `ammoFadeTime` nunca se encendía. Faltaban `CL_UpdateUIVisibilityBits`, el `CG_MenuShowNotify` original y el anillo de usercmds.
- Funciones que eran stubs, ahora con la semántica original:
  - `R_UI3D_ScrPlaceFromTextureWindow`: era nulo y hacía caer `Menu_Paint`;
  - `CL_LocalClient_IsCUIFlagSet`: sin ella no había ownerdraws;
  - `UI_ShouldDrawCrosshair`;
  - `CG_flrand` / `CG_random`: con rand() de 15 bits como MSVC; abortaban al recibir daño;
  - `GamerProfile_GetProfileSettings`;
  - dvars que CG_Draw2D lee por puntero: `cl_hudDrawsBehindUI`, `team_indicator` y otras.
- Lo que no tiene equivalente en el harness devuelve 0 vía `safe0_h5.txt`, en bloque comentado: demos, killcam, consola de chat, nombres sobre jugadores, flash, extracam, lagómetro y `UI_SetActiveMenu` al final de partida. La partida por defecto, sin `H0_STUB_SOFT`, llega ya hasta el «GAME OVER» sin abortar.

**Teclas en el HUD: decisión.** En táctil no hay teclado ni teclas de actionslot.
- `H13_GPAD=1` (por defecto) usa la rama de mando del original (`gpad_enabled`), solo mientras se pinta el HUD:
  - el dpad sale con iconos, como en las capturas de consola, en lugar de «[5]» / «[6]» / «[UNBOUND]»;
  - `GetPlatformCommand` traduce `+activate` y `+reload` a `+usereload`;
  - `CL_GetGamePadBinding` devuelve el nombre en inglés del botón táctil que hace esa orden (USE, FIRE, AIM, RELOAD, KNIFE, JUMP, CROUCH, WEAPON, MENU). Así sale «Hold USE to Rebuild Barrier».
- `H13_GPAD=0` sigue la rama de teclado, que depende de `CL_GetKeyBinding` (OLA 10).

**Zona segura.** Hay un único punto de entrada, `H13_SafeInsets`, que toma los márgenes de:
1. la función de la OLA 10, si publica el puntero `g_h10GetSafeInsets`;
2. si no, `g_p5Safe`: los insets reales que pasa la app (recorte, esquinas, barra de gestos; cambian al girar);
3. en el Mac, `H10_SAFE=l,t,r,b`.

Encima se aplica un margen mínimo, `H13_SAFE_MIN`, como fracción del lado corto (0,015 por defecto). Se aplica como el safe area de consola (`ScrPlace_CalcSafeAreaOffsets`): la escala sigue siendo la pantalla entera y solo se mueven los bordes viewable/tweakable. Así vale para cualquier aspecto y para ambos apaisados.

Aviso para la OLA 10: pasar el inset como viewportX/Y a `ScrPlace_SetupFloatViewport`, como hacen ui_p5 y h10_settings, pierde el desplazamiento y solo encoge la escala.

Respecto a la consola de las referencias, el HUD queda más pegado a la esquina: allí el safe area de TV es de ~7 %, aquí de 1,5 % más los insets. Con `H13_SAFE_MIN=0.07` se reproduce la posición del vídeo.

**Coste:** 0,09-0,13 ms/frame de CPU para todo el HUD en el Mac, contra ~5 ms del de 7c.

**Variables:**

| Variable | Efecto |
|---|---|
| `H13=1` (build.sh) | Lo compila. Por defecto sigue a 0 para no tocar otros builds; la app del Fold necesita `H13=1`. |
| `H13_HUD=0` | Vuelve al HUD de 7c. |
| `H13_GPAD`, `H13_NETFS`, `H13_SCORECFG` | Las tres a 1 por defecto. |
| `H13_SAFE_MIN`, `H10_SAFE` | Zona segura. |
| `H13_DUMP=1` | Vuelca los menús del HUD. |
| `H13_VIS=1` | Diagnóstico de visibilidad, fundidos y hudelems cada 300 frames. |
| `H7C_HUD_DEBUG=1` | Texto de salud y zombis de 7c. |

**Pendiente:**
- No se probó en el Fold. El guion está listo, sin ejecutar: `native/nativeapp/run_h13_fold.sh`, con capturas a los 20/30/40/50 s.
- Abatido en solitario: sin Quick Revive, el original pasa directo a «GAME OVER», así que no hay barra de última resistencia que capturar. La barra de revivir de co-op y los nombres de compañeros dependen del co-op (OLA 11, pausada).
- Pistas de compra (puerta y arma de pared): usan la misma ruta (`CG_DrawCursorhint`) que la de la barricada, ya verificada, pero no tienen captura propia.
- Ventajas (perks) y power-ups (2x, Max Ammo): son hudelems y ownerdraws del mismo camino, pero no aparecieron en las partidas de prueba.
- El menú de marcador o fin de partida (`UI_SetActiveMenu`) corresponde a la UI (OLA 10).

## Resultados OLA 12 (barricadas de ventana y cristales en Pentagon), 2026-11-17

La lógica es el GSC original (`_zombiemode_blockers.gsc`, `_zombiemode_spawner.gsc`); no se reescribió nada de juego. Lo que fallaba estaba en el port y en el arnés. Verificado en el Mac (arnés vk, `BACKEND=vk OPT=-O2 H5G=1 H5FX=1 H6SND=1 OSUF=12 H12GLASS=1 ./build.sh`), con floatz activo (el `h5_fx.cpp` de la 7d, sin `H7D_FLOATZ=0`).

**Funciona (evidencia en `docs/evidencia/h12/`)**
- Ventana 13 de punta a punta, A–G con rótulo dibujado en la captura y `h12_secuencia.log` / `h12_ventana13_detalle.log`:
  - A: cristal entero.
  - B: el zombi golpea (`ai_zombie_door_pound`).
  - C: rompe el primer panel; la nota `board` lanza `glass_break` y el panel sale despedido (`fake_physicslaunch`).
  - D: hueco sin cristal.
  - E: el zombi cruza (`traverseAnim`).
  - F1/F2: el jugador mantiene USAR y gana +10 por tablón, con sonido y astillas.
  - G: 6/6 tablones y 540 puntos.
- El zombi solo entra cuando no quedan tablones ni paneles; si hay tablones, los arranca (`boardtear`).
- Los 46 Glass del mapa usan el cliente original de cristal: `glass_client`, `glass_renderer`, `glass_shard` y `glass_allocator` de zdec, en `harness2/h12_glasscl.cpp`. El servidor manda el estado con `WriteSnapshotToClient` por un `msg_t` en memoria y el cliente lo lee con `ReadGameState`/`ParseSnapshot`.
  - Al agrietarse: material agrietado y `dst_generic_glass_small`.
  - Al romperse: `dst_generic_glass_large` y 75 fragmentos GlassShard (región 9 del codemesh). Unos 63 caen y desaparecen en ~1,5 s; quedan 12 pegados al marco, como en el original.
  - Secuencia en `h12_cristal_R0..R4_*.jpg` y `h12_cristal_secuencia.jpg`; log en `h12_cristal.log`.
  - Se prueba con `H12_GLASSSHOOT=3,5000`: el jugador dispara al cristal 3.

**Fallos del port corregidos (zdec, commit local 3ae074b)**
- `glass_allocator`: punteros de 4 bytes en la lista libre.
- `glass_client`: `12*n` en lugar de `sizeof(GlassClient)`.
- `glass_renderer`: bloque pequeño de 32 B en LP64.
- `glass_shard`, índices cíclicos del contorno: el patrón del decomp `((int)-fabs(unsigned)) >> 31` desborda el cast y clang lo optimiza mal. El área salía 0 y el cristal no se dividía (1 fragmento quieto que tapaba la ventana).
- `glass_shard`, `qsort`: usaba un tamaño de elemento de 4 bytes.
- `glass_shard`, física: sin `Phys_ObjCreate`, cae en GlassPhysics.

**Cambios del arnés (`H12_*` para activar o desactivar)**
- `h12_barrier.cpp`: registros `[H12W]`, `[H12A]` y `[H12N]`; `H12_STORY=N`; `H12_GLASSSHOOT`; `H12_FXDUMP`.
- `h12_glasscl.cpp` (nuevo; `H12_GLASSCL=0` lo apaga y `H12_GLASSDIAG=ms` registra los fragmentos).
- `h5_fx.cpp`: llamada `::H12_GlassGenerateVerts()` antes de `RB_UpdateDynamicBuffers`, con declaración débil.
- `build.sh`: línea de `H12GLASS`.
- Retoques ya existentes de `h8_doors.cpp` (cristales) y `h5_audio_cl.cpp`.
- `nativeapp/src/android_main.cpp`: propiedad `debug.bo1.h12=1`.
- Nuevos `nativeapp/run_h12_fold.sh` y `nativeapp/fire_taps.sh`.

**No coincide con el original o falta**
- Aviso «Hold X to Rebuild Barrier» y popup +10: corresponden a la OLA 13 (HUD).
- Los fragmentos usan GlassPhysics, sin colisión con el mundo: atraviesan el suelo y desaparecen al acabar su vida, en lugar de rebotar. Hace falta física real (`Phys_ObjCreate`).
- Los fragmentos se ven algo claros u opacos: la luz de modelo es neutra (`R_AllocModelLighting` y `R_SetModelLightingCoordsForSource` son débiles; falta la rejilla de luz por fragmento).
- Las esquirlas de modelo de los FX de cristal (`fx_glass_piece01/02`) solo salen con `H7D_FXMODELS=1` (OLA 7d).
- La llegada del zombi a la ventana 13 no es determinista: hicieron falta 2 o 3 pasadas de 85 s.
- No se ha visto el tablón volando hasta su sitio (ref. t013).
- Fold: guion listo y **sin ejecutar** (Fold caído); el APK con `H12GLASS=1` no se ha compilado para Android.

## Resultados OLA 10 (menú de ajustes original, perfiles, FPS, FOV, táctil y zonas seguras), 2026-11-17

Todo se probó en el Mac, sin adb ni Fold. La verificación del Fold queda preparada en `native/nativeapp/h10_fold_touch.sh`, **sin ejecutar**. La evidencia está en `docs/evidencia/h10/` (14 capturas y 4 logs filtrados).

**Qué hay.** Son los menús originales dentro de la partida, pintados por la UI del motor (`Menu_PaintAll`, `Menu_HandleKey`):
- el menú de pausa `pausedmenu` y los ajustes `options_*`;
- la sección Graphics (`options_graphics`), con perfiles Bajo / Medio / Alto / Personalizado.
- Al tocar cualquier valor suelto, el perfil pasa a PERSONALIZADO.
- Se guarda en `players/config.cfg` con el formato original (`seta nombre "valor"`); `H10_CFG` cambia la ruta.
- Los perfiles dependen de la plataforma. En Android: Bajo 67 % / picmip 2 / 30 fps, Medio 85 % / 60, Alto 100 % / 60. En el Mac, Alto va sin límite (manda el vsync).
- De la columna de ajustes se quitaron VOICE CHAT y la pestaña CONTROLS (8 paneles, 30 botones, 15 marcos).

**Límite de FPS** (30 / 60 / 90 / 120 / sin límite, dvar `com_maxfps`).
- Usa un plazo absoluto en `H10_PostFrame`: duerme y apura el último milisegundo con espera activa.
- Con vsync solo actúa por debajo del refresco.
- En pausa baja a `H10_PAUSEFPS` (30 en Android, por batería).
- Medido (`h10_fps_medidas.log`):

  | Prueba | Medida |
  |---|---|
  | offscreen, límite 30 | 30,0 fps (frame máx. ~37 ms) |
  | offscreen, límite 60 | 60,0 |
  | offscreen, límite 90 | 90 |
  | offscreen, límite 120 | 120 |
  | offscreen, sin límite | ~140 |
  | ventana con vsync, límite 30 | 30,0 (máx. 33,4 ms) |
  | ventana con vsync, sin límite | 51–56 |

**FOV** (`cg_fov_default`, rango original 65–80): es un slider táctil en Graphics y se aplica a la cámara y al viewmodel. Capturas `h10_7_fov65.jpg` y `h10_8_fov80.jpg`.

**Táctil nativo** (`H10_TOUCH`, encendido en Android; `H10_DPI`).
- Las filas se agrandan según los dpi, con objetivo ≥ 44 pt (k = filas × hasta 3,2; popups hasta 1,7).
- El texto se recoloca según su modo de alineación vertical.
- Arrastrar desplaza el panel que hay bajo el dedo; los sliders se arrastran.
- Los popups crecen hasta el borde del marco.
- El mando es alternativa sin conflicto con el táctil: D-pad o stick, A/B y START. Desplaza la lista fila a fila antes de saltar a Back.
- El BACK del sistema hace de Back del menú. Con el menú abierto el primer dedo va a la UI; con el menú cerrado, el táctil del juego no cambia.

**Zonas seguras en tiempo de ejecución.**
- La app lee DisplayCutout, `getMandatorySystemGestureInsets` (API 29) y `getRoundedCorner` (API 31), toma el máximo por lado y los relee al girar o plegar.
- Los menús se resuelven contra ese rectángulo; los fondos a pantalla completa cubren también el recorte.
- `H10_SAFE=l,t,r,b` simula insets en el Mac y `H10_SAFE_MIN` fija el margen mínimo (0,02 en Android aunque no haya datos).
- Hay 4 casos capturados: 1280x720; 2400x1080 con insets a la izquierda y a la derecha (las dos rotaciones); 1600x1200 4:3.

**Encargos de la OLA 13, hechos.**
1. `g_h10GetSafeInsets` se publica como PUNTERO DE DATOS. Usa la misma fuente que los menús: `g_h10SafeFrac`, si no `g_p5Safe`, y `H10_SAFE`. Se apaga con `H10_SAFEPUB=0`.
2. El inset ya no se pasa como viewportX/Y.
   - En h10, los menús usan `s_place`, desplazada de verdad, también para `scrPlaceFull` mientras pinta la UI (`H10_PLACEFULL=0` lo quita).
   - En `ui_p5.cpp`, cambio mínimo: se mueven los bordes viewable/tweakable igual que `SafePlace` de h13.
3. `CL_GetKeyBinding` devuelve teclas reales.
   - Toma los binds del `config.cfg` del jugador o, si no los hay, del rawfile `default_mp_controls.cfg` de las zonas (47 binds).
   - Los nombres salen como `Key_KeynumToString(k,1)`; sin tecla, `KEY_UNBOUND`. `H10_KEYS=0` lo apaga.
4. `UI_SetActiveMenu` tiene la semántica original: NONE cierra, INGAME abre la pausa, SCOREBOARD/ENDOFGAME cierran todo, abren el menú si existe y devuelven 1. `H10_ACTIVEMENU=0` lo apaga.
   - **Hallazgo:** entre los 225 menús de las zonas de zombies no hay `scoreboard` ni `endofgame`. El marcador y el fin de partida son cosa del cgame y del GSC.
   - Log: `h10_ganchos_ola13.log`.

**Arreglos en zdec** (commit `62f0e3b`, solo local): LP64 de expresiones y sliders en ui_shared, com_expressions, com_expressions_eval y cmd.
- tamaños de `expressionEntry` y `expressionRpn`;
- cadenas PTR32;
- búfer de compilación en la arena de 32 bits;
- `scrollInfo_s::item`.

**Hallazgos.**
- `rectClient.y` es relativo al menú y el motor reconstruye `rect` al abrir. Para mover un item hay que tocar los dos.
- Las expresiones de `rectExpData` solo se evalúan con `.filename` puesto.
- Alineación de pantalla completa: base 0, tamaño 2·margen + zona segura y `scaleVirtualToFull` de pantalla entera.

**Ficheros.**
- harness2 (no es git): `h10_settings.cpp`, `h10_macin.mm`, `h5_play.cpp` (PAUSA con `g_h10MenuOpen`), `build.sh`, `main2.cpp`, `h7_gfx.cpp`, `world_h4.cpp` y `ui_p5.cpp` (mínimo);
- `nativeapp/src/android_main.cpp`: insets, táctil, mando y teclas; `debug.bo1.h10` y `debug.bo1.h10safe`;
- `nativeapp/h10_fold_touch.sh`.

**Variables:** H10, H10_OPEN, H10_PILOT, H10_DUMP, H10_RAW, H10_ITEMS(2), H10_LIST, H10_CFG, H10_QUALITY, H10_TOUCH, H10_DPI, H10_SAFE, H10_SAFE_MIN, H10_SAFEPUB, H10_PLACEFULL, H10_KEYS, H10_ACTIVEMENU, H10_SHADOWS, H10_ORIG, H10_TRACE, H10_NOLIMIT, H10_PAUSEFPS, H10_FPSLOG, H10_PAD, H10_PAUSE, H10_KEEPCONTROLS.

**Pendiente.**
- Fold: ejecutar `h10_fold_touch.sh` y ajustar las fracciones de toque si caen fuera.
- Sin probar:
  - Aplicar → reinicio al cambiar la resolución;
  - REINICIAR / SALIR → Sí;
  - ratón en la ventana del Mac (`P4_WINDOW=1`).
- RSS y fps por perfil con el Mac descargado: la medida Bajo/Alto de hoy se hizo con carga ~50 por otros agentes (`h10_perfiles_bajo_alto.log`).
- La franja inferior de 40 px con inset abajo queda en un tono algo distinto del fondo.

## Resultados OLA 14 (sonido completo de Pentagon), PAUSADA 2026-11-17

Traspaso completo, con evidencias y comandos para retomar, en `docs/evidencia/h14/LEEME.md`.

- **Hecho y verificado en el Mac (por logs):**
  - Sonido por defecto con `H5G`: `H6SND=0` lo quita al compilar y `H6A=0` o `debug.bo1.snd=0` en ejecución.
  - Choque H6SND+H5FX resuelto con traza: el worker de h5_audio_cl abortaba en `FX_InitMarksSystem` y ahora devuelve.
  - `h6a_pak.sh build|verify|fold`: verificación con ffmpeg de las 1702 entradas, 0 corruptas, y una corrupción provocada se detecta.
  - Oclusión con el hilo ORIGINAL y un mutex real.
  - Salas de ambiente por los 8 disparadores reales (autoprueba `H6A_AMBTEST`).
  - Pasos de zombi por notetrack.
  - Golpes de cuchillo de cgMedia.
  - Música de ronda.
  - Potenciadores y anunciador de potenciadores.
- **Hecho sin probar en partida:**
  - Ascensores, minigun, energía, portales y pack, pantallas de la caja y última oportunidad. Solo se probaron con estados inyectados (`H6A_SYSTEST=1`).
  - Comandos `s`/`k`/`q`: el servidor no mandó ninguno.
  - Impactos por superficie y whizby: necesitan la tabla de FX en vk, y la prueba vk se quedó a 0,4 fps.
- **Falta:**
  - VO de inicio y de personajes: los streams no están en los gamedata.
  - Tarea rand de MSVC, con la lista de usos en el LEEME.
  - WAV de 3 minutos y su análisis.
  - Recorte de memoria.
  - Cvars de volumen `snd_menu_*` y el gancho para la ola 10.
  - Prueba en el Fold.
- **Memoria:**
  - H13+sonido llega a 1797 MB de RSS al cargar y la guarda de 1500 MB del Fold mata la app.
  - El sonido aporta como mucho unos 120 MB: mezclador de 875 KB, caché de streams con tope de 64 MB (6,8 MB usados en 240 s) y pak de 53,8 MB por mmap, que es file-backed.
  - El grueso parece ser H13 + texturas.
  - Candidatos: `H6A_CACHE_MB=16` y `madvise` del pak.
- **Compilación:**
  - Mac con sonido y Mac sin sonido: OK.
  - Mac con sonido y H13=1: fallaba por 2 duplicados (`CG_IsShowingZombieMap` y `CL_LocalClient_IsCUIFlagSet`, del pegamento de h5_audio_cl.cpp). Ahora son `weak`, igual que las de `h6a_cgsnd.inc`, pero **sin recompilar**.
  - NDK con H13: **sin verificar**.

## Resultados OLA 15C (sonido restante), 2026-11-17

Detalle, números y capturas en `docs/evidencia/h15c/LEEME.md`. Todo en el Mac (`out_vk_s15_h5`); medido, no escuchado.

- **Causa real de los 0,4 fps de la OLA 14:** `P3_TRACE` encendido. El nombre de textura por cada draw se resolvía en el hilo principal. Con `P3_TRACE=off`, vk y trace van a ritmo real.
- **rand MSVC:**
  - zdec `fe182ec` añade `Com_RandMsvc()` (`rand() & 0x7FFF`) en los 11 ficheros de la lista del LEEME de h14.
  - La captura antes/después con `H5FX_TEST` y el mismo guion da partículas iguales.
- **Impactos:** la tabla de impactos se carga en `InitSound` también sin FX. En trace hubo 33 impactos en 60 s (antes 0) y en vk 12-22 en 40 s.
- **Whizby:** sonó `prj_whizby` con `H6A_WHIZTEST`, pero es **inyectado**. El co-op real sigue sin probar.
- **WAV de 3 min:**
  - Piloto más `H6A_BUYTEST` (entrada guionizada).
  - **La puerta se compró de verdad** (750 puntos): sonaron `zmb_wooden_door_fall` y `zmb_cha_ching`, y después `mus_elevator_muzak`. En la pared sin puntos sonó `zmb_no_cha_ching`.
  - Pico -0,91 dBFS, 0 recortes, sin silencios y RMS mediano -30,7 dBFS.
  - Rondas con su música (inicio ×3 y fin ×2), barricadas, cuchillo, ambiente y jingle de Quick Revive.
  - Disparos con 40-60 ms de retardo (6 de 32 localizados).
- **Volúmenes:**
  - El menú SOUND ORIGINAL (`options_sound`, cvars `snd_menu_*`) ya funcionaba con el dedo y se guardaba en config.cfg, pero no se recargaba al arrancar.
  - Ahora `H10_CfgApplySound()` las aplica tras `SND_Init`.
  - Medido: master 0,5 da -12,06 dB y music 0 quita la música.
- **Memoria:**
  - Caché de streams de 20 MB (antes 64) y pak con `MADV_RANDOM` más `MADV_DONTNEED` cada 10 s (`H6A_PAKTRIM_S`).
  - En el Mac el pak residente es de 1,5-3,5 MB y la caché de 5,9 MB: **el sonido no explica los 1797 MB del Fold**.
- **Voces:**
  - 1288 de 2292 alias de stream no tienen fichero: `vox_plr` 1268, anunciador de Pentagon/zombis 17 y `vox_temp` 3.
  - Faltan los `localized_English_iwNN.iwd` que no son 00/01/05.
  - `h6a_voces.sh faltan|check|install` deja la ruta preparada.
  - El log avisa una vez por fichero.
- **Otros mapas:** `h6a_pak.sh maps|add` (solo hay zombie_pentagon en gamedata, así que no se ha ejecutado).
- **Falta:**
  - Whizby del co-op real.
  - Caja y compra de arma en partida.
  - Deslizadores a 0 si el menú se abre antes del sonido.
  - Prueba en el Fold.
  - Compilación H13/NDK (la lleva la 15A).

## Resultados OLA 15A (integración, build canónico y memoria), 2026-11-17

Evidencia y detalle en `docs/evidencia/h15a/LEEME.md`. Todo se probó en el Mac; en el Fold no se ejecutó nada y el APK no se instaló.

- **Enlazan** (recompilado de verdad):
  - Mac por defecto, -O0 (i15) y -O2 (i15o), con vk, H5G, H5FX, sonido, H13, H12GLASS, h10, h7e y h11;
  - Mac con H13=0;
  - NDK APP=1 con sonido y con H6SND=0.
- **Arreglos traídos de fuentes_f15:**
  - entidades falsas de FX de 512 a 1024;
  - Com_SetTimeScale real, extraído de common.cpp, en vez de un stub que aborta;
  - v9budget: el ritmo de subida solo aborta tras `V9_UPLOAD_SUSTAIN` ventanas seguidas (3 por defecto) y cada ventana suelta solo avisa; test t_budget ampliado.
- **Valores por defecto:** H13=1, H12GLASS=1 y sonido activo. nativeapp tiene vk, -O2, H5G y H5FX por defecto. Un build sin variables es el completo, y cada pieza se apaga con `=0`.
- **Memoria:**
  - Herramienta `H15_MEMPROFILE`, que registra RSS, anon, file, VSS, HWM y heap por fase, también en logcat.
  - `TexCacheTrim` vuelve a mmapear tex.pkg con MAP_FIXED cada 120 frames; se apaga con `V9_TEXPKG_TRIM=0`.
  - En el Mac, con tex.pkg, el pico de footprint es 1028 MB en 3 min con la config del Fold (objetivo ≤ 1150, cumplido).
  - El recorte baja unos 53 MB de rss en 60 s; en 3 min no hay diferencia medible en el Mac (el footprint es el mismo).
  - Sonido y H13 aportan casi 0 en el Mac.
  - Quitar los mips altos ahorra 165 MB pero se ve peor: descartado.
  - Sin tex.pkg el footprint llega a 1785 MB (RGBA8).
  - Los 1797 MB del Fold no se reproducen en el Mac; queda pendiente medir con H15_MEMPROFILE allí.
- **APK canónico** `native/nativeapp/out/bo1native.apk`:
  - 4 645 294 bytes, md5 5e20c77d…;
  - el anterior se guarda como `.prev`;
  - apksigner pasa (v2 y v3, firma debug);
  - sin datos del juego.
- **`native/nativeapp/deploy_data.sh`:** dry-run por defecto (48 ficheros, 742 MB); `--push` usa adb con comprobación de md5.
- **`native/h0/harness2/selftest_mac.sh`:** partida pilotada de 3 min con modo dios. Con tex.pkg y la config del Fold PASA dos veces (rondas 1 a 3, sin errores, 4 capturas).
- **git local** sin push: harness2 en `cd3d6ca` y nativeapp en `692988c`.
- **Pendiente:**
  - medir y probar en el Fold;
  - `-ffile-prefix-map` para las rutas `/Users/` de miniaudio y mojoshader en libmain.so;
  - repetir el selftest sin tex.pkg.

## Resultados OLA 15E (gameplay, HUD y menús), 2026-11-17

Detalle, comandos y capturas en `docs/evidencia/h15e/LEEME.md`. Todo se probó en el Mac (`out_vk_g15_h5`, `P3_TRACE=off`); en el Fold no se ejecutó nada.

- **Barricadas:**
  - **Vuelo del tablón:** lo hace el GSC, que lo sube girando, espera unos 0,85 s y lo lleva en línea recta en unos 100 ms (trType 4). Está en el log [H12T] y el tablón queda dibujado en su sitio (6/6). En las fotos el vuelo apenas se distingue.
  - **Cristal:**
    - colisión `GlassShard_PortCollide` (zdec `fdd1bb7`, gancho débil, y harness `h12_glasscl.cpp`) con una traza de punto por fragmento en movimiento;
    - 208 choques y 60 fragmentos posados, sin ninguno en movimiento al final;
    - se apaga con `H12_GLASSCOLL=0`.
  - **Determinismo:** con `H12_STORY` y `H5_FIXEDDT H12_SEED H12_PARK`, el mismo binario da la llegada y el primer golpe idénticos; los pasos siguientes varían ±0,4 s. Las capturas van por evento, no por reloj. Con `H12_TRACKFROM` se ahorran capturas de rastreo.
- **HUD:**
  - capturados las pistas de puerta, arma, caja y perk, el icono de perk, Max Ammo!, 2x, insta-kill y abatido/revivido en solitario (sin barra, como el GSC);
  - falta el parpadeo de fin de los power-ups.
- **Marcador y fin de partida:**
  - Tab, el botón táctil MARCADOR y Select del mando muestran `CG_SP_DrawScoreboard` (Points/Kills/Headshots, la tabla en solitario del original).
  - El fin de partida muestra GAME OVER, «You Survived N Round(s)», el marcador en la intermisión y luego missionfailed. Tiene la misma posición que el original.
  - Arreglos en h13_hud.cpp:
    - las órdenes 'v' se ejecutan (`H13_CLDVARS`);
    - `cg->physicsTime` avanza (`H13_PHYSTIME`);
    - `cg_scoreboardHeight` vale 330 en SP (`H13_SBDVARS`);
    - hay un guardia contra el ciclo de ganchos h13 ↔ h7e_light, que reinstala el suyo en cada frame.
  - Pendiente:
    - la cámara de intermisión (orden 41), que es zona de render;
    - los puntos visibles durante la intermisión;
    - los botones de MissionFailed: el arnés solo tiene fast_restart.
- **Táctil:**
  - nueva disposición horizontal anclada a la zona segura derecha (unidades de alto);
  - 0 solapes en 16:9, 20:9 y 4:3, con y sin H10_SAFE;
  - SALTO ya no pisa los puntos;
  - etiquetas de depuración solo con propiedad o variable de entorno.
  - Solo comprobado con `-fsyntax-only` del NDK: `nativeapp/src/android_main.cpp` está sin commitear.
- **OLA 10 en el Mac:**
  - Apply → Yes guarda y ejecuta vid_restart, y la siguiente ejecución arranca al 75%;
  - RESTART LEVEL y QUIT llegan a fast_restart y disconnect;
  - fps a 720p con la máquina cargada (load 5-11): Bajo 60, Medio 60 (con límite) y Alto 87 de mediana (sin límite);
  - el ratón físico no se probó (el piloto usa la misma ruta).
- **Guardado:**
  - no es viable sin portar `g_sp_savegame` a 64 bits (65 errores de layout x86); `G_SP_SaveGame` es un stub;
  - el original de zombies no guarda.
  - El plan está en el LEEME: campos en vez de bloques, `cscr_save` y `bo1_restore_partial`. Hay que decidir antes si se quiere, porque no es fiel al original.

## Resultados OLA 15B (render en el Mac), 2026-11-17

Evidencia y comandos: `docs/evidencia/h15b/LEEME.md`. Todo se probó en el Mac (vk, `P3_TRACE=off`), sin tocar el Fold.

**Rombos oscuros del suelo (pitch 30-70°): arreglado.** No eran la moqueta, sino el cristal de las ventanas. Las 132 secciones `unbroken_section` que la OLA 12 (`H12_GLASSORDER`) movía tras los actores quedaban al final de `g_h4DrawExtra`, después del viewmodel, que borra la profundidad. Así, los cristales de otras salas salían a través de suelos y paredes.

Arreglo, con el orden del original (opaco, actores, translúcido, viewmodel):
- nuevo pase `g_h4DrawTranslucent` / `H4_DrawTranslucentOnce` (`world_h4.cpp`);
- lo llama el viewmodel antes de su depth hack, o `RenderFrame` si no hay viewmodel;
- `h12_barrier.cpp` se engancha ahí.

Se comparó antes y después en 8 cámaras (`H15_OLDORDER=1` = orden antiguo). Se descartaron con pruebas, una por una:
- lightmaps, sonda, peso de capa;
- las texturas del material;
- luz primaria, mips, smodels, brushmodels, FX y cristal H8.

Diagnósticos `H15_*` documentados en el LEEME.

**Modelos de FX: encendidos por defecto** (`H7D_FXMODELS=0` los apaga). Prueba larga de 3 min con disparos: 0,04 ms/frame, peor frame 0,1 ms, 14 superficies/frame. El coste de 30-74 ms de la OLA 7d no se reproduce con el backend actual (`pipes=0` en régimen).

**UB de la decomp (zdec 7bfa55a, local):** `fabs((unsigned int)x)` → `fabs(x)` en 6 sitios (helicóptero, vehículo, cm_showcollision). No quedan otros patrones de esa familia.

**No hecho:**
- luz pendiente de 7e (agujas, portal, pantallas de la caja, GlassShard);
- cielo, sol, bloom, viñeta y DOF frente a las referencias. Solo se vio que `H4_SKY=1` casi no cambia nada en las cámaras probadas.

**Hallazgos:**
- 471 DynEnts (papeles, carpetas) no se dibujan;
- `H7E_LMTEST` con k≠0 escribe ceros, porque `LockRect` vk no lee de vuelta;
- `h12_glasscl.cpp` no compila con `H12GLASS=1`;
- objetos `h13*.o` viejos dejan negras las capturas GFX.

## Resultados OLA 15F (cierre de render y build en el Mac), 2026-11-17

Evidencia: `docs/evidencia/h15f/LEEME.md`. Commits locales: harness2 `1590480` y `7bc53db`; nativeapp `e8f6cf9`. `vk/` sigue fuera de git (`.bak_f15`).

**Build y APK:**
- `-ffile-prefix-map` en los cuatro scripts NDK: 0 rutas `/Users/` en el `libmain.so` del APK.
- APP=1 compila con y sin sonido; no hay símbolos duplicados (`llvm-nm` / `nm -m`).
- APK nuevo en `nativeapp/out` (`.prev` = 15A), verificado con apksigner v2/v3. No instalado.
- `selftest_mac.sh` (180 s, `tex.pkg`): PASA, 0 errores nuevos, ronda 3, RSS pico 846 MB.
- Pase translúcido 15B con `H12GLASS=1`: correcto.

**Hecho:**
- **DynEnts:** 215 de modelo con la pose del mapa, sin física (`h15f_dynent.cpp`). Papeles y carpetas ya salen.
- **Relojes** con la hora real, como `_ambient.csc`.
- **Luz giratoria del portal:** gira; su FX va fijo.
- **Esquirlas de cristal:** luz del lightgrid.
- **`LockRect` vk** lee de vuelta el contenido (D3D9). `H7E_LMTEST` ya funciona.
- **Cubos:** `GetLevelCount`, `GetLevelDesc` y `GetCubeMapSurface` implementados. La API para los reflejos de la OLA 9 está documentada.

**Comprobado sin cambios:**
- El cielo del mapa es solo la caja que sella el BSP; no se ve desde dentro, ni en las referencias.
- La niebla CS10 es fiel al original y actúa a distancia.
- Bloom y película salen del vision set.
- El vision de Five no trae DOF ni viñeta.

**No hecho:**
- Pantallas de la caja: las lleva la OLA 9 (`h9_video.cpp`).
- Física de DynEnts: Nitrous sin portar.
- `LockRect` con lectura de vuelta de DXT/ASTC ya materializados.

**Rendimiento:** fps dentro del ruido; +1-3 % de draws.

## Resultados OLA 9 (sombras, reflejos y vídeo de pantallas), 2026-11-17

Todo se hizo en el Mac; nada en el Fold. Evidencia y comandos en `docs/evidencia/h9/LEEME.md`. El código va en archivos nuevos del harness2 (`h9_shadow.cpp`, `h9_reflect.cpp`, `h9_video.cpp`), con enganches pequeños en `world_h4.cpp`, `h7c_gfx.cpp`, `h5_game.cpp`, `h7e_light.cpp` y `h10_settings.cpp`.

**Sombras de focos.** Siguen la técnica del original en PC:
- Se eligen hasta `sm_maxLights` focos con `R_ShadowedSpotLightScore`, con historial y fundido.
- Se dibujan en un render target `SHADOWMAP_SPOT` de 512x2048 (4 casillas) con la técnica 2.
- En el pase principal se usan la técnica 14, la imagen de código 7 y la matriz de lookup.
- MojoShader no tiene samplers de comparación. Por eso cada `texldp` del sampler de sombra se reescribe en el bytecode como `texld` + `cmp`, con la misma media de 4 muestras.
- Proyectan sombra el mundo (`shadowGeom`), los smodels y los actores.
- Coste en el M1 con 4 focos: de +0,3 a +0,8 ms por frame y unos 6 MB de render target.
- Se ve en la sala de conferencias: sillas y mesa sobre la moqueta.

**Perfiles:**
- Escritorio: Bajo 0 focos, Medio 2, Alto 4.
- Android: Bajo 0, Medio 0, Alto 2, provisional hasta medirlo en el Fold.
- Fila SOMBRAS del menú (`sm_enable`): visible por defecto.
- `H9_SHADOW=n` tiene prioridad sobre el perfil.

**Reflejos.** Los modelos usan la sonda de su objeto, como el original:
- smodels: `reflectionProbeIndex`;
- entidades y viewmodel: `R_CalcReflectionProbeIndex`, portado (`r_dpvs.cpp` no está compilado).

En las vistas probadas no hay cambio visible y el coste es prácticamente nulo. Se desactiva con `H9_REFLECT=0` o con `h10_reflections 0`. No hay cubos en tiempo real.

**Pantallas.** El original no reproduce vídeo:
- La pared de la sala de guerra son imágenes fijas.
- El mapa no tiene ningún Bink.
- Los monitores de la caja cambian de modelo según `box_indicator`, siguiendo `zombie_pentagon.csc`: la secuencia por sitio de la caja, cada 3 s, con logo y fire sale. Eso se reproduce con las mismas tablas y tiempos.
- Se desactiva con `H9_SCREENS=0`. El sonido de las pantallas falta.

**Selftest 180 s** (`OSUF=n9`):

| Pasada | Resultado | Pico de RSS | Footprint |
|---|---|---|---|
| OLA 9 activa | PASA, ronda 3 | 699 MB | 1799 MB |
| OLA 9 apagada | PASA | 691 MB | 1789 MB |
| Binario de la 15F, misma sesión | PASA | 692 MB | 1784 MB |

La OLA 9 añade unos +10 MB. El footprint absoluto, más alto que esta mañana, se debe al estado del Mac: el binario de la 15F da lo mismo.

**Hallazgos:**
- vk: hay que restaurar el viewport antes de volver a `FRAME_BUFFER`. Si se hace después, el frame sale en blanco.
- `genstubs.py` convierte cualquier símbolo weak sin definir en un abort.
- El diagnóstico PROBEFILL de la 15B con `H9_REFLECT=0` cae en `PassTransitionForSample`. El fallo viene de antes de esta ola.

**Pendiente:**
- Medir en el Fold y ajustar Alto en Android (2 o 4 focos, casilla de 256).
- Comprobar visualmente la fila SOMBRAS del menú.
- Hacer que reciban sombra los modelos con `g_h4ModelLitTech`.
- Dejar de volver a deformar los actores en CPU para cada foco.
- Sonido de las pantallas.

## Resultados OLA 16 (Fold), 2026-11-17

La build completa (con la OLA 9) se probó en el Pixel Fold **cerrado**, en la pantalla exterior a 2092x1080 en horizontal. La interior queda sin probar. Detalle, cifras y capturas en `docs/evidencia/fold16/LEEME.md`.

**Funciona en el Fold:**
- arranque y carga (~2 s de carga del mapa);
- HUD original: puntos, munición al disparar, tiza de ronda, indicador de daño, GAME OVER y marcador;
- menús táctiles: pausa, ajustes, Graphics, cambio de FPS que pasa a PERSONALIZADO, desplazamiento hasta SHADOWS y FOV, Back;
- movimiento, disparo, cuchillo y recarga táctiles, con el piloto ajustado a la disposición 15E;
- sonido sin cortes: 299 de 299 tramos con señal en 5 min;
- limitador: 30 en pausa y 90 a mano;
- partida de 5 min sin errores ni guardas internas, en estado térmico 0 (batería 31-33 °C).

**Cifras:**
- Pico de VmRSS: Alto 1458 MB, el 97 % del tope de memguard. Medio 1224, Bajo 1163. En juego, 1230-1260.
- fps medio / mínimo:
  - Alto (2 focos): 22,7 / 20,2;
  - Medio: 23,1 / 21,3;
  - Bajo (límite 30): 27,1 / 16,9;
  - partida de 5 min en Alto: 24,1 / 18,8.
- El límite es la CPU: `H4_Frame` ≈ 22,5 ms, ~3850 draws.
- Las sombras de 2 focos cuestan unos 3,5 ms por frame (−7 % de fps), de ellos 1-2 ms en el pase de CPU. Se quedan en 2 focos en Alto. La casilla de 256 no se probó, porque la GPU no es el cuello de botella.

**Arreglado:**
- Reinicio en bucle por el giro de la exterior: el motor ya espera a la ventana horizontal (nativeapp `77a3d75`).
- `H15_MEMPROFILE` en Android (harness2 `5f1dca9`).
- Nueva propiedad `debug.bo1.env` (sin acceso a las guardas).
- Guiones:
  - `setprop` vacío;
  - locale de awk;
  - BO1ENV y capturas;
  - piloto 15E;
  - `deploy_data.sh` ya no pisa `players/*`.
- `mon_kill_fold.sh` sigue al pid tras un reinicio (h0/gles, fuera de git).
- Objeto viejo de miniaudio con ruta `/Users/`: ahora hay 0 rutas.

**Falla o queda pendiente:**
- La guarda de dumpsys RSS (1500) mata 7 de 16 arranques al cargar, porque dumpsys cuenta dos veces la memoria gráfica (1503-1833 MB con VmRSS de 1040-1400). Hace falta una decisión del usuario.
- El `players/config.cfg` del móvil quedó sobrescrito con el del Mac. Conviene borrarlo o elegir el perfil.
- En la pantalla exterior, las filas de los menús miden ≈38 dp, por debajo de 44 pt, y Back mide ≈22 dp.
- Las fracciones de `h10_fold_touch.sh` no valen para la exterior.
- Sin probar en el Fold: barricadas, cristales y rondas posteriores a la 1 (el piloto no llega), y la pantalla interior.
- Los fps están lejos de 60: hace falta bajar CPU (portales de smodels, draws).

## Resultados OLA 17 (batería), 2026-11-17

Indicador de batería del móvil en el HUD. Detalle y capturas en `docs/evidencia/fold16b/LEEME.md`.

**Hecho:**
- Icono relleno según el nivel, porcentaje y rayo al enchufar o cargar. En rojo por debajo del 15 %.
- Esquina superior izquierda, dentro de la zona segura (`H13_SafeInsets`, insets del sistema en tiempo de ejecución).
- Se dibuja con la lista 2D del renderer original (sin capa Android), encima del HUD y de la pausa/ajustes (`h13_batt.cpp`, llamado desde `H5F_Draw2D`).
- Dato: un hilo de la app Android lo lee cada 30 s (intent `ACTION_BATTERY_CHANGED`, con BatteryManager de reserva). Nada por frame.
- En el Mac no se dibuja nada salvo con `H13_BATT_SIM=pct,carga`. `H13_BATT=0` lo quita.
- Fila BATTERY INDICATOR (YES/NO) en SETTINGS > GAME, bajo SUBTITLES: dvar `h13_battery`, 1 por defecto, guardada en `players/config.cfg`.
- Arreglo de paso: el título GAME del panel derecho ya no baja al hueco de VOICE CHAT (`PatchRootMenu` solo mira la columna izquierda).

**Verificado:**
- Mac: capturas con la simulación (57 %, 12 % cargando en rojo, pausa, ajustes, 4:3). El toque en la fila guarda el valor. `selftest_mac.sh` PASA y el HUD no cambia.
- Fold (interior abierto, sesión del usuario): muestra el % real, 17 % y luego 16 %, igual que `dumpsys battery`.
- Sin probar en el Fold: el rayo con cargador, el rojo por debajo del 15 % y la exterior.

**Pendiente o aviso:**
- El usuario ve destellos blancos al acercarse a la mesa. No viene de esta ola. Su config del móvil tiene 4 focos de sombra (config del Mac de la OLA 16). Hay que aislarlo con `H9_SHADOW=0` y `H9_REFLECT=0`.
- La regla RSS de dumpsys de `mon_kill_fold.sh` volvió a matar un arranque en la carga (1828 MB).

## Resultados OLA M0 (infraestructura de mapas; Five completo, Kino con datos), 2026-11-17

Decisión del usuario: portar los 10 mapas fieles al original, uno tras otro. M0 deja la base común. Evidencia en `docs/evidencia/m0/`.

**Hecho:**
- **Catálogo** `native/h0/harness2/maps/<zona>.json` ×10 (en git, sin datos del juego). Se genera desde los manifiestos de vel.gg con `maps/bo1maps.py gen`. Contenido:
  - sha256 y tamaño de cada .ff y de cada fichero suelto;
  - para cada .iwd, los nombres y CRC32 del directorio central (los .iwd van recortados por mapa);
  - el vídeo de carga `video/<zona>_load.webm`.
  - Orden del menú original: Kino, Five, Ascension, Call of the Dead, Shangri-La, Moon, Nacht, Verrückt, Shi No Numa, Der Riese.
  - `bo1maps.py inc` escribe `maps/maps_catalog.inc`, la tabla que compila el motor (y toca `h18_maps.cpp` para recompilar).
- **Validador** `bo1maps.py check [--map Z] [--lang L] [--deep] [--json]`: lista por mapa y por idioma qué falta. Con `--deep` comprueba sha y CRC.
  - La base de Five (`native/gamedata`) tenía 5 faltas: `localization.txt`, `localized_English_iw04.iwd`, `playlists_sp.info`, `patch_mp.ff` y `en_patch_mp.ff`.
- **Descargador de desarrollo** `bo1maps.py fetch <zona> [--seed DIR] [--video] [--dry]`, que escribe en `native/gamedata_maps/<zona>/`:
  - antes de empezar, comprueba el espacio libre (necesario ×1,1 + 2 GB);
  - comparte en vez de duplicar: almacén por contenido `_obj/<sha>` y enlaces duros. `--seed` reaprovecha lo que ya hay en la base;
  - reanuda las descargas con Range y verifica el sha;
  - cliente con UA genérico y sin datos del usuario.
  - Bajados solo Five (lo que faltaba) y Kino completo (48 ficheros, 594 MB, más el vídeo). `_obj` ocupa unos 1,0 GB. No se ha bajado ningún otro mapa.
  - Ojo: la ruta sin sufijo de vel.gg sirve los bytes ORIGINALES (fallback); `.kop` es la versión Opus.
- **Motor** `harness2/h18_maps.cpp` (en todos los builds):
  - Resuelve el mapa al arrancar, por orden: `H5_MAP` o `P4_MAP` explícitos, después `players/bo1_map.txt` (lo escribe el menú; se lee siempre en Android y en el Mac solo con `P4_WINDOW` o `H18_MAPFILE=1`), y si no hay nada, Five por defecto.
  - Elige la carpeta del mapa (la de `BO1_MAPS` o `../gamedata_maps` si está completa; si no, la base) y fija `P3_GAMEDATA`.
  - `tex.pkg` y `h6a/` son por mapa. Los ajustes (`players/config.cfg`) son siempre los de la base.
  - Quitados los `zombie_pentagon` fijos: `main2.cpp` (fallback y arranque), `h5_game.cpp:288` y `android_main.cpp` (`P4_MAP`/`H5_MAP` pasan a "auto" y se añade `BO1_MAPS=<ext>/maps`).
- **Selector en el menú original**:
  - Nueva fila MAPS en la pausa de zombies, en el sitio de QUIT (QUIT baja una fila). Se ve cuando se ve RESTART LEVEL.
  - Abre el menú `h18_maps` (SELECT MAP), clonado de `pausedmenu` con sus mismas barras, resaltado, fuente y sonidos. Tiene una fila por mapa:
    - el mapa actual lleva "(CURRENT)";
    - los mapas sin datos salen en gris (como SETTINGS deshabilitado) con "- N FILES MISSING";
    - al final, BACK.
  - Los nombres se pasan de UTF-8 a Latin-1 para que Verrückt se vea bien.
  - Entra en la capa táctil (`TouchCollect`, filas de 44 pt o más dentro de la zona segura). El mando navega con arriba, abajo, A y B, y ESC vuelve a la pausa.
  - Al elegir un mapa, `h18_map <zona>` escribe `bo1_map.txt` y reinicia la app (Android, `g_h10RestartApp`) o relanza el binario con execv (Mac).
- **Pipeline por mapa** `maps/map_pipeline.sh check|pak|texpkg|all <zona>`:
  - `pak` lanza `h6a_pak.sh build <zona>` con `P3_GAMEDATA=<carpeta del mapa>` y deja el resultado en `<carpeta>/h6a/wma_adpcm.pak`;
  - `texpkg` graba los niveles DXT (`V9_TEXREC`) con una partida corta y pasa `texcache_build`, que deja `<carpeta>/tex.pkg`.
- **Vídeo de carga**: diseño y gancho, sin reproductor todavía.
  - `H18_PlayLoadVideo()` se llama al arrancar, antes de cargar las zonas, desde el puntero `g_h18PlayVideo` que rellenará cada plataforma:
    - Android: AMediaExtractor + AMediaCodec, que traen VP9 y Opus del sistema;
    - Mac: demuxer WebM propio + VideoToolbox VP9 + AudioToolbox Opus.
  - Si falta el fichero o falla, se sigue sin error. Con `H18_NOVIDEO=1` se omite.

**Verificado (Mac):**
- `selftest_mac.sh` con el binario m0 (Five por defecto, desde la base) PASA: rc 0, 0 errores nuevos, ronda 3, 4 capturas (`selftest_five.txt`).
- El selector se ve y responde a ratón, mando y ESC (`selector_*.jpg`). Al tocar KINO, el proceso se relanza en Kino desde `bo1_map.txt` (`relanzar_mac.txt`, `relanzar_kino_tras_menu.jpg`).
- **Kino carga y se juega en el Mac**: servidor, GSC, render, HUD, M1911, ronda 1 y zombis saliendo a los 15 s. Corre 20 s sin señal ni assert y con 0 errores de script (`kino_carga.txt`, `kino_*.jpg`).
- `check --deep`: Five y Kino en `gamedata_maps` COMPLETOS, con vídeo (`check_*.txt`). La descarga reanuda con Range (`descarga_reanudar.txt`).
- El APK compila con el selector (`OSUF=m0 APK_OUT=<scratch>`): 4,7 MB, sin datos del juego y sin rutas `/Users/` en `libmain.so`. No se ha instalado: no se ha usado el Fold.
- Visto una sola vez: `[ASSERT] glass_shard.cpp:525 numVerts > 2` (cristal, `H12_GlassGenerateVerts`) en una partida de 20 s sin guion. No se repite en 2 ejecuciones con OLA 17 ni en 2 con m0. M0 no toca el cristal, así que queda como intermitente.

**Riesgos de Kino para M1:**
- Un triángulo gris enorme en pantalla (geometría o skinning rotos, o un sistema de cliente de Five aplicado a Kino).
- Faltan `shock/electrocution.shock` y `zombie_death.shock`.
- Alias de sonido no válidos: `fly_gear_zombie`, `fly_step_zombie_*`, `zmb_vocals_zombie_ambience`, `evt_pad_cooldown`, `evt_beam_fx` (`[ERROR] errors when building fast file`).
- Falta `wma_adpcm.pak` de Kino (`map_pipeline.sh pak zombie_theater`).
- Hay código cliente pensado para Five que hay que revisar por mapa:
  - `h5_audio_cl` (portales, pantallas, ascensores);
  - `h9_video` (pantallas);
  - `h8_doors`, `h12_barrier`;
  - las vision sets de `h7e`.
- 19 builtins siguen sin portar (por ahora no se llaman).
- `common_zombie.ff` existe en dos versiones según el grupo de mapas.

**Pendiente:**
- Reproductor de vídeo real (Android/Mac).
- `tex.pkg` y `.pak` de Kino.
- Deploy por mapa al Fold: `deploy_data.sh` solo copia `game/`. Faltan `<ext>/maps/<zona>` y su `tex.pkg`, y en /sdcard no hay enlaces duros, así que los ficheros comunes se duplican. Requiere el Fold, no tocado en esta ola.
- Probar el selector y el reinicio en Android.

## Resultados OLA 18 (guardas de memoria, escalones de 2/2,5/3 GB, config.cfg, destellos, selector y Kino en el Fold), 2026-11-18

Evidencia (capturas, CSV, copia del config.cfg original): `docs/evidencia/fold18/LEEME.md`.

**Guardas, siempre activas:**
- `memguard.cpp` mide VmRSS:
  - techo duro 3072 MB;
  - objetivo 2048 MB;
  - MemAvailable < 1500 MB → PRESION;
  - MemAvailable < 1000 MB durante 2 s, o < 500 MB en una muestra → aborta.
- PRESION (`g_mgPressure`, que vk lee con referencia débil):
  - recorta `tex.pkg` en cada frame;
  - quita el mip mayor a las texturas nuevas;
  - `M_PURGE`.
- Las variables de entorno solo aprietan los topes.
- `android_main.cpp`:
  - `V9_MAX_MB` 640 → 1024, `MG_RSS_MAX_MB` 1500 → 3072;
  - `debug.bo1.env` solo baja las claves de guarda;
  - nuevo `debug.bo1.env2`, porque PROP_VALUE_MAX es de 92 caracteres.
- vk (fuera de git, copias `*.bak_o18`): degradación por presupuesto. Al 80 % las texturas nuevas pierden 1 mip y al 92 %, 2; el tope aborta solo al 100 %.
- `mon_kill_fold.sh` (fuera de git, copia `.bak_o18`):
  - mide VmRSS, con el techo en 3072 MB;
  - mata con avail < 800 MB en 3 muestras o < 500 MB en una;
  - sigue al pid nuevo tras un reinicio;
  - la TOTAL RSS de dumpsys solo se registra.

**Escalones** (5 min pilotados en Five):

| Escalón | VmRSS pico | MemAvailable mín | fps media / mín |
|---|---|---|---|
| T1 2 GB (interior, maxTex 512) | 1447 MB | 4331 MB | 21,8 / 12,9 |
| T2 2,5 GB (exterior, maxTex 1024) | 1266 MB | 4579 MB | 25,2 / 21,1 |
| T3 3 GB (exterior, maxTex 2048) | 1267 MB | 4668 MB | 26,2 / 20,7 |

- Sin cierres de la app ni del sistema, y PRESION nunca se encendió.
- El frame_max sube a 134-137 ms en la exterior (picos sueltos, no tirones nuevos repetidos).
- Los fps no dependen del techo de memoria: el juego va limitado por la CPU (~25 ms/frame).
- El perfil **Alto de Android** pasa de maxTex 512 a 2048. Coste: +20 MB de texturas y +30 MB de VmRSS. Five casi no tiene niveles > 512 en `tex.pkg`.

**config.cfg:**
- La copia del original está en la evidencia; tenía FOV 80 puesto por el usuario.
- Se vació en el móvil: el shell no puede borrarlo.
- `h10_settings` trata un fichero sin `seta` como inexistente. Se regeneró con Alto: calidad 2, maxTex 2048, 2 luces, 60 fps, FOV 65.
- `deploy_data.sh` nunca copia `players/*`. Opción nueva `--map ZONA`.

**Destellos junto a la mesa:**
- No se reproducen en la exterior (2 y 4 luces), con 0 saltos blancos en los vídeos.
- Falta probarlo en la interior con la config del usuario.

**Selector de mapas** (APK combinado M0 + OLA 17 + OLA 18):
- Va: MAPS → SELECT MAP. Los mapas sin datos salen en gris y no se lanzan. Back vuelve. La lista se desplaza.
- Al elegir Kino, la app se reinicia limpia, con un solo pid.
- Las filas miden 42,7 dp, algo por debajo de 44 pt.

**Kino** (datos con `--map`, 629 MB):
- Sin `tex.pkg` abortaba por el tope Vulkan: 880 MB de RGBA8.
- Con la degradación, carga y se juega:
  - VmRSS pico 1813 MB, MemAvailable mín 3972 MB;
  - fps 25,3 de media;
  - tirones en la carga de hasta 1,8 s.
- Hubo 1 reinicio limpio a los ~87 s, sin causa aislada; se queda para M1.

**Commits locales:**
- harness2 `37458d5`, `196a49c`;
- nativeapp `71f07e7`.

## Resultados OLA M1 (Kino der Toten jugable y fiel en el Mac), 2026-11-18

Todo esto se probó solo en el Mac; no se tocó el Fold ni adb. Evidencias en `docs/evidencia/m1/` (17 jpg + LEEME.md).

**Corregido:**
- **Triángulo gris.** Los materiales honorguard de los zombis no están en los datos del usuario. Se sustituyen en `world_h4` (H4_FixModelMaterial), y el dibujo con skin salta los techset '2d'.
- **ASSERT en R_TextWidth(NULL).** CG_DrawCursorhint con HINT_NOICON sin cadena (pad del teletransportador recién enlazado). Corregido en zdec, cg_newDraw_mp.
- **Ganchos de comandos de servidor.** h5_audio_cl pisaba a h7e/h13, y h7e se reinstalaba cada frame. Ahora cada uno se instala una vez y encadena con el anterior: audio → h7e → h13.

**Errores de carga, alias y shock:**
- Con el pak propio de Kino no hay errores de alias (xWMA 644 del pak).
- `shock/electrocution.shock` y `zombie_death.shock` no están en ningún ff ni iwd del usuario. El motor recurre a `shock/default.shock`, igual que en Five, y ya figuran como conocidos.
- Avisos conocidos nuevos:
  - el aviso de facción de MG42, que es diagnóstico del motor y el campo se envía igual;
  - devgui_zombie_theater.cfg.

**Servidor GSC original (sin tocar) en Kino.** Verificado con el devgui original (`H5_DEV=1`) y uso real:
- dinero;
- palanca de energía (ZPO);
- Juggernog 2500 (salud 250) y Quick Revive 500, con jingles y voces;
- PaP 5000, que da m1911_upgraded_zm «Mustang & Sally»;
- trampa del vestíbulo, 1000 («The trap is active», e11);
- ronda de perros (dog_start, un perro vivo, dog_stop);
- teletransportador: enlace del pad, viaje a la sala de proyección y vuelta (en Kino es gratis);
- proyector (sip) y luces tl*;
- puertas: open_sesame abre 12/12 con giro y deslizamiento de brushmodels;
- barricadas: 22 ventanas; los zombis rompen tablones (14 zmb_break_boards en 3 min).

**Cliente reproducido desde los .csc (sin VM de CSC), en h7e/h7c:**
- Niebla de Kino: CS10 es «0» y la niebla viene de setVolFog del script, con level_fog_init más dog_start/dog_stop en transición de 7 s.
- Energía: las lámparas pasan a _on_nonflkr, cagelight a cagelight_on y entran los mixers ZPO/pl1/tl*/sip/ft1.
- Tablero de la caja: 81 cagelights, en estados apagado, parpadeo y verde con FX lightboard_green.
- FX de trampas: e1–e4 eléctricas y f1 de fuego, 27 puntos.
- Proyector (beam, screen y bobinas ps1–ps3) y relojes del PaP girando al revés tras pack_clock_start.
- Fundido black_box y 7 efectos al volver del teletransporte (fov, bw, red, flashy, flare).
- Sonidos de cliente del teletransportador: warmup, cooldown, 2d fnt/rear y beam.
- El código específico de Five en h5_audio_cl/h9_video/h8_doors/h12_barrier/h7e queda detrás de mapname (Kino entra por la rama s_kino).

**selftest_mac.sh.** `MAP=zombie_theater` elige el mapa (sin MAP se comporta como antes):
- Kino: PASA, 0 errores nuevos, ronda 2–3, 4–5 capturas.
- Five: PASA, 0 errores nuevos, ronda 3.

**Rendimiento y memoria en el Mac:** 180 s de juego = 10 800 frames a 60 Hz de render, servidor a 20 Hz.

| | reloj | ms/frame medio | pico RSS | footprint/anon | sombras | floatz | HUD |
|---|---|---|---|---|---|---|---|
| Kino | 92–98 s | ≈8,5–9 | 743–745 MB | 1704 MB | 0,76 ms | 0,42 ms | 0,08 ms |
| Five | 108 s | ≈10 | 704 MB | 1678 MB | 0,79 ms | 0,31 ms | 0,09 ms |

Kino pide unos 40 MB más de RSS que Five y su rendimiento es equivalente.

**Faltan en los datos del usuario (assets por defecto, `[DB] asset por defecto`):**
- los materiales honorguard;
- richtofen_body*;
- mtl_zombie_teleporter_2;
- zombie_logo;
- `wc/decal_flag_nazi_theater` (faltan los estandartes del vestíbulo respecto a la referencia);
- imágenes de theater_door_main;
- los xmodels zombie_theater_lobby_door_tearin(_white);
- 165 xanims crew_* (de vehículos, benignos);
- el csv de configStrings.

**Pendiente:**
- La caja misteriosa no se ha abierto en prueba: la ubicación inicial es aleatoria y devgui `chest` no la movió.
- Reparación de barricadas por el jugador.
- Textura del anillo del teletransportador (punteado azul).
- extracam y visiones de la eeroom.
- Probar Kino en el Fold (M1 fue solo Mac).

**Riesgos para Nacht:**
- Diferencias de versión de common_zombie (el DLC trae su propio common_zombie de 79 MB).
- Assets ausentes en los datos.
- Código de cliente por mapa: cada mapa necesita su rama .csc (niebla, luces, FX), como Five y Kino.

**Commits locales (sin push):**
- harness2 `6d05c42`;
- zdec `d670c4a`.

## Resultados OLA M2 (cliente de cada mapa en su fichero), 2026-11-18

Es un refactor sin cambios de comportamiento, para que se puedan añadir 8 mapas en paralelo sin chocar en los mismos ficheros. Solo se probó en el Mac. Evidencias en `docs/evidencia/m2/` (5 jpg + LEEME.md). Commit local harness2 `5bf2e8a`.

**Estructura nueva:**
- `h19_mapcl.h` define el struct `H19MapCl` con los ganchos de cada mapa:
  - gráficos: init, levelNotify, sysState, frame, clockHand, screensFrame, levelEffect;
  - sonido: audioStart, audioNotify, audioSys, audioFrame, audioStatus;
  - servidor: doorEnt.
  
  También declara los ayudantes comunes: FX, modelos de cliente, mezcladores, `H19_Rand01`, entidades del mapa y entidades falsas de sonido.
- `h19_mapcl.cpp` tiene la tabla `kTable` con los 10 mapas del catálogo. `H19_Map()` elige la entrada por `mapname`. `H19_MAPCL=0` apaga todos los clientes de mapa, y la variable de cada entrada (`H19_FIVE`, `H19_KINO`…) apaga el suyo.
- `maps/h19_<zona>.cpp`:
  - Five lleva lo que antes estaba en h7e (ZPO/TLO/vis1–4, test_spin_fx), h9_video (pantallas de la caja) y h5_audio_cl (ascensores, minigun, portales, sonido de pantallas);
  - Kino lleva todo lo de M1 que estaba en h7e y h5_audio_cl;
  - los otros 8 son plantillas con los ganchos a nullptr.
- `build.sh` compila `maps/h19_*.cpp` con un comodín. Añadir un mapa = un fichero; si el mapa no está en el catálogo, además una línea en `kTable`. Guía: `docs/NUEVO_MAPA.md`.
- Los comunes solo llaman a la tabla:
  - h7e_light.cpp: `_lights.csc` (mezcladores, flicker, giro), relojes de `_ambient.csc` y modelos de cliente;
  - h5_audio_cl.cpp: last stand de `_load.csc`, ambiente y música;
  - h9_video.cpp: solo el punto de llamada H9V_Frame;
  - h8_doors.cpp: gancho doorEnt.
- Los mapas no instalan su propio gancho de comandos de servidor. La cadena audio → h7e → h13 sigue igual que en M1, y los '9' llegan ya decodificados a sysState, levelNotify, audioSys y audioNotify.

**Cuidados para no cambiar el comportamiento:**
- Kino usa la misma secuencia aleatoria que el flicker (`H19_Rand01`).
- El reloj del PaP entra por clockHand en el mismo sitio del bucle.
- El orden de los mezcladores no cambia. Si `levelNotify` devuelve true, el genérico no se ejecuta.
- No se ha borrado ni renombrado ningún .cpp, para que las carpetas out_* de otras olas no enlacen un .o duplicado; h9_video.cpp se queda como fichero de llamada.

**selftest_mac.sh** (OSUF=m2; la línea base es el binario M1 en la misma sesión):

| | resultado | reloj | ms/frame | pico RSS |
|---|---|---|---|---|
| Kino M1 / M2 | PASA / PASA | 96 / 88 s | 8,9 / 8,1 | 744 / 747 MB |
| Five M1 / M2 | PASA / PASA | 104 / 102 s | 9,6 / 9,4 | 704 / 704 MB |

- Mismos stubs que M1.
- La captura de Kino a los 5,7 s es idéntica byte a byte.
- Los eventos de cliente coinciden. Las únicas diferencias son las esperadas: Kino ya no imprime los restos de Five en el log `[H6A]`, y lo demás es azar de la partida.
- Prueba dirigida (energía real, H7E_NOTIFY, H6A_SYSTEST): M1 y M2 hacen la misma secuencia de acciones de cliente.

**Hallazgo:** en Kino, pulsar la energía a los 5 s (`H7E_POWER=5000`) hace caer al servidor GSC a los 23–32 s, también con el binario M1. Unas veces cae en FS_FOpenTextFileWrite (un stub) desde XAnimAllocInfoWithParent y otras en SIGSEGV dentro de DynEntSv_GetClosestEntities, desde RadiusDamage. No tiene que ver con el cliente.

**Pendiente:** la caída anterior. El resto de pendientes de M1 sigue igual.

## Resultados OLA M4 (Der Riese, zombie_cod5_factory), 2026-11-18

Der Riese es jugable en el Mac con el GSC original sin tocar y su cliente hecho a mano en `harness2/maps/h19_zombie_cod5_factory.cpp`. Evidencia en `docs/evidencia/m4/LEEME.md`.

**Datos.** `bo1maps.py fetch --video` bajó 504 MB. `map_pipeline.sh check` da COMPLETO. El `pak` tiene 2292 sonidos (79,8 MB). Falta `tex.pkg`, que solo hace falta para el Fold.

**Cliente.** Reproduce los `.csc` del mapa:
- *Niebla de cliente.* `level_fog_init`, más `dog_start`/`dog_stop` en 7 s (setVolFog). CS10 vale "0" en este mapa.
- *Corriente* (`ZPO`/`pl1`):
  - 32 `light_electric` con su color × intensidad;
  - cambio de modelos de lámpara (indlight, milit_lamp, tinhat);
  - los 12 `sm_light_tp_*` en rojo con glow.
- *Teletransportadores:*
  - `pw<N>`: chispa por los cables de 18, 31 y 22 tramos, con sonido que sigue la chispa; luego `t<N>1`, que pone el mapa en verde;
  - `TRf`/`TRs`: el receptor parpadea y pasa a rojo; con `pap1` se pone verde;
  - `scd<N>`: postes `zombie_elec_pole_terminal` cada 2–6 s;
  - `black_box_start/end` y efectos posteriores `tae`, con la lógica de Kino.
- *Trampas:* `<nombre>_trap` lanza los FX `fx_zombie_electric_trap` y `<lado>off` los apaga.
- *Sonido:*
  - generadores, disyuntores, `dyn_light` y `switch_progress`;
  - megafonía en 16 altavoces: inicio, corriente, cuenta atrás de 30 s, enlace, trampas y fin de teletransporte, con la misma guarda `pa_is_speaking`;
  - `power_loop`, warmup/cooldown, `t2d`, `homepad_power_loop`, `break_arc` y `linkall_2d`.
- *No reproducido:* el flytrap (`ag1`, necesita mover modelos de cliente), zombify y la radio.

**Prueba dirigida** (`H5_DEV=1` y `H5_TIMED` con `SCRIPT=0`). En una sola partida se ve:
- corriente con la palanca real;
- enlace de los 3 pads con el núcleo (`pac/TRf/scd/TRs/pw/tp/tpw/black_box_end/tpc`);
- `pap1`;
- teletransporte de pago (`t2d`, `black_box_start`, `black_box_end`, `tae`, `tpc0`);
- compra de PaP (m1911 → Mustang & Sally);
- trampa del puente (`bridge_trap` y `bridgeoff`);
- la caja, que da un arma.

**Perros: SÍ y funcionan.** Ronda de perros completa:
- `dog_start` → 6 perros (2 a la vez) con sus sonidos de aparición, mordisco y muerte → `dog_stop` → ronda siguiente;
- la niebla de los perros entra y sale.

El devgui `dog_round` no hace nada en Der Riese, igual que en el original: `enable_dog_rounds()` corre antes de que `_zombiemode_ai_dogs::init` ponga `dog_rounds_enabled = false`. Para probar se usa `dog_round_skip`.

**Motor (zdec).** Encontré un aborto con fuego intenso en todos los mapas: assert en `FX_PointGroupToHandle`/`FromHandle`.
- *Causa:* en LP64 `FxPointGroupPool` mide 72 bytes, no 68, porque es una unión con un puntero. El límite `0x19800` se quedó con el tamaño de 32 bits.
- *Arreglo:* el límite sale de `sizeof(marksSystem->pointGroups)`.
- *Comprobado:* el piloto con munición infinita y una ronda de perros completa ya no cae.

**Selftest** (180 s, OSUF=m4):

| Mapa | Resultado | Reloj | ms/frame | RSS |
|---|---|---|---|---|
| Der Riese | PASA | 93 s | 8,6 | 706 MB |
| Five | PASA | 107 s | 9,9 | 707 MB |
| Kino | PASA | 94 s | 8,7 | 746 MB |

`selftest_conocidos.txt` recibe 2 líneas de los datos de Der Riese: el ff se construye con errores y falta el techset `l_sm_b0c0_b1c1n1s1`.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| xmodel `zombie_teleporter_mainframe_base` | modelo por defecto |
| techset `l_sm_b0c0_b1c1n1s1` | material sustituto en world_h4 |
| xanims `crew_*`, `int_meatshield_*`, `int_contextual_melee_*` | anim por defecto, no se usan en zombies |
| `zombie_death.shock` | default.shock |

**Dependencia.** Der Riese necesita `R_SetTerrainScorchTextures` en `world_h4.cpp` (cambio de la OLA M3, sin commit al cerrar M4). Sin él, la carga cae con ERR_DROP «Code texture 29 'terrainScorchTexture0' isn't valid».

**Pendiente:**
- `tex.pkg` del mapa y prueba en el Fold;
- flytrap y easter eggs de cliente;
- poses de prueba de las trampas warehouse y wuen;
- ver la caja moverse (osito al azar).

## Resultados OLA M3 (Nacht der Untoten, zombie_cod5_prototype), 2026-11-18

Nacht es jugable en el Mac con el GSC original sin tocar y su cliente hecho a mano en `harness2/maps/h19_zombie_cod5_prototype.cpp`. Evidencia en `docs/evidencia/m3/LEEME.md`.

**Datos.** `bo1maps.py fetch zombie_cod5_prototype --seed <kino> --video` bajó 530 MB (53 ficheros). `check --deep` da COMPLETO. El `pak` tiene 1967 sonidos (67,3 MB). `texpkg` no genera `tex.pkg`: `V9_TEXREC` no graba nada en el Mac. Le pasa igual a Kino y a Der Riese, y queda pendiente para el Fold.

**Render (común, `world_h4.cpp`).** Nacht cargaba con ERR_DROP y luego sin suelo. Cuatro arreglos, todos copiados del original:
- `R_SetTerrainScorchTextures` en los lotes iluminados del mundo y de los brushmodels, como `R_TessTrianglesList` y `R_TessBModel`. Sin él da «Code texture 29 'terrainScorchTexture0'». Der Riese también lo necesita (M4).
- `codeImages[FLOATZ]` desde el RT del prepase floatz (blanco si no hay prepase). Sin él da «Code texture 19», en el agua `wc/zombie_water_new`.
- Fase `LIT_PHASE_POST_RESOLVE`. Los lotes con `MTL_TECHFLAG_NEEDS_RESOLVED_POST_SUN` (el agua):
  - quedan fuera de la fase principal y del prepase;
  - se hace `R_Resolve` a `RESOLVED_POST_SUN`;
  - después se dibujan.

  Sin el RT (postfx apagado), esos lotes se omiten.
- `R_VertexStream2_Init(vertexStream2DataSize)`: tercer flujo de vértices del mundo (150620 bytes). Sin él v9 omitía el suelo y las paredes por capas («stream 2 sin buffer»).

Five y Kino no tienen esos materiales y su selftest no cambia.

**Cliente** (reproduce los `.csc`):
- *Visión.* `createart` hace `VisionSetNaked("zombie_prototype", 0)`. El servidor la escribe en el CS 1550 como cadena info, sin comillas. Se lee por frame y se aplica con `H7_VisionSetNaked`. Antes no había visión: el postfx y el agua quedaban apagados.
- *createfx.* Los 112 `oneshotfx` se leen del rawfile `clientscripts/createfx/zombie_cod5_prototype_fx.csc`, y `level._effect` sale de `zombie_cod5_prototype_fx.csc`. Se lanzan con inicio en `delay*1000` (playFx de 6 parámetros); `-15` significa que ya llevaban 15 s. Se espera a que corra el reloj de FX: antes, `FX_SpawnEffect` cae. Resultado: 112 de 112 lanzados.
- *zombify.* Grano en el jugador cada 0,1 s (`sysState`).
- *Sonido:*
  - `amb_spooky_2d`: 5–8 s, a 300–2000 u alrededor del jugador, y espera a que acabe;
  - `fire_med` en (164.8, -63.5, 127.1);
  - radio KZMB: flanco de la clientflag 14 del scriptmover → «static», fundido de 1 s o 0,5 s, y luego canción siguiente (`wtf`, `abra_macabre`…); `ktr` la para y `rrd` la reanuda;
  - las salas, la reverb y la música ya las llevaba `h5_audio_cl`.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`, una partida): 4 compras.
- Kar98k de pared (200).
- Caja fija (950): da `hs10_zm`.
- Puerta (1000).
- Escombros de la escalera (1000), con su polvo.
- Radio: al dispararle, cambia de canción.
- 12 ventanas con tablones (`exterior_goal`).

Nacht no tiene corriente, ventajas, Pack-a-Punch ni trampas: `level.has_pack_a_punch = false` y no hay interruptor.

**Perros: NO.** El GSC no llama a `enable_dog_rounds` y no hay `zombie_dog_spawner`. El devgui `dog_round` vuelve sin hacer nada, como en el original.

**Selftest** (180 s, OSUF=m3):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Nacht | PASA | 54 s | 5,0 | 585 MB |
| Five | PASA | 107 s | 9,9 | 706 MB |
| Kino | PASA | 96 s | 8,9 | 748 MB |

`selftest_conocidos.txt` recibe 2 líneas de los datos de Nacht: el ff se construyó con errores y `dest_opel_blitz` trae physPreset sin collmap.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| xanims `crew_*`, `int/ai_contextual_melee_*`, `*_meatshield_*`, `ai_zombie_tesla/freeze_death` (191) | anim por defecto; no se usan en Nacht |
| stringtable `configStrings_pc_zombie_cod5_prototype_tdm.csv` | tabla por defecto (solo MP) |
| materiales `$levelbriefing`, `menu_mp_lobby_new`, `$ps3_*`, `*_donotremove` | material por defecto; no se dibujan en zombies |
| `shock/zombie_death.shock` | default.shock |

**Hueco común** (no es de M3). Los `script_model` del SERVIDOR no se dibujan: la caja y su arma flotante, la radio, y en Kino la mesa del PaP. El harness dibuja actores, brushmodels y `script_model` de cliente, pero no las XModel de entidades de servidor. La lógica funciona y se ven los avisos.

**Pendiente:**
- dibujar los `script_model` de servidor (común a todos los mapas);
- `tex.pkg` y prueba en el Fold;
- huevo de la canción (`evt_egg_killme`; lo lleva el GSC, sin probar);
- `ktr`/`rrd` de la radio, sin probar en partida;
- ver el agua en captura: su camino de post-resolve se activa desde el frame 2, pero no está cotejado a ojo.

## Resultados OLA M5 (Shi No Numa, zombie_cod5_sumpf), 2026-11-18

Shi No Numa es jugable en el Mac con el GSC original sin tocar y su cliente hecho a mano en `harness2/maps/h19_zombie_cod5_sumpf.cpp`. Evidencia en `docs/evidencia/m5/LEEME.md`.

**Datos.**
- `bo1maps.py fetch` va a la raíz por defecto `native/gamedata_maps/zombie_cod5_sumpf`, fuera de git. En el disco exFAT externo falla al deduplicar: exFAT no tiene enlaces duros (`os.link`, Errno 45).
- `map_pipeline.sh check` da COMPLETO y vídeo OK, y el `pak` se generó.
- Falta `tex.pkg`, que solo hace falta para el Fold.

**Arreglo común (`h5_light.cpp`).** `Byte4PackRgba`, con el mismo cálculo que `cg_scr_main.cpp` (TU de CSC sin compilar). La usa `SP_light` en las luces primarias de script (spawnflags 0x10) de Shi No Numa. Sin ella, el stub abortaba al cargar.

**Cliente** (reproduce los `.csc`; sin ganchos nuevos, `h19_mapcl.h` intacto):
- *Visión.* `zombie_sumpf` desde el CS 1550, como en M3. `vision/zombie_cod5_sumpf.vision` no está en los datos.
- *Niebla de cliente* (setVolFog): `level_fog_init`, más `dog_start` y `dog_stop` en 7 s, con los valores del `.csc`.
- *createfx.* 303 `oneshotfx` y 6 `loopfx`, leídos del rawfile; los bucles se rearman con `FX_IsEffectDone`. Resultado: 309 de 309 lanzados. Hay 42 `level._effect`.
- *Trampas eléctricas* (4). `<zona>_tgt` lanza `fx_zombie_electric_trap` en los structs `<zona>_elec_light` (20 puntos), y `<zona>_elec_lightoff` los apaga.
- *Sonido:*
  - paquetes de `_ambientpackage.csc` (zombies, shack, wood_shack, perks_hut, perks_hut_semi_open, hut_downstairs) con disparadores `ambient_package`, prioridad y elementos `amb_spooky_2d`/`wood_creak` (pool de 5);
  - `meteor_loop`;
  - radio KZMB por la clientflag 14 (`ktr`/`rrd`).
- *No reproducido:* zombify, `swamp_german_safe` y pasos. `zapper_switch_fx` y `start_lights` no se llaman desde `main`.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`, `SCRIPT=0`):
- `open_sesame` abre las 4 chozas y el sorteo de ventajas (`rando_perk`/`perk_lottery`) coloca las máquinas.
- Compras reales:
  - Juggernog (−2500, salud 250);
  - Double Tap (−2000), con la botella;
  - trampa eléctrica NO (−1000): 5 FX, y se apaga a los 25 s;
  - tronco (−750): `switch`, motores y cuchillas, «The trap is active.»;
  - caja `start_chest` (−950): dio la RPK y la CZ75.
- Radio: un `damage` pone la canción `wtf`.

Shi No Numa no tiene corriente ni Pack-a-Punch, y tampoco ronda de monos.

**Perros: SÍ y funcionan.** Pasada con el piloto y `dog_round_skip`:
- `dog_start` (111,4 s) → perros muertos → `dog_stop` (150,8 s) → «Max Ammo!» → ronda 6 normal;
- la niebla de perros entra y sale.

**Selftest** (180 s, OSUF=m5, mismo binario):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Shi No Numa | PASA, 0 errores nuevos | 109 s | 10,1 | 698 MB |
| Five | PASA, 0 errores nuevos | 96 s | 8,9 | 706 MB |
| Kino | PASA, 0 errores nuevos | 96 s | 8,9 | 747 MB |

`selftest_conocidos.txt` no cambia: Shi No Numa no da errores nuevos.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| `vision/zombie_cod5_sumpf.vision` | se usa la visión del servidor (CS 1550) |
| xanims `crew_*`, `uaz_*`, `int_meatshield_*`, `int_contextual_melee_*` (191) | anim por defecto; no se usan en zombies |
| stringtable `configStrings_pc_zombie_cod5_sumpf_tdm.csv` y materiales `$levelbriefing`, `$ps3_*`, `*_donotremove` | por defecto; solo MP o no se dibujan |
| `shock/zombie_death.shock` | default.shock |

Los `script_model` de servidor (máquinas, caja, radio) siguen sin dibujarse. Es el hueco común que ya se vio en M3.

**Pendiente:**
- tirolina (no hay pose válida para `zip_lever_trigger`);
- caja que se mueve;
- huevos del meteorito, el libro y el váter (los lleva el GSC; sin probar);
- `tex.pkg` y prueba en el Fold.

## Resultados OLA M6 (Verrückt, zombie_cod5_asylum), 2026-11-18

Verrückt es jugable en el Mac con el GSC original sin tocar y su cliente hecho a mano en `harness2/maps/h19_zombie_cod5_asylum.cpp`. Evidencia en `docs/evidencia/m6/LEEME.md`.

**Datos.**
- En vel.gg el slug es `verruckt` (el catálogo `maps/zombie_cod5_asylum.json` lo resuelve). `fetch` (con vídeo) fue a la raíz interna `native/gamedata_maps/zombie_cod5_asylum`, fuera de git: 427 MB nuevos con dedup. No se usó `BO1_MAPS` externo (exFAT sin enlaces duros, ver M5).
- `map_pipeline.sh check`: COMPLETO y vídeo OK. `pak`: 2097 sonidos, 73,4 MB, 0 corruptos, 7 avisos. `texpkg` no se ejecutó (V9_TEXREC no graba en Mac); falta `tex.pkg`, solo para el Fold.

**Común mínimo (`h7e_light.cpp`, 1 hunk).** El `'@ <id>'` de `ActivateClientExploder`/`DeactivateClientExploder` (CG_SP_ClientExploderCommand) llega al mapa como `sysState("@exploder", "<id>")` (id negativo = quitar; id = orden de primera aparición del número de exploder, desde 1). Los mapas que no lo esperan devuelven `false`. `h19_mapcl.h` intacto. Documentado en `docs/NUEVO_MAPA.md`.

**Cliente** (reproduce los `.csc`):
- *Visión* `zombie_asylum` desde el CS 1550 (como M3); la niebla del CS 10 la llevan los comunes.
- *createfx*: 68 `level._effect`, 204 `oneshotfx` y 18 FX del exploder 101, leídos del rawfile. El exploder entra a los +6,35 s de la corriente, como en el GSC.
- *Trampas eléctricas*: `auto246` (norte, 6 puntos) y `auto242` (sur, 7 puntos) con `zapper_wall`/`zapper_fx` 30 s y la cadena de chispas por `trap_wire_sparks_<lado>`; `<lado>off` las apaga.
- *Corriente* (`ZPO`): chispas por los cables de ventajas y puerta (5 cadenas, 187 puntos). `start_lights`: circuito, `light_sound` en `electrical_surge`/`light_ceiling`, bucles de zumbido, `zmb_turn_on`, `player_ambience` y la risa.
- *Sonido*: paquetes `zombies`, `bathroom` (gotas) y `outside` con sus 3 disparadores; chispas del generador hasta `switch_flipped_generator`; radio KZMB (clientflag 14, `ktr`/`rrd`).
- *No reproducido*: pasos, lámpara de la morgue (comentada en el original). Las 13 luces `elect_light` no las usa ningún script: se dejan apagadas.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`, `SCRIPT=0`):
- corriente con `use_master_switch` (abre sola la puerta eléctrica del centro);
- puertas `north_lower_door` y `auto91` (−750 cada una);
- Juggernog (−2500, salud 250); trampas norte y sur (−1000, 25 s); caja (−950, `g11_lps_zm`);
- huevo del retrete: 3 `toilet_flush` → `zmb_cha_ching` → música `EGG` (`mus_asylum_egg`);
- radio: con `H19_VERRUCKT_RADIO` suena `wtf`; el disparo real no le da (script_model de servidor sin colisión de bala).

Sin Pack-a-Punch (`level.has_pack_a_punch = false`), como el original.

**Perros: NO**, como el original: `level.dogs_enabled = false`, nadie llama a `_zombiemode_ai_dogs::init` ni a `enable_dog_rounds`, y no hay spawners de perro. El devgui `dog_round` no hace nada.

**Selftest** (180 s, OSUF=m6, mismo binario):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Verrückt | PASA, 0 errores nuevos | 126 s | 11,7 | 650 MB |
| Five | PASA | 106 s | 9,8 | 707 MB |
| Kino | PASA | 96 s | 8,9 | 747 MB |
| Nacht | PASA | 52 s | 4,8 | 588 MB |
| Der Riese | PASA | 94 s | 8,7 | 704 MB |

`selftest_conocidos.txt` no cambia.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| `vision/zombie_cod5_asylum.vision` | se usa la visión del servidor (CS 1550) |
| `shock/zombie_death.shock` | default.shock |
| `tex.pkg` | solo afecta al Fold |

**Pendiente:** dibujar `script_model` de servidor (común); pasar visión/createfx/paquetes de ambiente/radio a comunes (ya repetidos en Nacht, Shi No Numa y Verrückt); pasos; prueba en el Fold.

## Resultados OLA M7 (Shangri-La, zombie_temple), 2026-11-18

Shangri-La es jugable en el Mac con el GSC original sin tocar y su cliente hecho a mano en `harness2/maps/h19_zombie_temple.cpp`. Evidencia en `docs/evidencia/m7/LEEME.md`.

**Datos.**
- Slug de vel.gg: `shangrila`. `fetch` (con vídeo) a la raíz interna `native/gamedata_maps/zombie_temple`, fuera de git.
- `check`: COMPLETO. `pak`: 1799 sonidos, 58,2 MB, 0 corruptos, 4 avisos. Falta `tex.pkg` (solo para el Fold). Las 4 `.vision` del mapa están.

**Comunes tocados** (hunks mínimos):
- `zdec g_scr_sp_entity.cpp`: `Path_GetLinkOverride`/`Path_LinkNodes`/`Path_UnlinkNodes` reservan `rec->links` en la arena Ptr32 (`Ptr32_ArenaAlloc/Free`; el campo es PTR32). Antes, el `unlinknodes` del GSC abortaba con «Ptr32_AssertInArena … fuera de la arena» a los ~19 s.
- `h10_settings.cpp`: `Key_StringToKeynum` original (tabla de keynames), para `G_LoadVehicle`/`script_vehicle`. Stubs: de 1579 a 1578.
- `h7e_light.cpp`: ayudantes de pose de los `script_model` de cliente (`H19_ModelCount/Tn/Name/Get/Pose`). Se declaran en el mapa que los usa; `h19_mapcl.h` queda intacto.

**Cliente** (reproduce `zombie_temple.csc`, `zombie_temple_fx.csc` y los `.csc` de trampas, PaP, IA y eclipse):
- *Visión* desde el CS 1550, con una pila por prioridad (`zombie_temple`, `_caves`, `_eclipse`).
- *Niebla*: las 4 nieblas del original con sus 18 valores. Disparadores de cliente `cave_vision_trig` y `waterfall_fog_change` (las brochas están en coordenadas locales: traza con el origen como traslación).
- *createfx*: 129 `level._effect` y 510 createfx (348 lanzados, 14 en bucle, 162 exploders en 58 números). El `db` inicial activa el exploder 401; `ec` activa el 402 y quita el 401.
- *Corriente* (`ZPO`): el generador vibra; a los 4,5 s, `pl1` y el cambio de modelo de las lámparas; ruedas de agua `wwl`/`wwr` (120° en 2,2/1,8 s).
- *PaP*: 16 ruletas según los bits de `pap_indicator_spinners`.
- *Trampas*: lanzas (clientflag 3, por fila, con polvo y sonidos) y paredes del laberinto (clientflag 4).
- *Tablas* flotantes; zombis Napalm (flags 0/2/4: fuego atado a huesos escribiendo `frameNow`, como FX_UpdateEffectBolt) y Shrieker (flag 3, su bucle).
- *Eclipse/amanecer*: exploders, niebla, visión, dvars y sonidos `evt_sq_gen`.
- *Sonido*: 11 antorchas `amb_fire_medium`.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`):
- corriente (`power_on`); puertas (`open_sesame`); caja y barricadas con el GSC original;
- PaP: las ruletas responden (14);
- lanzas: 24 movimientos; laberinto: 10 y 6 movimientos de pared, con `evt_maze_wall_down/up`;
- Napalm forzado (`zombiemode_debug_napalm 1`): 2 en 70 s, sin aborto, 0 errores GSC. El Shrieker no salió.

**Perros: NO**, como el original («we dont have dogs»; nadie llama a `enable_dog_rounds`).

**Ronda especial:** monos ladrones de power-ups (`zombie_temple_ai_monkey`; no probados). Napalm y Shrieker salen en rondas normales (desde la 5 y la 4).

**Selftest** (180 s, OSUF=m7, mismo binario; el binario incluye el `h19_zombie_coast.cpp` en curso de M8, inactivo fuera de su mapa):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Shangri-La | PASA, 0 errores nuevos | 121 s | 11,2 | 765 MB |
| Five | PASA | 107 s | 9,9 | 705 MB |
| Kino | PASA | 101 s | 9,4 | 747 MB |

`selftest_conocidos.txt` no cambia.

**Datos que faltan, o sin efecto en el harness:**

| Qué | Cómo se ve |
|---|---|
| `tex.pkg` | solo afecta al Fold |
| `r_skyTransition`, `r_lightTweakSunLight`, `r_exposureValue`, `r_poisonFX_*` | se ponen las dvars, sin efecto visible |
| `script_model` de servidor (caja, ventajas, puertas, palancas) | no se dibujan (hueco común) |

**No reproducido:**
- vapor de Napalm al nivel del agua, `r_flameScaler`, `setshaderconstant`;
- fxanim;
- clientflags 6-9 del huevo y chorros `WF`;
- vibración del mando;
- muñeco del géiser (co-op).

**Pendiente:**
- probar en partida los monos y el Shrieker;
- dibujar los `script_model` de servidor (común);
- prueba en el Fold.

## Resultados OLA M8 (Call of the Dead, zombie_coast), 2026-11-18

Call of the Dead es jugable en el Mac con el GSC original sin tocar. Su cliente está hecho a mano en `harness2/maps/h19_zombie_coast.cpp`. Evidencia en `docs/evidencia/m8/LEEME.md`.

**Datos.**
- En vel.gg el slug es `cotd` (`maps/zombie_coast.json`). `fetch`, con vídeo, fue a la raíz interna `native/gamedata_maps/zombie_coast`.
- `check`: COMPLETO, vídeo OK. `pak`: 1810 sonidos, 57,7 MB, 0 corruptos, 4 avisos de fondo de escala.
- `texpkg` no se ejecutó, porque V9_TEXREC no graba en Mac (solo afecta al Fold).
- Para cargar el mapa hace falta el `Key_StringToKeynum` de `h10_settings.cpp`: G_LoadVehicle lo usa con el `script_vehicle`. Lo trajo M7 en 9f808a6.

**Cliente** (reproduce los `.csc`, `h19_mapcl.h` intacto):
- *Visión*: una pila de prioridades como la de `zombie_coast.csc`:
  - `zombie_coast_2` es la base;
  - `zombie_coast_lighthouse` con FI/FO;
  - `zombie_coast_powerOn` con ZPO (0,1 s, se quita a los 6 s);
  - `zombie_coast_rovingEye` con `lhfo` (se quita a los 1,5 s).
- *Niebla de cliente* (CS 10 = "0"):
  - 5 juegos de valores del .csc (exterior, faro, proa, popa y hielo), con 45 disparadores `*_interior`/`exteriorfog_trigger`;
  - con la ventisca (clientflag de jugador 2) la niebla es la de la zona y sin ella la clara, siempre en 10 s.
- *Sol*: los destellos `coast_sun_light_flashes` (24 pasos) con la corriente y el parpadeo aleatorio de `lhfo` (1,5 s), sobre el sunLight del mundo. Se apaga con `H19_COAST_SUN=0`.
- *createfx*: 61 `level._effect`, 217 `oneshotfx` y 84 FX de exploder (22 números), leídos del rawfile. Exploders vistos: 101, 102, 110, 201, 211, 301, 310 y 900.
- *Faro*:
  - `LHL` enciende `fx_zmb_coast_spotlight_main`, que gira 5° cada 0,1 s;
  - `pp0/1/2` apuntan 1 s a la `pap_location`;
  - `PPH` vuelve a girar;
  - `lhfo/lhfd` dan ángulos al azar.
  
  El FX se orienta escribiendo `frameNow` mediante `UniqueHandleToEffect`.
- *Morse* (`lmc`/`slc`): el mensaje de 34 entradas con `lighthouse_morse_code` y los pitidos `zmb_beepbadoop*`.
- *Otros*: lluvia del jugador a ráfagas y 3 bengalas (`coast_flare` en `tag_fx`).
- *Sonido*: 46 transiciones de ventisca, 8 bucles de fuego, ráfagas `amb_blizzard_rand_*`, y el arranque, bucle, chispas, destello y bocina del faro.
- *No reproducido*:
  - filtro de escarcha (clientflags 5/6/7);
  - FX de electrocutado (clientflag 8);
  - luz, pasos y muerte del director en cliente;
  - jugador falso de la tirolina y del lanzador;
  - fxanims de la grúa y los botes;
  - `snd_futz` (`dclm`/`dmad`).

**Común mínimo** (`h5_game.cpp`, 1 hunk): `H5G_RegisterMissingDvars` registra `dynEnt_bulletForce`, `dynEnt_explodeForce` y `dynEnt_explodeMaxEnts` con los valores del original (DynEntCl_RegisterDvars no se compila).
- Antes, cualquier explosión cerca de DynEnts caía con SIGSEGV en `DynEntSv_GetClosestEntities`; en Coast, al disparar la M1911 mejorada.
- Explica también la caída de Kino con la corriente temprana (pendiente M2), aunque falta comprobarlo en partida.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`, `SCRIPT=0`):
- corriente con `use_elec_switch`;
- quick revive y Jugger-Nog (salud 250);
- puerta del barco (−750) y `beach_debris` (−750);
- caja (−950, inicio aleatorio por `random_pandora_box_start`, en `residence_chest` en la partida probada);
- PaP por devgui (Mustang & Sally, que dispara y explota).

El ciclo real del faro (`lhfo` a los 116 s; `lhfd`, `pp1` y exploders 211/201 a los 131 s) llega bien al cliente. No se probaron la tirolina, el lanzador ni los huevos.

**Perros: NO**, como el original (`dogs_enabled = false`, sin spawners; `dog_round` no hace nada).

**Enemigos especiales:**
- El director (George Romero) funciona: sale del agua (exploder 900), habla, persigue al jugador y se enfada con el daño (`light_start`, `ground_hit`).
- Los fallers no se han distinguido en el log.

**Guion:** `tpl` deja el cabeceo en 85 si el punto está por encima del ojo (`vectoangles` sin normalizar). Para mirar arriba se usa `tp X Y Z yaw pitch`. Común, sin tocar.

**Selftest** (180 s, OSUF=m8, mismo binario):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Call of the Dead | PASA, 0 errores nuevos | 63 s | 5,8 | 741 MB |
| Five | PASA | 104 s | 9,6 | 707 MB |
| Kino | PASA | 88 s | 8,1 | 744 MB |

`selftest_conocidos.txt` no cambia: el `loopSoundFade ... when we thought it never would` (3596 veces en Coast) ya estaba desde M1.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| `shock/zombie_death.shock` | default.shock |
| `tex.pkg` | solo afecta al Fold |

**Pendiente:**
- filtro de escarcha, electrocutado y luz/pasos del director en cliente;
- tirolina, lanzador, fxanims y huevos;
- `tpl` hacia arriba;
- dibujar los `script_model` de servidor (común);
- prueba en el Fold.

## Resultados OLA M9 (Ascension, zombie_cosmodrome), 2026-11-18

Ascension es jugable en el Mac con el GSC original sin tocar. Su cliente está hecho a mano en `harness2/maps/h19_zombie_cosmodrome.cpp`. Evidencia en `docs/evidencia/m9/LEEME.md`.

**Datos.**
- En vel.gg el slug es `ascension`. `fetch --video` bajó 675 MB.
- El disco interno estaba al 100 %, así que los datos van en una imagen APFS dispersa en el disco externo: `<disco-externo> montada en `/Volumes/bo1maps_m9`. `native/gamedata_maps/zombie_cosmodrome` es un enlace simbólico a ella. Tras reiniciar hay que volver a montarla con `hdiutil attach -nobrowse`.
- `check`: COMPLETO, vídeo OK. `pak`: 1788 sonidos, 56,3 MB, 0 corruptos.
- `texpkg` no se ejecutó, porque V9_TEXREC no graba en Mac.

**Cliente** (reproduce `zombie_cosmodrome.csc`, `_fx.csc`, `_amb.csc` y `createfx`; `h19_mapcl.h` intacto):
- *Visión*: pila de prioridades del .csc:
  - nopower 1, powerUP 2, powerON 3, monkey 4, begin 5, flare 6 y nopower 8 (`sia`);
  - al conectar begin + nopower; `ZID` quita begin en 8,5 s; `ZPO` pone powerUP y, 1 s después, powerON (2,5 s).
- *Niebla de cliente*: pila normal 1 / lander 2 (clientflag 0 del jugador) / monkey 3, con los valores de `set_fog` y `level_fog_init`.
- *createfx*: 76 `level._effect` y 203 FX lanzados. Hay 25 de exploder repartidos en 7 números; los propios son 5401, 5501-5503, 5601 y 5701.
- *Pantallas de la caja*: 8 monitores con `box_indicator` (n, f, 0-7), logo al 3 % y `amb_tv_static` / `mus_fire_sale`.
- *Lander*:
  - puertas y tapas de las 4 estaciones (12 modelos, MoveTo 1 s a sus script_struct, `zmb_lander_door`);
  - luces L_R/L_G;
  - pantallas del lander `_on` con el punto verde (LAxx) y su viaje de 10 s (bandera 9 + LLxx);
  - carteles del cohete (banderas 4/5/6);
  - motores en `tag_engine01-04`/`tag_bellow` que siguen al lander, luz de estado y sonido de suelo.
- *Otros*:
  - cohete: estela (bandera 0) y lluvia de 10 escombros con `RX`;
  - centrífuga: luces, chispas y vapor (bandera 11);
  - lander de mono (bandera 12) con MLO/MLF y `MRS`;
  - trampas de fuego (`f11/f10`, `f21/f20`);
  - antenas de radar (RotateYaw 360 en 10 s);
  - `test_spin_fx` por levelEffect.
- *Sonido*: 53 bucles de `snd_play_auto_fx`, alarmas del gantry (31 sirenas y 5 campanas) y minis/minie.
- *No reproducido*:
  - Earthquake, PlayRumbleOnEntity y `snd_set_snapshot`: el harness no los tiene;
  - soul_pull y chispas de NML: faltan `nml_spark_pull` y `nml_build_sparks` en los datos, y el original también falla;
  - ojos de mono;
  - parpadeo de luces de ventajas (`perksacola` solo tiene el PaP).

**Común:** ninguno. Solo cambia el fichero del mapa.

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`, `SCRIPT=0`):
- intro del lander (0-12,3 s);
- corriente por devgui (ZPO, exploder 5401, apertura de estaciones LL/LG);
- Quick Revive comprado de verdad (−500);
- trampa de fuego f1 (−1000, 3 FX y `zmb_firetrap_*`);
- fire_sale (pantallas en fsale);
- ronda de monos.

No se probaron el viaje en lander comprado, la centrífuga como trampa, el lanzamiento del cohete, el PaP real ni el huevo de Samantha.

**Perros: NO**, como el original. `dog_spawn_func` está definido, pero nadie llama a `enable_dog_rounds`.

**Monos espaciales: SÍ y funcionan.**
- Requisitos: la corriente y una ventaja COMPRADA en máquina (`perk_bought`). La ventaja dada por devgui no basta.
- `monkey_round` lleva a la ronda 4. Los monos caen en sus landers, atacan la máquina y se aplican la visión y la niebla monkey.

**Gorila cósmico: NO**, como el original: `_zombiemode_ai_ape.gsc` está en el ff, pero nada lo inicia.

**Selftest** (180 s, OSUF=m9, mismo binario):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Ascension | PASA, 0 errores nuevos | 126 s | 11,7 | 773 MB |
| Five | PASA | 101 s | 9,4 | 703 MB |
| Kino | PASA | 93 s | 8,6 | 745 MB |

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| `shock/zombie_death.shock`, `shock/electrocution.shock` | default.shock |
| `tex.pkg` | solo afecta al Fold |
| `flare.vision` | 0 dvars: el destello del mono no cambia nada |

**Pendiente:**
- confirmar en imagen las pantallas de la caja: el encuadre del monitor colgado no salió limpio;
- superficie lila sin textura junto al monitor de la centrífuga;
- `tpl` no mueve al jugador durante la intro del lander y a veces lo deja fuera del mapa;
- Earthquake/rumble común;
- dibujar los `script_model` de servidor (común);
- prueba en el Fold.

## Resultados OLA M10 (Moon, zombie_moon), 2026-11-18

Moon es jugable en el Mac con el GSC original sin tocar. Su cliente está hecho a mano en `harness2/maps/h19_zombie_moon.cpp`. Evidencia en `docs/evidencia/m10/LEEME.md`.

**Datos.**
- En vel.gg el slug es `moon`. `fetch --video` bajó 1019 MB.
- Como en M9, los datos van en una imagen APFS dispersa del disco externo: `<disco-externo> montada en `/Volumes/bo1maps_m10`; `native/gamedata_maps/zombie_moon` es un enlace a ella (tras reiniciar: `hdiutil attach -nobrowse`).
- `check`: COMPLETO, vídeo OK. `pak`: 1690 sonidos, 55,2 MB, 0 corruptos. `texpkg` no (V9_TEXREC no graba en Mac).

**Cliente** (reproduce `zombie_moon.csc`, `_fx.csc`, `_amb.csc` y `createfx`; `h19_mapcl.h` intacto):
- *Visión*: CS 1550 + pila `zombie_vision_set` (prioridad 5) con `moon_vision_set` por zona (NML, exterior, biodomo, túneles, interiores).
- *Niebla de cliente*: luna / No Man's Land (clientflag 0 del jugador = `moon_nml_transition`) / Tierra infernal / biodomo / túneles, con 55 disparadores de niebla; `r_skyTransition` como dvar.
- *createfx*: 65 `level._effect`, 238 FX (204 oneshot lanzados, 0 sin FX; 34 de exploder en 16 números). Exploders de cliente: Az1→300, Az4a→320, Az4b→340; teletransporte `tafx`→121/131 y `bmfx`→122/132.
- *Movibles*: 11 jump pads (brillo y avería/reparación por clientflag 3 del scriptmover), 4 puertas, 17 pantallas, 6 antenas (RotateYaw 360 en 60-120 s), 21 campos de esclusa (`airlock_fx`), consolas del túnel/hangar/biodomo, cúpula del biodomo rota (`BIO`).
- *Sonido*: 86 focos de `snd_play_auto_fx`, 29 `ambient_package` con sala con aire/sin aire (`zmb_moon_airless`) según corriente y brecha, pitidos aleatorios, alarmas y temblores de las excavadoras (`Dz<n>`), puertas de carga, teletransporte, máscara de gas y respiración.
- *No reproducido*: cielo/estrellas (con `H4_SKY=1` sale el cielo terrestre: no es paridad, se deja sin cielo); filtros del casco (clientflags 8/9, común); Earthquake/rumble; FX de las excavadoras en etiquetas de modelos de servidor; la Tierra no se dibuja (tope de 1200 u); gravedad de los ragdolls; huevos.

**Común** (hunks mínimos):
- `h5_audio_cl.cpp`: `H19A_RoomSet` / `H19A_RoomRefresh` (setAmbientRoomTone/Snapshot y reaplicar la sala activa); se declaran en el mapa, no en `h19_mapcl.h`.
- `selftest_mac.sh`: descarta los separadores vacíos `[ERROR]` de la pila de un error de script.
- `selftest_conocidos.txt`: 3 avisos de datos de Moon y el error de script del huevo (abajo) con su pila.
- Commit local de harness2: `53536c3` (solo esos 4 ficheros; los cambios de h11_*, h18_maps.cpp y build.sh son de otra ola y no se incluyen).

**Mecánicas** (`H5_DEV=1` + `H5_TIMED`):
- arranque en Area 51 / No Man's Land con PaP real (M1911 → Mustang & Sally);
- teletransporte real a la luna; corriente por devgui y por el interruptor REAL (`use_elec_switch`): exploder 140, pads, puertas, pantallas, esclusas y aire en 10 zonas;
- gravedad: 136 en el exterior / 800 en interiores con aire;
- oxígeno: sin god, sin corriente y sin casco hay jadeo (clientflag 2), `evt_suffocate_whump` y muerte en ~15 s → GAME OVER.

No se probaron: compra del casco confirmada, caja, Quick Revive y excavadoras completas, Wave Gun/QED, huevo.

**Perros: SÍ y funcionan** en No Man's Land: `nml_dogs_init` espera 30 s; salen 1-3 y persiguen al jugador. En la luna no hay rondas de perros, como el original.

**Astronauta: SÍ** (aparece ~63 s en la luna). **Quads/Nova**: no vistos (ronda 5 no alcanzada). **Monos**: Moon no los tiene.

**Selftest** (180 s, OSUF=m10, mismo binario; Moon con `H5_PLAY_SHOT=45` porque en NML no hay cambio de ronda y con 60 s solo salen 2 capturas):

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Moon | PASA, 0 errores nuevos | 106 s | 9,8 | 756 MB |
| Five | PASA | 109 s | 10,1 | 707 MB |
| Kino | PASA | 105 s | 9,7 | 744 MB |

El pico de 2,3 GB visto en la primera prueba era del primer arranque con la caché de pipelines vacía; con caché, la partida queda en ~750-800 MB.

**Datos que faltan:**

| Qué falta | Cómo se ve |
|---|---|
| material `sun_flare_icbm` (granada del astronauta) | aviso; sin destello |
| oclusión de `zmb_gersh_device` en el snapshot | aviso |
| `shock/zombie_death.shock` | default.shock |
| `tex.pkg` | solo afecta al Fold |

**Hallazgo:** el huevo (`zombie_moon_sq`, etapa ctvg) usa `script_struct` con `"model" "p_zom_moon_cassimir_plate"` que nadie precachea; el `SetModel` tras la carga da *script runtime error* (2 veces) y corta solo el hilo del huevo. Queda en conocidos; falta ver si el SP original precachea el `model` de los structs.

**Pendiente:**
- cielo estrellado y la Tierra; filtros del casco; Earthquake/rumble (comunes);
- dibujar los `script_model` de servidor (común);
- probar casco, Wave Gun, QED, excavadoras completas, Quads/Nova y huevo (precache de las placas);
- prueba en el Fold.

## Resultados OLA S1 (script_model del servidor en el render, común), 2026-11-18

**Qué faltaba:** los `script_model` (y `ET_GENERAL`/`ET_PLANE`) que crea el GSC del servidor no se pintaban en el cliente. Eso incluía las máquinas de perks, el Pack-a-Punch, la caja y su tapa, el arma final de la caja, la radio, palancas, manetas y puertas de ascensor.

**Qué se hizo:** `native/h0/harness2/h20_svmodels.cpp` (común a todos los mapas, sin listas por mapa). `H20_Install()` se llama desde `h5_game.cpp`.
- Filtro igual que `CG_ScriptMover`/`CG_General` y el snapshot:
  - entidad enlazada, sin `SVF_NOCLIENT` y sin bit en `clientMask`;
  - sin `EF_NODRAW` (0x20: `Hide()`);
  - `solid == 0xFFFFFF` es brushmodel (ya lo pinta h7c);
  - script mover con `eFlags & 0x200` no se pinta.
- Así funcionan `setmodel`, `show`/`hide`, `delete`, `linkto`, `moveto` y `rotateto`, porque se lee el estado del servidor en cada frame.
- Pose:
  - con el DObj del servidor (`G_DObjCalcPose`);
  - piel en CPU (`R_SkinXSurfaceSkinned`) con caché por entidad: solo se rehace si cambian modelo, LOD, origen, ángulos o hidetags;
  - LOD por distancia (`XModelGetLodForDist`).
- Luz de la rejilla (`H5L_Prepare`) con el centro de los límites de `CG_CalcWorldBounds`. Los `absmin/absmax` del servidor son una caja de radio y no valen.
- Recorte por cono de vista; sombras vía `H5V_DrawActorsShadow`.
- Colisión de bala: no hacía falta tocarla. `Bullet_Fire` → `G_LocationalTraceAllowChildren` → `DObjGeomTraceline` usa los collSurfs del XModel, como el original. Los modelos sin collSurfs (maneta del zapper, cartel de espera, tag_origin) no reciben balas, igual que en el original.
- Guion `H5_TIMED`: nueva acción `usetn TARGETNAME` (notify `trigger` del jugador al trigger más cercano con ese targetname).
- Diagnóstico:
  - `H20_LOG=1/2`;
  - `H20_TRACE=ms`;
  - `H20_TOUR=ms` (recorrido de capturas por cada modelo distinto; filtros `H20_TOUR_N`, `H20_TOUR_MATCH`);
  - `H20_SVMODELS=0` lo apaga.
- `selftest_mac.sh`: desde M10 un comentario partía la tubería y la comprobación de errores nuevos no funcionaba. Arreglado. Nuevo conocido benigno: `couldn't exec devgui_zombie` (solo con `H5_DEV=1`).

**Selftest 180 s:**

| Mapa | Resultado | ms/frame | Pico RSS | Antes |
|---|---|---|---|---|
| Five | PASA, 0 errores nuevos | 10,3 | 715 MB | 10,1 / 707 |
| Kino | PASA | 9,3 | 737 MB | 9,7 / 744 |
| Der Riese | PASA | 8,8 | 709 MB | 8,7 / 704 |
| Verrückt | PASA | 7,5 | 666 MB | 11,7 / 650 |
| Moon | PASA | 10,8 | 734 MB | 9,8 / 756 |

Coste: unos 40 modelos visibles, caché de unos 0,5 MB. Evidencia en `docs/evidencia/s1/` (recorridos de Five, Kino, Der Riese, Moon y Verrückt, y compra de la caja). Commit harness2 `fb7a691`.

**Pendiente:**
- arma que gira dentro de la caja: es CSC (`setclientflag(BOX_RANDOM)`), no del servidor;
- PaP de Five muy claro en sala oscura (comparar con el original);
- probar en el Fold.

## Resultados OLA E1b (Shi No Numa completo, zombie_cod5_sumpf), 2026-11-18

Evidencia en `docs/evidencia/e1b/` (LEEME.md, capturas, extractos de log y resumen del selftest).

**Hecho:**
- Tirolina: solo es GSC y no hizo falta código. La palanca se activa con un uso real («Press & hold USE to turn on the Zipline»). La plataforma baja en unos 5 s. La compra (−1500) se hizo con un uso real y el viaje enlazado dura unos 6 s. Respeta la espera original de 40 s. Mata a los zombis que estén dentro.
- Huevos, todos por GSC y con 0 errores de script:
  - teléfono y váter, «The One», con la música EGG;
  - radios 1/2/3 (secret_message);
  - superhuevo;
  - battle radio;
  - whisper;
  - libro maniac;
  - meteorito, disparándole.
  - KZMB ya estaba de M5.
- Caja que se mueve: el oso salió en la 9.ª tirada real, con la secuencia de sonidos completa.
- Zombify (cliente, `sysState` en `maps/h19_zombie_cod5_sumpf.cpp`): se reproduce `zombifyHandler`. Se probó con el `9` real (H19_SUMPF_ZOMBIFY). Es fiel al original y no tiene efecto visible: el GSC solo lo manda con `zombie_vars["zombify_player"]`, que aquí vale false, y `zombie_grain` no está en `level._effect`.
- FX de los pasos de la IA (`_footsteps.csc` do_foot_effect). Es un hueco común, no solo de este mapa:
  - `h19_mapcl.cpp` lee las llamadas `setFootstepEffect` del rawfile `clientscripts/<mapa>_fx.csc` y lanza los FX en el frame de render con `playfx(pos, pos+(0,0,100))`, como el original;
  - hunks comunes mínimos: 1 llamada en `h5_audio_cl.cpp` (PlayAIFootstep, on_fire = eFlags2 0x200000) y 1 línea en `h7e_light.cpp`;
  - afecta también a Nacht, Verrückt y Der Riese;
  - H19_FOOTFX=0 lo apaga.
- Perros: sí, y funcionan (dog_round_skip → dog_start, niebla y música de perros; la ronda completa ya se probó en M5).
- Selftest de Shi No Numa (180 s): PASA, pico de RSS 701 MB. Five y Nacht también PASAN.

**No se aplica:** swamp_german_safe (solo existe en la versión alemana), y zapper_switch_fx, start_lights y amb_whispers (el original no los llama).

**Pendiente:**
- arma que gira dentro de la caja (CSC BOX_RANDOM, igual que en S1);
- tex.pkg;
- probar en el Fold.

## Resultados OLA E1a (Der Riese completo, zombie_cod5_factory), 2026-11-18

Evidencia en `docs/evidencia/e1a/` (LEEME.md, capturas, extractos de log, guiones y resumen de los selftests). El GSC original queda sin tocar. Binario `out_vk_e1a_h5`.

**Hecho:**
- Flytrap: `maps/h19_zombie_cod5_factory.cpp` reproduce `flytrap_lev_objects`, `anti_grav_move` y `flytrap_audio_mover` de `zombie_cod5_factory_fx.csc`.
  - Con "ag1", los 8 script_model de cliente `ee_floaty_stuff` suben a los `trap_ag_spot` (4 s), giran con la misma aritmética que el CSC y salen volando hacia `trap_flyaway_spot` (5 s).
  - Cada objeto lleva el FX `powerup_on`, que le sigue por `frameNow`, y un bucle `flytrap_loop` en una entidad falsa; suenan `flytrap_spin` y `shoot_off`.
  - Se probó con un disparo real del arma mejorada a `trig_ee_flytrap`: suenan Samantha (laugh, act_0, act_1) y `hide_and_seek`.
- Escondite: el oso Bowie y el mono, a tiros (`object_hit` y `sam_fly_first`).
- Meteoritos 1, 2 y 3 con «use» real; el tercero pone la música `EGG` (`mus_factory_egg`).
- Radios one, three, four y five con «use» real. `radio_two` no existe en el mapa.
- Fonógrafos phono_two y phono_three con «use» real; suenan phono_one y phono_two por el contador del GSC.
- Trampas warehouse y wuen: con corriente (interruptor real) y «use» real se encienden con 4 y 3 FX. La del puente ya estaba en M4.
- Caja: `chest_move` → `zmb_box_move`, `zmb_box_poof` y el osito en el hueco.
- Perros: sí, y funcionan (dog_start, música y 6 perros).
- Selftest de 180 s: Der Riese, Kino y Five PASAN, con 0 errores nuevos. Picos de RSS: 712, 750 y 710 MB.

**Parcial:**
- Oso de perks y phono_one: la lógica del GSC responde, pero solo con `usetn`, porque no encontré una pose con vista limpia para disparar o usar.
- trig_ee (`MoveZ -10` del brush destino): hice la pose y el «use», pero no hay forma de verlo ni de registrarlo.

**No aplica:** la radio KZMB, porque Der Riese no tiene entidades `kzmb`; `vox_teddy` y `vox_telemap`, que no están en el mapa; y la recompensa final del escondite, que está comentada en el original.

**Comunes (hunks mínimos):**
- `h5_weapon.cpp`:
  - el guion `tpl` saturaba el pitch (vectoangles 0..360 → clamp 89) y miraba al suelo, así que ningún UseTriggerRequireLookAt saltaba; ahora normaliza a −180..180;
  - acción nueva `tpsee X Y Z [R]` / `tpsee TARGETNAME [R]`: busca un punto con suelo desde el que se ve el blanco, en tres pasadas (vista limpia, tolerante y menor obstáculo).
- `h20_svmodels.cpp`: la misma normalización del pitch en H20_TOUR.

**Pendiente:** encontrar las poses del oso de perks y de phono_one, el arma que gira dentro de la caja (CSC, común), tex.pkg y probar en el Fold.

## Resultados OLA U1 (2026-11-18): menú principal estilo original

- `harness2/h21_menu.cpp` (nuevo): GAME SETUP (nombre, SINGLE PLAYER/MULTIPLAYER, HIGH/LOW, CHOOSE MAP) y MISSION SELECT (10 mapas, imagen, descripción, BACK, HELL MODE). Se dibuja con la lista 2D del renderer original y fuentes del juego (bigFont/normalFont/smallFont); corre en `main2.cpp` tras `common_zombie` y antes del mapa (`H21_MENU=1`, puntero `g_h21Frontend`). Al empezar se relanza el proceso (motor no reentrante) con `H5_MAP`, `players/bo1_map.txt`, `H11_NAME` y, en co-op, `players/bo1_net.txt "host 4 <zona>"`.
- Imágenes: se leen en ejecución con el cargador del motor (`Image_LoadToBuffer` + `Image_LoadFromData`, en una copia del material `white`). Las 10 existen en la base: `loadscreen_zombie_{theater,pentagon}` en iw_04.iwd y `loadscreen_zombie_{asylum,coast,cosmodrome,factory,moon,prototype,sumpf,temple}` en iw_25.iwd (1024², DXT1; los de WaW sin `cod5_`). Fondo `menu_background_press_start` y marco `menu_zombie_lobby_frame_outer_ingame` (iw_05). La foto de Kino de vel.gg es arte propio de vel.gg (`art/loadscreen_*.webp`), no del juego. Sin imagen → fondo con el nombre.
- Descripciones: claves originales `MENU_ZOMBIE_<CLAVE>_DESC`; en las zonas comunes solo están THEATER, PENTAGON y COSMODROME (las demás viven en zonas de cada mapa, no cargadas): para esas 7 hay un texto corto propio.
- HELL MODE: es el mod `horde` de vel.gg (más zombis a la vez, ronda inicial más alta, sin máquinas de perks; dvars `fs_mods`/`horde_*`, paquete `web-manifest-horde.json` que no está en local). No está en los datos del juego ni se conocen sus valores → visible, en gris y «NOT AVAILABLE».
- GRAPHICS: `H10_CfgSetQuality` escribe en `config.cfg` las mismas claves que `ApplyProf` (perfil 0/2): el juego arranca con «calidad 0/2», no PERSONALIZADO. Verificado: LOW → escala 67 %, maxtex 256, sin sombras.
- Arreglo común: `H10_SaveNow()` solo guarda si están los dvars del menú de ajustes (antes, Cmd+Q fuera de partida habría reescrito `config.cfg` sin ellos).
- Entrada Mac: `h10_macin.mm` envía además el carácter tecleado (tipo 6, mayúsculas y signos) y ubica los eventos que llegan sin ventana (pruebas con `CGEventPostToPid`).
- Verificado en el Mac con eventos reales de ratón y teclado y con toques simulados (`H21_PILOT tapid`): ambas pantallas, LOW/HIGH, co-op (sala «Kyr»), arranque de Five. Evidencia en `docs/evidencia/u1/`.
- Fold (sin tocarlo): el código compila en el APK (inerte sin `H21_MENU`). Falta en la app: arrancar en modo menú, pasar toques a `H21_Touch` y el teclado en pantalla a `H21_Char`, y `g_h10RestartApp` ya relanza. Para elegir cualquier mapa en el Fold hacen falta sus datos desplegados (`deploy_data --map`) y `iw_04/iw_05/iw_25.iwd` de la base para las imágenes.

## Resultados OLA E2a (Shangri-La completo, zombie_temple), 2026-11-18

Evidencia en `docs/evidencia/e2a/` (LEEME.md con la tabla por elemento, capturas, `q3_cadena.log`, `kr.sh` y `q2.timed`). El GSC original queda sin tocar. Binario `out_vk_e2a_h5`.

**Hecho:**
- Monos (ambientales y ladrón), Shrieker, Napalm, pinchos y laberinto (M7), cascada (WF), vagoneta, géiseres, tobogán, huevo musical de los 3 meteoritos (`mus_egg`).
- Cadena de Shangri-La: las 8 etapas (OaFC, DgCWf, LGS, PtT, StD, bttp, bttp2, BaG) con los botones del reloj de sol y `cheat_sq`. Faltaba en el servidor el precache de la clave `model` de los script_struct (ver comunes): sin él, OaFC abortaba con «model 'p_ztem_glyphs_01_unlit' not precached».
- `maps/h19_zombie_temple.cpp`:
  - clientflags 6/7/8/9 de scriptmover: estelas de salsa débil y fuerte, fin junto al cristal (`p_ztem_crystal_and_holder`), rebote con `evt_sq_bag_crystal_bounce_loop`, estela de agua LGS;
  - StD: exploders 120-123 escalonados con WF tras SR y pinchos de cliente `p_ztem_spikemore_spike` (S1..S4) leídos de los `sq_sad`;
  - overlay de napalm (`r_flameScaler` por distancia y traza);
  - emisores de sonido de cliente `script_label` random/looper/line_emitter (82/3/41), géiseres ge0/ge1 y ambientes del eclipse en `sq_ambs`.

**Parcial:** `r_flameScaler` se escribe pero el render no lo usa; la estela de agua LGS no se disparó (el cheat salta la etapa); los chorros y pinchos de StD constan en el log, sin captura con vista útil.

**No:** gib por impacto en ragdoll (no hay ragdoll de cliente), water sheeting, rumble, snapshots de sonido (mts/zesn) y el jugador falso del géiser (solo co-op). Perros: no, Shangri-La no tiene rondas de perros.

**Comunes (hunks mínimos):**
- `h5_fx.cpp`: `EV_EARTHQUAKE` → CG_StartShakeCamera/CG_UpdateCameraShake y `H5FX_ShakeCamera` (CG_ShakeCamera, 18/16/10 grados); omite los decals proyectados (`H7D_PROJDECAL=1` los vuelve a dibujar) y los FX con distorsión (`H5FX_DISTORT=1`); `H5FX_DUMP`.
- `h5_play.cpp`: la sacudida se aplica solo a la vista del dibujo, no a la entrada.
- `h5_weapon.cpp`: la acción `dvar` crea la dvar si no existe (`cheat_sq`).
- zdec `g_spawn_mp.cpp` (G_SpawnStruct): registra la clave `model` de los script_struct al cargar el nivel.
- Hueco común detectado: los emisores `random`/`looper`/`line_emitter` son solo de cliente y ningún mapa los tenía; aquí van en el mapa.
- Selftest de 180 s: Shangri-La, Kino y Five PASAN, con 0 errores nuevos. Picos de RSS: 779, 750 y 712 MB (footprint 1742, 1708 y 1688 MB).

**Pendiente:** captura útil de los chorros y pinchos de StD, que el render use `r_flameScaler`, water sheeting y rumble, ragdoll de cliente (gib), estela LGS sin cheat, tex.pkg y probar en el Fold.

**E2a, 2ª pasada (pendientes de M7 y radios):**
- Radios de Brock (`zombie_temple_sq_brock.gsc`, 9 `sq_radios`): la 1 al empezar (`vox_radio_egg_0`) y la 2 tras OaFC (`radio2_override`, `vox_radio_egg_1a`), con «use» real; las demás salen por el mismo `create_radio` al cerrar cada etapa. No hay más huevos en el mapa (sin KZMB ni fonógrafos).
- Vapor del Napalm a la altura del agua (`_napalm_zombie_RunSteamEffects`): `CM_GetWaterHeight(pos, 200, -200)` cada 0,1 s, `napalm_feet_steam` que sigue al zombi en x/y; probado en la cueva inundada (agua a z −456). El overlay `r_flameScaler` sube de 0,30 a 0,91.
- Pendientes de M7: hechos monos/Shrieker, `script_model` de servidor (S1), clientflags 6-9 y WF, vapor; parcial `r_flameScaler` y estela LGS (sin cheat pide cambiar al rayo reductor, que el guion no sabe hacer); no: `setshaderconstant`, fxanim, vibración, muñeco del géiser (co-op), dvars de cielo/exposición, tex.pkg y Fold. Tabla en `docs/evidencia/e2a/LEEME.md`.
- StD: captura del túnel (`std_tunel.jpg`); el chorro apenas se distingue.
- No hecho: el paso `zmb_napalm_step` (`ent.step_sound`) necesita un gancho en `PlayAIFootstep`, que E2b tiene sin commitear en ese mismo sitio.
- Error del mono en `zombie_temple_ai_monkey.gsc:1242`: era del PORT, no del original. zdec `GScr_GetGenericField` leía el campo `model` (F_MODEL, 16 bits) con un solo byte, así que los modelos con índice ≥ 256 devolvían otro nombre. Los power-ups de Shangri-La tienen índices 255-261: `zombie_ammocan` = 258 se leía como 2, `zombie_power_lever_handle`. Con eso `self.model` no coincidía con ningún `model_name` y `currentPowerUp` quedaba undefined. Arreglado en zdec 6cc2a1e, con una línea (lee `*(unsigned __int16 *)`, igual que la copia de F_MODEL). Con el mono robando power-ups del devgui: antes, el error en cada robo; después, 0 (`docs/evidencia/e2a/mono_powerup.log`). No va a `selftest_conocidos.txt`. Afecta a cualquier GSC que lea `.model` de una entidad con índice de modelo ≥ 256. Selftests de 240 s después del arreglo (binario de un worktree limpio): Shangri-La PASA (ronda 3, 773 MB RSS), Kino PASA (ronda 3, 602 MB) y Five PASA (ronda 3, 716 MB); ver `docs/evidencia/e2a/selftest_*_3.txt`.

## Resultados OLA E2b (Call of the Dead completo, zombie_coast), 2026-11-18

Commit local `99f2ef0` en harness2, sin push. Evidencia y tabla por elemento en `docs/evidencia/e2b/LEEME.md` (capturas 01-08).

- Hecho en el cliente (`maps/h19_zombie_coast.cpp`, reproduce el .csc):
  - escarcha del agua helada (flags 5/6/7, `generic_filter_frost` invade/retreat, freeze);
  - tirolina: FOV 65→55, temblor y vuelta al FOV;
  - electrocutado del jugador (rumble) y de los zombis (`buff_electrified`);
  - director: luz `tag_light` por fases (docile, light_big con ira, light, blink), ira `ZDA` con Earthquake 0,4 / 1,7 s, pasos `fly_step_director_`, FX de muerte;
  - `snd_futz` con `dclm`/`dmad`;
  - fxanims de la grúa (4 ganchos) y de los 2 botes salvavidas.
- Funciona por el GSC sin cambios: el lanzador (flinger) y los huevos corriente/timón/EOT, ffs, cancer (exploder 780), hgs (exploder 770), el huevo de música (3 meteoritos, `WAVE -> EGG`) y las radios 0 a 3.
- Parcial:
  - aries, 2 de 4 fuentes: la 1 y la 3 dan CanDamage 0 desde todos los puntos probados;
  - radio 4, que no se disparó.
- No probados: aca, pisces, leo, entrega y capricorn, porque necesitan hgd.
- No aplica:
  - virgo, denlo y libra, que son de co-op;
  - el jugador falso de tirolina y del lanzador, que solo se ve en otros jugadores;
  - el lander, que es de Ascension.
- Perros: no, como el original.
- Hunks comunes, todos en el commit:
  - `h7_gfx`: `GenericFilterPasses` sustituye a `RB_GenericFilterFX` de zdec, que guardaba un puntero en un int de 32 bits y daba SIGSEGV en arm64. `H7_FILTER=0` lo apaga.
  - `h5_fx`: `H5FX_Earthquake`, el Earthquake de los scripts de cliente, en el mismo hueco que EV_EARTHQUAKE.
  - `h5_audio_cl`: `H19_AIFootPrepend` débil en `PlayAIFootstep`. E2a lo puede usar para `zmb_napalm_step`.
  - `h7e_light`: `H19_ModelBones`, los huesos de los modelos de cliente.
  - `h5_weapon` y `h5_play`: acciones `jump`, `melee` y `frag` de H5_TIMED con `g_h5eBtnUntil`. E3a lo reutiliza para `tact`.
  - En `h5_play`, `h5_weapon` y `h7e_light` solo entraron mis líneas. Los cambios de E3a/E3b siguen sin commitear en el árbol.
- Arreglos:
  - `FollowTagFx` vuelve a lanzar el FX si el hueso salta más de 256 u y descarta NaN. Sin esto, tras la muerte del director (se teletransporta) se colgaba al 100 % de CPU en `FX_SpawnTrailLoopingElems`.
  - La granada frag se lanza al soltar el botón (`frag 300`).
- Selftest (OSUF=e2b), todos PASA con 0 errores nuevos:
  - Coast, 180 s: RSS 743 MB, footprint 1724 MB;
  - Five, 120 s: RSS 707 MB, footprint 1680 MB;
  - Kino, 180 s: RSS 749 MB, footprint 1709 MB.
- Pendiente:
  - aries 1 y 3, y el resto de la cadena con hgd;
  - radio 4;
  - FX de explosión de la granada, que falta en h5_fx (hueco común);
  - FX de cliente de las armas maravilla.

## Resultados OLA E3a (Ascension completo, zombie_cosmodrome), 2026-11-18

Rama `wip/checkpoint-e3` de harness2: checkpoint f01804f (código) y cierre 08a5653, sin push. Evidencia, tabla por elemento y guiones en
`docs/evidencia/e3a/LEEME.md` (capturas 01-10).

- Hecho y probado en el Mac:
  - lander: llamadas y viajes comprados (1→5, 3→5, 4→5), puertas, luces, pantallas, motores, letreros del cohete y sacudidas de cliente
    (`lander_rumble_and_quake`, bandera 7);
  - cohete: panel, despegue (exploder 5701, Earthquake) y RX al derribarlo con la ray gun;
  - Pack-a-Punch: se abre como el original (3 viajes + lanzamiento) y la compra funciona;
  - centrífuga: luces (bandera 11) y giros del servidor;
  - agujero negro (Gersh) del CSC en `maps/h19_weap_black_hole_bomb.cpp`, común con Moon (`H19_BhbFrame`, `H19_BhbInside`);
  - huevos: radios 1-6, osos ×3 (`mus_egg`), muñecas, y la cadena de Samantha 1-6 entera, con la recompensa (Death Machine) y el grito
    "sia" con su sacudida.
- Superficie lila: no es un fallo del render. Es el color de fondo detrás de geometría con backface culling, visto con la cámara dentro
  de un sólido (`tpl` dejaba al jugador atascado). Desde suelo válido no aparece.
- Monos espaciales: sí y funcionan. Gorila cósmico: no, tampoco en el original. Perros: no, como el original.
- No: `PlayRumbleOnEntity` y `snd_set_snapshot` (no hay en el arnés). Teléfonos rojos sin probar (salen al azar).
- Hunks comunes:
  - `h19_mapcl.cpp`: declaración y llamada a `H19_BhbFrame` al principio de `H19_FootFxFrame`;
  - `h5_weapon.cpp` y `h5_play.cpp`: acciones `tact` (bit 15) y `weap NOMBRE` de H5_TIMED (`g_h5eWeapReq`).
- Guion: `usetn pf21_auto265` compra el viaje del lander; `zombie_cheat 1` apaga `player_too_many_weapons_monitor` (con el devgui de
  mejora quitaba armas y puntos); las letras de LUNA se cogen en el aire y solo si el lander fue llamado.
- Selftest (OSUF=e3a), todos PASA con 0 errores nuevos: Ascension 180 s (RSS 788 MB, footprint 1736 MB), Five 120 s (704/1674),
  Moon 180 s con `H5_PLAY_SHOT=45` (761/1715).
- Tras el parón: hay que volver a montar `bo1maps_m9.sparsebundle`. El assert de `r_state.h` no sale en Ascension; el código que pone
  constantes de color del cielo (`H7E_DrawSkybox`) es de E3b.

## Resultados OLA E3b (Moon, zombie_moon)

- El código entró en el checkpoint f01804f; la validación es el commit 497ebcf (vacío), sobre wip/checkpoint-e3. Evidencia: docs/evidencia/e3b/LEEME.md.
- Hecho:
  - Cielo. `H7E_DrawSkybox` es común (h7e_light) y `world_h4` lo llama antes del mundo: es el R_AddSkyboxModel del original, con los vértices locales y la viewproj de solo rotación. La matriz de color de `r_skyColorTemp` va en `COLOR_MATRIX_R/G/B` del estado de origen (`R_SetCodeConstant`). Antes la ponía `R_SetInputCodeConstant`, que dispara el assert `R_IsChangeablePixelShaderConst` (era mío). `SKY_TRANSITION` sale de `r_skyTransition`. Hay estrellas en la Luna y cielo terrestre en NML; Kino y Five también dibujan su skybox.
  - Casco: filtro, overlay y sonidos. Arreglo común en h7c_gfx/h5_weapon: `CG_RegisterWeapon` antes de cambiar de manos, y las manos se actualizan antes de la animación.
  - Excavadoras, en el cliente: marcha, brazo, FX en huesos y temblores.
  - QED y Gersh, lanzados.
  - Wave Gun en modo pistolas: el impacto es MOD_IMPACT, `DoDamage(health+666)` mata y se ven los rayos.
  - Perros: sí, salen en NML y funcionan.
  - Error del huevo: lo arregla zdec d7f3cd1 y se quitó de selftest_conocidos.
  - Huevos por el GSC: música (3 meteoritos, `WAVE -> EGG`, mus_egg), 8 bits (3 avisos y canciones) y radios 1 y 2.
- Parcial:
  - La Tierra se ve tenue.
  - Excavadoras: no se probó la brecha (unos 4 min) ni el hacker.
  - Wave Gun en modo microondas (apuntando): el código de clientflags 6/9 está, pero el arnés no llega a apuntar con el arma dual.
  - Radios 3 a 5, carrete y datalogs: sin activar desde los puntos probados.
  - Vibración: solo se cuenta, porque el Mac no tiene rumble.
- No:
  - cadena completa de Richtofen (ctvg necesita online y otros mapas);
  - Quads y astronauta sin ver en estas partidas;
  - Nova sin probar.
- Selftest OSUF=e3b, todos PASA con 0 errores nuevos:
  - Moon, 180 s con `H5_PLAY_SHOT=45` como argumento: RSS 760 MB, footprint 1714 MB;
  - Five, 180 s: RSS 710 MB;
  - Kino, 180 s: RSS 743 MB.
  - Moon con el reparto por defecto (SEG/3) da 2 capturas, porque en NML no cambia la ronda, y el selftest la marca FALLA aunque no haya errores.

## Resultados OLA F3 Comun (motor común), 2026-11-23
Rama wip/checkpoint-f1 de harness2; el código está en a14d056. La evidencia está en docs/evidencia/f3_comun/LEEME.md.
- **Emisores de _audio.csc, comunes.** Están en maps/h19_snd_emitters.cpp y se activan en todos los mapas con sus datos originales (random/looper/line_emitter, script_int, toggle por notify, punto más cercano de la línea). Shangri-La deja de tener su copia propia. Se comprobó en partida en Der Riese, Kino, Moon, Shangri-La y Call of the Dead.
- **Vídeo de carga.**
  - h22_codec es portable: demuxer WebM propio, libvpx VP9 y libopus, enlazados en estático vía H22_DEPS o Homebrew.
  - h22_video lo reproduce después de calentar los pipelines, con el audio como reloj, letterbox y salto con tecla o clic.
  - Se degrada sin vídeo, sin ventana, sin decodificadores o en el proceso del menú.
  - En Mac funciona. En Android falta compilar libvpx y libopus y llamar a H22_VideoSkip desde el toque.
- **CPU.** H4_Frame en Kino baja de 8,89 a 7,89 ms y en Moon de 9,02 a 7,95 ms. Se consigue con getenv cacheados, trace sin formateo cuando está apagado y h0_stub_log con atajo por puntero. El comportamiento no cambia.
- **Refactor vision/createfx/ambient de maps/h19_*.cpp: no hecho.** Los agentes de mapa siguen editando esos ficheros y h19_cfx.cpp (F1) se solapa con él.
- **Decisiones pendientes de producto:**
  - cómo llevar libvpx y libopus a Android: fuentes en third_party o .a del NDK precompilados;
  - si el vídeo se reproduce bloqueando antes de la carga (como ahora, según el contrato M0) o durante la carga, como el original.

## Resultados OLA F2 Visual (común a todos los mapas), 2026-11-23

Código (ya dentro del checkpoint `a14d056`, rama `wip/checkpoint-f1` de harness2; recompilado y validado hoy en el Mac):
- `maps/h19_weap_cl.cpp` (nuevo, `H19_WeapClFrame` desde `H7E_ClientFrame`): (1) caja misteriosa: con la bandera de cliente 15 del
  `chest_box` el arma sube 64 u y cambia 39 veces con las esperas del CSC; lista de armas leída de `include_weapon` del `<zona>.csc`
  (sin copiar números), modelos de doble empuñadura y `useweaponhidetags`; (2) CG_Missile: modelo del proyectil y estela en `tag_fx`
  para todo ET_MISSILE vivo, luz intermitente de la ballesta explosiva y el semtex; (3) FX de vista de la Wunderwaffe (tubo cada 0,1 s
  según munición, raíl cada 8-12 s) y de la Thundergun (celdas y vapor al cambiar la munición).
- `h5_fx.cpp`: EV_GRENADE/ROCKET/FLASHBANG/CUSTOM_EXPLODE con impacto por superficie (`CG_ImpactEffectForWeapon`) y
  `projExplosionEffect` (2-5 según la parte del CUSTOM). Arreglo de `ServerFrameEvents`: `G_ExplodeMissile` crea la entidad del evento
  con `G_Spawn` en el mismo frame y la primera vista se tragaba el evento; ahora una entidad nueva con `r.eventTime` de <=100 ms
  parte de la secuencia 0 (como CG_ResetEntity con EVENT_VALID_MSEC).
- `h7e_light.cpp`: `H19_ModelHide`, `H19_ModelHideParts` (hideTags por superficie) y la llamada a `H19_WeapClFrame`.
- Interruptores: `H19_WEAPCL=0`, `H19_BOXCL=0`, `H19_MISSILE=0`, `H19_VMFX=0`, `H5FX_EXPLODE=0`.

Pruebas dirigidas (evidencia en `docs/evidencia/f2_visual/`, guiones `t_factory.sh` y `t_cosmo.sh`):
- Der Riese: caja (37 ciclos, arma visible), Wunderwaffe (tubo, raíl, rayo), granada alemana en vuelo y su explosión, ray gun con
  `misc/fx_exp_raygun_impact` (3 explosiones).
- Ascension: caja (arma flotando sobre la caja abierta), Thundergun (celdas, fogonazo), frag con `fx_trail_grenade` y
  `fx_grenadeexp_concrete_1`, ballesta explosiva (luz del virote y explosión).

Rendimiento (selftest 120 s, mismo binario, apagado `H19_WEAPCL=0 H5FX_EXPLODE=0` frente a encendido; H4_Frame medio):
Der Riese 17,75 -> 14,67 ms; Ascension 22,52 -> 21,82 ms (ruido del Mac cargado: sin regresión). Footprint/anon pico
1566 -> 1567 MB y 1736 -> 1737 MB. Los cuatro PASAN.

No hecho: trazadores (el arnés no simula balas de cliente), FX de gibs/congelador (faltan `character/clientscripts/*.csc` en el
volcado), sonidos (agente de sonido). Aviso: el selftest de Five (mapa por defecto) cae a los 3 s en `PortalFrame`
(`maps/h19_zombie_pentagon.cpp`) -> `H19_PlayFx` -> `FX_SpawnEffect` con todo lo mío apagado: no es de esta ola.

## Resultados OLA F1 Riese+Temple (restos de Der Riese y Shangri-La), 2026-11-23

Evidencia en `docs/evidencia/f1_riese_temple/`: LEEME.md con una tabla por elemento, los guiones `r*.sh` y `t*.sh` y sus logs. Binario `out_vk_f1rt3_h5`, compilado sobre el checkpoint `a14d056` (rama `wip/checkpoint-f1`). El GSC original queda sin tocar. Las pruebas largas se cortaron a petición del usuario: el resto se probará en el Fold.

**Hecho y probado en partida (con «use» y disparos reales):**
- Der Riese:
  - oso de perks a tiros (`object_hit` + `sam_fly_first`; la pose sale de un barrido de 48);
  - `phono_one`;
  - `trig_ee` (MoveZ 69 → 59, medido con `entpos`);
  - flytrap.
- Shangri-La:
  - radios 3, 5, 6, 7 y 8 con f1rt3; las 2-8, en la partida t1 previa;
  - recompensa anti115 (todas las ventajas);
  - radio 9 completa: `picked_up` → la placa en solitario (`requiredPlayers` = 1 por sorteo) → escaleras → 60 s → flush → la radio baja la escalera → `vox_radio_egg_8`;
  - eclipse con SetSunlight y `r_lightTweakSunLight`; las capturas del día y del eclipse tienen la misma pose.
- zdec b245787: `givegamerpicture` es un método vacío, como 0x00651a30 en el SP. Así la recompensa ya no da error de script: 0 errores.

**Implementado; no se ve en el harness:** zombify de Der Riese. El `9` y el FX `zombie_grain` llegan, pero el FX es una nube de partículas (elemType 6, `R_AddParticleCloudToScene`) y el harness no dibuja nubes. Es un hueco común del render. En el original, además, el servidor no lo manda (`zombify_player` = false).

**Comunes (hunks mínimos, ya en a14d056):**
- `h5_weapon.cpp`: acción `entpos` y variable `H5E_SEEMASK` para `tpsee`.
- `world_h4.cpp`: el sol usa `R_SetSunLightOverride` y `R_UpdateLightsFromDvars` cuando cambia `r_lightTweak*`, igual que `R_UpdateFrameSun` / `R_UpdateFrontEndDvarOptions`.

**No se puede ahora (con la causa en el LEEME):**
- `r_flameScaler`: falta el código SP que lo lee y no hay ejecutable SP.
- Water sheeting y `r_poisonFX`: son postprocesos de `RB_*` que el harness no tiene.
- `setshaderconstant` por entidad, fxanim, `r_exposureValue` (va por la ruta refdef), rumble y ragdoll.
- El muñeco del géiser solo existe en cooperativo.

**Pendiente:**
- Repetir las radios 2 y 4 con f1rt3: su ventana en el guion es de unos 5 s.
- `zmb_napalm_step`: necesita un gancho en `PlayAIFootstep`.
- Nubes de partículas en el render común.
- Selftests de 180 s de Shangri-La, Der Riese, Five y Kino: se harán en el Fold.

## Resultados OLA F1 Mapas pequeños (Five, Kino, Nacht, Verrückt), 2026-11-23

Evidencia e inventario completo: `docs/evidencia/f1_small_maps/LEEME.md`. Código: `maps/h19_cfx.{h,cpp}` (nuevo, createfx de cliente compartido), `maps/h19_zombie_pentagon.cpp` y `maps/h19_zombie_theater.cpp`. Commits: el WIP a14d056 (código de F1 mezclado con el de otras olas) y 7b2a3ae (arreglo de PortalFrame), los dos en `wip/checkpoint-f1`.

- **Hallazgo principal**: Five y Kino no dibujaban NADA del createfx de cliente (372 y 190 oneshotfx) y perdían todos sus exploders (39 y 58). Ahora `h19_cfx.cpp` reproduce `_fx.csc` (oneshot con `delay`, loopfx y exploders con `cannon_effect` y `exploder_delay`) leyendo los rawfiles, sin copiar números. Nacht y Verrückt ya tenían su propia copia (M3/M6), que no se ha tocado.
- **Five, hecho y probado**: createfx, exploders 2000/2001/3500, portales (pack siempre encendido; la clientflag 5 cambia a normal con la corriente), FX de la trampa `nhe` (pieza, batería y USE real: «The trap is active.»), parpadeo de ventajas y teléfono 1 del huevo.
- **Five, hecho sin probar**: `cool_fx` (20 s), `ae1` (flare) y trampa `she`.
- **Five, teléfonos 2 y 3**: no responden en el harness; causa abierta. Pendiente para el Fold.
- **Kino, hecho y probado**: createfx, exploders (teletransporte, lámparas `tl*`, quad), salas del huevo con su visión (4 `trigger_eeroom_visionset`), huevo de los 3 meteoritos (música `EGG`), radio, retrato, caja abierta y trampa `e1`.
- **Kino, no se puede**: la extracam (falta una segunda cámara de render).
- **Nacht y Verrückt**: sin cambios de código; el cliente ya cubría lo de CSC. Sus huevos (`evt_egg_killme`, sillón, megafonía, `the_numbers`) y el armario de Nacht quedan sin probar, porque se pararon las pruebas largas en el Mac. Pasan al Fold.
- **Arreglo**: el portal del pack se lanzaba antes de que corriera el reloj de FX, lo que daba un SIGSEGV en el selftest de Five. Ahora espera a `t0`.
- **Pendiente**: selftests de los cuatro mapas con 7b2a3ae.

### OLA F3b (2026-11-23): decisiones del usuario aplicadas
Commits: harness2 b351449 (wip/checkpoint-f1) y nativeapp 3d5d0a1. Evidencia en docs/evidencia/f3_comun/LEEME.md §5.
- **libvpx 1.16.0 y opus 1.6.1** van como fuentes en native/third_party (con origen y sha256 en VERSION_BO1.txt). build_h22deps.sh, llamado por build.sh, las compila para el Mac (arm64-darwin22) y para Android (NDK arm64, con NEON). Avisos de licencia en harness2/avisos_terceros/ y dentro del APK (res/raw/avisos_terceros.txt).
- **Vídeo durante la carga**, como R_BeginRemoteScreenUpdate del original:
  - lo decodifica un hilo propio y el audio sale por el dispositivo de sonido del juego;
  - se presenta cooperativamente en las lecturas de zona, y con un hilo presentador durante SV_SpawnServer;
  - H5G_Run, al acabar la carga, deja que siga hasta el final o hasta que se salte;
  - el contrato M0 bloqueante se mantiene (sin H5_GAME, o con H22_BLOCK=1).
- **Saltar el vídeo:** en Android, toque o tecla real (H22_VideoSkip, con los eventos bombeados durante la carga); en el Mac, tecla o clic.
- **Probado:** Mac (Kino, selftest PASA) y Fold (Kino por log: vídeo entero de 30 s durante una carga de 2,9 s).
- **Coste:** unos 0,3 s más de carga de zonas en el Mac. Queda un hueco sin imagen de hasta 0,4 s en el Mac y 0,6 s en el Fold (antes de la primera lectura de zona y en H4_Setup).
- **Refactor del punto 4:** cancelado por ahora (lo decidió el usuario).

## Resultados OLA F1 Coast+Cosmodrome (restos de Call of the Dead y Ascension), 2026-11-23

El commit `b624eff` (harness2, rama `wip/checkpoint-f1`) añade lo siguiente.

En `h5_weapon.cpp`, cuatro acciones nuevas de `H5_TIMED`:
- `acude`: va con USAR al bucle de sonido que aparece junto a un punto.
- `tpdmg TN IDX [R [RMIN]]`: busca un suelo desde el que el `CanDamage` de G_RadiusDamage alcanza el trigger.
- `dispara`: apunta y dispara al actor más cercano, sin jefes invulnerables.
- `municion ARMA N`: llama a `Add_Ammo`.

En `h19_zombie_cosmodrome.cpp`, `snd_set_snapshot` → `SND_SetSnapshot(SND_SNAPSHOT_SCRIPT)` en `sia`.

La evidencia está en `docs/evidencia/f1_coast_cosmodrome/LEEME.md`. El usuario cortó las pruebas largas en el Mac, y lo que queda se prueba en el Fold.

**Probado:**
- Radio 4 (`vox_radio_egg_4`).
- Fuentes de la granada santa 285 y 286, la «1» que antes fallaba incluida (`zmb_wizzybizzy_explo`).
- Teléfono rojo egg_phone_1 (`vox_redphone_egg_1`) con `acude`.
- Snapshot `zmb_samantha_scream` 6 s y vuelta a `default`.

**Implementado sin probar:**
- Fuente 287 (bidón de la playa). Fallaba por falta de granadas, porque solo se empieza con 2; ahora el guion repone con `municion`.
- Fuente 315 y, a partir de ahí, hgd → aca → submarino → leo → entrega → capricorn. El guion `guion_coast_cad.sh FIN=1` ya está corregido: una compra por arma, Mule Kick y `dispara` sin el Director.

**Falta:**
- Los teléfonos 2 y 3. Solo sonó uno en 915 s, en la ronda 1 con modo dios. Hay que leer `init_redphone_eggs`; quizá espere un cambio de ronda.

**No aplica:**
- virgo, denlo y libra son de cooperativo.
- `PlayRumbleOnEntity` queda como no-op documentado, porque el Mac no vibra.

## Resultados OLA F1 Moon (restos de zombie_moon), 2026-11-23

- Commit local en `wip/checkpoint-f1` (harness2). Evidencia y causas en docs/evidencia/f1_moon/LEEME.md; guiones en `guiones/`.
  La ola se cortó por cambio de plan: lo que falta se prueba en el Fold.
- **Probado**:
  - Excavadoras de punta a punta y brecha del biodomo a ~279 s: BIO, exploders 200/111, gravedad 136.
  - Astronauta en la ronda 1 y quads desde la ronda 2-3 (hasta 7).
  - Radio 1.
  - Datalogs 1 y 2 (el carrete se coge y se lleva al reel-to-reel).
- **Tierra tenue**: es la niebla volumétrica de la luna (maxOpacity 0,95) sobre `mc_unlit_blend`. Con la fórmula original también
  queda tenue, así que no se cambia sin captura de referencia.
- **Implementado sin probar**:
  - Modo alterno de la Wave Gun: `h5_play.cpp` manda `cmd->lastWeaponAltModeSwitch`; sin él, `PM_Weapon_FinishWeaponChange` deja el arma en 0.
  - Hinchado `microwavegun_bloat`: `H19_ActorShaderPush/Pop` → `scriptVector3`.
  - Diag `XAnimInfo libres`.
  - Guiones corregidos:
    - hacker: el devgui se perdía porque `open_sesame` borra el dvar al acabar;
    - radio `window`: no se puede romper su cristal;
    - Nova 6 en gravedad normal (`tf.sh`).
- **Falta**:
  - Hackear la consola con el hacker.
  - Radios 2-5 y datalogs 3-6: `tpsee` no halla punto en las radios 3-5 ni en el tercer carrete.
  - Ver el hinchado y el gas Nova 6.
  - Pool XAnimInfo (4096) agotado con la Wave Gun dual: aborta en el stub `FS_FOpenTextFileWrite`.
  - Selftest Moon/Five/Kino de esta rama.

## Resultados OLA T1 tex.pkg+sonido (los 10 mapas), 2026-11-23

Evidencia, tabla por mapa y cómo reproducirlo: `docs/evidencia/t1_texpkg/LEEME.md`. Commit local harness2 `5d922a9` (sobre
`072cead`): `maps/map_pipeline.sh` y `maps/texpkg_cover.py` (nuevo).

- **Hecho**: `tex.pkg` y `h6a/wma_adpcm.pak` de los 10 mapas: Five (en la base), Kino, Nacht, Verrückt, Der Riese, Shi No Numa,
  Shangri-La, Call of the Dead, Ascension y Moon.
  - tex.pkg: 171-231 MB; pak: 55-80 MB.
  - Tiempos en el M1 por mapa: `pak` 28-37 s, `texpkg` 98-182 s, `verify` 75-208 s.
- **Validado el arreglo f25ea29** (mkdir de la carpeta rec): Nacht graba 12043 niveles y el paquete se abre y se usa.
- **Criterio de cobertura**: en una partida de verificación con otro recorrido, con la configuración del Fold (Alto, maxTex 2048,
  `V9_MAX_MB` 1024), los niveles que faltan en el paquete tienen que ser 0. Resultado: 0 niveles y 0 texturas que caen a RGBA8 en
  los 10 mapas, y 0 relocks sin acierto.
- **Memoria de texturas** con y sin paquete: 216-276 MB frente a 711-781 MB. El RGBA8 de respaldo baja de 680-753 MB a 0.
- **Cambios en `map_pipeline.sh`**:
  - graba con un config.cfg propio (`H10_CFG`: maxTex 2048, picmip 0). Antes mandaba el de la carpeta, con 1024, y `V9_MAXTEX=512`
    no hacía nada;
  - presupuesto de 8000 MB, para que la degradación no quite mips antes de grabarlos;
  - recorrido `TOUR` con devgui y `tpdmg` por máquinas, cajas, puertas y escombros;
  - subcomando `verify` nuevo;
  - `V9_TEXPKG` explícito: con `P3_GAMEDATA` apuntando a la carpeta del mapa, h18 no lo fija.
- **Hallazgo**: la grabación depende de la carga (`Materialize` al tener todos los niveles), no de lo que se dibuja. El recorrido
  apenas cambia nada: los mismos niveles con 60 s sin guion, con 100 s con guion y en la verificación. Los FX de huevos, trampas y
  armas van en el fastfile del mapa.
- **Fallo encontrado (no es del tex.pkg)**: Kino cae con el piloto en 3 de 5 partidas con guion, a los 21-25 s. Es un abort en el
  stub `FS_FOpenTextFileWrite` desde `XAnimAllocInfoWithParent`: el pool XAnimInfo agotado, como en Moon, pero sin Wave Gun. Puede
  ser el «reinicio limpio a los ~87 s» de Kino en el Fold (OLA 18).
- **Fold** (sin lanzar la app): `files/tex.pkg` (Five), `maps/zombie_theater/tex.pkg` y `maps/zombie_moon/tex.pkg` copiados con
  `deploy_data.sh --push`, con tamaño y md5 comprobados. Los paks ya eran idénticos.
- **Pendiente**:
  - probar en el Fold que Kino, Moon y Five usan el paquete (log `[v9] paquete de texturas ... abierto`, VmRSS);
  - el pool XAnimInfo en Kino;
  - que `deploy_data.sh` no copie `.DS_Store`;
  - el P3 por defecto del pipeline (out_vk_m0_h5, del 17-11).

## Resultados OLA U2 menú (menú original en el APK y controles táctiles en partida), 2026-11-23

Ramas `wip/menu-apk`: harness2 `0c907bd` (menú) y `f88c81f` (táctil); nativeapp `4a35125` y `3b3db5a`. Sin push y sin tocar `main`. Evidencia y capturas en `docs/evidencia/u2_menu_apk/LEEME.md`.

**Menú**
- La app arranca en el menú h21. El marcador de un solo uso `players/bo1_launch.txt` hace que el siguiente arranque entre directo al mapa. Salir de la partida vuelve al menú.
- MISSION SELECT pasa a dos columnas en el Fold plegado. Tiene botón START.
- Descripciones de los 10 mapas sacadas de las zonas. Las de WaW usan claves `WAW_MENU_ZOMBIE_*_DESC` y se carga primero el `en_patch.ff` más grande.
- Co-op local como hueco «NOT AVAILABLE».
- Teclado en pantalla para el nombre y Atrás.
- Versión 0.2.0 (versionCode 2).

**Controles en partida (`h23_touch.cpp`)**
- Implementan `DISENO_TACTIL.md`: stick flotante, mirar, disparo mantenido, mira como interruptor, cuchillo, salto, postura, recuadro de arma (tocar = recargar, deslizar = cambiar), granadas con icono y número, Usar solo con `ps.cursorHint`, pausa y puntos arriba a la izquierda.
- Los puntos y la munición del HUD original se esconden: `competitivemodescores` se saca de pantalla y se pone `ammoCounterHide`. `H23_HIDEHUD=0` los deja.

**Customize HUD**
- La pestaña CONTROLS de las opciones ejecuta `h23_customize`.
- Permite arrastrar, cambiar el tamaño (− / + y pellizco), restablecer y activar Auto-Aim.
- Hay dos perfiles (plegado y desplegado), guardados en `players/bo1_touch.cfg`.
- Auto-Aim: un giro de vista de 0,12 s hacia un zombi visible a menos de 8° y 1200 u al activar la mira. No toca física ni daño.

**Pruebas**
- En el Mac, sin ventana y a los tamaños del Fold: `h21_menu_test.sh` y `h23_touch_test.sh`, con toques simulados. Pasan todos los pasos.
- Auto-Aim solo se ha probado sin objetivo.

**APK**
- Instalado en el Fold sin lanzarlo.
- SHA-256 del APK: `820a7b4b…e011e9`. SHA-256 de `libmain.so`: `f0fe0814…6c086820`.

**Decisiones**
- La mira es un interruptor (decisión del usuario, distinta del PC).
- Los puntos y la munición se mueven a los controles, como en la APK móvil, en vez de duplicarlos.
- Customize HUD se abre desde la pestaña CONTROLS original en vez de desde un menú nuevo: así se respeta Options > Controls.
- Interior en vertical: se mantiene la capa DS antigua.

**Pendiente**
- Probar todo en el Fold con dedos reales.
- Auto-Aim con objetivo.
- Instalar los 8 mapas que faltan en el móvil.
- Fusionar `wip/menu-apk` a `main` cuando el usuario lo apruebe.

## Resultados OLA S-selftest (selftest de 180 s de los 10 mapas sobre main), 2026-11-23

Evidencia: `docs/evidencia/s_selftests/LEEME.md` (tabla por mapa, `cifras.txt`, resúmenes y capturas).
- **Configuración:**
  - harness2 `main` 10b0829, zdec b245787, binario `OSUF=ss`;
  - `selftest_mac.sh` de 180 s con piloto y modo dios, con el `tex.pkg` de T1 y los topes del Fold (640 MB, maxtex 512, 200 MB/s);
  - un mapa cada vez con el candado de GPU; salidas en el disco externo.

**Resultado: los 10 PASA**, todos con 0 señales, 0 errores nuevos y 0 errores de GSC.
- Moon con `H5_PLAY_SHOT=45` (NML no cambia de ronda; igual que en E3b).
- Verrückt al 2.º intento: el 1.º solo falló por capturas, porque el piloto no acabó la ronda 1.

**Cifras:**
- **Memoria:** RSS pico de 685 a 805 MB; footprint/anon de 913 a 1141 MB.
- **Texturas:** de 216 a 276 MB, con 0 RGBA8 de respaldo y 0 relocks sin acierto; el `tex.pkg` se abre en los 10.
- **Coste del frame en el M1:** `H4_Frame` de 4,1 a 11,1 ms, unos 90-240 fps sin vsync.
  - Coast (4 ms) no vale como medida: el piloto se queda sin munición mirando al jefe.
- **FX:** de 108 a 189 efectos precargados, ninguno falla.
- **Sonido:** todo el xWMA sale del pak (ninguno fuera); 37-74 voces máximas.
- **Pool XAnimInfo:** el mínimo de entradas libres es 3870 de 4095 (Moon).

**Fallos arreglados (commits locales en harness2 `main`):**
- **6b90fe7**: los emisores `looper` / `line_emitter` de `_audio.csc` (F3) gastaban un playback cada uno, con `playloopsound` en
  entidades falsas. Five (213 bucles) agotaba los 0x94 y daba «ran out of playbacks» ×67, con lo que el selftest FALLABA.
  - Ahora usan `SND_PlayLoopAt` / `SND_PlayLineAt` / `SND_Stop*At`, como `CScr_SoundLoopEmitter` / `CScr_SoundLineEmitter`. Son ranuras
    del motor que `SND_UpdateStaticSounds` actualiza sin gastar playbacks.
- **6d19c11**: la caída de Kino y Moon con piloto **no era el pool XAnimInfo**, sino el stub `FS_FOpenTextFileWrite`.
  - `XAnimAllocInfoWithParent` llama a `DB_LogMissingAsset`, que escribe `missingasset.csv`, cuando una xanim es la de por defecto. Pasa
    con las muertes genéricas `exposed_death*` y `ai_deadly_wounded_torso_hit`, que el ff del usuario no trae.
  - Ahora `iwd.cpp` implementa `FS_FOpenTextFileWrite`, `FS_FOpenFileAppend` y `FS_Write`: escriben en la carpeta base de datos, con eco
    `[FS]`, y devuelven 0 si no se puede abrir, como el original.
  - Kino con el recorrido de T1: caía en 1 de 6 partidas antes y PASA en 4 de 4 después, aunque esa rama se ejecutó 5 veces. Moon
    `te.sh` (Wave Gun dual) termina sin caer.
- **10b0829**: diagnóstico. `XAnimInfo libres` en `[H5F]`, y `[H5XA]` con `H5_XADIAG=1`: reparto por entidad, picos y `SIGABRT`.

**Decisiones:**
- Se escribe el fichero real en lugar de devolver 0 siempre, porque así queda el rastro de los assets que faltan, como en el original.
- Se descarta subir el pool XAnimInfo (`bo1_mod_scriptvars`): no hay pico ni fuga que lo justifique.
- El selftest no se cambia por los casos de pocas capturas: Moon ya usaba `H5_PLAY_SHOT=45`.

**Pendiente:**
- Pasar los selftests en el Fold.
- Kino y Moon en el Fold con la caída arreglada (hay que recompilar el APK con 6d19c11).

## Resultados OLA U2b (teclado del nombre y «Loading shaders»), 2026-11-23

Ramas `wip/ui-fix`: harness2 `071eb7e`, nativeapp `2ceb81f`. Sin push y sin tocar `main`. Evidencia en `docs/evidencia/u2b_arreglos/LEEME.md`.

**Teclado del nombre**
- Causa, en el logcat del Fold: `showSoftInput ... NativeContentView is not served`. Android 17 solo abre el teclado para un editor de texto con foco.
- Arreglo: `java/app/bo1native/Ime.java` (única clase del APK, `hasCode=true`) pone un EditText invisible con foco y le pide el teclado. `ime_android.cpp` copia el texto a `H21_SetName` en cada frame. «Listo», Intro, Atrás o cerrar el teclado terminan como Intro.
- Probado en el emulador (API 37, Gboard) con `tests/ime_test`, a 2092×1080 y 2208×1840.

**Loading shaders**
- El menú ya no precompila.
- En la partida, el vídeo de carga arranca antes y el precompilado corre debajo, bombeando el vídeo y sin barra. La barra solo sale si no hay vídeo.
- `H6_SavePipelines` guarda la VkPipelineCache tras precompilar, al cargar el mapa y al pausar, relanzar o salir. La app salía con `_exit` y la caché del Fold seguía siendo la del 17-11: 4,77 s de precompilado en cada arranque.
- Mac, caché como la del Fold: 1,57 s → 0,69-1,21 s hasta el menú.

**Pruebas y APK**
- `h21_menu_test.sh` y `h23_touch_test.sh` pasan.
- APK 0.2.1 (versionCode 3) instalado sin lanzar. SHA-256 `b6e450c7…a41281`.

## Resultados OLA U2c (cruceta táctil, mono y trampas), 2026-11-23

Ramas `wip/touch-actionslots`: harness2 `e2b6d15` y `35e44cb` (sobre `c698947`), nativeapp `c22efb6` (sobre `e074b94`). Sin push y sin tocar `main`. Evidencia en `docs/evidencia/u2c_cruceta/LEEME.md`.

**Cruceta (+actionslot 1-4).** Según el GSC de los 10 mapas (volcado con `H6A_DUMPRAW`):
- 1 = equipo: casco y hacker de Moon;
- 2 = nada (el «tirar puntos» está comentado);
- 3 = `altMode` de `_loadout`;
- 4 = la mina de pared: Betty en los mapas de WaW, claymore, Spikemore en Shangri-La.

Antes el arnés no tenía ningún camino para la cruceta. Ahora:
- `H5IN_SLOT1..4`;
- `H5P_ActionSlot` (`h5_play.cpp`) envía los bits 45-48 mientras se mantiene y, al pulsar, hace lo mismo que `CG_ActionSlotDown_f`;
- h23 tiene cuatro botones contextuales con el `dpadIcon` del original, a la izquierda entre la postura y el stick;
- los botones entran en Customize HUD (`slot1..4`).

**Pruebas en el Mac:**
- Moon: el casco se pone con la cruceta y se quita con otro toque, en plegado y desplegado.
- Kino y Der Riese: la claymore y la Betty se compran, salen en la cruceta y pasan a la mano.

**Mono.** Va por TÁCTICA y se lanza en Kino. Solo se lleva una táctica a la vez, así que no hace falta botón para elegir.

**Trampas.** Todas las de pago usan HINT_NOICON, así que dan pista de uso y sale USAR. Probado en Kino (vestíbulo) y Der Riese (almacén): se encienden y cobran 1000.

**Pruebas y APK**
- `h21_menu_test.sh` (4 perfiles) y `h23_touch_test.sh` (plegado con y sin cfg, abierto) pasan.
- APK 0.2.3 (versionCode 5) instalado sin lanzar. SHA-256 `8f0c6890…5019be1`.

**Decisiones:**
- La cruceta va a la izquierda, porque es donde la tiene el mando (pulgar izquierdo).
- Los botones se ocultan cuando el slot no tiene acción, con el criterio de `CG_ActionSlotIsUsable`, en vez de mostrarse siempre discretos.
- El mono y las trampas no necesitan código nuevo.

**Pendiente:**
- Probar en el Fold con dedos reales.
- La cruceta del mando en Android, en partida.
- El hacker y el modo alterno no se han probado por la cruceta.
