# OLA 15B: render (Mac, backend vk)

Todo se probó en el Mac con `P3_TRACE=off`; el Fold no se tocó. Compilación usada:

    cd native/h0/harness2
    OSUF=r15 H13=0 H12GLASS=0 BACKEND=vk H5G=1 H5FX=1 nice ./build.sh

`H13=0 H12GLASS=0` solo porque, con el `build.sh` de la OLA 15A, `h12_glasscl.cpp` no compila ('hybrid_vector' sin operador [] en la línea 236). Si quedan `out_vk_r15_h5/obj/h13*.o` de otra compilación, las capturas GFX salen negras: hay que borrarlos.

Plantilla de captura (cámaras fijas `x,y,z,yaw,pitch`):

    P3_GAMEDATA=$(cd ../../gamedata && pwd) env P3_TRACE=off P4_MAP=zombie_pentagon V9_MAXTEX=512 V9_MAX_MB=1200 \
      V9_RESMAX_MB=64 V9_VALIDATE=0 H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=0 H5_VIEW=1 H6A=0 P4_OUT=<dir>/x.png H5_PLAY_SHOT=0 \
      H5_PLAY_SECONDS=12 GFX_CAMS="<camaras separadas por ;>" GFX_AT=120 GFX_REP=1 [VAR=valor ...] \
      perl -e 'alarm 200; exec @ARGV' nice ../vk/run_vk.sh ./out_vk_r15_h5/p3

## 1. Rombos oscuros en el suelo de la sala de guerra: ARREGLADO

Causa: el cristal de las ventanas (132 secciones `unbroken_section`, material translúcido `wc/global_glass_frosted`) se dibujaba DESPUÉS del viewmodel. `H12_GLASSORDER` (OLA 12) lo enganchaba al final de la cadena `g_h4DrawExtra`, y el viewmodel borra la profundidad (depth hack, `h5_weapon.cpp`). Sin profundidad, los cristales de ventanas de otras salas, detrás de suelos y paredes, salían encima de todo. Eran rombos porque se trata de paneles vistos en perspectiva, y tenían rejilla porque es la textura del cristal esmerilado.

Arreglo (harness2):
- `world_h4.cpp`: nuevo pase `g_h4DrawTranslucent` con `H4_DrawTranslucentOnce()`.
- `h5_weapon.cpp`: lo llama antes de borrar la profundidad.
- `world_h4.cpp` (`RenderFrame`): lo llama si no hay viewmodel.
- `h12_barrier.cpp`: se engancha a ese pase en vez de a `g_h4DrawExtra`.

El orden queda como en el original (R_SortDrawSurfs): lo opaco y los actores, después lo translúcido y por último el viewmodel. `H15_OLDORDER=1` recupera el orden anterior para comparar.

Evidencia (a la izquierda el orden antiguo, a la derecha el arreglado):
- `rombos_antes_despues_sala_guerra.jpg`, con `GFX_CAMS="-498,2582,76,180,70;-498,2582,76,180,45;-498,2582,76,180,30;-498,2582,76,90,50"`:
  - los rombos desaparecen en los 4 ángulos;
  - el píxel (1010,145) pasa de (47,43,25) a (118,101,42), y la moqueta vecina está en (129,114,49).
- `rombos_antes_despues_ventanas.jpg`, con `GFX_CAMS="-850,3480,110,236,12;-780,3210,110,180,10;-850,3480,110,236,45;-780,3210,110,180,60"`:
  - el cristal de las ventanas se sigue viendo;
  - desaparecen las manchas sueltas.

Cómo se aisló (diagnósticos por variable de entorno, se quedan y no cuestan nada si no se definen):
- **Descartado sin efecto:**
  - lightmaps fijos (`H15_LMSEC`, `H15_LMSECB`);
  - sondas (`H15_PROBE=k` y `H15_PROBEFILL=1`, que pinta cada cara de un color);
  - peso de capa (`H15_SETG`);
  - todas las texturas del material planas (`H15_FILL="subcadena=AARRGGBB;..."`, todas las mips; `diag_texturas_planas_rombo_sigue.jpg`);
  - luz primaria, mips, smodels y brushmodels, FX, y cristal H8.
- **Pista que no llevó a la causa:** `H15_PIXEL="x,y"` lanza el rayo de un píxel contra los triángulos del mundo. El píxel del rombo y el de al lado caen en el mismo triángulo (surf 3636). Eso apuntó primero al shader, pero el rayo solo mira el BSP.
- **Bisección de lotes:**
  - `H15_SKIPB=a,b`, que quita los lotes del mundo en [a,b), con `H15_KEEP=subcadena`, que conserva los de ese material.
  - Solo la moqueta y nada más del mundo: el rombo sigue.
