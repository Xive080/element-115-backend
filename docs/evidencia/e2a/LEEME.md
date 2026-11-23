# Evidencia OLA E2a: Shangri-La (zombie_temple) completo

Binario `out_vk_e2a_h5/p3` (Mac, Vulkan/MoltenVK, `H5G=1 H5FX=1`), GSC original sin tocar, `H5_DEV=1` (devgui) en las partidas dirigidas.
`kr.sh OUTDIR SEGUNDOS [VAR=valor ...]` lanza una partida dirigida (`H5_TIMED`, `H7E_NOTIFY`); `q2.timed` es el guion de la cadena entera
(botones del reloj de sol, `cheat_sq` por etapa). Los `.log` son extractos filtrados.

| Elemento | Resultado | Prueba |
|---|---|---|
| Monos (ambientales y ladrón de perks) | hecho (GSC + FX de cliente) | selftest, sesión anterior |
| Shrieker (sonic zombie) | hecho; el cráter (decal proyectado) y la distorsión se omiten (ver comunes) | sesión anterior |
| Napalm zombie | hecho (GSC + FX). 2ª pasada: vapor `napalm_feet_steam` a la altura del agua (getwaterheight) probado en la cueva inundada; overlay `r_flameScaler` sube 0,30→0,91 al acercarse (parcial: el render no lo consume) | napalm_vapor.log |
| Trampas: pinchos y laberinto | hecho (M7) | M7 |
| Trampa de cascada (WF) | hecho: exploder 21 (22 FX), `evt_waterfall_trap`, terremoto 0,14/5,5 s/r400 con sacudida de cámara | sesión anterior |
| Vagoneta (minecart) | hecho: palanca con `usetn`, 250 puntos, viaje y sacudida | minecart_ride.jpg |
| Géiseres | hecho: terremotos de carga, el jugador sale a z 84; emisor de línea ge0/ge1 | geiser_lanzado.jpg |
| Tobogán de agua | hecho: `evt_slideloop`, ~456 u/s | tobogan.jpg |
| Huevo musical (3 meteoritos) | hecho: 3 × `zmb_meteor_activate`, música EGG (`mus_egg`) | sesión anterior |
| Cadena de Shangri-La (8 etapas) | hecho vía `cheat_sq` (la lógica de cada etapa es GSC): OaFC, DgCWf, LGS, PtT, StD, bttp, bttp2, BaG | q3_cadena.log, eclipse_reloj_solar.jpg |
| Eclipse / día (ec/db) | hecho (M7 + ambientes sq: clicky/whiny en 46 `sq_ambs`) | q3_cadena.log |
| Cristal y salsa (bttp2) | hecho: 7 estelas `fx_weak_sauce_trail` + 1 hot, bucle de rebote | bttp2_antes.jpg, bttp2_estela_cristal.jpg |
| StD: chorros y pinchos | hecho en log: exploders 120-123 (2 FX cada uno), pinchos S2/S3 con `p_ztem_spikemore_spike`. Captura del túnel con la piedra `sq_sad`: el chorro apenas se distingue (parcial en imagen) | q3_cadena.log, std_tunel.jpg, radios.log |
| Estela de agua LGS (cf 9) | parcial: implementada, no disparada. Sin cheat la etapa pide granada al cristal, rayo reductor como arma activa y cuchillo; el guion no cambia de arma (la recibe con GiveWeapon sin SwitchToWeapon) | — |
| Emisores de sonido (random/looper/line) | hecho: 82 random, 3 looper, 41 línea (hueco común, resuelto en el mapa) | log `emisores` |
| Gib por impacto en ragdoll | no: el harness no tiene ragdoll de cliente | — |
| Water sheeting, rumble, snapshots de sonido, brillo del Napalm (`setshaderconstant`), fxanim, sonido de paso `zmb_napalm_step` | no | — |
| Radios de Brock (`sq_radios`, 9) | hecho: la 1 suena al empezar (`vox_radio_egg_0`, 111 s) y la 2 tras OaFC (`radio2_override`, `vox_radio_egg_1a`), ambas con «use» real; las 3-9 salen por el mismo `create_radio` al cerrar cada etapa | radios.log, radio_2.jpg |
| Otros huevos | el musical (meteoritos) y la cadena son los únicos del original; sin radios KZMB ni fonógrafos en este mapa | — |
| Perros | no: Shangri-La no tiene rondas de perros en el original | — |

Selftest 180 s: Shangri-La, Kino y Five PASAN, 0 errores nuevos, RSS 779/750/712 MB (`selftest_*.txt`). Más detalle en «Resultados OLA E2a» en `docs/decisions/2026-11-16-plan-armas-zombies-gsc.md` y `selftest_*.txt`.

## Pendientes de M7, uno a uno (2ª pasada)

| Pendiente M7 | Estado |
|---|---|
| Probar monos y Shrieker en partida | hecho (E2a) |
| Dibujar `script_model` del servidor | hecho en común por OLA S1 |
| Clientflags 6-9 del huevo y chorros `WF` | hecho (E2a); la estela LGS, implementada sin disparo |
| Vapor de Napalm a la altura del agua | hecho (E2a, 2ª pasada) |
| `r_flameScaler` | parcial: se escribe; el render no lo lee |
| Brillo del Napalm (`setshaderconstant`) | no: el render no tiene constantes de sombreado por entidad |
| fxanim | no: no hay animación de cliente |
| Vibración del mando | no |
| Muñeco del géiser | no: solo co-op |
| `r_skyTransition`, `r_lightTweakSunLight`, `r_exposureValue`, `r_poisonFX_*` | no: dvars puestas, sin efecto en el render |
| Niebla de la cascada | hecho, equivalente: se pone al entrar (el original la repite cada frame dentro) |
| tex.pkg y prueba en el Fold | no (solo Fold; no tocar el Fold) |

Error del mono (`zombie_temple_ai_monkey.gsc:1242`, selftest de la 2ª pasada): era del port. zdec leía `.model` con un byte y los índices ≥ 256 daban otro nombre. Arreglado en zdec 6cc2a1e; ver `mono_powerup.log` y los `selftest_*_3.txt` (240 s, los tres PASAN en ronda 3: temple 773 MB, Kino 602 MB y Five 716 MB de RSS).
