# OLA 17: batería del móvil en el HUD (2026-11-17)

## Qué hace

- Icono de batería relleno según el nivel, porcentaje al lado y rayo cuando el móvil está enchufado o cargando. Por debajo del 15 %, todo en rojo.
- Esquina superior izquierda, **dentro de la zona segura** (`H13_SafeInsets`: recorte, esquinas y gestos leídos en tiempo de ejecución; nada fijo al Fold). Tamaño por el lado corto de la pantalla (icono ≈ 2,8 %).
- Se dibuja con la lista 2D del renderer original (`R_AddCmdDrawStretchPic`, `R_AddCmdDrawQuadPic` para el rayo, `R_AddCmdDrawText` con `fonts/normalFont` y sombra de estilo 3), encima del HUD y de la pausa/ajustes.
- Ajuste **BATTERY INDICATOR** (YES/NO) en SETTINGS > GAME, debajo de SUBTITLES; dvar `h13_battery` (1 por defecto), se guarda en `players/config.cfg`.
- Variables: `H13_BATT=0` lo quita (y la fila); `H13_BATT_SIM=pct,carga` lo simula (Mac).
- Solo Android lee la batería: hilo propio de `android_main.cpp`, cada 30 s, intent pegajoso `ACTION_BATTERY_CHANGED` (level/scale, plugged, status) con `BatteryManager` de reserva. Nada por frame. En el Mac no se dibuja nada sin la simulación y la fila no sale.

## Ficheros

- harness2: `h13_batt.cpp` (nuevo), `h13_hud.cpp` (`H13_SafeInsets` ya no es `static`), `h5_play.cpp` (llamada en `H5F_Draw2D`), `h10_settings.cpp` (fila, dvar, config), `build.sh`.
- nativeapp: `src/android_main.cpp` (hilo de batería).
- Arreglo de paso en `h10_settings.cpp`: `PatchRootMenu` tomaba el título `@PATCH_GAME_CAPS` del panel derecho de `options_game` como si fuera el botón GAME de la columna izquierda. El título bajaba al hueco de VOICE CHAT y el botón GAME no subía. Ahora solo mira la columna izquierda.

## Pruebas en el Mac (binario `out_vk_b17_h5`, vk, -O2)

| Captura | Qué |
|---|---|
| `01_mac_sim_57pc_exterior_2092x1080.jpg` | 57 %, zona segura de la exterior (l133 t110 r27 b84) |
| `02_mac_sim_12pc_cargando_rojo.jpg`, `02b_…` | 12 % cargando: rojo con rayo |
| `03_mac_sim_pausa.jpg` | Visible con la pausa abierta |
| `04_mac_ajustes_game_fila_bateria.jpg` | Fila BATTERY INDICATOR = YES, título GAME en su sitio |
| `05_mac_fila_bateria_NO_tras_toque.jpg` | Toque en la fila: pasa a NO, el indicador desaparece y se guarda `seta h13_battery "0"` |
| `06_mac_sim_100pc_cargando_4x3.jpg` | 1600x1200, zona segura t48 |

- `selftest_mac.sh` (OSUF=b17, 180 s): **PASA**. Código 0, 0 SIGNAL, 0 errores nuevos, ronda 3. Sin simulación no sale el indicador y el HUD queda igual (`datos/selftest_mac_resumen.txt`).

## Pruebas en el Fold (APK `nativeapp/out_b17/bo1native.apk`, md5 `6bef73d3…`, 0 rutas `/Users/`, `install -r`)

- El móvil estaba **ABIERTO** (interior, 2208x1840 en horizontal, pantalla completa). La primera prueba con guardas la mató `mon_kill_fold.sh` en la carga, por la regla de RSS de dumpsys (1828 MB; el doble conteo ya conocido de la OLA 16).
- Después el usuario abrió la app a mano y jugó. Solo se observó en pasivo: capturas y logcat, sin parar su sesión.
- **Porcentaje real:** logcat `bateria: 17% (intent)` con `dumpsys battery` level 17. Tras su reinicio, `bateria: 16% (intent)` con level 16. Sin cargador, así que sin rayo y en blanco (`07_…`, `08_…`; `datos/`).
- memguard en su sesión: RSS 1263-1267 MB, MemAvailable ≈ 5 GB.
- No se probó en el Fold: el rayo con cargador real, el rojo por debajo del 15 % ni la exterior. En el Mac sí están probados con la simulación.

## Aviso del usuario durante la prueba

- «Al acercarme a la mesa da flaseados blancos». No viene de esta ola: el indicador solo dibuja 2D en la esquina.
- En su sesión el log dice `[H9] sombras: … 4 focos`. Es el `players/config.cfg` del Mac que quedó en el móvil en la OLA 16 (`sm_maxLights 4`); Alto Android usa 2.
- Sospecha, sin confirmar: sombras de focos (OLA 9) o sondas de reflejo cerca de la mesa. Para aislarlo, probar con `debug.bo1.env=H9_SHADOW=0` y luego con `H9_REFLECT=0`.
