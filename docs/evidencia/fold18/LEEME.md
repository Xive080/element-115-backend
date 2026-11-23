# OLA 18: guardas de memoria, escalones 2 / 2,5 / 3 GB, config.cfg, destellos, selector de mapas y Kino (Pixel Fold), 2026-11-17/18

Pantalla: T1 y la prueba de cordura con el móvil **abierto** (interior, 2208x1840); desde T2 **cerrado** (exterior, 2092x1080 en horizontal).
Batería: 50-53 %, siempre **cargando por AC**. Temperatura de la batería 37,5-40,2 °C.

## Guardas (siempre activas)

- **memguard** (dentro de la app, cada 250 ms; log cada 2 s), medido con **VmRSS** de `/proc/self/status`:
  - techo duro 3072 MB (aborta);
  - objetivo 2048 MB (por encima, PRESION);
  - MemAvailable < 1500 MB → PRESION;
  - MemAvailable < 1000 MB durante 2 s, o < 500 MB en una muestra → aborta.
  - Con **PRESION**:
    - el recorte de `tex.pkg` pasa de cada 10 frames a cada frame;
    - las texturas nuevas pierden su mip mayor (lado > 128);
    - `mallopt(M_PURGE)`.
  - Se apaga tras 5 s con margen (avail > 1800 MB y RSS < 1920 MB).
  - Las variables de entorno solo pueden **apretar** los topes, nunca aflojarlos.
- **Presupuesto Vulkan** (`V9_MAX_MB` = 1024, antes 640):
  - al 80 % del presupuesto, las texturas nuevas pierden 1 mip; al 92 %, 2 (la app degrada en vez de morir);
  - el tope sigue abortando al 100 %.
- **mon_kill_fold.sh** (fuera de la app, sigue al pid nuevo tras un reinicio). Mata si:
  - VmRSS > 3072 MB;
  - avail < 800 MB en 3 muestras, o < 500 MB en una;
  - Gpu > base + 1800 MB;
  - Graphics > 1536 MB.
  - La TOTAL RSS de dumpsys solo se registra, porque al cargar cuenta dos veces la memoria gráfica.

## Escalones (5 min pilotados en Five, H15_MEMPROFILE, `datos/<t>_*.csv`)

| Escalón | Pantalla | maxTex | VmRSS pico | H15 pico | MemAvailable mín | fps media / mín | frame_max | v9 |
|---|---|---|---|---|---|---|---|---|
| cordura | interior | 512 | 1310 | 1417 | 4537 | 25,6 / 19,3 | 92,8 ms | 455 MB |
| T1 2 GB | interior | 512 | 1447 | 1418 | 4331 | 21,8 / 12,9 | 98,9 ms | 458 MB |
| T2 2,5 GB | exterior | 1024 | 1266 | 1388 | 4579 | 25,2 / 21,1 | 136,8 ms | 437 MB |
| T3 3 GB | exterior | 2048 | 1267 | 1388 | 4668 | 26,2 / 20,7 | 133,8 ms | 434 MB |

- Ninguna muerte por memguard ni por el monitor, y PRESION nunca se encendió.
- Las cuatro cargas de cada escalón son reinicios limpios tras el game over (`fast_restart`), con una sola instancia cada vez.
- **Los fps no dependen de la memoria**: el juego va limitado por la CPU (25 ms/frame). T1 da menos fps porque es la pantalla interior.
- **A/B de texturas** (exterior, frame 600), de maxTex 512 a 2048:
  - texturas: 246 → 266 MB;
  - v9: 413 → 433 MB;
  - VmRSS: 1211 → 1241 MB.
  - Five solo tiene 31 niveles de 1024 y 1 de 2048 en `tex.pkg`: el escalón alto apenas cambia la memoria.
- **Prueba de presión** (`MG_TEST_PRESSURE_S=25`):
  - se encendió PRESION y no hubo cierre;
  - RSS 1245 → 1236 MB;
  - fps ~23,6 → ~22,5 (el recorte por frame cuesta 1-2 ms de CPU).

