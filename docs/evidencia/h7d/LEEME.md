# OLA 7d: evidencia y prueba larga pendiente

## Capturas (Mac, mismo motor y texturas que el Fold, 1280x720)

- `mac_marcas_pared_t06s.jpg` y `_zoom`: el primer impacto de `H7D_MARKTEST=1` en la pared. Se ven el agujero de bala (decal de
  `impacts/fx_small_plaster_1`, ruta original `FX_CreateImpactMark` → `R_MarkFragments_Go` → `R_AddMarkMeshDrawSurf`) y el polvo del impacto.
- `mac_marcas_pared_t09s.jpg` y `_zoom`: 3 s más tarde. El agujero sigue ahí (la marca persiste) y se ha añadido otro al lado.
- `mac_combate_t32s.jpg` y `mac_combate_impacto_t32s.jpg`: combate pilotado (`H5_PLAY_SCRIPT=2`) con marcas, modelos de FX y el
  prepase floatz activos.

## Prueba larga: pendiente, lanzarla más adelante

El coordinador la aplazó y no se ha ejecutado. Mide 13 zombis en las rondas 3 a 5, más RAM y temperatura. Los dos scripts están listos.

### Mac: `native/h0/harness2/long_test_mac.sh`

    cd native/h0
    EXTRA="$PWD/harness2/h7e_light.cpp" BACKEND=vk OPT=-O2 H5G=1 H5FX=1 OSUF=7d ./harness2/build.sh
    ./harness2/long_test_mac.sh <salida> 15                  # 15 min de reloj, todo encendido
    ./harness2/long_test_mac.sh <salida_sin> 15 H7D_FLOATZ=0 H7D_FXMODELS=0   # comparativa

El `EXTRA` con `h7e_light.cpp` solo hace falta mientras build.sh no lo incluya (lo llama world_h4).

Escribe dos ficheros en `<salida>`:

- `muestras.csv`, con una línea cada 10 s. Columnas:
  - frames y fps del intervalo;
  - RSS;
  - ronda y zombis vivos;
  - superficies FX (media y máximo);
  - marcas del mundo, decals con luz y modelos FX;
  - prepase floatz en ms;
  - `H4_Frame` y skinning en ms.
- `juego.log`, el log filtrado y cortado a 30 MB.

Al terminar imprime una tabla con el mínimo, la media y el máximo de cada columna.

### Fold: `native/nativeapp/long_test_fold.sh`

Uso: `long_test_fold.sh MINUTOS [etiqueta]`, con `FOLD=<serie>`; `PILOT=0` lanza la prueba sin piloto.

Guardas:

- Se lanza solo si `adb` responde, si MemAvailable es de 3500 MB o más y si `stubs.txt` no tiene símbolos de libandroid ni de liblog.
- Durante toda la prueba corre `mon_kill_fold.sh`, que hace force-stop si Graphics pasa de 800 MB, si Gpu sube más de 800 MB sobre la base o si MemAvailable baja de 3000 MB.
- No toca ajustes del sistema, ni reinicia, ni desinstala.

Lo pilota `pilot_touch.py`:

- detecta la orientación y la disposición reales;
- comprueba que la app tiene el foco antes de cada toque;
- nunca toca los márgenes de gestos;
- se para si la app muere.

Cada 10 s añade una línea a `out_fold/<etiqueta>/muestras.csv` con estos datos:

- fps, frame_avg, frame_max y cpu por frame (de la línea `fps=` de la app);
- RSS, PSS, Graphics y MemAvailable (del CSV del monitor);
- temperatura de la batería y la temperatura máxima de thermalservice;
- frecuencia de la cpu7;
- ronda y zombis vivos;
- superficies FX, marcas, decals, modelos FX y ms del prepase floatz.

### Qué mirar

- Que el RSS se mantenga por debajo de 1500 MB sin subir el tope.
- Si el RSS se acerca a 1500 MB, cuantificar dos mitigaciones con una pasada cada una:
  - `V9_MAXTEX=256`;
  - texturas ETC2.
- El coste del prepase floatz frente a `H7D_FLOATZ=0`. En el Fold el R32F es de 1840x1104, unos 7,8 MB.
- El coste de los modelos de FX frente a `H7D_FXMODELS=0`. En el Mac salieron caros (ver el plan, Resultados OLA 7d).
- Que fps y temperatura se mantengan estables entre las rondas 3 y 5.

## Arreglo del prepase floatz: paredes que desaparecían (2026-11-17)

Aviso de la ola 12: con el prepase floatz activo, en la sala inicial de Pentagon (ventana 13) no se pintaba la pared con el marco
de la ventana y los modelos y zombis salían encima de los tablones. Con `H7D_FLOATZ=0` se veía bien.

- Causa: el pase principal se quedaba sin depth. Con `R_AllocateMinimalResources` el FRAME_BUFFER tiene `depthStencil` nulo
  (usa el depth automático del dispositivo). El RT FLOAT_Z sí llevaba el depth del dispositivo, así que al volver al
  FRAME_BUFFER `R_HW_SetRenderTarget` llamaba a `SetDepthStencilSurface(NULL)`. Sin depth, gana lo último que se dibuja (los
  lotes van por material, no por distancia).
- No era el contenido del prepase: con `H7D_FZDBG=23` (sin clear, sin quad, sin mundo y sin constante) el fallo seguía; con
  `H7D_FZDBG=8` (sin cambiar de RT) desaparecía.
- Arreglo (h5_fx.cpp, al iniciar el prepase): FRAME_BUFFER, SCENE y FLOAT_Z reciben el depth del dispositivo si lo tenían nulo.
  Es lo mismo que ya hacía h7_gfx.cpp antes del bloom. El floatz sigue activo por defecto.
- Comprobación con la misma cámara fija (`H12_CAM=w13`, captura a los 11 s): `mac_floatz_arreglado_ventana13.jpg` (con floatz)
  es idéntica byte a byte a `mac_floatz_off_ventana13.jpg` (sin floatz). `mac_floatz_bug_ventana13.jpg` muestra el fallo.
- `H7D_FZDBG` (bits, solo diagnóstico): 1 sin clear, 2 sin quad, 4 sin mundo, 8 nada por frame, 16 sin constante.
