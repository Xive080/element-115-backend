# OLA 9: sombras, reflejos y vídeo de pantallas (zombie_pentagon, Mac M1, backend vk)

Todo se ha medido en el Mac; en el Fold no se ha probado nada. El código está en `native/h0/harness2`:
- `h9_shadow.cpp`, `h9_reflect.cpp` y `h9_video.cpp`, que son nuevos.
- Enganches pequeños en `world_h4.cpp`, `h7c_gfx.cpp`, `h5_game.cpp`, `h7e_light.cpp` y `h10_settings.cpp`.

## Compilar

```sh
cd native/h0/harness2
OSUF=n9 OPT=-O2 BACKEND=vk H5G=1 H5FX=1 JOBS=3 nice -n 10 ./build.sh
```

## Capturas (plantilla)

Antes y después de un mismo cambio, solo varía la variable que se prueba: `H9_SHADOW`, `H9_REFLECT` o `H9_SCREENS`.

```sh
S=<carpeta de salida>; n=c7
C="-780,3210,110,180,10;-498,2582,76,180,45;-850,3480,110,236,12;-900,2400,60,90,20"   # sombras: cam 1 = sala de conferencias
P3_GAMEDATA=$(cd ../../gamedata && pwd) env P3_TRACE=off P4_MAP=zombie_pentagon V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 \
  V9_VALIDATE=0 H5_GAME=1 H5_PLAY=1 H5_PLAY_SCRIPT=0 H5_VIEW=1 H6A=0 P4_OUT=$S/$n.png H5_PLAY_SHOT=0 H5_PLAY_SECONDS=6 \
  H9_SHADOW=4 H9_DIAG=1 H9_SHADOW_FADE=1 H5_VIEWMODEL=0 H13_HUD=0 GFX_CAMS="$C" GFX_AT=200 GFX_REP=3 \
  perl -e 'alarm 400; exec @ARGV' nice ../vk/run_vk.sh ./out_vk_n9_h5/p3 > /dev/null 2> $S/$n.log
```

Para el «antes» se usa `H9_SHADOW=0`. Las pantallas se probaron con la cámara `GFX_CAMS="-637,2985,123,295.8,-6"` y otras tres:
- antes: `H9_SCREENS=0`;
- después: por defecto, con la caja ya colocada y `box_indicator` recibido.

Para comparar dos capturas, se calcula la diferencia ×20 con ffmpeg:

```sh
ffmpeg -i a.png -i b.png -filter_complex "[0]format=gbrp[a];[1]format=gbrp[b];[a][b]blend=all_mode=difference,lutrgb=r=val*20:g=val*20:b=val*20" d.png
```

## Variables

| Variable | Efecto |
|---|---|
| `H9_SHADOW=n` | 0 = sin sombras; de 1 a 4 = número de focos. Sin la variable mandan `sm_enable`/`sm_maxLights`, que fija el perfil H10. |
| `H9_SHADOW_RES=256\|512` | Tamaño de casilla del mapa de sombra. Por defecto 512: render target de 512x2048 en D24S8 + R5G6B5, unos 6 MB; con 256, unos 1,5 MB. |
| `H9_SHADOW_CASTERS=bits` | Qué proyecta sombra: 1 mundo, 2 smodels, 4 actores. Por defecto 7. |
| `H9_REFLECT=0` | Desactiva la sonda de reflejo por objeto en los modelos. |
| `H9_SCREENS=0` | Desactiva el cambio de modelo de las pantallas de la caja. |
| `H9_DIAG`, `H9_DUMPPS`, `H9_SHADOW_DBG`, `H9_SHADOW_FADE` | Solo diagnóstico. Están explicadas en la cabecera de `h9_shadow.cpp`. |
| `H10_SHADOWS=0` | Oculta la fila SOMBRAS del menú Gráficos (`ui_showShadowOptions`). |

## Perfiles (h10_settings.cpp)

La columna es el número de focos con sombra (`sm_enable`/`sm_maxLights`):

| Plataforma | Bajo | Medio | Alto |
|---|---|---|---|
| Escritorio | 0 | 2 | 4 (igual que el original) |
| Android | 0 | 0 | 2 (provisional, sin medir en el Fold) |