## config.cfg

- Copia del original: `datos/config.cfg.movil_antes_o18` (md5 `ad394b39…`). El regenerado está en `datos/config.cfg.regenerado_o18`. Tenía FOV 80, maxTex 512, 2 luces, 60 fps y calidad 3.
- El shell no puede borrar ficheros de la app, así que se vació. La app ahora trata un config.cfg sin líneas `seta` como inexistente y lo regenera.
- Regenerado con el perfil Alto de Android:
  - calidad 2, maxTex 2048, `sm_maxLights` 2, `sm_enable` 1;
  - `com_maxfps` 60, FOV 65, `h13_battery` 1.
- `deploy_data.sh` ya **nunca** copia `players/*`.

## Destellos blancos junto a la mesa

- **No se reproducen** en el exterior, ni con 2 luces ni con 4 (config o18d):
  - vídeos `screenrecord` analizados frame a frame: 0 saltos de píxeles blancos;
  - capturas de 4 posiciones: `08_mesa_4focos_t6s.jpg`, `09_mesa_normal_*.jpg`.
- El caso que vio el usuario era en la pantalla interior con la config del Mac.
- Sin reproducción no había nada que aislar, así que no se probaron `H9_SHADOW=0` ni `H9_REFLECT=0`.

## Selector de mapas (APK combinado: M0 + OLA 17 + OLA 18, exterior)

1. Pausa → fila **MAPS**: `01_pausa.jpg`.
2. **SELECT MAP**: `02_mapas.jpg`.
   - Kino sale en blanco al tener datos.
   - El resto sale en gris con «N FILES MISSING»: `03_gris.jpg`.
   - Tocar un mapa gris solo lo resalta; no lanza nada.
3. **Back** vuelve a la pausa: `04_back.jpg`.
4. La lista se desplaza: `05_desplazar.jpg`, `06_arriba.jpg`.
5. Tocar KINO escribe `players/bo1_map.txt` = `zombie_theater` y **reinicia la app limpia**, con un solo pid nuevo: `07_kino.jpg`.
- Detalles:
  - filas de 112 px (≈ 42,7 dp), algo por debajo de 44 pt;
  - la barra de resaltado es más estrecha que los nombres largos (estético).
- Al acabar se dejó `bo1_map.txt` vacío: la app vuelve a Five por defecto.

## Kino (zombie_theater, OLA M1 sin terminar)

- Datos: `deploy_data.sh --map zombie_theater`, 51 ficheros y 629 MB, md5 verificado, a `files/maps/zombie_theater`. Quedaban 139 GB libres.
- **Primer intento**:
  - abortó por el presupuesto Vulkan: «TOPE TOTAL SUPERADO (1024 MB)»;
  - causa: 880 MB de texturas RGBA8, porque Kino no tiene `tex.pkg`;
  - pico RSS 1618 MB.
- **Con la degradación por presupuesto, carga y se juega 3 min**:
  - VmRSS pico 1813 MB (H15 hwm 1857 MB);
  - MemAvailable mín 3972 MB;
  - v9 821 MB;
  - fps media 25,3 (en juego 20-26);
  - tirones en la carga de hasta 1,76 s;
  - 6 avisos «presupuesto al 80-9x %».
- Hubo **1 reinicio limpio a los ~87 s**, sin señal y con salud 100. Hay 0 zombis porque Kino no los genera aún (M1). La causa no se aisló.
- Kino no se ha arreglado.

## Ficheros

- `datos/<t>_mem.csv`: monitor. Columnas `t_s,gpu_mb,total_gpu_mem_mb,memavail_mb,vmrss_mb,rss_anon_mb,rss_file_mb,rss_shmem_mb,pss_mb,dumpsys_rss_mb,graphics_mb`.
- `datos/<t>_muestras.csv`: muestras del piloto.
- `datos/<t>_resumen.txt`: salida de `long_test_fold.sh`.
- `datos/selector_mem.csv`: monitor durante la prueba del selector.
