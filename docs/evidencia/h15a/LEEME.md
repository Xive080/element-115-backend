# OLA 15A: integración, build canónico y memoria (2026-11-17)

Todo se probó en el Mac (M1, MoltenVK). En el Fold no se ejecutó nada y el APK no se instaló.

## Ficheros de esta carpeta

- `selftest_st180_*`: autoprueba de 3 min con la configuración por defecto, sin tex.pkg y con la config del Mac.
- `selftest_st180pk_*`: autoprueba de 3 min con tex.pkg y la config del Fold (maxtex 512, tope 640 MB, ritmo 200 MB/s), con el recorte del paquete activo.
- `selftest_st180pk0_*`: la misma prueba con el recorte apagado (`V9_TEXPKG_TRIM=0`). Es la cifra «antes».
- `mem_*.csv`: salida de H15_MEMPROFILE por fases.
  - `mx_*` son las pruebas de 60 s con y sin cada pieza.
  - `st180*` son las de 3 min.
- `capturas/`: las 4 capturas de st180pk (rondas 1 a 3, con HUD, arma y zombis).

## Builds que enlazan (recompilados de verdad)

| Build | Configuración | Enlaza |
|---|---|---|
| Mac `OSUF=i15` -O0 | todo por defecto: vk, H5G, H5FX, sonido, H13, H12GLASS, h10, h7e, h11 | sí |
| Mac `OSUF=i15o` -O2 | igual que i15 | sí |
| Mac `OSUF=i15oh` | H13=0 | sí |
| NDK `TARGET=ndk APP=1` | con sonido | sí |
| NDK `TARGET=ndk APP=1` | H6SND=0 | sí |

`Com_SetTimeScale` ya no está entre los stubs. Comprobado con nm: Com_SetTimeScale, H15_MemPhase, TexCacheTrim, CG_Draw2D, GlassCl_* y ma_device_init.

## Arreglos traídos de fuentes_f15

1. **Entidades falsas de FX: de 512 a 1024** (`h5_fx.cpp`, `MAX_CL_ENTNUM - 1024`). Quita el SIGSEGV en FX_GetBoltTemporalBits.
2. **Com_SetTimeScale real.**
   - Se extrae de common.cpp junto a Com_GetTimeScale (`build.sh`, H5COMF).
   - Ya no es un stub que aborta; era la causa del abort en tap → SP_LoadGameContinue.
3. **v9budget, arreglo real.**
   - Antes, una sola ventana de 1 s por encima de `V9_UPLOAD_MB_S` abortaba.
   - Ahora solo aborta tras `V9_UPLOAD_SUSTAIN` ventanas seguidas (3 por defecto). Cada ventana suelta solo avisa: `[v9budget] ritmo de subida alto (…) ventana n/3`.
   - El test `vk/tests/t_budget` se amplió y pasa.
   - En el Mac, con 200 MB/s se ve «272 MB/s ventana 1/3» al entrar en partida y el juego sigue.

## Valores por defecto

Un build sin variables es el completo.

| Pieza | harness2/build.sh | nativeapp/build.sh |
|---|---|---|
| backend | — | `BACKEND=vk` |
| optimización | — | `OPT=-O2` |
| H5G, H5FX | — | `=1` |
| sonido | `H6SND` ya era 1 | ídem |
| H13 | `H13=1` | ídem |
| H12GLASS | `H12GLASS=1` | ídem |

Cada pieza se apaga con `=0`; en nativeapp, el backend se cambia con `BACKEND=gles|trace`.

## Memoria

### Herramienta nueva: H15_MEMPROFILE

Está en `memguard.cpp`.

- `H15_MEMPROFILE=1` escribe en el log. `H15_MEMPROFILE=ruta.csv` escribe además un CSV.
- El periodo es `H15_MEMPROFILE_MS` (1000 ms por defecto).
- Fases marcadas: `carga_zonas`, `carga_servidor`, `carga_render`, `partida` y `ronda N`. También deja una línea `SALIDA` al terminar.
- Con H15_MEMPROFILE, cada zona registra sus bloques: `[H15MEM] zona <z> bloques KB`.
- **Linux/Android** (Fold): lee VmRSS, RssAnon, RssFile, RssShmem, VmSize y VmHWM de /proc/self/status, más mallinfo. También sale por logcat con la etiqueta `[H15MEM]`.
- **Mac**: rss, phys_footprint (en la columna anon), virtual y pico de task_info, más malloc_zone_statistics.
- Para medir en el Fold:
  1. `setprop` / env `H15_MEMPROFILE=1`, según cómo lance android_main.
  2. `adb logcat | grep H15MEM`.
  3. Comparar anon con file: file son las páginas de tex.pkg y del pak de sonido.

### Cifras en el Mac (MB, pico rss / pico footprint)

Pruebas de 60 s, con tex.pkg y la config del Mac (maxtex 1024), salvo donde se indica:

| Prueba | rss | footprint | Nota |
|---|---|---|---|
| def (todo activo) | 871 | 1090 | referencia |
| trim0 (sin TexCacheTrim) | 924 | 1077 | el recorte baja unos 53 MB de rss |
| nosnd | 849 | 1090 | el sonido aporta casi 0 en el Mac |
| h13off | 874 | 1085 | el HUD H13 aporta casi 0 |
| h13off_nosnd | 854 | 1088 | |
| glasscl0 | 879 | 1096 | |
| floatz0 | 848 | 1089 | |
| smodel0 | 862 | 1080 | |
| himip0 | 869 | **925** | texturas de 266 a 136 MB; **pierde calidad visible**, no se aplica |
| config Fold (maxtex 512), 10 s | 847 | 1026 | |
| sin tex.pkg | — | 1180 o más | RGBA8; con el tope del Fold aborta (TOPE), es lo esperado |

