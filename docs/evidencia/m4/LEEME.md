# OLA M4: Der Riese (zombie_cod5_factory) en el port nativo

Pruebas solo en el Mac, el 2026-11-18. No se tocó el Fold ni adb.

- Binario: `out_vk_m4_h5/p3` (harness2 con `maps/h19_zombie_cod5_factory.cpp`, más el arreglo LP64 de `zdec/src/EffectsCore/fx_marks.cpp`).
- Servidor: GSC original de Der Riese sin tocar.
- Cliente: reproducción a mano de los `.csc` del mapa.
- Datos: `native/gamedata_maps/zombie_cod5_factory`, creado con `bo1maps.py fetch --video`. `map_pipeline.sh check` da COMPLETO y vídeo OK. `map_pipeline.sh pak` da 2292 sonidos, 79,8 MB y 0 corruptos.
- Pruebas: partidas dirigidas con `H5_DEV=1` (devgui original) y guion `H5_TIMED` (tp/tpl/use/shot). Usan `SCRIPT=0`; si no, el piloto se lleva al jugador.

## Capturas

| Archivo | Qué demuestra |
|---|---|
| 01_corriente_interruptor.jpg | Palanca `use_power_switch`: llega `ZPO`, se encienden las 32 `light_electric` y cambian las lámparas |
| 02_enlace_pad0_cuenta_atras.jpg | Pad 0 activado (`pac0`): reloj de bolsillo de la cuenta atrás de 30 s |
| 03_pad0_enlazado_teletransporte.jpg | Pad enlazado: «Press & hold USE to teleport to the mainframe [Cost: 1500]» |
| 04_cuarto_negro_teletransporte.jpg | Teletransporte real: cuarto negro (`black_box_start`/`black_box_end`) |
| 05_llegada_mainframe.jpg | Llegada al mainframe (`tpc0`, efecto posterior `tae`) |
| 06_pap_abierto_comprar.jpg | Con los 3 enlaces llega `pap1`: puerta del PaP abierta, «Hold USE to buy Pack A Punch [Cost: 5000]» |
| 07_pap_mustang_sally.jpg | PaP comprado: `m1911_upgraded_zm` (Mustang & Sally) |
| 08_trampa_puente_activa.jpg | Trampa eléctrica del puente: «The trap is active.» (6 FX `fx_zombie_electric_trap`) |
| 09_caja_fg42.jpg | Caja `start_chest`: FG42 (en otra pasada salió el M72 LAW, en otra el SPAS-12) |
| 10_ronda_perros_niebla.jpg | Ronda de perros: niebla `dog_start` (setVolFog oscura, 7 s) |
| 11_ronda_perros_combate.jpg | Combate con los perros (pasada con el piloto) |
| hoja_partida_completa.jpg / hoja_ronda_perros.jpg | Todas las capturas de las dos pasadas |
| registro_*.txt | `levelNotify` y líneas `[H19]` de las dos pasadas |
| traza_choque_fx_marks_lp64.txt | Assert de `FX_AllocMarkPoints` encontrado con fuego intenso, antes del arreglo |

## Mecánicas propias del mapa (GSC original y cliente M4)

Secuencia completa en una partida (`registro_partida_completa.txt`):

- **Energía.** `ZPO` en t = 7,05 s. Al llegar:
  - se encienden 32 luces;
  - las lámparas cambian de modelo (10/5/2);
  - los mapas de los teletransportadores se ponen en rojo;
  - suenan generadores, disyuntores y megafonía (`pa_power_on`).
- **Enlace de los 3 pads.** Para cada pad N llega `pac<N>` → `TRf` → `scd<N>` → `TRs` → `pw<N>` → `tp<N>` → `tpw<N>`. Después:
  - el cable da chispa por sus 18, 31 o 22 tramos y su sonido `tele_spark` lo acompaña;
  - el mapa del teletransportador pasa a verde (`t01`/`t11`/`t21`);
  - el GSC dispara el pad (`black_box_end` y `tpc<N>`).
- **PaP.** Con el tercer enlace llega `pap1`:
  - receptor en verde;
  - suenan `homepad_power_loop`, `break_arc` y `linkall_2d`;
  - se abre la puerta.
  - Compra a 5000: m1911 → Mustang & Sally.
- **Teletransporte de pago.** Tras el enfriamiento («Teleporter is cooling down») la secuencia es `tpw0` → `t2d` (`teleport_2d_fnt`/`rear`) → `black_box_start` → `black_box_end` → `tae` → `tpc0`.
- **Trampa eléctrica.** La del puente lanza `bridge` y `bridge_trap`: 6 FX y `pa_trap_inuse_bridge`. Se apaga con `bridgeoff` a los 25 s.
  - Las de warehouse y wuen usan el mismo código, pero no tienen pose de prueba.
