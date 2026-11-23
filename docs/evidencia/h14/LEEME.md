# OLA 14 (sonido completo de Pentagon): evidencias y traspaso, PAUSADA 2026-11-17

La ola está pausada a petición del usuario. Este documento dice qué está hecho y verificado, qué está hecho sin probar, qué falta
y cómo retomarlo. Todo se probó en el Mac. El Fold no estaba conectado y no se forzó adb.

## Ficheros de esta carpeta

| Fichero | Qué demuestra |
|---|---|
| `traza_choque_fx_marks.txt` | La traza de lldb del choque entre H6SND y H5FX: abort en `Sys_AssistAndWaitWorkerCmdInternal` ← `FX_InitMarksSystem` (fx_marks.cpp:89). |
| `salas_ambiente.txt` | `H6A_AMBTEST=3000`: las 6 salas cambian de verdad con los 8 disparadores del mapa. Cambian tono, reverb e instantánea. |
| `oclusion.txt` | El hilo original `SND_LosOcclusionThreadMain` lanzado (1609 particiones), con tandas por segundo y voces ocluidas. |
| `pasos_ia.txt` | Los pasos de zombi por notetrack (`footstep_*` → `fly_step_zombie_<superficie>`) y las notas `sndnt#`. |
| `partida_240s_alias.txt` | Todos los alias que sonaron en 240 s de partida con piloto: rondas, potenciadores, anunciador, cuchillo, barricadas, etc. |
| `autoprueba_sistemas.txt` | `H6A_SYSTEST=1`: ascensores, minigun, energía, pantallas de la caja, portales y pack, y última oportunidad. Son estados inyectados. |

## Estado por tarea

### Hecho y verificado (en logs, en el Mac)

1. **Sonido por defecto**
   - `build.sh`: `H6SND` vale 1 por defecto cuando hay `H5G`. `H6SND=0` lo quita al compilar.
   - En ejecución lo apaga `H6A=0`, que deja el log «sonido desactivado en ejecucion». En Android lo apaga `debug.bo1.snd=0`, que hace `setenv H6A=0` en android_main.cpp.
2. **Choque H6SND+H5FX**
   - Causa: el `Sys_AssistAndWaitWorkerCmdInternal` de h5_audio_cl abortaba y sustituía al stub safe0 de FX, que devolvía 0.
   - Arreglo: ahora devuelve sin hacer nada. La traza está en `traza_choque_fx_marks.txt`.
   - Mac vk con H5G, H5FX y sonido compila y juega.
3. **Pak**
   - `native/h0/harness2/h6a_pak.sh build|verify|fold` y `h6a_wma_pak.py --verify`.
   - La verificación comprueba la cabecera, el orden, los rangos y decodifica las 1702 entradas con ffmpeg.
   - Pak actual: 0 corruptos y 4 avisos de saturación. Esos 4 ya vienen así en el xWMA original: disparo silenciado de spas y wa2000, freezegun abierto y ladrido.
   - Una copia corrompida a propósito se detecta.
   - El pak regenerado es idéntico byte a byte al existente.
   - `h5_audio.cpp` comprueba la cabecera al abrir y da un mensaje claro si falta el pak.
   - Varios mapas: `h6a_pak.sh build zombie_pentagon zombie_theater ...` funde y deduplica. **No se ha ejecutado con otros mapas.**
4. **(a) Oclusión**
   - El hilo ORIGINAL de snd_occlusion.cpp corre con su propio `TraceThreadInfo`.
   - `CRITSEC_SOUND_OCCLUSION` es ahora un mutex recursivo real (rt2.cpp) y `g_tls` es `thread_local`.
   - `H6A_OCCTHREAD=0` lo pasa a modo síncrono.
5. **(b) Salas de ambiente**
   - Se parsean los ambient_package de los CSC y los disparadores `trigger_multiple` de la entidad del mapa.
   - El contacto se calcula con `CM_TransformedBoxTrace` contra la caja del jugador.
   - Hay fundido cruzado de tono, reverb, instantánea y contextos, como en `_ambientpackage.csc`.
   - Verificado con la autoprueba: con el piloto el jugador no entra en las salas.
6. **(c) Pasos de IA**
   - Funciona por el gancho de notetracks de la ola 12 (`g_h12NoteHook`, weak).
   - 201 pasos en 60 s y 1318 en 240 s.
7. **(d) Golpes cuerpo a cuerpo**
   - Se usan los cgMedia originales (`CG_RegisterSounds` extraída tal cual).
   - Sonó `wpn_melee_knife_hit_body` (10 veces) y `_lfe` (7).
8. **(e) Música de ronda**
   - Sonaron `mus_zombie_round_start` y `mus_zombie_round_over`, y el estado `WAVE` (`mus_pentagon_underscore`) por musicCmd.
