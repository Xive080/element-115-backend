# OLA F1: Call of the Dead (zombie_coast) y Ascension (zombie_cosmodrome)

Evidencia de las pruebas en el Mac, hechas el 2026-11-23 sobre la rama `wip/checkpoint-f1` de harness2. Commit del código: `b624eff`.

El usuario pidió parar las pruebas largas en el Mac. Lo que falta se probará en el Fold.

## Qué hay en esta carpeta

- `guion_run.sh`: lanza una partida dirigida con `H5_TIMED`, bajo el candado `gpu.lock`.
  - Las rutas se calculan desde el propio guion.
  - `BIN=` apunta al binario `p3` del build `BACKEND=vk H5G=1 H5FX=1`.
- `guion_coast_cad.sh`: la cadena del huevo en solitario de Coast. Con `FIN=1` incluye también la parte final (caja, leo, entrega y capricorn).
- `guion_ascension_tel.sh`: los teléfonos rojos, con `sia` inyectado (`H7E_NOTIFY=20000:sia`).
- `coast_cad1_extracto.log` y `ascension_tel1_extracto.log`: líneas relevantes de los logs de las partidas.
- Capturas en JPG:
  - `coast_radio4.jpg`
  - `coast_aries_fuente285.jpg`
  - `coast_aries_fuente286.jpg`
  - `coast_caja_ray_gun.jpg`

## Acciones de guion nuevas (h5_weapon.cpp)

| Acción | Qué hace |
|---|---|
| `acude X Y Z ...` | Cada 0,25 s busca una entidad con `loopSoundId` junto a uno de los puntos (40 u en planta, 60 u en z). Cuando la encuentra, lleva al jugador al suelo, lo pone mirándola y pulsa USAR 2 s. |
| `tpdmg TN IDX [R [RMIN]]` | Busca la IDX-ésima entidad con ese targetname. Lleva al jugador a un suelo desde el que `CanDamage` (la prueba de G_RadiusDamage, máscara 0x802013) alcanza la caja de la entidad. |
| `dispara X Y Z R MS` / `dispara yo R MS` | Apunta a la cabeza del actor vivo más cercano y dispara. Descarta los jefes invulnerables (salud ≥ 100000, como el Director). |
| `municion ARMA N` | Llama a `Add_Ammo` (g_items.cpp). Sirve para reponer las granadas, porque el jugador solo empieza con 2. |

## Resultado por elemento

### Coast

| Elemento | Estado | Prueba |
|---|---|---|
| Radio 4 (`radio_egg_4`, 2090.5 59.2 20.2) | **PROBADO** | Suena `vox_radio_egg_4` con `tpl` desde z 220 y USAR. Está en cad1 (t=33-35) y en radio4/hg2-hg4. |
| Fusible, `ffd` y `hgs` (exploder 770) | **PROBADO** | cad1 |
| Aries: fuente 285 (-506,1000,318), la que fallaba como «1» | **PROBADO** | `tpdmg` y granada lanzada: explosión en (-405,1046,256) y `zmb_wizzybizzy_explo`. |
| Aries: fuente 286 (-442,-601,26) | **PROBADO** | Explosión en (-435,-608,17) y `wizzybizzy_explo`. |
| Aries: fuente 287 (-2474,-2314,26), el bidón RTG de la playa, la que fallaba como «3» | **IMPLEMENTADO, SIN PROBAR** | Ver la nota 1. |
| Aries: fuente 315 (1046,3734,52) | **SIN PROBAR en esta ola** | En la ola E2b funcionó. |
| `hgd`, golpe a la gárgola (`aca`), submarino (`shs`/`sr`/`bp`/`ss`, exploders 750 y 755) | **SIN PROBAR** | Dependen de las cuatro fuentes. |
| leo, entrega y capricorn (`re`, `s_s`, `sdm`, `dmf`, tesla) | **GUION LISTO, SIN PROBAR** | Ver la nota 2. |
| virgo, denlo y libra | **NO APLICA en solitario** | Son pasos de cooperativo en el GSC. |

**Nota 1 (fuente 287).** En cad1 fallaron todos los intentos sobre 287 porque el jugador se quedó sin granadas: solo tiene 2 y ya las había gastado en 285 y 286. El log solo registra dos misiles en toda la partida. Para arreglarlo, el guion ahora hace `municion frag_grenade_zm 2` antes de cada intento.

**Nota 2 (leo, entrega y capricorn).** En cad1 la caja dio `ray_gun_zm` y `humangun_zm`. Pero la segunda compra de cada vuelta sustituyó el arma, y `dispara` apuntó al Director. Ya está corregido en el guion:
- una sola compra por arma, en `start_chest`;
- Mule Kick con `zombie_devgui specialty_additionalprimaryweapon`;
- `dispara` filtra a los jefes.

### Ascension

| Elemento | Estado | Prueba |
|---|---|---|
| Teléfonos rojos | **PROBADO, 1 de 3** | Ver la nota 3. |
| `snd_set_snapshot` (`setgroupsnapshot` → `SND_SetSnapshot`) | **PROBADO** | Ver la nota 4. |
| `PlayRumbleOnEntity` (`do_that_sam_rumble`, lander, centrífuga, cohete) | **No-op documentado** | El Mac no vibra. En el Fold sería el Vibrator del sistema, pero no se ha pedido. |

**Nota 3 (teléfonos rojos).** En t=222 s sonó `zmb_egg_phone_loop` en egg_phone_1 (-193,1472,73). `acude` llevó al jugador hasta él y se reprodujo `vox_redphone_egg_1`. No volvió a sonar ningún teléfono hasta t=915 s.

Hipótesis sin verificar: el GSC espera algo más, como un cambio de ronda, y la partida se quedó en la ronda 1 con modo dios. Falta leer `init_redphone_eggs` en el GSC volcado y probarlo con `round_next`.

**Nota 4 (snapshot).** Con `sia` aparecen en el log `snapshot de script 'zmb_samantha_scream'` y, 6 s después, `'default'`. El snapshot existe en los datos, así que no sale el aviso «NO está».
