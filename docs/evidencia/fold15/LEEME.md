# Prueba F15 en el Fold (2026-11-17), PARADA a petición del usuario a las 13:45

Traspaso para retomar. El Fold quedó limpio: app cerrada (force-stop), `debug.bo1.frames 0`, f15env.txt borrado, sin monitores ni
procesos míos. En zdec no hice ningún cambio, así que no hay commit. Todo lo tocado está en harness2 y nativeapp, en una COPIA de trabajo
(el árbol real no se tocó). Las fuentes modificadas están en `fuentes_f15/` y los diffs en `f15_*.diff`.

## APK instalada en el Fold

`apk/bo1native_f15f_instalada.apk`, instalada a las 13:33. Es una build DELGADA de diagnóstico y no debe quedarse como canónica:
- H6SND=0, sin H13 ni H12GLASS;
- lleva los cambios F15: lector de f15env, arreglo fake cent, barrido F15_SWEEP, [F15C], F15_MATLIST y F15_SKIPMAT.

`apk/bo1native_f15g.apk` es la build con H13=1 y H12GLASS=1 (con sonido). A veces la mata la guarda de RSS (1500) al cargar.
`native/nativeapp/out/bo1native.apk` NO se tocó. La APK canónica final que pidió el coordinador (H13+H12GLASS+ola 10) queda pendiente.

## Build (copia aislada)

La copia se hizo a las 12:44. `native/h0/harness2` y `native/nativeapp` se copiaron al scratchpad, y zdec, third_party y
`h0/{compat,gles,harness,vk}` se enlazaron. A las 13:08 se resincronizaron h10/h12/h13/h5_audio_cl y build.sh (md5 y hora en
`fuentes_f15/versiones_harness2.txt`). Para retomar sin scratchpad hay que copiar otra vez el árbol y poner encima `fuentes_f15/*`:
`*.cpp` va a h0/harness2, `android_main.cpp` va a nativeapp/src y los `.sh` van a nativeapp, junto con `run_env.sh` y `mon_kill_f15.sh` de esta carpeta.

```
cd <copia>/nativeapp
OSUF=f15 H6SND=0 BACKEND=vk OPT=-O2 H5G=1 H5FX=1 ./build.sh            # build delgada (build_f15*.log)
OSUF=f15g H13=1 H12GLASS=1 BACKEND=vk OPT=-O2 H5G=1 H5FX=1 ./build.sh  # HUD + cristales + sonido
export FOLD=<serie-adb>           # el serial <serie-adb> por defecto NO vale
adb -s $FOLD install -r out/bo1native.apk
./run_env.sh ETIQ SEGUNDOS SHOT "VAR=v;VAR=v"   # escribe files/f15env.txt (V9_UPLOAD_MB_S=400 + VARs) y lanza run_h5_fold.sh con mon_kill_f15.sh
```

`mon_kill_f15.sh` mata si el RSS de dumpsys pasa de 1500 MB y sigue al pid nuevo cuando la app se reinicia por cambio de aspecto.

## Fallos encontrados (con arreglo en la copia o sin él)

1. **Abort al primer segundo:** `[v9budget] RITMO DE SUBIDA SUPERADO (247.6/228.2 MB/s > 200)`, porque la subida de mips altos de la
   ola 7g son 115,8 MB. Lo sorteo con `V9_UPLOAD_MB_S=400` vía f15env. **Pendiente arreglarlo de verdad** (vk_budget o H7_LoadHighMips).
2. **SIGSEGV en FX_GetBoltTemporalBits** (h5_fx.cpp:291): `cg_fakeEntitiesArray` tenía 512 entradas y dobjHandle 0x7FF indexa
   fake[1023]. Arreglado en la copia con `calloc(MAX_CL_ENTNUM - 1024, ...)` (`h5_fx_fake_cent.diff`). **Hay que llevarlo al árbol.**
3. **Enlace de H13 con la ola 14:** `CG_IsShowingZombieMap` y `CL_LocalClient_IsCUIFlagSet` estaban duplicados. Arreglado en la copia con
   `weak` en h5_audio_cl.cpp (`h5_audio_cl_weak_h13.diff`).
4. **RSS con H13 y sonido:** dumpsys llega a 1797 MB al cargar y la guarda (1500) lo mata. La build f15g también cae a veces (1501/1502).
5. **Menú de la ola 10:** un toque abrió el menú → SP_LoadGameContinue → stub `Com_SetTimeScale` → abort.
6. **«No te deja moverte»:** lo causó mi `H12_CAM` fijo en las pruebas cam0-3. El jugador sí se movía; la cámara no lo seguía. Sin
   H12_CAM el movimiento táctil funciona (|v| hasta 289).

## Resultados medidos

