# OLA F2 Visual (común a todos los mapas): evidencia

Fecha: 2026-11-23. Binario `out_vk_f2v_h5/p3` (BACKEND=vk H5G=1 H5FX=1 OSUF=f2v) sobre la rama `wip/checkpoint-f1` de harness2.

## Qué se probó

| Función | Código | Der Riese (`zombie_cod5_factory`) | Ascension (`zombie_cosmodrome`) |
|---|---|---|---|
| Arma girando en la caja (CSC `_zombiemode_weapons.csc`, bandera de cliente 15) | `maps/h19_weap_cl.cpp` (BoxFrame) | sube y cambia 37 ciclos, `der_riese/t017300.jpg` | `ascension/t016400.jpg` (arma flotando sobre la caja abierta) |
| Explosión de granada (EV_GRENADE_EXPLODE, impacto por superficie + projExplosionEffect) | `h5_fx.cpp` (EntityEvent + ServerFrameEvents) | stielhandgranate, `der_riese/t033000.jpg` | frag_grenade_zm, `fx_grenadeexp_concrete_1` en el log |
| Misil en vuelo (CG_Missile: projectileModel + estela en tag_fx) | `maps/h19_weap_cl.cpp` (MissileFrame) | granada alemana dibujada | frag con `fx_trail_grenade`; virote de ballesta con luz intermitente |
| Ray gun: explosión verde (EV_CUSTOM_EXPLODE, `misc/fx_exp_raygun_impact`) | `h5_fx.cpp` | 3 disparos, `der_riese/t048150.jpg` | - |
| Wunderwaffe: tubo y raíl de la vista (`_zombiemode_tesla.csc`) y disparo | `maps/h19_weap_cl.cpp` (VmFrame) | `der_riese/t025150.jpg` (rayo), log | - |
| Thundergun: celdas y vapor de la vista (`_zombiemode_weap_thundergun.csc`), fogonazo | `maps/h19_weap_cl.cpp` | - | `ascension/t024100.jpg`, log |
| Ballesta explosiva: luz del virote y explosión | `maps/h19_weap_cl.cpp` + `h5_fx.cpp` | - | log (`explosive_bolt_zm`, explosión a los 1,45 s) |

Los logs filtrados están en `der_riese/log_filtrado.txt` y `ascension/log_filtrado.txt` (prefijos `[H19W]` y `[H5FX] explosion`).

## Causa del fallo de las explosiones (arreglado)

`G_ExplodeMissile` (game/g_missile.cpp) crea una entidad NUEVA (`G_Spawn`, ET_GENERAL) y le añade el evento en el mismo frame.
`ServerFrameEvents` (h5_fx.cpp) descartaba los eventos de toda entidad vista por primera vez, así que nunca salía ninguna explosión.
Ahora, si la entidad es nueva y su `r.eventTime` es de hace <=100 ms, se parte de la secuencia 0 (como CG_ResetEntity del cgame con
EVENT_VALID_MSEC), y el evento se entrega.

## Guiones

`guiones/run.sh` (partida dirigida bajo el candado de GPU), `guiones/t_factory.sh`, `guiones/t_cosmo.sh`. Ejemplo:

    GPULOCK=<scratchpad>/gpu.lock F2V_TMP=<tmp> ./guiones/t_factory.sh <salida>

Interruptores: `H19_WEAPCL=0` (todo lo de cliente de armas), `H19_BOXCL=0`, `H19_MISSILE=0`, `H19_VMFX=0`, `H5FX_EXPLODE=0`.

## Rendimiento y memoria

Ver la sección «Resultados OLA F2 Visual» del plan (`docs/decisions/2026-11-16-plan-armas-zombies-gsc.md`): mismo binario con
`H19_WEAPCL=0 H5FX_EXPLODE=0` frente a todo encendido.

## No hecho (causa exacta)

- Trazadores de bala: en el original los dibuja el cliente al simular sus propias balas (DrawBulletImpacts / tracer de cgame). El arnés
  no simula balas de cliente (los disparos los resuelve el servidor), así que no hay de dónde sacar el trazador sin escribir esa capa.
- FX de gibs y de muerte de cliente (`on_gib_event` de `_zombiemode.csc`, congelador de Call of the Dead: banderas de actor 14/15 y
  shatter/crumple): necesitan `level._gibbing_actor_models` de `character/clientscripts/*.csc`, que el volcado actual (solo
  `clientscripts/` y `maps/`) no trae. EV_PLAY_WEAPON_DEATH_EFFECTS: ningún CSC registra callback, no hay nada que reproducir.
- Sonidos de caja/armas: son del agente de sonido.
