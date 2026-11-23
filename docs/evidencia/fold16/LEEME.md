# OLA 16: build completa (con la OLA 9) en el Pixel Fold, 2026-11-17

Pruebas de las 22:05 a las 22:45 con el móvil **CERRADO**: todo se hizo en la **pantalla exterior** (2092x1080 en horizontal). La interior no se ha probado en esta ola.
Siempre con guardas: memguard en la app (VmRSS < 1500 MB, MemAvailable > 2500 MB) y `mon_kill_fold.sh` (Graphics > 800 MB, Gpu > base + 800 MB, MemAvailable < 3000 MB y, desde la F15, TOTAL RSS de dumpsys > 1500 MB).

## APK

- `native/nativeapp/build.sh` sin variables (vk, -O2, H5G, H5FX, sonido, H13, H12GLASS, h10, OLA 9). md5 `cac74390…`, 4 682 158 bytes, instalado con `install -r`.
- **0 cadenas `/Users/`** en `libmain.so`. La primera build tenía 1: `h5_audio_ma.o` era un objeto viejo de las 15:35, compilado antes de `-ffile-prefix-map`, y el build solo lo rehace si cambia el `.c`. Se borró el objeto y se recompiló.
- `f15env.txt` retirado del móvil. Datos con `deploy_data.sh --push`: los 45 ficheros ya estaban iguales (md5), salvo `players/config.cfg` (ver Incidencias).

## Memoria (H15_MEMPROFILE, VmRSS en MB)

| Fase | RSS | anon | file |
|---|---|---|---|
| carga_zonas | 279 | 118 | 159 |
| carga_servidor | 1038 | 424 | 613 |
| carga_render | 1145 | 531 | 614 |
| partida (1.er frame) | 1373 | 548 | 824 |
| pico (partida, +5 s) | **1458** | 569 | 888 |
| juego estable | 1230-1260 | 565 | 662-668 |

- **Pico de RSS por perfil:** Alto 1458 (la partida de 5 min: 1453), Medio 1224, Bajo 1163. El pico de Alto es el **97 % del tope de memguard (1500)**. Nunca saltó memguard.
- En juego, el `file` (~660 MB) es sobre todo memoria del driver Mali mapeada, no `tex.pkg`. El recorte del paquete cada 10 frames (antes 120) **no bajó el pico de forma medible**: se queda porque es inofensivo.
- El presupuesto Vulkan (`[v9] tot`) es de 428-431 MB. El tope de la app es `V9_MAX_MB=640`, como desde la OLA 7g. Con 400 MB abortaría.
- **TOTAL RSS de dumpsys al cargar: 1503-1833 MB**, con VmRSS de 1040-1400. Al cargar, dumpsys cuenta dos veces la memoria gráfica; en juego estable ya casa (1250 frente a 1235). La regla de 1500 MB de `mon_kill_fold.sh` (versión F15) **mató 7 de 16 arranques** en la carga, nunca en juego.
- MemAvailable en juego: 5,3-5,7 GB, después de liberar las apps en caché (ver Incidencias).

## FPS por perfil (exterior, 2092x1080, vsync 60)

| Perfil | Ajustes | fps medio | fps mínimo | CPU/frame |
|---|---|---|---|---|
| Alto (2 focos de sombra) | 100 %, picmip 0, límite 60 | 22,7 | 20,2 | 26-28 ms |
| Medio (sin sombras) | 85 %, picmip 1, límite 60 | 23,1 | 21,3 | 25,7 ms |
| Bajo | 67 %, picmip 2, límite 30 | 27,1 (30 casi todo el rato) | 16,9 | 22,8 ms |
| Alto, partida pilotada de 5 min | — | 24,1 | 18,8 (máx. 50,4) | 25,9 ms |

- Va limitado por la CPU: `H4_Frame` ≈ 22,5 ms, `SV_Frame` ≈ 4,5 ms y ~3850 draws en la sala de guerra. Bajar la resolución apenas cambia nada.
- **Limitador:** en pausa baja a 30 (30,0 medido). Desde el menú se pasó a 90 y el perfil pasó a PERSONALIZADO.

## Sombras (Alto Android = 2 focos, casilla 512, 6 MB de render target)

- **A/B** en la misma vista inicial (5 muestras de 2 s) con `debug.bo1.env=H9_SHADOW=0`:

  | Sombras | fps | frame | CPU/frame |
  |---|---|---|---|
  | 2 focos | 23,3 | 43,5 ms | 26,1 ms |
  | ninguna | 25,0 | 40,0 ms | 23,6 ms |

  Coste: unos **3,5 ms por frame (−7 % de fps)**. El pase de sombras mide 1,0-2,0 ms de CPU (`[H9] pase`).
- Se ven sutiles: la silla oscurece el papel y la mesa (`10_sombras_2focos_izq_sin_sombras_der.jpg`).
- La fila SHADOWS del menú Graphics se ve con YES (`07_…`).
- Propuesta: dejar **2 focos en Alto**, porque con el límite de CPU actual 4 focos costarían otros ~2-3 ms. La casilla de 256 no se probó: la GPU no es el cuello de botella.

## Temperatura (partida de 5 min, Alto)

- Batería: 31,1-32,6 °C.
- Sensores (BIG, MID, LITTLE, G3D…): media 50,8 °C; picos de 68-69 °C solo durante las cargas.
- Thermal Status 0 todo el rato; la CPU7 subió hasta 2850 MHz.
- La batería del móvil bajó del 27 % al 19 %: no se hicieron pruebas más largas.

