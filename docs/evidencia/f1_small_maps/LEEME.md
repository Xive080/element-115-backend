# OLA F1: mapas pequeños (Five, Kino, Nacht, Verrückt)

Port nativo (harness2, rama `wip/checkpoint-f1`, binario `out_vk_f1_h5/p3`, Vulkan/MoltenVK, 1280x720), Mac, 2026-11-23.
Partidas dirigidas con `H5_TIMED` (`tpsee`, `use`, `usetn`, `ads`, `fire`, `shot`), `H5_DEV=1` (devgui original: `zombie_devgui money|power_on`), `zombie_cheat 1` y `SCRIPT=0`.

## 1. Inventario (scripts originales del ff contra lo que había)

Comparé los `clientscripts/*.csc` y `maps/*.gsc` de cada mapa (sacados con `H6A_DUMPRAW`) con los clientes a mano `maps/h19_<zona>.cpp`.
El servidor ejecuta el GSC original sin tocarlo, así que todo lo que es GSC (huevos, trampas, caja, ventajas, armas de pared, potenciadores) ya está y solo hay que probarlo.
Lo que faltaba era lo del cliente (CSC), que aquí se escribe a mano.

Leyenda: **hecho F1** = lo añade esta ola; **ya estaba** = de olas anteriores; **probado F1** = probado en partida en esta ola; **no** = no se puede, con la causa.

### Five (zombie_pentagon), con perros

| Elemento | Origen | Antes de F1 | Estado |
|---|---|---|---|
| createfx de cliente: 372 oneshotfx | createfx/zombie_pentagon_fx.csc | **no se dibujaba ninguno** | hecho F1 (372 lanzados, 0 sin FX) |
| exploders 2000 (al empezar), 2001 y 3500 (corriente), 1001-1004 (respiraderos del quad) | ídem + ActivateClientExploder | se perdían | hecho F1 (2000: 17 FX, 2001: 4, 3500: 14) |
| FX de trampas `nhe`/`she` (zapper en los script_struct sin modelo) | zombie_pentagon.csc trap_fx_monitor | faltaba | hecho y probado F1 (`nhe1` → 4 FX, captura 01) |
| trampa eléctrica: pieza, batería, compra | GSC zombie_pentagon_traps | sin probar | probado F1 (`zmb_battery_pickup`, `zmb_battery_insert`, `zmb_cha_ching`, «The trap is active.») |
| portales: pack siempre encendido; clientflag 5 cambia normal/pack; `cool_fx` 20 s; `ae1` visión flare | zombie_pentagon_teleporter.csc | faltaba | hecho F1; probado el cambio por la clientflag 5 al dar la corriente (captura 02) |
| parpadeo de luces de ventajas (`perksacola`) | _zombiemode.csc perk_start_up | faltaba | hecho F1 (el mapa trae 1 struct `perksacola`: 6 pasos) |
| huevo de los 3 teléfonos (`secret_phone_trig`) → DOA + música `egg` | GSC zombie_pentagon_amb | sin probar | ver §2 |
| luces, visión por planta, pantallas, ascensores | — | ya estaba (M2/7e/9/14) | — |
| `smodel_light_electric` | — | — | no aplica: el mapa no tiene ninguno |

### Kino der Toten (zombie_theater), con perros

| Elemento | Origen | Antes de F1 | Estado |
|---|---|---|---|
| createfx: 190 oneshotfx | createfx/zombie_theater_fx.csc | **no se dibujaba ninguno** | hecho F1 (190 lanzados, 0 sin FX) |
| 58 exploders (37 números): teletransporte 102/201/202, quad 10xx/20xx, lámparas `tl*` | ídem | se perdían | hecho F1 (vistos 102, 1001-1016, 2002-2004) |
| salas del huevo (`trigger_eeroom_visionset` x4): visión asylum / pentagon / girl new / girl old | zombie_theater.csc | faltaba | hecho y probado F1 (capturas 04 y 05) |
| parpadeo de ventajas | _zombiemode.csc | faltaba | hecho F1 |
| `pl1`: smodel_light_electric → lights_indlight_on | zombie_theater.csc | faltaba | hecho F1 (el mapa tiene 0: no cambia nada) |
| meteoritos x3 (`meteor_egg_trigger`) → música `egg` | GSC zombie_theater_amb | sin probar | probado F1 |
| radios `audio_egg_radio` → `vox_zmb_egg_0N` | GSC | sin probar | probado F1 (`vox_zmb_egg_00`) |
| retratos `portrait_egg` (vox por personaje) | GSC | sin probar | probado F1 (`vox_plr_3_egg_port_nikolai_0`) |
| caja | GSC | sin abrir en prueba (M1) | probado F1: se abre, gira y sale el osito (captura 03) |
| trampas e1-e4/f1 | — | ya estaba (M1) | probado F1 otra vez (`e11`) |
| cámara extra del proyector (extracam) | zombie_theater.csc | — | **no**: el harness no tiene una segunda cámara de render |

