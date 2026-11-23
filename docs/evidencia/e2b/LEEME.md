# OLA E2b: Call of the Dead (zombie_coast) completo

Pruebas en el Mac (sin Fold) con el binario `out_vk_e2b_h5/p3` (OSUF=e2b, Vulkan/MoltenVK, H5G y H5FX), el 2026-11-18. El servidor
ejecuta el GSC original sin tocar; el cliente del mapa es `harness2/maps/h19_zombie_coast.cpp`. Partidas dirigidas con `H5_DEV=1`
(devgui original: `open_sesame`, `power_on`, `director_easy`, `round_next`), `H5_TIMED` (tp/tpl/tpsee, `use`, `usetn`, y las acciones
nuevas `jump`, `melee` y `frag`) y `SCRIPT=0`; el resto con el piloto (`SCRIPT=2`).

| Elemento | Estado | Prueba |
|---|---|---|
| Escarcha del agua helada (flags 5/6/7, `generic_filter_frost`) | hecho | 01; log `agua helada: escarcha (frost_invade)`, opacidad 0,1 cada 3 s, `frost_retreat` al salir y `quitada` |
| Congelado (flag 6, `freeze`) | hecho, sin verlo en partida | el GSC solo lo pone con la opacidad al máximo (30 s en el agua) |
| Tirolina (flag 0: FOV 65 a 55, temblor, vuelta al FOV) | hecho | 02 durante el viaje, 03 llegada; `tirolina: FOV 65 -> 55 y temblor`, `evt_zipline_slide`, `fin de la tirolina` |
| Jugador falso de tirolina y lanzador (flags 1/3/4) | no aplica en solo | el .csc solo los crea para los OTROS jugadores |
| Lanzador (flinger) | ver tabla de huevos | GSC |
| Electrocutado: jugador (flag 8) y zombis (flag de actor 2) | hecho | 15 rumbles del jugador; `buff_electrified` en `j_spinelower` |
| Director: luz de `tag_light` por fases (flag 3) | hecho | 04; docile, light_big (ira), light, light_blink, light_blink |
| Director: ira `ZDA` (Earthquake 0,4 / 1,7 s) | hecho | `el director se enfada (ZDA)`; sacudida con `H5FX_Earthquake` (h5_fx) |
| Director: pasos `fly_step_director_` (flag 4) | hecho | `fly_step_director_default` en el log de sonido |
| Director: muerte (flag 5, FX de cabeza y torso) | hecho | 05 ira, 06 humo de la muerte; con `director_easy` |
| `snd_futz` (`dclm`/`dmad`) | hecho | pone la dvar del motor como el .csc |
| fxanims: grúa (4 ganchos) y botes salvavidas (2) | hecho | 07, 08; `6 fxanims animados` (DObj de cliente, árbol fxanim_props_dlc3) |
| Módulo de aterrizaje (lander) | no aplica | es de Ascension; en Coast solo queda comentado en `_zombiemode_player_zipline.gsc` |
| Faro, PaP, Morse, niebla, createfx | hecho en M8 | — |
| Perros | NO, como el original | `dogs_enabled = false`, sin spawners |

## Huevos de Pascua (GSC original; se juzgan por sonidos, exploders y clientnotify)

| Paso | Estado | Prueba |
|---|---|---|
| Corriente, timón (2) y EOT (3/1) | hecho | `zmb_haxorz_suxorz`, bocina; `usetn` |
| ffs (gárgola + `trig_start_voices`) | hecho | `vox_chr_0_egg_response_0` |
| cancer (fusible) | hecho | `zmb_grabit_wontyou`, `trig_fuse_replace` → exploder 780, `zmb_winepull`, `zmb_craziness_supreme` |
| hgs (campo de fuerza) | hecho | exploder 770 y `zmb_wizzybizzy_home_loop` 21,5 s después |
| aries (granada santa, 4 fuentes) | parcial: 2 de 4 | fuentes 2 y 4 con `frag` real: `zmb_wizzybizzy_explo`. La 1 y la 3 no reciben daño desde los puntos probados (la explosión no las ve: CanDamage 0); sin hgd no se puede seguir |
| aca, pisces, leo, entrega, capricorn | no probados | necesitan hgd; `melee` (cuchillo) ya existe para aca y capricorn |
| virgo, denlo, libra | no aplica en solo | solo con más de un jugador |
| Lanzador (flinger) | hecho (GSC) | `zmb_flinger_fling`, `airrush`; 08 en vuelo |
| Radios (`vox_radio_egg_0..4`) | parcial: 4 de 5 | 0 a 3 suenan con `use` (`vox_radio_egg_1` 45,7 s, `_2` 37,9 s); la 4 no se disparó desde los puntos probados |
| Huevo de música (3 meteoritos) | hecho | tras el 3.º `zmb_meteor_loop` usado: `musica 'WAVE' -> 'EGG'` |

## Selftest (`selftest_mac.sh`, OSUF=e2b)

| Mapa | Juego / reloj | Resultado | Pico RSS / footprint |
|---|---|---|---|
| zombie_coast | 180 s / 65 s | PASA, 0 errores nuevos | 743 MB / 1724 MB |
| Five (por defecto) | 120 s / 83 s | PASA, 0 errores nuevos | 707 MB / 1680 MB |
| zombie_theater (Kino) | 180 s / 99 s | PASA, 0 errores nuevos | 749 MB / 1709 MB |

## Capturas

01 escarcha, 02 tirolina (FOV 55), 03 llegada de la tirolina, 04 luz eléctrica del director, 05 director enfadado,
06 FX de muerte del director, 07 gancho de la grúa (fxanim), 08 lanzador en vuelo.

## Pendiente

aries 1 y 3 (CanDamage 0), resto de la cadena con hgd, radio 4, FX de explosión de la granada (hueco común de h5_fx),
FX de cliente de las armas maravilla.