## Sonido (solo logs)

- Salida AAudio a 48 kHz (periodo de 480).
- En 5 min hubo 299 tramos de 1 s y **0 en silencio**. La mezcla tarda de media 0,7-2,5 ms por cada cuanto de 10 ms (máximo 5,9 ms), con 6-23 voces.
- Falta la VO `vox_plr_*` (ya se sabía: no está en los datos).

## Menús y táctil (`datos/menus_tactil.txt`, capturas 03-07)

- Funciona toda la cadena: BACK abre la pausa, SETTINGS, GRAPHICS, el valor de FRAME RATE LIMIT (que pasa el perfil a PERSONALIZADO), el desplazamiento por páginas de 3 filas hasta SHADOWS y FIELD OF VIEW, y el botón Back táctil, que cierra y guarda la config.
- **Tamaño de los toques en la exterior:** las filas miden 100 px (≈38 dp), por debajo de 44 pt, porque el factor tope x3,2 se aplica sobre un alto seguro de 886 px. El botón Back mide ≈57 px (≈22 dp).
- Las fracciones de `h10_fold_touch.sh` son de otra proporción de pantalla y fallan en la exterior: el primer toque cae en RESUME.
- Zona segura de la exterior en horizontal: l133 t110 r27 b84.

## Partida (sin H12_CAM; el jugador se mueve)

- Piloto con la disposición 15E: 87 disparos, 7 cuchillazos, 31 movimientos, 49 giros y 16 recargas, sin ningún toque rechazado.
- Los puntos suben de 500 a 550/630 y la munición baja (8/24 → 5/11). Se ven zombis, el indicador de daño y la tiza de ronda (`09_…`).
- En 5 min hubo 4 partidas: el piloto muere hacia los 70-80 s. Sale GAME OVER con el marcador (`02_…`) y se reinicia la partida sola.
- Solo se jugó la ronda 1. Las barricadas y los cristales **no se probaron** en el Fold: el piloto no llega a ellas.
- HUD: la munición se oculta en reposo y aparece al disparar, como en el original.

## Fallos encontrados y arreglados (commits locales)

1. **Reinicio por giro en la exterior** (nativeapp `77a3d75`).
   - La primera ventana llega en vertical (1080x2092) y la horizontal tarda unos 2,5 s. El motor arrancaba en vertical y la app se reiniciaba, a veces en bucle: en un caso, 8 procesos en 30 s, cada uno con su pico de carga.
   - Ahora espera al giro, como mucho 4 s. Medido: 776 ms y un solo proceso.
2. **H15_MEMPROFILE no funcionaba en Android** (harness2 `5f1dca9`): el constructor leía la variable antes de que `android_main` la pusiera.
3. **`debug.bo1.env="VAR=v;…"`**: variables de prueba sin recompilar. No deja tocar MG_RSS_MAX_MB, V9_MAX_MB ni V9_RESMAX_MB.
4. Guiones:
   - `setprop … " "` fallaba por adb, porque el espacio se perdía.
   - `awk` escribía la temperatura con coma decimal.
   - Hay variables BO1ENV y AVAIL_MIN y capturas periódicas.
   - `pilot_touch.py` usaba la disposición vieja de antes de la 15E.
   - `deploy_data.sh` ya no pisa `players/*`.
5. `mon_kill_fold.sh` (h0/gles, fuera de git; la copia anterior es `.bak_o16`) es ahora la versión F15: sigue al pid nuevo. Antes la segunda instancia iba sin monitor.
6. vk `vk_frame.cpp` (fuera de git, `.bak_o16`): recorte de `tex.pkg` cada 10 frames.

## Incidencias (decisión del usuario)

- **`players/config.cfg` del móvil quedó sobrescrito con el del Mac** (calidad 2, `sm_maxLights 4`, `h10_maxTex 1024`, `com_maxfps 0`, FOV 65). Lo copió `deploy_data.sh` (ya corregido). No pude borrarlo porque el permiso lo denegó.
  - Las pruebas usaron configs aparte (`files/o16*.cfg` vía `H10_CFG`).
  - Antes de jugar a mano conviene borrarlo (`adb shell rm /sdcard/Android/data/app.bo1native/files/game/players/config.cfg`) o elegir el perfil Alto en el menú. `maxTex 1024` sube la memoria de texturas.
- **Memoria del móvil:** al empezar, MemAvailable estaba en 3,2 GB (con el swap casi lleno) y el monitor mató la primera prueba (avail < 3000). Usé `am kill-all`, que solo cierra procesos en caché sin borrar datos, y subió a 6 GB.
- **Guarda de dumpsys RSS a 1500:** mata casi la mitad de los arranques por el doble conteo de la carga. Intenté hacerla opcional (la guarda real de RSS es memguard), pero el permiso lo denegó. Queda como está y el usuario decide.

## Ficheros

`datos/`:
- `largo5min_*`: muestras cada 10 s, memoria y piloto;
- `mem_*.csv`: monitor;
- `log_*.txt`: fps, fases y sombras de las pruebas c = Alto, e = Medio, f = Bajo y h = sin sombras;
- `therm_alto.csv`;
- `giro_antes_despues.txt`;
- `menus_tactil.txt`.
