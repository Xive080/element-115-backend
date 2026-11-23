# OLA M5: Shi No Numa (zombie_cod5_sumpf) en el port nativo

Pruebas solo en el Mac, el 2026-11-18. No se tocó el Fold ni adb.

- Binario: `out_vk_m5_h5/p3` (harness2 en 3889fb4 con `maps/h19_zombie_cod5_sumpf.cpp` y `Byte4PackRgba` en `h5_light.cpp`).
- Servidor: GSC original de Shi No Numa sin tocar.
- Cliente: reproducción a mano de los `.csc` del mapa.
- Datos: `native/gamedata_maps/zombie_cod5_sumpf` (raíz por defecto, fuera de git).
  - En el disco exFAT externo `fetch` falla al deduplicar: `os.link` da Errno 45, porque exFAT no admite enlaces duros.
  - `map_pipeline.sh check` da COMPLETO y vídeo OK. El `pak` se generó. Falta `tex.pkg`, que solo hace falta para el Fold.
- Pruebas: partidas dirigidas con `H5_DEV=1` (devgui original) y guion `H5_TIMED` (tpl/use/shot), con `SCRIPT=0`. La ronda de perros se probó en otra pasada con el piloto (`SCRIPT=2`).

## Capturas

| Archivo | Qué demuestra |
|---|---|
| 01_inicio_niebla_pantano.jpg | Arranque: visión `zombie_sumpf` (CS 1550), niebla de `level_fog_init` y createfx (niebla baja y luna) |
| 02_choza_ventaja_double_tap.jpg | Choza NO abierta: el sorteo de ventajas dejó Double Tap. Se ve «Hold USE to buy Double Tap Root Beer [Cost: 2000]» |
| 03_bebiendo_double_tap.jpg | Compra real: −2000 y botella `zombie_perk_bottle_doubletap`. En otra pasada salió Juggernog (2500 y salud 250) |
| 04_trampa_electrica_comprar.jpg | Trampa eléctrica NO: «Press & hold USE to activate the electric barrier [Cost: 1000]»; llega `north_west_tgt` y se encienden 5 FX |
| 05_caja_start_chest.jpg | Caja `start_chest`: «Press USE for a Random Weapon [Cost: 950]» |
| 06_caja_rpk.jpg | La caja dio la RPK (en otra pasada salió la CZ75) |
| 07_trampa_tronco_activa.jpg | Trampa del tronco (pendulum, 750): «The trap is active.»; suenan `switch`, `motor_start_*`, `motor_loop_*` y `blade_right` |
| 08_ronda_perros_niebla.jpg | Ronda de perros: `dog_start` trae la niebla de perros (setVolFog, 7 s) |
| 09_ronda_perros_combate.jpg | Perros del infierno en el centro |
| 10_fin_ronda_perros_max_ammo.jpg | Fin de la ronda de perros: «Max Ammo!» y `dog_stop` (niebla normal en 7 s) |
| hoja_partida_dirigida_1/2.jpg, hoja_ronda_perros.jpg | Todas las capturas de las dos pasadas |
| registro_partida_dirigida.txt / registro_ronda_perros.txt | Líneas `[H19]`, `levelNotify`, compras y rondas |

## Mecánicas del mapa (GSC original y cliente M5)

Del GSC:
- no hay corriente ni Pack-a-Punch (`level.has_pack_a_punch = false`);
- no hay monos: el mono de címbalos solo es un arma de la caja;
- sí hay perros (`enable_dog_rounds`).

Resultados:
- **Chozas y sorteo de ventajas.** `open_sesame` abre las 4 chozas (puertas de 750).
  - Cada choza lanza `rando_perk` y `perk_lottery`.
  - Las máquinas llegan a `random_vending_start_location_N`, que salen al azar.
  - Se encienden `jugg_on`, `revive_on`, `doubletap_on` y `fast_reload_on`.
- **Compra de ventaja.** Comprobada la compra de Juggernog (−2500, salud 250) y la de Double Tap (−2000).
- **Trampas eléctricas** (4: NO/NE/SO/SE).
  - El servidor manda `clientnotify(<zona>_tgt)` y el cliente lanza `fx_zombie_electric_trap` en sus structs `<zona>_elec_light`.
  - Con `<zona>_elec_lightoff` se apagan, a los 25 s.
  - Probada la NO (−1000). Las otras 3 usan el mismo código.