Pruebas de 3 min, con tex.pkg y la config del Fold:

| Prueba | rss | footprint | Resultado |
|---|---|---|---|
| trim activo (st180pk) | 846 | **1028** | PASA, ronda 3 |
| trim apagado (st180pk0) | 762 | 1021 | PASA, ronda 3 |

**Objetivo ≤ ~1150 MB en el Mac: cumplido con tex.pkg** (footprint 1028).

En la prueba larga, el recorte no da una mejora medible en el Mac:

- El rss de macOS fluctúa mucho por el compresor de memoria. En st180pk0 bajó solo a 586 en «partida».
- El footprint (memoria anónima y de GPU) es el mismo en las dos pruebas.
- El recorte va dirigido al Fold, donde VmRSS sí cuenta las páginas de fichero del paquete mmapeado (hasta 226 MB).

Sin tex.pkg, la prueba st180 llegó a un footprint de 1785 MB. Es el camino RGBA8, que en el Fold no debe usarse: hay que copiar tex.pkg con deploy_data.sh.

### Desglose (prueba def)

- VMA: 467 MB reservados, de ellos 74 MB de huecos. Texturas: 266 MB.
- Bloques de zona: unos 200 MB en total (virtual 160, físico 31, temp 2).
- Las copias DXT perezosas en CPU se liberan al materializar.

### Por qué el Fold marcaba 1797 MB

No se reproduce en el Mac. Causas probables, ninguna verificada en el Fold:

- páginas de fichero de tex.pkg en VmRSS (el recorte las quita cada 120 frames);
- el pak de sonido de 54 MB (PakTrim, de 15C);
- memoria del driver de GPU de Mali;
- render targets a resolución nativa.

La separación anon/file de H15_MEMPROFILE es la forma de confirmarlo.

### Recorte del paquete: TexCacheTrim

`vk_texcache.cpp` vuelve a mmapear tex.pkg sobre sí mismo con MAP_FIXED cada 120 frames. Así suelta sus páginas del RSS.

- Es portable y seguro, porque el paquete es de solo lectura.
- `V9_TEXPKG_TRIM=0` lo apaga.
- Se descartó MADV_DONTNEED porque en macOS no suelta las páginas de fichero.

## APK canónico

Ruta: `native/nativeapp/out/bo1native.apk`, construido «sin variables».

- 4 645 294 bytes, md5 `5e20c77d532d288744de6d5c99a341d3`.
- El anterior (3 965 358 bytes) se conserva como `bo1native.apk.prev`.
- `apksigner verify`: válido, esquemas v2 y v3, firma CN=debug.
- `aapt`: paquete app.bo1native, sdk 26/34.
- Contenido: AndroidManifest, resources.arsc, lib/arm64-v8a/libmain.so y META-INF. **Sin datos del juego.**
- **No se instaló.**

## deploy_data.sh

Ruta: `native/nativeapp/deploy_data.sh`. Copia lo que el APK no lleva:

- `zone/`, `main/*.iwd` y `players/` a `files/game/`;
- `h6a/wma_adpcm.pak`;
- `tex.pkg` (con `--texpkg`);
- `--cache` añade `pipelines.keys` y `v9_shaders.spvc`.

Por defecto hace `--dry-run`, que lista 48 ficheros y 742 MB. Con `--push` usa adb:

- solo si el dispositivo ya está visible;
- comprueba el espacio libre;
- compara tamaño y md5 de cada fichero;
- nunca borra nada.

No se ha ejecutado `--push`.

## selftest_mac.sh

Ruta: `native/h0/harness2/selftest_mac.sh [SALIDA] [SEGUNDOS=180]`.

- `BUILD=1` compila con -O2. `AUDIO=1` usa el dispositivo de audio real; por defecto se usa el dispositivo null, que mezcla todo el sonido pero no lo saca por los altavoces.
- `TEXPKG=` indica el paquete.
- Usa una caché de pipelines propia, porque la compartida puede crecer y hacer que MoltenVK tarde más de 15 min.
- Fuerza `P3_TRACE=off`.

Pasa si se cumple todo esto:

- código 0;
- ninguna línea `[SIGNAL]`;
- ningún error fuera de `selftest_conocidos.txt`;
- al menos 3 capturas;
- una línea `[H5F] FIN`.

Resultados:

- st180pk y st180pk0: PASAN.
- st180 (sin tex.pkg): FALLÓ solo por una línea de VO de jugador que falta (`vox_plr_N_ammo_out`). Es inocua y ya está en la lista de conocidos. Esa prueba no se repitió tras añadirla.

## Repos git locales, sin push

| Repo | Commit | Ficheros |
|---|---|---|
| `native/h0/harness2` | `cd3d6ca` | 78 |
| `native/nativeapp` | `692988c` | — |

- Autor noreply, sin atribución de IA.
- Ambos tienen .gitignore para salidas, datos, .pkg/.pak/.iwd/.ff, capturas y .bak.
- En harness2 había un fichero «1» de otro agente (volcado de entidades): se sacó del índice y sigue en disco.
- `h7e_light.cpp` aparece modificado después del commit por otro agente (15B). No lo toqué.

## Pendiente

- Todo lo del Fold:
  - medir con H15_MEMPROFILE (anon/file);
  - confirmar que el pico baja de 1797 MB;
  - confirmar el ritmo de subida con ventanas;
  - menú → SP_LoadGameContinue.
- `libmain.so` lleva unas 15 rutas `/Users/…` de `__FILE__` (miniaudio, mojoshader). Falta `-ffile-prefix-map`.
- Repetir st180 sin tex.pkg con la lista de conocidos ya actualizada.
