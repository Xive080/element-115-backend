# Evidencia OLA E1a: Der Riese (zombie_cod5_factory) completo

Binario `out_vk_e1a_h5/p3` (Mac, Vulkan/MoltenVK, `H5G=1 H5FX=1`), GSC original sin tocar, `H5_DEV=1` para el devgui.
Las partidas se dirigen con `H5_TIMED` (h5_weapon.cpp). Los guiones son `ee.sh` (f6), `ee2.sh` (f7), `ee3.sh` (f8), `ee4.sh` (f9)
y `caja.sh` (c1). Llaman a un `run.sh` del scratchpad que lanza `../vk/run_vk.sh` con `H5_MAP=zombie_cod5_factory`, `H6A_DEVICE=null`,
`V9_MAX_MB=1200` y el cerrojo de capturas. Los `.log` son extractos filtrados del log de cada partida.

| Elemento | Resultado | Prueba |
|---|---|---|
| Flytrap (`trig_ee_flytrap`, arma mejorada) | hecho: "ag1"; 8 `ee_floaty_stuff` suben, giran y salen volando con FX y sonido; Samantha (laugh, act_0, act_1) | f6.log, hoja_flytrap.jpg, flytrap_flotando.jpg |
| Escondite: oso Bowie | hecho, a tiros | f6.log, oso_bowie_*.jpg |
| Escondite: mono | hecho, a tiros (pose con el menor obstáculo) | f8.log, mono_*.jpg |
| Escondite: oso de perks | parcial: la lógica GSC responde (`usetn`); no encontré una pose de disparo | f9.log |
| Meteoritos 1-3 + música EGG | hecho: `zmb_meteor_activate` x3; el 3º pone la música `EGG` (`mus_factory_egg`) | f6.log |
| Radios one/three/four/five | hecho, con «use» real (radio_two no está en el mapa) | f6.log, f7.log, f8.log |
| Fonógrafos | phono_two y phono_three con «use» real; phono_one solo por `usetn` (sin pose con vista limpia) | f7.log, f9.log |
| trig_ee (MoveZ -10) | parcial: pose y «use» hechos; el brush destino queda lejos y el movimiento no se ve ni se registra | f8.log |
| Trampas warehouse / wuen | hecho, con corriente y el interruptor real (4 y 3 FX); la del puente ya estaba en M4 | f6.log, trampa_*.jpg |
| Caja: se mueve con el osito | hecho (`zmb_box_move`, `zmb_box_poof`, osito en el hueco) | c1.log, hoja_caja.jpg, caja_osito.jpg |
| Perros | sí, funcionan: `dog_start`, música, 6 perros con rayo y spawn | c1.log |

Memoria: RSS máximo 767 MB (f6) y 740 MB (c1).

El selftest de 180 s (Der Riese, Kino y Five) aparece en «Resultados OLA E1a» del plan (`docs/decisions/2026-11-16-plan-armas-zombies-gsc.md`).
