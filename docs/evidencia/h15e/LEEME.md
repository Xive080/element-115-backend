# OLA 15E: gameplay, HUD y menús (evidencia)

Todo se probó en el Mac, con vk y `P3_TRACE=off`. El Fold no se tocó. El brillo y la saturación no son criterio.

## Build y ejecución

```sh
cd native/h0/harness2
nice -n 5 env BACKEND=vk WIN=1 OPT=-O2 H5G=1 H5FX=1 H6SND=1 H13=1 H12GLASS=1 OSUF=g15 JOBS=4 \
  EXTRA="$PWD/h15e_gameplay.cpp" ./build.sh          # -> out_vk_g15_h5/p3
```

Para ejecutar se usa `run.sh ETIQUETA SEGUNDOS VAR=...`, un envoltorio de `../vk/run_vk.sh` con:

- `P3_TRACE=off V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0`;
- `H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=0 H5_VIEW=1`;
- `P4_W/P4_H` (variables W/H) y `P4_OUT=<dir>/s.png`;
- `H5_PLAY_SHOT=0`;
- `H5_PLAY_SECONDS=<s>`, que son segundos **de juego**.

## 1. Barricadas

| Qué | Cómo | Resultado |
|---|---|---|
| Vuelo del tablón al reponerlo | `run.sh bar3 100 H12_STORY=2 H12_CAM=-850,3480,110,236,12 H12_GOD=1 H5_HUD=1 H5_VIEWMODEL=0 H12_TRACK=2 H12_TRACKFROM=50600 H12_TRACKSHOTS=16 H12_TRACKMS=80 H12_LOG=1 H5_FIXEDDT=1 H12_SEED=7 H12_PARK=170,-170` (bar4: `H12_CAM=-780,3210,110,180,10 H12_TRACKFROM=45000 H12_TRACKSHOTS=40 H12_TRACKMS=16`) | Lo hace el GSC (ver más abajo) y se dibuja (los tablones aparecen en G). En las fotos el tablón en vuelo apenas se distingue: es oscuro y está lejos. Ver `barr_vuelo_tablon_trk.jpg` y `barr_vuelo_tablon_bar4.jpg`. |
| Historia de la ventana 2 | el mismo comando | `barr_historia_B_C_E_G.jpg`: el zombi golpea, rompe, cruza; al final, 6/6 tablones |
| Cristal con colisión | `run.sh gl 40 H12_GLASSSHOOT=3,5000 H12_GLASSDIAG=200 H5_FIXEDDT=1 H12_SEED=7` | `barr_cristal_diag.txt`: 208 choques, 60 fragmentos posados, al final 0 en movimiento y 0 físicas vivas |
| Cristal roto | el mismo | En `barr_cristal_disparo.jpg` se ve la rotura. Los fragmentos en el suelo no salen en las fotos. |

Esto es lo que hace el GSC con el tablón, sacado de `barr_bar3_log.txt` y `barr_bar4_log.txt`:

1. Sube del suelo girando (trType 4, z de 30 a 73).
2. Espera unos 0,85 s.
3. Vuela en línea recta hasta su sitio en unos 100 ms (283 → 141 → 0 u).

El arranque del panel está en la historia C y D.

**Coste de la colisión:** una traza `CM_BoxTrace` de punto por fragmento en movimiento y frame. Se apaga con `H12_GLASSCOLL=0`; la restitución se ajusta con `H12_GLASS_BOUNCE` (0,3).

**Cómo forzar que llegue el zombi (determinismo):** `H12_STORY=2 H12_PARK=170,-170 H5_FIXEDDT=1 H12_SEED=7 H12_GOD=1`.

- `H12_STORY` programa cada paso por **evento** (golpe, nota board, traverse, USAR), no por reloj. Así las capturas A-G caen siempre en el mismo momento de la historia.
- Con el mismo binario, en bar3 y bar4 B (32050) y C (33000) salen idénticos. D y E varían entre 0,3 y 0,4 s (D 41650/42050, E 44550/44850).
- Con otro binario (bar2) todo se desplaza unos 0,6 s. Ver `barr_bar2_historia_log.txt`.
- Para rastrear tablones, `H12_TRACKFROM=<ms>` evita gastar las capturas en el arranque.