Personalizado usa la fila SOMBRAS del menú y `sm_maxLights` en config.cfg.

Se comprobó con un `H10_CFG` temporal:
- calidad 0: no se crea ningún mapa de sombra;
- calidad 2 en escritorio: 4 focos.

## Resultados

### Sombras

Ver `t1_sombras_sala_conferencias_antes_arriba_despues_abajo.jpg`: las sillas y la mesa proyectan sombra sobre la moqueta.

Tiempo de frame en el M1 a 1280x720, `GFX_REP=30`, en ms por frame:

| Focos | cam 0 | cam 1 | cam 2 | cam 3 |
|---|---|---|---|---|
| 0 | 4,34 | 7,82 | 7,15 | 8,90 |
| 2 | 4,97 | 8,43 | 7,62 | 9,16 |
| 4 | 5,08 | 8,60 | 7,87 | 9,61 |

Con 4 focos el coste es de +0,3 a +0,8 ms y de +170 a +350 draws.

### Reflejos (sondas)

Los modelos usan ahora la sonda de su propio objeto:
- smodels: `reflectionProbeIndex`;
- resto: `R_CalcReflectionProbeIndex`, portado.

Antes usaban la última sonda que hubiera dejado el mundo. En las vistas probadas no hay cambio visible, porque la sonda ya era la correcta en esa sala (`t2_sondas_diferencia_x20.jpg`). El coste es prácticamente nulo: 172 consultas BSP en total y ningún MB.

Cristales: no se hizo ningún trabajo propio. Si son superficies BSP, toman `GfxSurface::reflectionProbeIndex` desde la OLA 15B. No se ha generado ningún cubo en tiempo real, aunque la API de la 15F lo permitiría. No se comprobó a fondo si el original genera alguno.

### Pantallas

`t3_pantallas_caja_antes_izq_despues_der.jpg`: los monitores pasan de la pantalla apagada a la secuencia de imágenes `p_zom_monitor_screen_*` que corresponde al sitio de la caja.
- La pared curva de la sala de guerra no es vídeo: son imágenes fijas.
- El mapa no tiene ningún Bink.
- El sonido de las pantallas no se reproduce.

## Selftest (180 s de juego, OSUF=n9)

Las tres pasadas se hicieron en la misma sesión del Mac:

| Pasada | Resultado | Pico de RSS | Footprint |
|---|---|---|---|
| OLA 9 activa (perfil Alto, 4 focos) | PASA, ronda 3, 0 errores nuevos | 699 MB | 1799 MB |
| `H9_SHADOW=0 H9_SCREENS=0 H9_REFLECT=0` | PASA, ronda 3 | 691 MB | 1789 MB |
| Binario de la 15F (`out_vk_f15x_h5`), sin OLA 9 | PASA, ronda 3 | 692 MB | 1784 MB |

La OLA 9 añade unos +8 a +15 MB.

El footprint absoluto de hoy (unos 1790 MB) es más alto que en la medición de la 15F de esta mañana (1058 MB), pero el binario de la 15F da lo mismo ahora. Es el estado del Mac, no el código: ya en la fase `carga_servidor`, antes de pintar nada, sale 1003 frente a 694. En RSS estamos por debajo de la referencia de unos 1028 MB.

## Hallazgos para otras olas

- **Viewport en vk.** Un `R_SetViewport` hecho justo después de volver a `R_RENDERTARGET_FRAME_BUFFER` no llegaba a los draws del mundo, y el frame salía en blanco. Hay que restaurar el viewport completo antes de cambiar de target.
- **Símbolos weak.** `genstubs.py` convierte cualquier símbolo sin definir en un stub que aborta, así que un `__attribute__((weak))` nunca vale nulo. Toda función weak que se llame tiene que existir de verdad.
- **Crash ajeno a esta ola.** El diagnóstico PROBEFILL de la 15B con `H9_REFLECT=0` cae en vk `PassTransitionForSample` (`vector length_error`). Viene de antes, no lo provoca la OLA 9.
- **Lo que no recibe sombra.** Los modelos dibujados con `g_h4ModelLitTech` no reciben sombra; solo el mundo con la técnica 14.
- **Coste de los actores.** Los actores se vuelven a deformar en CPU para cada foco.