- **Caja.** Funciona en `start_chest`: abre y entrega el arma.
  - Que la caja se mueva depende del osito, que sale al azar a partir de varios usos. No se forzó y no se vio en las pasadas.
- **Perros.**
  - Ronda de perros completa: `dog_start` → 6 perros (2 a la vez) → `dog_stop` → ronda siguiente.
  - Suenan `zmb_hellhound_spawn`/`_bite`/`_death`, `aml_dog_attack_jump`, `zmb_dog_round_start` y `zmb_vox_ann_dogstart`.
  - Funciona la niebla de cliente de inicio y fin.
  - En Der Riese el devgui `dog_round` no hace nada, igual que en el original: `enable_dog_rounds()` corre antes de que `_zombiemode_ai_dogs::init` ponga `dog_rounds_enabled = false`.
  - `force_dogs` no es una dvar registrada. Para la prueba se usa `zombie_devgui dog_round_skip` (va a `level.next_dog_round`).

## Datos de usuario que faltan (cómo se ven por defecto)

- **xmodel `zombie_teleporter_mainframe_base`:** sale el modelo por defecto.
- **techset `l_sm_b0c0_b1c1n1s1`:** lo usan `wc/zombie_factory_notes` y `glo_dec_blood_smear02_blend` (error al construir el fast file). La pared lleva el material sustituto de world_h4.
- **xanims `crew_*`, `int_meatshield_*`, `int_contextual_melee_*` y `ai_zombie_crawl_freeze_death_*`:** anim por defecto. No se usan en zombies.
- **`shock/zombie_death.shock`:** default.shock. Ya pasaba en Kino y es benigno.
- **`Field loopSoundFade changed ... Player Entity`:** miles de líneas del motor original sin efecto visible. Viene de `playloopsound` con fundido sobre el jugador (trampas o teletransporte).

## Arreglo de motor encontrado (zdec)

Con fuego intenso (piloto con munición infinita) el juego abortaba en `FX_PointGroupToHandle`.

- **Error:** «handle 104472 not in [0, 104448)».
- **Causa (LP64):** `FxPointGroupPool` es una unión con un puntero, así que mide 72 bytes en arm64 (68 en x86). El límite `0x19800` (1536 × 68) no cambió, y el handle 104472 = 1451 × 72 es válido.
- **Arreglo:** el límite pasa a `sizeof(marksSystem->pointGroups)` en `FX_PointGroupToHandle` y `FX_PointGroupFromHandle`.
- **Alcance:** afecta a TODOS los mapas, en cuanto hay muchas marcas de impacto.
- `FxTriGroupPool` mide 24 en los dos ABI, así que no tiene el problema.

## Reproducir

En el scratch de la sesión (fuera del repo):
- `kr.sh`: partida bajo el mutex de capturas;
- `full.sh`: escenario completo de la tabla de arriba;
- poses:
  - pads `tp 1264 1269 214 90 0`, `tp 294 -3184 200 270 0`, `tp -1779 -1109 257 180 0`;
  - núcleo `tp -56 292 130 90 0`;
  - palanca `tpl 532 -1830 110 531 -1760 130`;
  - PaP `tpl -61 520 130 -61 577 153`;
  - trampa del puente `tpl 530 -1337 125 486 -1337 125`.
- Perros: `SCRIPT=2 ... H5_TIMED="4:dvar player_sustainAmmo 1;20:dvar zombie_devgui dog_round_skip"`.

## selftest_mac.sh (180 s de juego, OSUF=m4, KEEPLOG=1, mismo binario)

| Mapa | Resultado | Reloj | ms/frame (reloj/10 800) | Ronda | Pico RSS | footprint/anon |
|---|---|---|---|---|---|---|
| Der Riese (`MAP=zombie_cod5_factory`) | PASA, 0 errores nuevos | 93 s | 8,6 | 2 | 706 MB | 1563 MB |
| Five (sin MAP) | PASA, 0 errores nuevos | 107 s | 9,9 | 2 | 707 MB | 1679 MB |
| Kino (`MAP=zombie_theater`) | PASA, 0 errores nuevos | 94 s | 8,7 | 2 | 746 MB | 1707 MB |

- **Primera pasada de Der Riese:** FALLÓ solo por dos líneas conocidas de los datos: el ff se construye con errores y falta el techset `l_sm_b0c0_b1c1n1s1`. Se añadieron a `selftest_conocidos.txt` con su motivo.
- **Resumen:** `selftest_factory_resumen.txt`.
- **Captura de la ronda 2:** `12_selftest_factory_ronda2.jpg`.
- **Comparación con M2:** las cifras de Five y Kino están dentro de la variación de M2 (Kino 88–96 s, Five 102–104 s, RSS 704–747 MB).
- **Carga del Mac:** el otro agente (M3) compilaba a la vez.
- **Partida dirigida completa (150 s):** RSS 715–758 MB, sin crecimiento, incluidas la ronda de perros y el teletransporte.
