# Evidencia OLA F1: restos de Moon (zombie_moon)

Probado en el Mac (harness2, rama `wip/checkpoint-f1`, OSUF=f1m, Vulkan/MoltenVK) con `H5_DEV=1` (devgui original) y guiones
`H5_TIMED` (`guiones/`). La ola se cortó a mitad por cambio de plan: las pruebas que faltan se harán en el Fold.

## Capturas

| Fichero | Qué muestra |
|---|---|
| `astronauta_r1.jpg` | El astronauta en la ronda 1 (partida B, t=40 s), junto a Quick Revive. |
| `radio1.jpg` | Radio 1 del huevo activada (partida C, `vox_story_1_log_1`). |
| `tierra_con_niebla.jpg` | La Tierra desde la luna con la niebla de la luna (lo que se ve en partida). |
| `tierra_sin_niebla.jpg` | El mismo encuadre con `H7C_FOG=0`: la Tierra azul y brillante. |
| `brecha_biodomo.jpg` | Biodomo tras la brecha (partida A, 284 s). La captura no enfoca la excavadora; la prueba es el log. |

## Resultados

- **Excavadoras y brecha (A, 320 s, `ta.sh`)**: OK de punta a punta. `Dz5`/`BCA` a 32,2 s y `Dz2`/`TCA` a 34,2 s (exploder 112).
  Brecha a 278,8 s: `Az5` + `BIO`, exploder 200 (2 FX); a 281,2 s `Az2b`, `Az2a`, `sl2`, `sl3` y exploder 111 (10 FX).
  Gravedad del jugador en el biodomo: 800 → 136.
- **Astronauta y quads (B, 252 s, `tb.sh`)**: astronauta en la ronda 1 (t=35 s) con `zmb_hellhound_bolt`, `zmb_hellhound_spawn`
  y `zmb_zombie_astronaut_loop`; vuelve más veces. Quads (`actor_zombie_moon_quad`) desde t≈85 s en `generator_exit_east`,
  hasta 7 a la vez. Llegó a la ronda 6.
- **Nova 6**: en B no hubo gas porque el jugador estaba en gravedad baja. `override_quad_explosion` anula la explosión en baja
  gravedad, igual que el original. `tf.sh` (bosque del biodomo, gravedad normal) quedó preparado y **sin ejecutar**.
- **Radios (C, `tc.sh`)**:
  - Radio 1: OK (`vox_story_1_log_1` + `vox_radio_egg_snapshot`).
  - Radio 2 (`window`): no sonó porque el guion disparaba antes y rompía el cristal. Leyendo `checkfor_radio_override` se ve que
    el original **solo** la activa mientras quede entero un cristal a menos de 50 u. Corregido en `tc.sh`, sin volver a probar.
  - Radios 3-5: `tpsee` no encuentra suelo desde el que el ojo quede a ≤ 80 u. Falta saber dónde se pone el jugador;
    `fake_use` pide pies a menos de 64 u en 3D.
- **Datalogs/carrete (C)**: carrete cogido y llevado dos veces → `vox_story_2_log_1` y `vox_story_2_log_2`. El tercero apareció en
  (1438, 2676, -379) y `tpsee` no encontró punto (igual que las radios 3-5).
- **Tierra tenue (D, `td.sh`)**: la causa es la niebla volumétrica de la luna (`kFogMoon`, maxOpacity 0,95) aplicada a 128 490 u.
  Material `mc/mtl_zom_moon_vista_earth`, techset `mc_unlit_blend`, que usa las constantes de niebla 56-61. Con la fórmula
  original (`R_SetFrameFog`) también sale niebla al ~95 %, así que no hay una corrección fiel sin captura de referencia: **sin cambios**.
- **Hacker (A/E)**: **causa encontrada, sin volver a probar**. `zombie_devgui_open_sesame` tarda 0,05 s por puerta + 1 s. Al acabar
  su vuelta, `zombie_devgui_think` hace `SetDvar("zombie_devgui", "")`, y la orden `give_hacker` puesta mientras tanto (a 7 s) se pierde.
  Los guiones piden ahora el equipo a 12-16 s.
- **Wave Gun alternativa (E)**: **causa encontrada y arreglada en `h5_play.cpp`, sin probar**. `PM_Weapon_FinishWeaponChange` deja
  `ps->weapon = 0` si el arma nueva es `WEAPINVENTORY_ALTMODE` y `ps->lastWeaponAltModeSwitch` queda a 0. El original lo rellena
  `BG_GetValidPrimaryWeaponForAltMode` con `cmd->lastWeaponAltModeSwitch`, que el cliente manda desde `cgameUserCmdLastWeaponForAlt`;
  el usercmd del arnés no lo ponía. Ahora se manda la primaria (el arma en mano).
  El hinchado (`microwavegun_bloat`, clientflag 9 → `scriptVector3`) está implementado y **sin ver**.
- **Fallo del pool XAnimInfo**: dos partidas con la Wave Gun dual (B original, E) abortan en `FS_FOpenTextFileWrite`
  (stub) desde `XAnimAllocInfoWithParent`. Pila: `GScr_SetAnimKnobInternal` → `XAnimSetCompleteGoalWeightKnobAll` → pool de 4096
  agotado. El arnés usa los pools retail (`bo1_mod_scriptvars 0`). El diag de Moon ya imprime `XAnimInfo libres N` para ver si es
  una fuga; **sin medir**.

## Cómo repetirlo

Con los sparsebundle montados, desde `guiones/`:
`GPULOCK=<candado> F1M_TMP=<tmp> BIN=<p3> ./ta.sh SALIDA` (y `tb`…`tf`). `SCRIPT=2` activa el piloto que mata.
`run.sh` toma el candado de la GPU con `mkdir` y lo suelta con `trap`.