- **Arranque:** unos 6,5 s en frío y 2 s en caliente. Prewarm de 192/199 pipelines en 3,1 s.
- **Rendimiento con la build f15:** 60 fps y CPU de 12-13 ms; RSS de 1390-1450 MB, con un pico de 1484 al cargar.
- **Cámaras 7e cam0-3:** 60 / 41-55 / 60 / 60 fps. Las capturas (`capturas/shot_f15_cam*`) coinciden con el Mac. Diferencias:
  rectángulos oscuros en cam0 y la ventana de la puerta de cam2 sale blanca y opaca.
- **HUD H13:** cuesta 0,21-0,28 ms por frame. Zona segura l133 t16 r16 b16. Se ven los 500 puntos, la munición y el dpad.
- **Mientras el usuario juega con H13:** 24-60 fps con 2000-5000 draws. Con H7C_SMODEL=0 baja a 2499 draws y 10,9 ms: las caídas vienen
  de los smodels, que no tienen portales.
- **Temperaturas:** G3D 37, BIG 38, LITTLE 39; batería 31 °C.
- **Sin hacer:**
  - comprar puerta y romper cristal;
  - barricada de la ventana 13;
  - botones de fuego y recarga;
  - 5 min con temperatura cada 30 s;
  - el sonido aparte;
  - la APK canónica.

## Transparencia al mirar al suelo: estado

Lo que se ve son rombos oscuros con textura de moqueta en el suelo de la sala de guerra, con pitch 30-70. Las capturas son
`capturas/barrido/*`, `capturas/sheet_p*.jpg`, `capturas/suelo_y180.jpg` y `capturas/suelo_p0p30.jpg`. **Ojo:** las capturas del barrido
van con una vista de retraso; la imagen vNNN corresponde a la vista NNN+1 del log.

**Descartado con evidencia**, siempre en la vista -498,2582,76 con yaw 180 y pitch 70:
- **El culling del mundo no es la causa.** Con H4_CULL=0 la imagen sale igual (`suelo_floor_cull0/1`, 60 frente a 22,9 fps). Los
  «FALSOS DESCARTES 2» de [F15C] son superficies en el borde del frustum (precisión de BoxVisible frente a ClipOutside) y no se ven en pantalla.
- Tampoco es smodels, bmodels, marcas, floatz ni FX: con H7C_SMODEL=0, H7C_BMODEL=0, H7D_MARKS=0, H7D_FLOATZ=0 o H5FX_OFF=1 la imagen
  no cambia (`suelo_bisect.jpg`).
- Tampoco es el suelo de baldosa coplanar (floor_tile05, z=16) ni la superficie wall_wood07: quitarlos con `F15_SKIPMAT` no cambia
  nada (`suelo_skip.jpg`).

**Lo que sí se sabe:**
- El rombo forma parte de la moqueta del mundo. Al quitar la moqueta de mezcla `*91n_40n(pent_art_carpet_yellow01:pent_art_carpet_grey01_blend)`
  desaparece el suelo entero y se ve el piso de abajo (`suelo_skip2.jpg`).
- Con pitch 30 las sillas y la mesa se ven bien (`suelo_p0p30.jpg`), y el rombo queda junto a la base de una silla.

**Hipótesis por comprobar:**
- (a) Es la capa gris de la mezcla de moquetas (alfa de vértice o máscara) dibujada demasiado oscura.
- (b) Es una sombra horneada en el lightmap de un objeto que no se dibuja, por ejemplo un script_model o un destructible.

Para distinguirlas falta la misma cámara en el Mac. El comando estaba en marcha cuando se paró; quitar la traza de stdout lo acelera:

```
cd native/h0/harness2; export P3_GAMEDATA=$(cd ../../gamedata && pwd)
env P4_MAP=zombie_pentagon V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=0 H5_VIEW=1 \
  P4_OUT=<dir>/m.png H5_PLAY_SHOT=0 H5_PLAY_SECONDS=30 GFX_CAMS="-498,2582,76,180,70;-498,2582,76,180,30" GFX_AT=120 GFX_REP=5 \
  perl -e 'alarm 280; exec @ARGV' ../vk/run_vk.sh ./out_vk_13_h5/p3 2>&1 >/dev/null | grep -a "GFX\]"
```

Después habría que probar F15_SKIPMAT solo con el material de mezcla y con las demás capas. También queda por confirmar con el usuario
si los rombos son lo que él ve, porque él habló de «cristales o puertas». Aún no hay arreglo.

Para repetir la vista del suelo en el Fold:
`./run_env.sh f15_x 25 15 "H12_CAM=-498,2582,76,180,70;H4_CULLCHECK=1;F15_MATLIST=1"`. Las líneas `[F15M]` y `[F15S]` listan los lotes
y las superficies planas visibles. Con `F15_SKIPMAT=sub1,sub2` se ocultan materiales.

## Propuesta para build.sh (NO aplicada; la ola 14 lo está editando)

Que H13 y H12GLASS vengan encendidos por defecto: `H13=${H13-1}` y `H12GLASS=${H12GLASS-1}`, igual que ya se hace con H6SND. No es
viable hasta que el RSS de H13 con sonido baje de 1500 o se suba la guarda.