9. **(g) Potenciadores y anunciador**
   - Sonaron `zmb_spawn_powerup(_loop)`, `zmb_powerup_grabbed`, `zmb_full_ammo`, `zmb_double_point_loop`, `zmb_vox_ann_maxammo` y `zmb_vox_ann_doublepoints`.
10. **Compilación con H13**
    - Las funciones extraídas en `h6a_cgsnd.inc` se marcan `__attribute__((weak))` (sed en build.sh). Con `H13=1`, cg_main_mp.cpp entera las define sin choque.
    - El resultado de los enlaces está en la tabla «Compilaciones» de abajo.

### Hecho pero solo verificado por autoprueba o sin probar

- **(h) Ascensores, minigun, energía (ZPO), portales y pack, pantallas de la caja (`amb_tv_static` / `mus_fire_sale`) y última oportunidad (`evt_laststand_loop`, `chr_heart_beat`, `revive_gasp`).**
  - Están en `ClientSysFrame` de h5_audio_cl.cpp: equivalen a `_load.csc`, `zombie_pentagon_amb.csc`, `zombie_pentagon_teleporter.csc` y `zombie_pentagon.csc`.
  - Suenan con los alias reales, pero **los estados se inyectaron** (`H6A_SYSTEST=1`). El piloto no llega al interruptor ni a los ascensores, y `bo1_testclient_labs` no actúa en este arnés.
  - No hay retardos de `wait()` entre pantallas.
  - No se emula `_busing.csc` (setBusState de la última oportunidad).
- **(f) Comandos `s` / `k` / `q`** (playlocalsound, stoplocalsound, fundido).
  - Están implementados según cg_servercmds_mp.cpp, pero en 240 s el servidor no mandó ninguno.
  - Compras, cha-ching, ventajas, puertas y caja van como sonidos de entidad (EV_SOUND_ALIAS), ya cubiertos. **No se han oído porque el piloto no compra.**
- **(d) Impactos de bala por superficie (`EV_BULLET_HIT`) y whizby/crack.**
  - El código está escrito.
  - Necesita `cgMedia.fx` (la tabla de impactos, que solo carga con FX en vk). La prueba vk iba a 0,4 fps por la carga de la máquina y se paró antes de llegar al primer disparo.
  - Los impactos salieron a 0 en trace porque allí no hay tabla de FX. El whizby solo se prueba con jugadores remotos (co-op).

### Falta

- **(g) Voces del anunciador de inicio y de los personajes (`vox_plr_*`, `pentagon_ann/level_start`).** Son streams que **no están** en los gamedata del usuario: localized_English_iw01 y iw05 solo traen VO de dolor y 32 ficheros de plr3. El camino de código se alcanza y falla al abrir el fichero.
- **Tarea 5 (rand de MSVC):** no empezada.
  - Plan: `src/universal/com_rand_msvc.h` con `inline int Com_RandMsvc() { return rand() & 0x7FFF; }`.
  - Usos a corregir:
    - ui_utils.cpp:871
    - r_buffers.cpp:597-599
    - DynEntity_pieces.cpp:207-209
    - fx_system.cpp:1413 (además desborda: 479*rand()/0x8000)
    - fx_update.cpp:2175
    - cg_view_mp.cpp:2104-2105
    - cg_main.cpp:25, 44, 61
    - cg_sp_servercmds.cpp:107, 113, 114
    - cg_weapons.cpp:5973
    - cg_scr_main.cpp:1834
    - bg_wind.cpp:313-321 y 336
  - Hay que hacer capturas de FX antes y después.
- **Tarea 6 (WAV de 3 minutos + análisis con ffmpeg y sox + escucha):** no hecha.
- **Tarea 7 (memoria):** solo hay datos sueltos; ver «Memoria» abajo.
- **Tarea 8 (volúmenes):** no hecha.
  - Las cvars originales son `snd_menu_master` / `_music` / `_sfx` / `_voice` / `_cinematic` (snd_dvar.cpp:290-294). Se aplican al cuadrado por grupo en snd.cpp:3252-3263.
  - El gancho para la ola 10 va fuera de h10_settings.cpp.
- **Probar en el Fold:** `h6a_pak.sh fold` y el log `[H6A] wma_adpcm.pak` en logcat.

## Memoria

- **Problema abierto:** H13+sonido llega a **1797 MB de RSS al cargar**, y la guarda de 1500 MB del Fold mata la app (dato del agente del Fold, no medido aquí).
- **Mac, vk sin H13** (`V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64`, sonido + FX): `ps` dio **682 MB de RSS** a unos 240 frames.
  - `memguard` imprime `RSS=0` en el Mac porque lee /proc.
