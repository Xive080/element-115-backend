# OLA M6: Verrückt (zombie_cod5_asylum) en el Mac

Capturas del port nativo (harness2, `out_vk_m6_h5/p3`, Vulkan/MoltenVK, 1280x720), tomadas el 2026-11-18 en el Mac (sin Fold).
Las partidas de mecánicas usan `H5_DEV=1` (devgui original del GSC: `zombie_devgui money|dog_round`), `H5_TIMED` (tpl, USE y disparo) y `SCRIPT=0`.

| Archivo | Qué demuestra |
|---|---|
| 01_corriente_exploder.jpg | sala del interruptor tras `use_master_switch` (t=7,05 s): `ZPO`, `start_lights`, chispas de cables y exploder 101 (18 FX, a los +6,35 s como en el GSC) |
| 02_trampa_norte_activa.jpg | trampa eléctrica norte (`auto246`, −1000): «The trap is active.», `zapper_wall`/`zapper_fx` y chispas de los cables |
| 03_trampa_sur_activa.jpg | trampa sur (`auto242`, −1000), mismo aviso; se apagan solas a los 25 s (`northoff`/`southoff`) |
| 04_caja_cambiar_arma.jpg | caja (−950): «Hold USE to trade Weapons»; se recogió `g11_lps_zm` |
| 05_retrete_huevo.jpg | retrete (`toilet`, UseTriggerRequireLookAt): 3 usos → 3 `toilet_flush`, `zmb_cha_ching` y música `EGG` (`mus_asylum_egg`) |
| 06_selftest_verruckt.jpg | captura del selftest de Verrückt (PASA), ronda 2 |

## Notas

- **Perros: NO** (como el original). El `main` del mapa pone `level.dogs_enabled = false`, nadie llama a `_zombiemode_ai_dogs::init` ni a `enable_dog_rounds` y los mapents no traen spawners de perro. El devgui `dog_round` sale sin hacer nada.
- **Sin Pack-a-Punch** (`level.has_pack_a_punch = false`), como el original.
- Compras comprobadas: Juggernog (−2500, salud 250), trampas norte y sur (−1000 cada una), caja (−950), puerta `north_lower_door` (−750) y puerta `auto91` (−750). La puerta eléctrica del centro (`electric_door`) se abre sola con la corriente (`door_buzzer` + `door_slide_open` x2).
- Radio KZMB: con `H19_VERRUCKT_RADIO=44000` (damage en la radio) suena la canción 0 `wtf`. El disparo real (`fire 800`) no le da: la radio es un `script_model` de servidor y no tiene colisión de bala en el harness.
- Retrete: el uso pide estar a menos de 72 u del centro del trigger (bounds, como el SP). Desde (-164,-845) funciona; desde más lejos no.
- **No se ven** la caja, las máquinas de ventajas, las cajas de las trampas ni la radio: son `script_model` del SERVIDOR (hueco común, ya visto en M3).
- Las capturas son oscuras porque el mapa original lo es.
- Datos: no se usó `BO1_MAPS=<externo>`; `fetch` fue a la raíz interna (`native/gamedata_maps`, fuera de git, 427 MB nuevos con dedup). Falta `vision/zombie_cod5_asylum.vision` (se usa la visión del CS 1550) y `shock/zombie_death.shock` (default.shock, ya conocido).

## Selftest (180 s de juego = 10800 frames, OSUF=m6, mismo binario, Mac)

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Verrückt | PASA, 0 errores nuevos | 126 s | 11,7 | 650 MB |
| Five | PASA | 106 s | 9,8 | 707 MB |
| Kino | PASA | 96 s | 8,9 | 747 MB |
| Nacht | PASA | 52 s | 4,8 | 588 MB |
| Der Riese | PASA | 94 s | 8,7 | 704 MB |
