# OLA E3a: Ascension (zombie_cosmodrome) completo

Capturas del port nativo en el Mac (harness2, binario `out_vk_e3a_h5/p3`, Vulkan/MoltenVK, 1280x720), 2026-11-18, sin Fold.
Código en la rama `wip/checkpoint-e3` de harness2: checkpoint f01804f y cierre 08a5653.

Las partidas dirigidas usan `H5_DEV=1` (devgui original), `H5_TIMED` y `SCRIPT=0`. Los guiones están en `guiones/`:
`run.sh SALIDA SEGUNDOS "GUION" [VAR=val]` (carpeta temporal en `$E3A_TMP`), `t2c.sh` (lander + cohete + RX), `t3.sh` (radios, osos,
muñecas, agujero negro), `t10.sh` (botones sincronizados aislados), `t11.sh` (radios y osos), `t14.sh` (cadena de Samantha 1-6, unos 8 min).

| Archivo | Qué demuestra |
|---|---|
| 01_lander_en_vuelo.jpg | viaje comprado en el lander (estación 1 → 5): motores, puertas, pantallas, sacudidas de cliente |
| 02_cohete_despegando.jpg | despegue del cohete tras los 3 viajes y el panel `trig_launch_rocket` (exploder 5701, bandera 0) |
| 03_cohete_RX_restos.jpg | el cohete derribado con la ray gun (`rocket_dmg` → clientnotify `RX`): restos |
| 04_pack_a_punch.jpg | la máquina del Pack-a-Punch, abierta por la secuencia original (3 viajes + lanzamiento) |
| 05_agujero_negro_vision.jpg | visión `zombie_black_hole` dentro del agujero negro (Gersh) |
| 06_agujero_negro_portal.jpg | portal y destello del Gersh (CSC `_zombiemode_weap_black_hole_bomb`, común con Moon) |
| 07_monitor_centrifuga_sin_lila.jpg | el monitor de la caja de la centrífuga desde suelo válido: sin superficie lila |
| 08_lila_desde_dentro_de_solido.jpg | la "superficie lila": solo sale con la cámara metida en un sólido por `tpl` |
| 09_paso6_gersh_combinacion.jpg | paso 6: el Gersh en el punto focal (−31,−1336,−165) con la ray gun mejorada |
| 10_recompensa_death_machine.jpg | recompensa de la cadena: Death Machine en la mano |

## Resultado por elemento

- **Lander y viajes: HECHO.** Llamadas desde las cajas 1/3/4 y viajes 1→5, 3→5, 4→5; letreros del cohete (banderas 4/6/5).
  El viaje se compra con `usetn pf21_auto265` (el trigger_use `zip_buy`, brush *219, unido al lander); `use` real no llega al trigger.
- **Cohete y lanzamiento: HECHO.** Panel → despegue a los 10 s (moveto +50000 en 50 s), Earthquake del servidor, RX con la ray gun.
- **Pack-a-Punch: HECHO.** Como el original: se abre tras los 3 viajes al cohete y el lanzamiento; la compra (−5000) funciona.
- **Centrífuga: HECHO.** Luces de aviso (bandera 11), giros al azar del servidor. Rumble: no hay en el arnés.
- **Superficie lila: no es un fallo del render.** Es el color de fondo detrás de geometría con backface culling, visto con la cámara
  dentro de un sólido (jugador atascado en z −439/−479 por `tpl`). Desde suelo válido (−499,569,−485) y (−488,450,−485) no aparece.
- **Agujero negro (Gersh): HECHO** en `maps/h19_weap_black_hole_bomb.cpp` (común): portal, destello, tirón de los zombis,
  horizonte de sucesos al apagarse y visión. `H19_BHB=0` lo apaga. Moon usa `H19_BhbInside` para su visión.
- **Sacudidas de cliente: HECHO.** `lander_rumble_and_quake` (bandera 7) y el grito de Samantha ("sia").
- **Radios 1-6: HECHO** (secuenciales). **Osos ×3 → `mus_egg`: HECHO.** **Muñecas: HECHO** (voz de respuesta).
- **Cadena de Samantha:** ver la tabla de abajo.
- **Monos espaciales: SÍ y funcionan** (ronda de monos, landers, visión y niebla).
- **Gorila cósmico: NO**, tampoco en el original (nadie arranca `_zombiemode_ai_ape`).
- **Perros: NO**, como el original.

| Paso | Qué es | Resultado (t12) |
|---|---|---|
| 1 | agujero negro sobre el generador | HECHO (`zmb_gersh_teleporter_out`) |
| 2 | terminal | HECHO (`zmb_comp_activate`) |
| 3 | 4 botones en < 0,5 s (ronda de monos) | HECHO (`zmb_misc_activate`, `vox_ann_egg3_success`, `vox_gersh_egg3`) |
| 4 | placa de presión 120 s | HECHO (`vox_ann_egg4_success`) |
| 5 | LUNA con el lander (5→4, 4→5, 5→3, 3→4) | HECHO (4 × `zmb_powerup_grabbed`, `vox_ann_egg5_success`, `vox_gersh_egg5`) |
| 6 | Gersh + ray gun mejorada + muñeca + thundergun mejorada | HECHO al primer intento (`zmb_egg_soul`, `vox_ann_egg6_success`, `vox_gersh_egg6_success`, Death Machine `minigun_zm`, `zmb_samantha_scream` y sacudida "sia") |

## Notas del guion

- La intro bloquea al jugador hasta t ≈ 12,3 s; las acciones van después de 13 s.
- `monkey_round` necesita una ventaja comprada en máquina (`perk_bought`).
- Botones: 4 `tpl` cada 0,12 s con USAR mantenido funcionan; cada 0,15 s no.
- Las letras se cogen en el aire: `trigger_radius` r200 h150 en la letra, solo si el lander fue **llamado** (no al subirse).
- `zombie_cheat 1` apaga `player_too_many_weapons_monitor`, que quitaba armas (y con ellas los puntos) al mejorar con el devgui.
- Paso 6: el Gersh se suelta ~2,3 s después de pulsar y dura ~8 s abierto; dar las muñecas antes de que se suelte lo cancela.
  Orden que funcionó: thundergun mejorada en la mano, Gersh y muñeca desde (−20,−1400) mirando abajo, thundergun a 200 u y ray gun al final.
  Al tomar la ray gun de la caja hay que tener en la mano la thundergun base (la caja sustituye el arma de la mano).
- `H6A_LOG=30000` hace falta para ver toda la cadena en el log de sonido.
- El árbol tras el parón: la imagen `bo1maps_m9.sparsebundle` hay que montarla de nuevo (`hdiutil attach -nobrowse`). El assert de
  `r_state.h` no sale en Ascension con este árbol.

## No reproducido

- `PlayRumbleOnEntity` y `snd_set_snapshot` (no hay en el arnés).
- Teléfonos rojos: no probados (salen al azar a los 120-300 s).

## Selftest

Binario `out_vk_e3a_h5/p3` (rama `wip/checkpoint-e3`, commit 08a5653). Todos PASA con 0 errores nuevos.

| Mapa | Segundos | Reloj | Pico RSS | Footprint |
|---|---|---|---|---|
| Ascension | 180 | 146 s | 788 MB | 1736 MB |
| Five | 120 | 69 s | 704 MB | 1674 MB |
| Moon (`H5_PLAY_SHOT=45`, como M10) | 180 | 112 s | 761 MB | 1715 MB |