- **Lo que lo encontró:**
  - `H15_NOEXTRA=1` (sin la cadena `g_h4DrawExtra`): el rombo desaparece (`diag_sin_cadena_extra_sin_rombo.jpg`).
  - Después, `H12_GLASSORDER=0` también lo quitaba.

Otros diagnósticos añadidos:
- `H15_SURF=idx`: vértices, decl y texturas de una superficie.
- `H15_PICK="x,y,z0,z1"`: triángulos en una vertical.
- `H15_DYN="x,y,z,r"`: DynEntityDefs cercanos.
- `H15_LMDUMP` no sirve: `LockRect` de una textura vk devuelve un búfer a cero, sin lectura de vuelta.
- `F15_SKIPMAT`.

Barrido de puertas y cristal: hecho con las cámaras de ventanas de arriba y los 4 ángulos de la sala de guerra. No apareció ningún otro artefacto de transparencia.

No probado: `H12GLASS=1` (cristal rompible de cliente), porque no compila (OLA 15A).

## 2. Luz pendiente de 7e (agujas del reloj, luces del portal, pantallas de la caja, GlassShard): NO HECHO

No hubo tiempo después de aislar los rombos. Sigue tal como lo dejó la OLA 7e.

## 3. Modelos de FX (casquillos, astillas, sangre): ACTIVADOS POR DEFECTO

Medición: `OSUF=r15 ./long_test_mac.sh <dir> 3 P3_TRACE=off H7D_FXMODELS=1` (y `=0` para comparar), con SCRIPT=2: el jugador dispara, 24 casquillos.

| | modelos FX | coste | H4_Frame |
|---|---|---|---|
| encendidos | 14 superficies/frame (máx. 20) | 0,042 ms/frame (peor frame 0,1 ms; deformado 0,016) | 17,6 ms |
| apagados | — | — | 20,8 ms (ruido entre partidas) |

Ver `fxmodelos_on_*.txt/csv` y `fxmodelos_off_*`.

El coste de 30-74 ms/frame de la OLA 7d no se reproduce. En `sample` (15 s de la partida con disparos), `DrawFxModels` aparece en 8 de 11 282 muestras del hilo principal. El resto de `H4_DrawSkinnedSurf` son actores y smodels. El backend da `pipes=0` en régimen. No se pudo identificar qué ola lo arregló.

Al bajar de 1 ms, `h5_fx.cpp` los enciende por defecto; `H7D_FXMODELS=0` los apaga.

## 4. Cielo y niebla: SOLO EXPLORADO

`H4_SKY=1` (dibujar las 6 superficies de cielo, que se omiten por defecto) no cambia nada en 3 de 4 cámaras. En la cuarta solo cambia un borde del suelo (`cielo_H4_SKY_0_vs_1.jpg`).

No se compararon con las referencias el sol, el bloom, la viñeta ni el DOF (`r_dof_*`, `r_sky*`). Queda pendiente.

## 5. UB de la decomp: HECHO (zdec, commit local 7bfa55a)

`fabs((unsigned int)float)` → `fabs(float)` en 6 sitios:
- `g_helicopter1.cpp:1193,1225,1228`;
- `g_scr_vehicle.cpp:7772`;
- `cm_showcollision.cpp:352,353`.

El patrón `((signed int)-fabs(...))>>31` del cristal ya estaba corregido en la OLA 12. No quedan casos de `(signed int)-fabs`, `fabs((unsigned`, `__SETS__`, `__OFSUB__`, `__CFADD__` ni `__CFSHL__`.

## Hallazgos para otras olas

- **471 DynEnts sin dibujar.** El port no dibuja ninguno de `cm.dynEntDefList[0]` (pilas de papeles, carpetas, destructibles); `h5_game.cpp` solo incluye `DynEntity_client.h`. Por eso faltan los papeles de las mesas respecto a las referencias.
- **`H7E_LMTEST` con k≠0 está roto.** Lee con `LockRect`, que en vk devuelve ceros, y escribe esos ceros de vuelta.
- **`h12_glasscl.cpp` no compila** con `H12GLASS=1` (OLA 15A).
- **Objetos `h13*.o` viejos:** dejan las capturas GFX en negro.