- **Lo que pesa el sonido**, según los logs de arranque:
  - Mezclador: 875 KB.
  - Caché de streams: tope de 64 MB. Se observaron 6,8 MB con 7 ficheros en 240 s, y 3 MB más con `mus_fire_sale` ×6 pantallas, que es el mismo fichero.
  - `wma_adpcm.pak`: 53,8 MB por mmap. Son páginas de fichero que se pueden descartar, pero cuentan en RSS cuando se tocan; en 240 s se tocaron 3165 entradas.
  - Bancos de sonido de la zona (SndBank): no medidos.
  - Hilo de oclusión: su pila más 4×1609 B de checkcount.
- **Recortes candidatos (sin aplicar ni medir):**
  - `H6A_CACHE_MB=16`. Ya existe la variable, y el stream más grande visto es de 4,6 MB.
  - En Android, `madvise(MADV_DONTNEED)` de las páginas del pak ya mezcladas, o `MADV_RANDOM` al abrir.
  - Medir con `dumpsys meminfo` qué parte de los 1797 MB es del pak (file-backed) y qué parte es anónima.
  - Lo grande parece ser H13 + texturas, no el sonido: 64 + 54 MB en el peor caso.

## Compilaciones (verificación final de la ola)

| Configuración | Resultado |
|---|---|
| Mac `OSUF=s14 BACKEND=vk H5G=1 H5FX=1` (sonido) | **OK**, enlaza (con el `weak` de h6a_cgsnd.inc) |
| Mac `OSUF=s14n ... H6SND=0` (sin sonido) | **OK** |
| Mac `OSUF=s14h ... H13=1` (sonido + HUD) | **FALLÓ al enlazar**: 2 símbolos duplicados con h13w_cg_compass.o |
| NDK `OSUF=s14 TARGET=ndk APP=1 ... H13=1` | **sin verificar** (compilación parada al cerrar) |
| NDK `OSUF=s14n ... H6SND=0 H13=1` | **sin verificar** |

Los dos duplicados con H13 son `CG_IsShowingZombieMap` y `CL_LocalClient_IsCUIFlagSet`, que h5_audio_cl.cpp define como pegamento. Ya llevan `__attribute__((weak))` (líneas 930 y 933), pero **no se ha vuelto a compilar**: lo primero al retomar es la compilación Mac con H13=1 y las dos NDK. Una compilación NDK anterior, sin H13 y antes de los sistemas de cliente, sí enlazó: libmain.so con SND_*, FX_InitMarksSystem y ma_device_init, y sin stubs de sonido.

## Variables de prueba nuevas

| Variable | Efecto |
|---|---|
| `H6A=0` | Sin sonido en ejecución. |
| `debug.bo1.snd=0` | Lo mismo en Android. |
| `H6A_AMBTEST=<ms>` | Recorre los centros de los disparadores de sala. |
| `H6A_SYSTEST=1` | Inyecta los estados de cliente de Pentagon. |
| `H6A_OCCTHREAD=0` | Oclusión síncrona. |
| `H6A_DUMPRAW=<dir>` | Vuelca los rawfiles de clientscripts/maps y `mapents.txt`. |
| `H6A_CACHE_MB` | Tope de la caché de streams. |
| `H6A_WAV` / `H6A_PACE=1` | Grabar a WAV a ritmo real. |

## Comandos para retomar

```sh
cd native/h0/harness2
export P3_GAMEDATA=$(cd ../../gamedata && pwd)
OSUF=s14 BACKEND=vk H5G=1 H5FX=1 ./build.sh                       # Mac con sonido+FX
OSUF=s14 TARGET=ndk APP=1 BACKEND=vk H5G=1 H5FX=1 H13=1 ./build.sh  # NDK (Fold)
./h6a_pak.sh verify                                              # integridad del pak
./h6a_pak.sh fold                                                # copiarlo al Fold (solo si adb ya lo ve)
# partida rápida con log de sonido (trace)
H5_SET="bo1_testclient_god 1" H6A_LOG=100000 H6A_DEVICE=null H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=2 \
  H5_PLAY_SECONDS=240 P3_BACKEND=trace ./out_vk_s14_h5/p3 >/dev/null 2>snd.log
# autopruebas
H6A_AMBTEST=3000 ... ; H6A_SYSTEST=1 ...
# impactos/whizby: lo mismo con ../vk/run_vk.sh y H5_VIEW=1 (necesita la tabla de FX) con la máquina descargada
# WAV de la tarea 6: H6A_WAV=out.wav H5_REALTIME=1 H6A_PACE=1 H5_PLAY_SECONDS=180 ...
```

## Copias

- `harness2/*.bak_s14` son los originales antes de la ola: build.sh, rt2.cpp, h5_audio.cpp, h5_audio_cl.cpp, h6a_wma_pak.py y nativeapp/src/android_main.cpp.
- `*.bak_s14_fin` es el estado al pausar.
- Commit en zdec (android-arm64, local, sin push): `8e61a08 cg_sound: CG_SoundWhizby ... .get()`.
