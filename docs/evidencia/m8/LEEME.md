# OLA M8: Call of the Dead (zombie_coast) en el Mac

Capturas del port nativo (harness2, `out_vk_m8_h5/p3`, Vulkan/MoltenVK, 1280x720), tomadas el 2026-11-18 en el Mac (sin Fold).
Las partidas dirigidas usan `H5_DEV=1` (devgui original: `zombie_devgui money|power_on|pack_current_weapon|dog_round`), `H5_TIMED` (tp/tpl, USE y disparo), `SCRIPT=0` y, para probar el cliente sin esperar al servidor, `H19_COAST_NOTIFY` (inyecta los clientnotify `pp1`, `PPH`, `lhfo`, `lhfd`, `lmc`, `slc`).

| Archivo | Qué demuestra |
|---|---|
| 01_faro_sin_corriente.jpg | playa, mirando al faro antes de la corriente: visión `zombie_coast_2`, faro apagado |
| 02_corriente_destello_powerOn.jpg | `ZPO`: visión `zombie_coast_powerOn` (0,1 s, se quita a los 6 s), destellos del sol (`coast_sun_light_flashes`) y el faro encendido (`LHL`, `fx_zmb_coast_spotlight_main`) |
| 03_faro_haz_girando.jpg, 04_faro_haz_girando_2.jpg | el haz del faro gira 5° cada 0,1 s (`RotateTo` del .csc) |
| 05_ventisca_niebla_exterior.jpg | ventisca del servidor (`manage_blizzard`, flag de cliente 2): niebla exterior del .csc en 10 s, exploders 101/102 |
| 06_lhfo_vision_rovingEye.jpg | `lhfo` (el faro "enloquece" antes de mover el PaP): visión `zombie_coast_rovingEye` y haz con ángulos al azar |
| 07_faro_tras_ciclo.jpg | el faro sigue girando tras `lhfd` + `pp1` (apunta 1 s a la ubicación del PaP) y `PPH` |
| 08_interruptor_corriente.jpg | interruptor real `use_elec_switch`: «Hold USE to Turn On the Power» → `zmb_switch_flip`, `evt_poweron_*`, ZPO |
| 09_juggernog.jpg | Jugger-Nog (−2500, salud 250) con la corriente; la máquina no se ve (script_model de servidor) |
| 10_pap_mustang_sally_disparo.jpg | `pack_current_weapon` → `m1911_upgraded_zm` (Mustang & Sally) y disparos con explosión, ya sin caída (ver abajo) |
| 11_caja_residence.jpg | caja (−950) en `residence_chest`: el inicio es aleatorio (`level.random_pandora_box_start`) |
| 12_director_george.jpg | el director (George Romero) fuera del agua, con su lámpara, en el selftest dirigido |

## Notas

- **Perros: NO**, como el original: `level.dogs_enabled = false` y no hay spawners de perro. `dog_round` no hace nada.
- **Enemigos especiales:** `custom_ai_type` = director + faller.
  - El director sale del agua a los ~6 s de `fade_in_complete` (exploder 900, `zmb_director_exit_water`, `vox_romero_start_*`). Camina hacia el jugador y, al recibir daño, se enfada (`zmb_director_light_start`, `damage_zort`, `ground_hit`). Sus voces y taunts (`vox_romero_taunt_*`, `vox_director_behind_you`) suenan.
  - Los fallers no se han comprobado por separado: el log no los distingue de los zombis normales.
- **Compras comprobadas:**
  - quick revive (−500);
  - corriente con `use_elec_switch`;
  - Jugger-Nog (−2500, salud 250);
  - puerta del barco (`pf452_auto01`, −750, `zmb_ship_door`);
  - escombro `beach_debris` (−750);
  - caja (−950, dos tiradas, `spectre_zm`);
  - PaP por devgui.
  
  El PaP real aparece en una de las 3 `pap_location` cuando el faro termina su ciclo (100-120 s + 15 s). Ese ciclo del servidor llega bien al cliente (`lhfo` a los 116 s, `lhfd` y `pp1` a los 131 s, exploders 211/201).
- **Arreglo común:** antes, disparar la M1911 mejorada (o cualquier explosión cerca de DynEnts) tiraba el juego con SIGSEGV en `DynEntSv_GetClosestEntities`, porque `dynEnt_explodeMaxEnts` no estaba registrada (dato a cero de genstubs). `h5_game.cpp` la registra ahora con los valores del original, junto con `dynEnt_bulletForce` y `dynEnt_explodeForce`. Era la misma caída de Kino con la corriente temprana (pendiente M2).
- **Guion:** `tpl` deja el cabeceo en 85 (mirando al suelo) cuando el punto mirado está por encima del ojo, porque usa `vectoangles` sin normalizar. Por eso las capturas del faro usan `tp X Y Z yaw pitch`. Común, sin tocar.
- **No se ven** la caja, las máquinas, las piezas del PaP ni los barcos/grúa animados: son `script_model` del SERVIDOR (hueco común).
- Datos: `fetch` (slug `cotd`, con vídeo) va a la raíz interna `native/gamedata_maps/zombie_coast`. `check`: COMPLETO. `pak`: 1810 sonidos, 57,7 MB, 0 corruptos. Falta `shock/zombie_death.shock` (se usa default.shock) y `tex.pkg` (solo para el Fold).

## Selftest (180 s de juego = 10800 frames, OSUF=m8, mismo binario, Mac)

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Call of the Dead | PASA, 0 errores nuevos | 63 s | 5,8 | 741 MB |
| Five | PASA, 0 errores nuevos | 104 s | 9,6 | 707 MB |
| Kino | PASA, 0 errores nuevos | 88 s | 8,1 | 744 MB |

En Call of the Dead sale 3596 veces `Field loopSoundFade changed for archived eType Player Entity when we thought it never would`. Es el diagnóstico de `sv_msg_write` que ya está en `selftest_conocidos.txt` (OLA M1), así que el fichero no cambia.