### Nacht der Untoten (zombie_cod5_prototype), sin perros

| Elemento | Estado |
|---|---|
| createfx, visión, radio KZMB (ktr/rrd), luces | ya estaba (M2/M3) |
| huevo `evt_egg_killme` x3 (dañar 3 trigger_damage) → música `egg` | ver §2 |
| armario de armas (`weapon_cabinet_use`) | ver §2 |

### Verrückt (zombie_cod5_asylum), sin perros

| Elemento | Estado |
|---|---|
| createfx, visión, radio, trampas, start_lights, exploder 101 | ya estaba (M6) |
| retrete x3 → música `egg` | ya probado en M6 |
| sillón del dentista x3 → sonido `chair` | ver §2 |
| megafonía `play_pa_system` (alarm, comp, generador, `amb_pa_system`) y `play_the_numbers` | ver §2 |

## 2. Pruebas en partida (Mac)

| Archivo | Qué demuestra |
|---|---|
| 01_five_trampa_nhe_activa.jpg | Five: pieza (`trigger_trap_piece`) → batería (`trigger_battery_trap_fix`) → USE real en la caja (−1000): «The trap is active.», `nhe1` y rayos zapper del cliente |
| 02_five_portal_del_pack.jpg | Five: portal del Pack-a-Punch (`pentagon_teleport_fx_pack`, `zombie_pentagon_teleporter`), encendido desde el principio como en `teleporter_fx_setup` |
| 03_kino_caja_abierta_osito.jpg | Kino: la caja se abre (`usetn treasure_chest_use`), gira 22 armas y sale el osito (la caja se mueve) |
| 04_kino_sala_huevo_asylum_vision.jpg | Kino: dentro de `trigger_eeroom_visionset` asylum_room → `VisionSetNaked zombie_theater_eroom_asylum` (cámara pegada a la pared: el guion teletransporta a coordenadas fijas) |
| 05_kino_sala_huevo_girlnew_vision.jpg | Kino: sala girls_new_room con su visión sepia; al salir vuelve `zombie_theater` |

Resultados de los logs:
- **Five**: createfx 372/372; exploders 2000 (17 FX), 2001 (4) y 3500 (14) con la corriente; `portales normales (clientflag 5 = 1)` con la corriente; parpadeo de ventajas (6 pasos). Trampa `nhe` probada con USE real; con `usetn` no se compra.
- **Five, teléfonos**: con USE real, el teléfono 1 (−2215,2239) da `zmb_egg_phone_activate`. Los teléfonos 2 y 3 no respondieron ni a `usetn` ni a USE, y en la 1ª partida `usetn` tampoco activó el 1. Solo se oye el bucle `zmb_egg_phone_loop` de los teléfonos 1 y 3. La causa no está cerrada (sospecha: `UseTriggerRequireLookAt` o el `PlayFXOnTag(..., "tag_light")` sobre `p_zom_emergency_phone`). **Falta probarlo en el Fold.**
- **Kino**: createfx 190/190; exploders 102 (teletransporte), 1001-1016 (lámparas `tl*`) y 2002-2004. Los 3 meteoritos dan `zmb_meteor_activate` y `vox_plr_3_egg_pedastool_0..2`, y la música pasa de `WAVE` a `EGG` (`mus_egg`, 228 s). Radio: `vox_zmb_egg_00`. Retrato: `vox_plr_3_egg_port_nikolai_0`. Trampa del vestíbulo: `e11`, con 0 errores de script.
- Fallo propio encontrado y arreglado (commit 7b2a3ae): `PortalFrame` lanzaba el portal del pack antes de que corriera el reloj de FX, lo que provocaba un SIGSEGV en `FX_SpawnEffect` y tumbaba el selftest de Five.

## 3. Sin probar y lo que no se puede

- **Sin probar en partida** (había guiones listos, pero se cortaron porque el usuario pidió no hacer más pruebas largas en el Mac; van al Fold):
  - Nacht: `evt_egg_killme` x3 (disparo con `ads`+`fire`), radio KZMB `ktr`/`rrd` y armario de armas.
  - Verrückt: sillón del dentista x3 (`chair`), megafonía, `the_numbers` y radio.
  - Five: teléfonos 2 y 3, `cool_fx`, `ae1` y trampa `she`.
  - Selftests de los cuatro mapas con el arreglo de PortalFrame.
- **Radio KZMB con disparo real** (Nacht y Verrückt): no se puede de momento, porque es un `script_model` de servidor sin colisión de bala en el harness. Es un hueco común, no del mapa. Se prueba con `H19_NACHT_RADIO` o `H19_VERRUCKT_RADIO`.
- **Extracam del proyector de Kino**: no se puede, porque el harness no tiene una segunda cámara de render.
- **Brillo de ojos de los zombis**: no lo dibuja ningún código. Es común a todos los mapas, no es de esta ola.