## 2. HUD (antes de la compactación; capturas `hud_*`)

Para el comando y el guion, ver `hud_log.txt`.

- Pistas de compra de puerta, arma de pared, caja y perk (W, D, B, P).
- Icono del perk.
- Max Ammo!, 2x e insta-kill (U0-U2).
- Abatido y revivido en solitario con Quick Revive (L1-L4). No hay barra de revivir, igual que en el GSC en solitario.
- Lado a lado con el original: `hud_comparativa_ref.png`.
- **Sin capturar:** el parpadeo de fin de los power-ups. En el original no hay temporizador numérico.

## 3. Marcador y fin de partida

```sh
W=1280 H=720 run.sh sg4 110 H15E_HUD=1 H15E_STEPS=SG H5_FIXEDDT=1 H12_SEED=7
# 4:3 con registro de las órdenes 'v': W=960 H=720 run.sh sg3 150 ... H13_CLDVARS_LOG=1
```

- `menu_S1_marcador_tab.jpg`: Tab o el botón MARCADOR (`H13_ShowScores`) muestran el marcador SP de zombies, con las columnas Points, Kills y Headshots (las de la tabla en solitario 0x00a60400).
  - Downs y Revives solo existen en la tabla online. En solitario no son del original y no se añaden.
- Fin de partida (G0 → G6):
  - «GAME OVER / You Survived 1 Round»;
  - la intermisión (pm_type 5) con el marcador;
  - `hud_missionFailed` a los ~28 s.
- `menu_comparativa_ref.jpg` pone lado a lado el marcador, el fin de partida y el original (five.mkv a 1632 s). La posición y el ancho coinciden: el marcador queda unos 18 px más abajo a 720p.
- Arreglos:
  1. **Órdenes de servidor 'v'** (SetClientDvars): nadie las ejecutaba. Ahora `H13_RunClientDvars` las aplica en el frame del cliente, así que `ammoCounterHide` y `miniscoreboardhide` se oyen. Se apaga con `H13_CLDVARS=0`.
  2. **cg->physicsTime** no avanzaba, así que el marcador no salía en la intermisión (CG_FadeColor). Se apaga con `H13_PHYSTIME=0`.
  3. **cg_scoreboardHeight 330:** el arnés no ejecuta CG_Init → `CG_SP_SetupScoreboardDvars`. Con el 435 de MP, el marcador pisaba «GAME OVER». Se apaga con `H13_SBDVARS=0`.
  4. **Recursión infinita** entre los ganchos de órdenes de servidor (h13 ↔ h7e_light, que reinstala el suyo en cada frame). Se resuelve con un guardia de reentrada en `H13_ServerCmd`.
- La botonera final del original es MissionFailed, y en el arnés solo existe fast_restart: en su lugar sale la sobrecapa H5P «MENU: otra partida».
- **Diferencias pendientes:**
  - La cámara de intermisión (orden 41, CameraSetPosition/Activate) no está implementada, así que el fondo es negro.
  - Los puntos (menú `competitivemodescores`) siguen visibles en la intermisión hasta missionfailed. En el original se van cuando sale el marcador (`menu_ref_secuencia_1620_1629.jpg`: a 1627 s se ven y a 1629 s no). La condición visible del menú tiene un término `dvarstring()` sin argumento en el volcado (`H13_DUMP=1`). Falta averiguar qué es.
  - El dinero inyectado por el guion no cuenta en el marcador (`score = score_total`), por eso sale 500.

## 4. Táctil

Las capturas se generan con `touch_overlay.py W H [R B]` (los mismos números que `kBtns` de `android_main.cpp`): dibuja cada botón con ffmpeg drawbox sobre la captura.

- `tactil_ov169.jpg` (16:9), `tactil_ov209.jpg` (20:9) y `tactil_4x3.jpg` / `tactil_4x3_safe.jpg` (4:3, sin y con H10_SAFE 60,40): **0 solapes** entre botones, ninguno fuera de pantalla y ninguno sobre los puntos o la munición.
- Disposición:
  - `lx` = distancia desde el borde derecho seguro, en unidades de alto;
  - `ly` = fracción del alto seguro;
  - margen mínimo de 0,015·H, como el HUD.