- **Tronco** (pendulum). La compra cuesta 750 y la trampa se activa con sus motores y cuchillas.
- **Caja.** Funciona en `start_chest` (−950, da un arma). Que se mueva (6 sitios) no se forzó.
- **Perros: SÍ y funcionan.** Ronda completa con el piloto:
  - `dog_start` (t = 111,4 s) → perros muertos → `dog_stop` (t = 150,8 s) → «Max Ammo!» → ronda 6 normal;
  - la niebla de perros entra y sale en 7 s;
  - `dog_round_skip` lleva a la ronda de perros, igual que en Der Riese.
- **Radio KZMB** (`sumpf_kzmb`, clientflag 14). Un `damage` provocado pone la canción 0 (`wtf`).
- **Meteorito.** `meteor_loop` suena en (11264, −1920, −592). El huevo del meteorito y del libro va en el GSC y no se probó.
- **Paquetes de ambiente** (`_ambientpackage.csc`). Hay 6 paquetes: zombies, shack, wood_shack, perks_hut, perks_hut_semi_open y hut_downstairs.
  - Se activa el de más prioridad según los disparadores `ambient_package` que toca el jugador.
  - Suenan `amb_spooky_2d` y `wood_creak` a la distancia y cada tiempo del `.csc`.
- **createfx.** Hay 309 en el rawfile `clientscripts/createfx/zombie_cod5_sumpf_fx.csc`: 303 `oneshotfx` y 6 `loopfx`, que se rearman al acabar. Se lanzaron 309 de 309 y no faltó ningún FX.
- **Sin probar:** la tirolina (no hay pose válida para la palanca `zip_lever_trigger`).

## Datos de usuario que faltan (cómo se ven por defecto)

| Qué falta | Cómo se ve |
|---|---|
| `vision/zombie_cod5_sumpf.vision` | No está en los datos. Se usa la visión del servidor `zombie_sumpf` (CS 1550), que es la que pone el GSC |
| xanims `crew_*`, `uaz_*`, `int_meatshield_*`, `int_contextual_melee_*`, etc. (191) | Anim por defecto; no se usan en zombies |
| stringtable `configStrings_pc_zombie_cod5_sumpf_tdm.csv` | Tabla por defecto (solo MP) |
| materiales `$levelbriefing`, `menu_mp_lobby_new`, `$ps3_*`, `*_donotremove` | Material por defecto; no se dibujan en zombies |
| `shock/zombie_death.shock` | default.shock (igual que en los otros mapas) |

Hueco común, que no es de M5: los `script_model` del servidor (máquinas de ventajas, caja y radio) no se dibujan. Los avisos y la lógica funcionan. Ver el pendiente de M3.

## Arreglo común

`h5_light.cpp` recibe `Byte4PackRgba`, con el mismo cálculo que `cg_scr_main.cpp`. El servidor la llama en `SP_light` para las luces primarias de script (spawnflags 0x10), que trae Shi No Numa. Sin ella, el stub abortaba al cargar el mapa.

## Reproducir

En el scratch de la sesión (fuera del repo):
- `kr.sh`: partida bajo el mutex de capturas;
- `full3.sh`: escenario de la tabla;
- poses (`tpl X Y Z TX TY TZ`):
  - choza NO `tpl 8565 3155 -690 8521 3200 -630`;
  - trampa NO `tpl 8270 3210 -611 8296 3012 -640`;
  - caja `tpl 9637 565 -680 9637 519 -640`;
  - tronco `tpl 9591 1095 -690 9578 1139 -621`.
- Ojo: `tpl` traza desde Z+32 con una cápsula de 70. En las chozas bajas hay que dar Z unos 25 por debajo del suelo.
- Perros: `SCRIPT=2 ... H5_TIMED="3:dvar zombie_devgui money;5:dvar zombie_devgui dog_round_skip"` durante 200 s.
- Radio: `H19_SUMPF_RADIO=<ms>` manda `damage` a la radio en ese instante (solo para pruebas).

## selftest_mac.sh (180 s de juego, OSUF=m5, KEEPLOG=1, mismo binario)

| Mapa | Resultado | Reloj | ms/frame (reloj/10 800) | Ronda | Pico RSS | footprint/anon |
|---|---|---|---|---|---|---|
| Shi No Numa (`MAP=zombie_cod5_sumpf`) | PASA, 0 errores nuevos | 109 s | 10,1 | 2 | 698 MB | 1601 MB |
| Five (sin MAP) | PASA, 0 errores nuevos | 96 s | 8,9 | 3 | 706 MB | 1674 MB |
| Kino (`MAP=zombie_theater`) | PASA, 0 errores nuevos | 96 s | 8,9 | 3 | 747 MB | 1709 MB |

- `selftest_conocidos.txt` no cambia.
- Resumen de Shi No Numa: `selftest_sumpf_resumen.txt`.
- Five y Kino quedan dentro de la variación de M2 a M4.
