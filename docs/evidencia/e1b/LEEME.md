# OLA E1b: Shi No Numa (zombie_cod5_sumpf) completo

Las pruebas se hicieron en el Mac, con el binario `out_vk_e1b_h5/p3` (OSUF=e1b, Vulkan/MoltenVK, H5G y H5FX). El servidor ejecuta el GSC original sin tocar. Para entrar en las zonas se usó la acción `tpl`, y los usos y disparos fueron reales (`use` y `fire`). `usetn` solo se usó cuando el trigger está detrás de geometría.

| Elemento | Estado | Prueba |
|---|---|---|
| Tirolina (palanca, bajada de la plataforma, compra de 1500, viaje) | hecho (solo GSC) | 01–04; extractos `zip1` |
| Teléfono y váter («The One», música EGG) | hecho (GSC) | 05; phone_hook, dial 9-1-1, riiing, toilet_flush, mus_sumpf_egg |
| Radios 1/2/3, superhuevo, battle radio, whisper, libro maniac | hecho (GSC) | extractos `eggs1`/`eggs2` |
| Meteorito (disparo) | hecho (GSC) | 06; vox_plr_0_meteor_0 |
| Radio KZMB | hecho (OLA M5) | — |
| Zombify | hecho y fiel: no tiene efecto visible | se envía el `9` real. El GSC solo lo activa con `zombify_player`, que aquí vale false, y `zombie_grain` no está definido en ningún .csc |
| FX de los pasos de la IA (`setFootstepEffect`) | hecho (es común) | `[H19] pasos de la IA: 17 setFootstepEffect`, más de 200 FX |
| Caja que se mueve (oso) | hecho (GSC) | 07–08; zmb_laugh_child → zmb_box_move → zmb_box_poof_land |
| Perros | sí; funcionan | dog_start, niebla de 7 s, mus_zombie_dog_start. La ronda completa ya se probó en M5 |
| Arma girando dentro de la caja | no (es un pendiente de S1, CSC BOX_RANDOM) | — |
| swamp_german_safe, zapper_switch_fx, start_lights | no se aplican: el original no los llama | — |

Selftest (`MAP=zombie_cod5_sumpf`, 180 s): PASA, 0 errores nuevos, pico de RSS 701 MB y footprint de 1613 MB (`selftest_sumpf_resumen.txt`). También pasan Five (120 s) y Nacht (180 s, con H19_FOOTFX=0 y con 1). Nacht a 120 s no llega a la ronda 2 porque el piloto se queda con un zombi atascado; no tiene relación con este cambio.

El error `Field loopSoundFade changed ... Player Entity` sale miles de veces, pero ya es conocido (M4/M8) y está en `selftest_conocidos.txt`.

Capturas: 01 aviso de la palanca · 02 aviso de compra (1500) · 03 sobre la plataforma mientras baja · 04 llegada a la cabaña · 05 teléfono · 06 roca del meteorito · 07 tirada en la caja (+950) · 08 la caja ya se ha ido · 09 selftest en la ronda 2. Las capturas tomadas con `tpl` en el pantano miran al suelo por la pose de prueba; eso no es del juego.
