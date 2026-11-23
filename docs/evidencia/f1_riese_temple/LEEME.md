# OLA F1: restos de Der Riese (zombie_cod5_factory) y Shangri-La (zombie_temple)

Pruebas en el Mac con los binarios `out_vk_f1rt*_h5/p3` (Vulkan/MoltenVK, H5G, H5FX). El último, `f1rt3`, está compilado sobre el checkpoint `a14d056` (rama `wip/checkpoint-f1`). El servidor ejecuta el GSC original sin tocar. Las partidas son guiadas con `H5_TIMED` (`run.sh`; `F1BIN=<sufijo>`, y `GPULOCK=<dir>` como candado de GPU opcional). Los usos y disparos son reales (`use` / `fire`); `usetn` no se usa.

Acciones de guion nuevas (comunes, en `h5_weapon.cpp`):
- `entpos TARGETNAME`: imprime el origen de cada entidad con ese targetname. Sirve para ver un MoveZ o un MoveTo del GSC.
- `H5E_SEEMASK=0x...`: cambia la máscara de la vista de `tpsee`. `0x11` es la de `Player_GetUseList` y `0x280E833` la de las balas. La de por defecto (0x2810011) incluye el playerclip, que no tapa ni el uso ni los disparos.

## Der Riese

| Elemento | Estado | Prueba |
|---|---|---|
| Oso de perks (`object_hit`, 3 osos de peluche a tiros) | hecho (GSC) | `r3_riese.log`: `object_hit` + `sam_fly_first` disparando desde (945,-710,65) hacia (945,-510,80). La pose sale del barrido `r2` (`r2_barrido_oso.log`). El oso está detrás de una estantería y no se distingue en `riese_oso_perks_*.jpg`; la prueba es el log |
| phono_one | hecho (GSC) | `r3_riese.log`: con «use» real suena `phono_one` (28,9 s); `riese_phono_one.jpg`. Antes fallaba porque E1a apuntaba fuera del centro de los límites del trigger (lookat 0,675 < 0,76) |
| trig_ee (interruptor del huevo) | hecho (GSC) | `entpos auto397`: 69,0 → 64,1 → 59,0 (MoveZ −10 en 5 s) tras «use» real; `riese_trig_ee*.jpg` |
| Flytrap | hecho (E1a), repetido aquí | `r3_riese.log`: `ag1`, 8 objetos flotan |
| Zombify (`zombifyHandler` / `zombie_monitor`) | hecho y fiel; en partida normal no se activa | `r4.sh` / `r4_zombify.log`. El servidor solo lo manda con `zombie_vars["zombify_player"]`, que en el original vale false, así que en partida normal no llega. Con `H19_FACTORY_ZOMBIFY=5000,15000` se envía el `9` real («sistema 5»), y el cliente lanza `misc/fx_zombie_grain_cloud` cada 0,1 s en los pies del jugador. Mirando al suelo no se ve diferencia (`riese_zombify_on.jpg` frente a `_off.jpg`: PSNR de 55 dB, y lo mismo con `H5FX_DISTORT=1`). Causa: `H5FX_DUMP` muestra que el efecto tiene un solo elemento de tipo 6, una nube de partículas (elemClass 2, `FX_DrawElem_Cloud` → `R_AddParticleCloudToScene`). El harness no dibuja nubes de partículas: es un hueco común del render, no del mapa |
| Radio KZMB | no aplica | El mapa no tiene entidades kzmb |
| Arma girando en la caja | no es de esta ola | Es común (BOX_RANDOM); la lleva otro agente |

## Shangri-La

