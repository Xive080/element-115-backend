# Evidencia OLA S-selftest: selftest de 180 s de los 10 mapas sobre `main` (2026-11-23)

Hecho en el Mac (M1, 16 GB) con harness2 `main` en 10b0829 (6b90fe7 + 6d19c11 + 10b0829 sobre 5d922a9) y zdec b245787 (con el
`cm_trace.cpp` ajeno sin commitear), binario propio `OSUF=ss` (`out_vk_ss_h5/p3`), Vulkan/MoltenVK. Un mapa cada vez bajo el candado de
GPU (`mkdir`), compartido con el agente del menú. Temporales y salidas completas en el disco externo (`<disco-externo>
1 GB, fuera de git). Ascension y Moon, desde los sparsebundle m9/m10, ya montados.

## Método

- `OSUF=ss KEEPLOG=1 MAP=<zona> TEXPKG=<carpeta del mapa>/tex.pkg ./selftest_mac.sh <salida> 180 V9_CSV=<salida>/v9.csv H5_XADIAG=1`.
  Five, sin `MAP` y con `native/gamedata/tex.pkg`.
- Con `TEXPKG` el selftest pone los topes del Fold: `V9_MAX_MB` 640, `V9_MAXTEX` 512, `V9_RESMAX_MB` 64 y `V9_UPLOAD_MB_S` 200.
  Son los paquetes de la ola T1, sin regenerar.
- Piloto `H5_PLAY_SCRIPT=2` con modo dios, 10800 frames de render a 60 Hz de paso fijo y servidor a 20 Hz.
- Moon se lanza con `H5_PLAY_SHOT=45`: en No Man's Land no cambia la ronda y, con el reparto por defecto (cada 60 s), solo saca 2 capturas.
  Pasaba lo mismo en E3b.
- Cifras sacadas con `ss_metrics.sh` (en el scratchpad); el resultado está en `cifras.txt`.
  - **fps** = 1000 / media de `H4_Frame` (`[H5D-PERF] total`): coste del frame en el M1, sin límite de vsync.
  - **Texturas** = pico de `bytes_texture`, con el RGBA8 de respaldo subido y los relocks sin acierto (`V9_CSV`).
  - **GSC** = `[H5G-ERRORES]` y builtins `NO_PORTADO` llamados.
  - **FX** = efectos precargados y fallidos.
  - **Sonido** = peticiones de `CG_PlaySound*` (cuentan los bucles continuados en cada frame), lecturas xWMA del pak o fuera de él, y
    voces simultáneas máximas.

## Resultados (ronda final, binario 10b0829)

| Mapa | Resultado | Ronda máx. | Reloj (s) | H4_Frame (ms) / fps | RSS pico (MB) | footprint/anon pico (MB) | Texturas (MB) | RGBA8 / relocks | GSC errores / no portados | FX precargados / fallan | Sonido: peticiones, pak / sin pak, voces máx. | XAnimInfo libres mín. |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Five | PASA | 3 | 108 | 9,07 / ~110 | 805 | 1039 | 276 | 0 / 0 | 0 / 0 | 137 / 0 | 91079, 2468 / 0, 45 | 4004 |
| Kino | PASA | 3 | 94 | 8,26 / ~121 | 772 | 1106 | 257 | 0 / 0 | 0 / 0 | 152 / 0 | 68058, 2143 / 0, 42 | 4014 |
| Nacht | PASA | 2 | 51 | 4,42 / ~226 | 685 | 913 | 217 | 0 / 0 | 0 / 0 | 108 / 0 | 44767, 1126 / 0, 37 | 4007 |
| Verrückt | PASA (2.º intento) | 3 | 115 | 10,51 / ~95 | 720 | 1006 | 228 | 0 / 0 | 0 / 0 | 137 / 0 | 27179, 2481 / 0, 53 | 4005 |
| Der Riese | PASA | 2 | 92 | 7,80 / ~128 | 722 | 1003 | 216 | 0 / 0 | 0 / 0 | 147 / 0 | 99519, 1524 / 0, 63 | 4007 |
| Shi No Numa | PASA | 2 | 108 | 9,37 / ~107 | 758 | 1015 | 217 | 0 / 0 | 0 / 0 | 128 / 0 | 64466, 2407 / 0, 60 | 4006 |
| Shangri-La | PASA | 3 | 126 | 11,13 / ~90 | 792 | 1141 | 251 | 0 / 0 | 0 / 0 | 189 / 0 | 186912, 2029 / 0, 59 | 4003 |
| Call of the Dead | PASA | 1 | 55 | 4,13 / ~242 | 780 | 1072 | 268 | 0 / 0 | 0 / 0 | 166 / 0 | 182385, 3015 / 0, 74 | 4022 |
| Ascension | PASA | 2 | 131 | 10,64 / ~94 | 769 | 1134 | 254 | 0 / 0 | 0 / 0 | 154 / 0 | 647315, 2861 / 0, 73 | 4006 |
| Moon | PASA (SHOT=45) | NML | 105 | 8,19 / ~122 | 781 | 1077 | 248 | 0 / 0 | 0 / 0 | 150 / 0 | 1076798, 9793 / 0, 67 | 3870 |

Resumen:
- En todos los mapas: 0 `[SIGNAL]`, 0 errores nuevos, 0 errores de GSC y ningún builtin sin portar llamado.
- Todos abren el `tex.pkg`. Ninguna textura cae a RGBA8 y no hay relocks sin acierto. La memoria de texturas sale igual que en T1
  (216-276 MB).
- RSS pico de 685-805 MB y footprint de 913-1141 MB: dentro del objetivo de unos 2 GB, con tope de 3 GB.
- **Notas por mapa:**
  - **Verrückt**: el 1.er intento sale FALLA solo por capturas (2), sin errores. El piloto no acabó la ronda 1 en 180 s (`verruckt_a`).
    Al repetirlo llegó a la ronda 3, con 5 capturas.
  - **Coast**: el piloto se queda sin munición frente al jefe (modo dios) y la vista apunta al cielo. Eso explica sus 4 ms por frame,
    que no sirven como medida de rendimiento del mapa. Ver `coast.jpg`.
  - **Nacht**: es pequeño, de ahí sus 4,4 ms.
- Las cifras de fps son del M1, no del Fold.

## Fallos encontrados y arreglados

1. **«ran out of playbacks» en Five (selftest FALLA, 67 errores al arrancar).**
   - **Causa:** los emisores `looper` y `line_emitter` de `_audio.csc` (OLA F3, `maps/h19_snd_emitters.cpp`) se hacían con
     `playloopsound` en entidades falsas. Cada uno gastaba un playback (`SND_AllocatePlayback`, 0x94 = 148). Five tiene 213 bucles.
   - **En el original**, `soundloopemitter` y `soundlineemitter` (`CScr_SoundLoopEmitter` / `CScr_SoundLineEmitter`) llaman a
     `SND_PlayLoopAt` / `SND_PlayLineAt`. Así ocupan las ranuras `loopEmitters[256]` / `lineEmitters[128]`, que
     `SND_UpdateStaticSounds` toca en cada frame sin playback. El punto de la línea más cercano al oyente lo calcula el motor.
   - **Arreglo** (6b90fe7): se usan esas mismas llamadas, y `soundstop*emitter` pasa por `SND_StopLoopAt` / `SND_StopLineAt`.
   - **Resultado:** Five da 0 errores y 213 bucles sonando.
2. **Caída de Kino y Moon con piloto a los ~20-45 s (`kino_caida_missingasset.txt`).**
   - **No era el pool XAnimInfo.** Con el diagnóstico nuevo, el pool nunca baja de 3869 libres de 4095 en ningún mapa, y 7-8 entradas
     por zombi. En la partida que cayó había 4052 libres a los 20 s. Después no hubo ninguna bajada de 256 en un frame (la línea de
     pico no salió) y el volcado del `SIGABRT` (que sale con menos de 64 libres) tampoco salió.
   - **Causa:** `XAnimAllocInfoWithParent` llama a `DB_LogMissingAsset` cuando la xanim es la de por defecto (el fastfile del usuario no
     la trae). `DB_LogMissingAsset` abre `missingasset.csv` con `FS_FOpenTextFileWrite`, que en el arnés era un stub que aborta. La pila
     `FS_FOpenTextFileWrite ← XAnimAllocInfoWithParent` se había leído como «pool agotado» (T1 y F1 Moon), pero esa rama
     (`exceeded maximum number of anim info`) es un `Com_Error` y no pasa por ahí.
   - **Anims que faltan** (todas genéricas de muerte de `generic_human`): `exposed_death`, `exposed_death_headshot`,
     `exposed_death_firing_02`, `exposed_death_falltoknees_02` y `ai_deadly_wounded_torso_hit`. El juego sigue con la anim por defecto,
     igual que el original.
   - **Arreglo** (6d19c11, `iwd.cpp`): `FS_FOpenTextFileWrite`, `FS_FOpenFileAppend` y `FS_Write` escriben de verdad. El fichero va a la
     carpeta base de datos (`P3_GAMEDATA`, como `fs_homepath`), con eco `[FS]` en stderr. Si no se puede abrir, devuelven 0, que es la
     rama del original (`com_missingAssetOpenFailed`).
   - **Antes** del arreglo, Kino con el recorrido de T1 al revés (`VREV=1`) cayó en 1 de 6 partidas (`kino_vtour2`).
   - **Después**, 4 de 4 partidas PASA (`kino_fs1-4`), aunque esa rama se ejecutó 5 veces (`fs_missingasset.txt`). Moon con la Wave Gun
     dual (`te.sh` de F1, `SCRIPT=2`) también termina sin caer; pasó por la rama 1 vez, con 4030 libres como mínimo.
3. **Diagnóstico** (10b0829): la línea `[H5F]` de cada 5 s lleva `XAnimInfo libres N`. Con `H5_XADIAG=1` sale además `[H5XA]`:
   - el reparto por entidad (mayores, actores, muertos);
   - una línea extra cuando las libres caen 256 de golpe o quedan menos de 512, con el árbol de la entidad mayor;
   - el mismo reparto en el `SIGABRT` (gancho débil en `rt2.cpp`).

## Ficheros

- `cifras.txt`: una línea por selftest. `resumenes/<mapa>.txt`: el `resumen.txt` de cada uno, con las fases de memoria.
- `<mapa>.jpg`: la 2.ª captura de cada partida.
- `kino_caida_missingasset.txt`: pila de la caída y `[H5XA]` hasta el frame anterior.
- `fs_missingasset.txt`: lo que escribe `DB_LogMissingAsset` tras el arreglo.

## Reproducir

```
cd native/h0/harness2 && OSUF=ss OPT=-O2 BACKEND=vk H5G=1 H5FX=1 JOBS=6 nice -n 10 ./build.sh
export TMPDIR=<disco externo>
OSUF=ss KEEPLOG=1 MAP=<zona> TEXPKG=../../gamedata_maps/<zona>/tex.pkg ./selftest_mac.sh <salida> 180 V9_CSV=<salida>/v9.csv H5_XADIAG=1
OSUF=ss KEEPLOG=1 TEXPKG=../../gamedata/tex.pkg ./selftest_mac.sh <salida> 180            # Five
```

Moon, añadiendo `H5_PLAY_SHOT=45` al final.

## Notas

- `missingasset.csv` aparece ahora en la carpeta base de cada mapa (`native/gamedata_maps/<zona>`, fuera de git) cuando se usa una anim que
  falta. En el Fold irá a `files/game` o a `files/maps/<zona>`. No hace falta desplegarlo.
- Pendiente: pasar estos selftests en el Fold (no se lanzó la app, por orden).
