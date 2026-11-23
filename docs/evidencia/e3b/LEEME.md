# Evidencia OLA E3b: Moon (zombie_moon)

Probado en el Mac (harness2, OSUF=e3b, Vulkan/MoltenVK) con `H5_DEV=1` (devgui) y guiones `H5_TIMED`.

## Capturas

| Fichero | Qué muestra |
|---|---|
| `cielo_luna_tierra.jpg` | Cielo de la Luna: estrellas, Vía Láctea y la Tierra (`skybox_zom_moon` dibujado con `H7E_DrawSkybox`). |
| `cielo_estrellas.jpg` | Detalle de las estrellas. |
| `cielo_nml.jpg` | Cielo de la Tierra en No Man's Land (NML), con la mezcla `r_skyTransition`. |
| `w1_013500.jpg` | Casco puesto (`equip_gasmask_zm`): filtro y overlay. |
| `w1_026500.jpg` | Caja mágica con la Wave Gun. |
| `w1_054000.jpg` | Gersh dado y lanzado. |
| `w1_049000.jpg` | QED lanzado. |
| `wavegun_zap_muerte.jpg` | Wave Gun en modo pistolas: rayos del zap y +50 al matar. |

## Líneas de log (resumen)

- Cielo: `[H7E] skybox 'skybox_zom_moon': 1 superficies en el ojo (R_AddSkyboxModel)`. No sale ningún assert `R_IsChangeablePixelShaderConst` en ninguna partida.
- Excavadoras: `excavadoras marcha/cava/brazo 1/0/1, FX en huesos 7 (0 sin hueso), temblores 459`.
- Wave Gun (modo pistolas), con un diagnóstico temporal que ya no está en el código: `dano 4 mod MOD_IMPACT arma microwavegundw_zm`, seguido de `salud -666 ... MOD_UNKNOWN`. Es el DoDamage(health+666) de `microwavegun_dw_zombie_hit_response_internal`; salieron 6 muertes en 25 s.
- Perros en NML: `IA: actor_zombie_dog=3(114u) actor_zombie_moon_zombie_militarypolice=17`.
- Huevo de música: los 3 `zmb_meteor_activate`, después `[H6A] musica t=35300: 'WAVE' -> 'EGG' (... 'mus_egg')`.
- 8 bits, en orden: `mus_8bit_notice` x3, `mus_8bit_0` y `mus_8bit_1`.
- Radios: `vox_story_1_log_1` y `vox_story_1_log_2`, cada una con `vox_radio_egg_snapshot`.

## Cómo repetirlo

Hay que montar los datos del mapa:

```
hdiutil attach -nobrowse <disco>/bo1maps_m10.sparsebundle
```

(`jugar_mac.sh` lo hace).

Pasos del guion:

1. `dvar zombie_devgui money`, `power_on` y `open_sesame`.
2. `tp 14057 -15356 -590 90 0`: es la plataforma de NML y lleva a la Luna.
3. Meteoritos:
   - el primero, con `tpl` casi debajo de (-51.5 235 -158.5), más `jump` y `use`;
   - los otros dos, con `tpsee X Y Z 40` y `use 800`.

Hay que usar `SCRIPT=0`, porque el piloto mueve la vista entre `tpsee` y `use`.

Para la Wave Gun:

1. `scr_force_weapon microwavegundw_zm` y luego coger de la caja una sola vez.
2. Volver a NML con `tp 13862 -13948 -680` y disparar con `fire 2500`.
