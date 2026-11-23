# OLA M7: Shangri-La (zombie_temple) en el Mac

Capturas del port nativo (harness2, `out_vk_m7_h5/p3`, Vulkan/MoltenVK, 1280x720), tomadas el 2026-11-18 en el Mac (sin Fold).
Las partidas de mecánicas usan `H5_DEV=1` (devgui original del GSC: `zombie_devgui power_on|open_sesame|money`, `zombiemode_debug_napalm 1`), `H5_TIMED` (tpl/tp y capturas), `H7E_NOTIFY` (inyectar `ec`) y `SCRIPT=0`; la de Napalm usa `SCRIPT=2` y `H5E_NEAR=170`.

| Archivo | Qué demuestra |
|---|---|
| 01_ruedas_agua_corriente.jpg | ruedas de agua `water_wheel_left/right` girando tras `wwl`/`wwr` (corriente a t=3 s; generador vibrando, `pl1` y 3 lámparas `model_lights_on` encendidas a los +4,5 s) |
| 02_templo_dia.jpg | escalera del templo desde la salida, de día (exploder 401 del `db` inicial: mariposas, libélulas, pájaros) |
| 03_eclipse_ec.jpg | misma vista 1 s después de `ec` (inyectado): exploder 402 (luna del eclipse, estrellas fugaces), niebla `eclipse_fog_on` y visión `zombie_temple_eclipse` (prioridad 3) |
| 04_combate_jungla.jpg | ronda con Napalm forzado (`zombiemode_debug_napalm 1`): el zombi Napalm sale a los 10,4 s y su fuego va pegado a los huesos (en esta captura sale un zombi normal) |
| 05_selftest_shangrila.jpg | captura del selftest de Shangri-La (PASA), ronda 2 |

## Comprobado en partida (log `[H19] Shangri-La`)

- **Corriente** (`power_on`): `ZPO` → generador (RotateRoll ±0,25 cada 0,1 s), `pl1` y lámparas a los +4,5 s, `wwr`/`wwl` (ruedas), exploders 48/49/15/8/9 del servidor.
- **PaP**: el servidor manda `pap_indicator_spinners = 14` al abrir puertas; las 16 ruletas (`pap_spinner1..4`) giran o vuelven a su sitio según los bits, con `evt_pap_spinner0N` y `evt_pap_timer_stop`.
- **Lanzas** (clientflag 3): al pisar la trampa `st5` salen las de su fila 3 veces (24 movimientos), con `punji_dust`, `evt_spiketrap_warn`, `evt_spiketrap` y `evt_spiketrap_retract`.
- **Laberinto** (clientflag 4): al entrar en las celdas el servidor baja y sube paredes (`evt_maze_wall_down/up`); el cliente mueve las paredes `maze_trap_wall` (10 movimientos en la prueba) con su polvo.
- **Puertas** (`open_sesame`), **caja** y **barricadas**: GSC original, sin cliente propio (la caja de cliente está comentada en el original).
- **Napalm**: 2 zombis Napalm en 70 s con `zombiemode_debug_napalm 1`; fuego en J_Wrist_RI/LE, J_SpineLower, J_Head y calor, que sigue a los huesos (se escribe `frameNow` del efecto, como FX_UpdateEffectBolt). Shrieker no salió en la prueba (el GSC prueba primero el Napalm); su bucle de sonido está hecho igual.
- **Visión y niebla**: `db` inicial (exploder 401), visión `zombie_temple`, cueva (`cave_vision_trig`: visión `zombie_temple_caves` 2 s y `cave_fog_on` 5 s) al entrar y salir.
- **Antorchas**: 11 bucles `amb_fire_medium` (snd_play_auto_fx).

## Notas

- **Perros: NO** (como el original): `zombie_temple_fx.csc` dice «we dont have dogs» y nadie llama a `enable_dog_rounds`. Los spawners `*_dog` de las zonas no son perros.
- **Rondas especiales**: monos ladrones de power-ups (`zombie_temple_ai_monkey.gsc`) y zombis Napalm/Shrieker en rondas normales (desde la ronda 5 y 4). En el selftest de 3 rondas no salen; con el devgui sí (Napalm comprobado).
- **No se ven**: la caja, las máquinas de ventajas, las puertas (carretillas, columnas) y las palancas: son `script_model` del SERVIDOR (hueco común, ya visto en M3). Las ruedas, el generador, las lámparas, las ruletas, las lanzas, las paredes del laberinto y las tablas sí, porque son de cliente.
- **Sin efecto visible en el harness** (se ponen las dvars del original): `r_skyTransition` (estroboscopio del cielo), `r_lightTweakSunLight`, `r_exposureValue`, `r_poisonFX_*` del viaje en el tiempo. `SetSunlight` no tiene equivalente.
- **No reproducido**: vapor de Napalm a la altura del agua (`getwaterheight`), `r_flameScaler`, brillo de Napalm (`setshaderconstant`), cadenas fxanim, rastros de cristales y estela de agua del huevo (clientflags 6-9), chorros de la cascada del huevo (`WF`), vibración del mando del laberinto y muñeco falso del géiser (solo cooperativo).
- La niebla de la cascada se pone al entrar en `waterfall_fog_change` (el original la repite cada frame mientras sigues dentro).
- Datos: `fetch` a la raíz interna `native/gamedata_maps/zombie_temple` (fuera de git), COMPLETO con vídeo; `pak` 1799 sonidos (58,2 MB, 0 corruptos, 4 avisos). Falta `tex.pkg` (`texpkg` no graba en el Mac; solo afecta al Fold). Las 4 `.vision` del mapa están.

## Selftest (180 s de juego = 10800 frames, OSUF=m7, mismo binario, Mac)

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Shangri-La | PASA, 0 errores nuevos | 121 s | 11,2 | 765 MB |
| Five | PASA | 107 s | 9,9 | 705 MB |
| Kino | PASA | 101 s | 9,4 | 747 MB |