- SALTO ya no pisa los puntos.
- Hay un botón MARCADOR nuevo (mantener pulsado) y Select del mando hace lo mismo.
- Las etiquetas de depuración solo aparecen con `debug.bo1.touchlabels=1` o `BO1_TOUCH_LABELS=1`.
- Comprobado en el código: `-fsyntax-only` con el NDK. No se ha probado en el dispositivo.

## 5. OLA 10 en el Mac (piloto H10_PILOT)

```sh
run.sh p3 40 H10_CFG=$PWD/p3/config.cfg H10_PILOT="2 open options_graphics;3 set h10_renderScale 75;5 tap 0.795 0.924;6 tap 0.39 0.578;7 shot tras_si;9 close;10 open pausedmenu;11 tap 0.13 0.254;12 tap 0.42 0.62;13 shot tras_restart;15 open pausedmenu;16 tap 0.098 0.293;17 shot quit;18 tap 0.42 0.62;19 shot tras_quit"
run.sh p4 10 H10_CFG=<copia de p3/config.cfg>
for q in 0 1 2; do run.sh fps$q 45 H10_CFG=... H10_QUALITY=$q H10_FPSLOG=1; done
```

- **Apply** abre «Apply Settings? Yes/No» y **Yes** guarda la config con `h10_renderScale "75"` y ejecuta `vid_restart`. La segunda ejecución arranca a «resolución interna 75% → 960x540» (`ola10_segunda_ejecucion.txt`).
- **RESTART LEVEL** abre «Continue restart?» y RESTART LEVEL ejecuta `fast_restart`: en el arnés no tiene efecto; en Android relanza la app.
- **QUIT** abre la ventana de confirmación y la confirmación ejecuta `disconnect`. Ver `ola10_piloto_log.txt` y `ola10_apply_restart_popups.jpg`.
- **Ratón físico en la ventana del Mac: no se probó.** El piloto entra por la misma ruta (H10_Pointer/H10_Key) que el ratón de la ventana.
- **FPS a 1280x720** (`ola10_fps_perfiles.txt`). La máquina estaba **cargada**: load average 1 min de 5-7 y 15 min de 10-11, con otras olas compilando.

| Perfil | Interna | fps (mediana / mín.) | Frame máx. |
|---|---|---|---|
| Bajo (0) | 67% 856x482, límite 60 | 60 / 24 (arranque) | ~20 ms |
| Medio (1) | 85% 1088x612, límite 60 | 60 / 53 | ~20 ms |
| Alto (2) | 100% 1280x720, sin límite | 87 / 71 (máx. 119) | ~19 ms |

## 6. Guardado (diagnóstico; no implementado)

- `G_SP_SaveGame` del binario es un **stub** (stubs.o). `build.sh` excluye `g_sp_savegame.cpp` (H5X).
- Al compilarlo con las mismas flags salen **65 errores**:
  - `static_assert` del layout x86 de 32 bits (gentity_s 760, gclient_s 10720, tagInfo_s, badplace_t, actor_sentient_info…);
  - casts de puntero a `unsigned int`.
- `SP_LoadGameContinue_f` existe (comando `loadgame_continue`) y hoy recarga el mapa (`SP_TemporaryReloadMap`).
- El GSC de zombie_pentagon no guarda nunca. El menú de pausa original (RESUME, SETTINGS, RESTART LEVEL, QUIT) no tiene «guardar».
- **Conclusión:** guardar y continuar una partida a medias sin tocar el GSC exige serializar la VM de scripts (hilos, waits, variables), las entidades, los actores y los pathnodes. Es decir, portar `g_sp_savegame` a 64 bits.
- **Plan:**
  1. Desacoplar el formato del layout de memoria: guardar campo a campo con las tablas `saveField` en vez de bloques de struct, y ofrecer `PTR32` para los punteros.
  2. Activar `cscr_save` (ya compila) para la VM.
  3. Probar ida y vuelta con `bo1_restore_partial`.
  4. Llevarlo a la pausa (guardar y salir) y al menú principal (continuar).
- Es trabajo de una ola propia. No es fiel al original, que no lo tiene: hay que decidirlo antes.