| Elemento | Estado | Prueba |
|---|---|---|
| Radios 2-8 de Brock (`vox_radio_egg_1a`, `_2` … `_7`) | hecho (GSC), con «use» real; pendiente repetir la 2 y la 4 | En la partida t1 (binario f1rt, antes del checkpoint) sonaron las 7, pero ese log se perdió al limpiarse el scratchpad. Con f1rt3: `t3a_temple.log` (sonaron `_2`, `_4`, `_5`, `_6`, `_7`) y `t3b_temple.log` (`_2`, `_5`, `_6`, `_7`). La pose de `tpsee` es la misma en todas las partidas, así que los fallos dependen del tiempo: la radio sale al cerrar la etapa y desaparece con los botones de la siguiente, y el guion le deja unos 5 s. La 2 (`_1a`) y la 4 (`_3`) no sonaron con f1rt3. Hay que repetirlas en el Fold, sin la prisa del guion |
| Recompensa (anti115: todas las ventajas) | hecho (GSC); `temple_recompensa_ventajas.jpg` | `zmb_meteor_activate`, nivel `SQS`, exploder 520 apagado. Antes daba 2 errores de script: `givegamerpicture: not ported`. En el SP, `givegamerpicture` apunta a 0x00651a30, una función vacía, y ahora zdec hace lo mismo (b245787). Tras el arreglo, 0 errores de script |
| Radio 9 (`radio9_override`) | hecho (GSC), con «use» real | `t3a_temple.log`, `t3b_temple.log` (en las dos) y `temple_radio9.jpg` (el grabador está a los pies). Espera a `picked_up` y luego a `flush_done`. En solitario basta una placa: la que tenga `requiredPlayers` = 1, que se sortea, y en estas partidas fue `pap_blocker_trigger4`. Después vienen las escaleras (`entpos pap_stairs1..4`: +16 / +64 u), `evt_pap_timer_start`, 60 s y el flush. La radio baja la escalera hasta (35,-242,3) y suena `vox_radio_egg_8`. En t1 no sonó porque el guion estaba solo 2 s en cada placa |
| Eclipse: SetSunlight + `r_lightTweakSunLight` | hecho | `t2_eclipse.log`: `[H4] sol desde r_lightTweak*: luz 11.00 -> difuso 12.130 6.395 2.768`. `temple_dia.jpg` frente a `temple_eclipse_sol.jpg` (misma pose): el cielo de transición con estrellas y una luz más fría y oscura. `R_SetSunLightOverride` (es el `CScr_SetSunLight` del CSC) va en el eclipse de `h19_zombie_temple.cpp`. world_h4 aplica el override y `R_UpdateLightsFromDvars` igual que `R_UpdateFrameSun` / `R_UpdateFrontEndDvarOptions`. `daybreak` no llama a `ResetSunlight` en el original, y aquí tampoco |
| Cielo de transición (`r_skyTransition`) | hecho (skybox común de E3b) | Las mismas capturas |
| Overlay del napalm (`r_flameScaler`) | no se puede | El cliente calcula la dvar (E2a), pero en zdec solo está registrada. El código del SP que la lee (overlay de pantalla) no está decompilado y en el disco no hay ejecutable SP del que sacarlo |
| Water sheeting | no se puede ahora | Lo que hay: `G_m_setwatersheeting`, el comando `!`, `CG_SP_WaterSheetingCommand` y `refdef.waterSheetingFx`. Falta el postproceso compuesto de `RB_*`, que el harness no tiene (dibuja el mundo con su propio camino, sin refdef) |
| `setshaderconstant` (brillo del napalm) | no se puede ahora | El render no tiene constantes de sombreado por entidad |
| fxanim | no se puede ahora | No hay animación de cliente para los modelos fxanim |
| `r_exposureValue` | no se puede ahora | `R_SetExposure` va por la ruta refdef; el harness usa una exposición fija (`H4_EXPO`) |
| `r_poisonFX` | no se puede ahora | Es un postproceso que el harness no tiene |
| Rumble del laberinto | no se puede | No hay mando con vibración en el harness |
| Ragdoll (gib por impacto) | no se puede ahora | No hay ragdoll de cliente |
| Muñeco del géiser | no aplica en solitario | Solo existe en cooperativo |
| Paso `zmb_napalm_step` (`ent.step_sound`) | pendiente | Necesita un gancho en `PlayAIFootstep` (`h5_audio_cl.cpp`), y otro agente estaba cambiando ese mismo sitio |

## Ficheros

- Guiones: `run.sh`; Der Riese: `r1.sh`, `r2.sh` + `r2.timed`, `r3.sh`, `r4.sh`; Shangri-La: `t1.sh` + `t1.timed` (primera pasada), `t2.sh`, `t3.sh` + `t3.timed`.
- Logs: `r2_barrido_oso.log`, `r3_riese.log`, `r4_zombify.log`, `t2_eclipse.log`, `t3a_temple.log`, `t3b_temple.log`.
- Selftests de 180 s con f1rt3: no se hicieron. El usuario pidió dejar las pruebas largas para el Fold. En t2, t3a y t3b hubo 0 errores de script, con un pico de RSS de 520, 797 y 805 MB.
