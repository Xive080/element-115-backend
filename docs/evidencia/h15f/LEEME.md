# OLA 15F: cierre de render y build (Mac), 2026-11-17

Todo en el Mac. No se tocó la Fold. Binario `harness2/out_vk_f15x_h5/p3` (-O2, todo por defecto), `P3_TRACE=off`.
Commits locales sin push:
- harness2 `1590480` (15B + build NDK sin rutas) y `7bc53db` (15F);
- nativeapp `e8f6cf9` (glue con `-ffile-prefix-map`).

`vk/` no está en git; sus copias previas son `vk_texture.cpp.bak_f15`, `build_vk.sh` y `build_mojoshader_vk.sh`.
Las capturas tienen brillo y saturación exagerados en algunas: no se toma como criterio.

## 1. Build con H12GLASS=1, APK y autoprueba

- `h12_glasscl.cpp` ya compilaba. El error de `hybrid_vector` era un log viejo (14:31) anterior al arreglo de 15E (14:32).
- **Rutas del Mac fuera de libmain.so.** Se añadió `-ffile-prefix-map` en:
  - `harness2/build.sh` (rama NDK y miniaudio);
  - `vk/build_vk.sh`;
  - `vk/build_mojoshader_vk.sh`;
  - `nativeapp/build.sh` (glue).

  Resultado: 0 cadenas `/Users/` en el `libmain.so` del APK, con y sin sonido. El .so sin strip aún las lleva en la información de depuración del sysroot del NDK, pero eso no viaja en el APK.
- **NDK APP=1.** Con sonido y con `H6SND=0`: compilan los dos y `llvm-nm` no encuentra símbolos fuertes duplicados. En el Mac, `nm -m` tampoco.
- **APK** (`native/nativeapp/out/bo1native.apk`):
  - 4.678.062 B;
  - `.prev` es el APK de la 15A (4.645.294 B);
  - `apksigner` verifica v2 y v3; `aapt` da el paquete `app.bo1native`;
  - NO instalado.
- **selftest_mac.sh** (180 s, `TEXPKG=pkg_pent7g.pkg`, topes del Fold): **PASA** las dos veces.

  | Momento | Errores nuevos | Ronda | RSS pico | footprint |
  |---|---|---|---|---|
  | Tras la tarea 1 | 0 | 3 | 847 MB | 1053 MB |
  | Cierre, con todo | 0 | 3 | 846 MB | 1058 MB |

  Ficheros: `t1_selftest_*` y `cierre_selftest_st180b_*`.
- **Translúcidos 15B con H12GLASS=1:** salen bien el cristal de las ventanas, la ventana 13 y la rotura del cristal 3 con esquirlas. El suelo de la sala de guerra sale sin rombos.
  Capturas: `t1_h12glass1_*.jpg`.

## 2. DynEnts (`harness2/h15f_dynent.cpp`)

Flujo del original:
1. `DynEntCl_InitEntities` usa la pose de `dynEntDef` y `health`.
2. `DynEntCl_GetCurrentXModel` elige `xModel`, o `destroyedxModel` si no queda salud.
3. `R_DrawAllDynEnt` lo pinta rígido.

Datos de este mapa:
- lista 0 (modelo): 471 ranuras, de las que **215** tienen modelo; las otras 256 son ranuras extra de piezas vacías;
- lista 1 (brush): 0.

Cómo se dibujan:
- como los smodels del port: vértices en mundo cacheados por superficie y LOD original;
- luz de modelo del lightgrid (clave H5L propia);
- visibilidad por cono y distancia (`H15F_DYNENT_DIST`, por defecto 1200), porque no hay dpvs.

Coste en la sala de guerra: ~31 dibujados, 36 superficies, caché de 0,08 MB (tope `H15F_DYNENT_MB` = 4), +1-3 % de draws.

Ya se ven los papeles y las carpetas sobre las mesas (`t2_dynents_antes_izq_despues_der.jpg`).

**Sin física** (Nitrous no está portado): no caen, no saltan con los disparos y no se rompen.

Variables: `H15F_DYNENT=0` los apaga; `H15F_DYNENT_LOG=1` registra cuántos se dibujan.

## 3. Luz pendiente de la 7e (`h7e_light.cpp`, `h12_glasscl.cpp`)

- **Relojes.** Agujas `hour/minute/second_hand` como `clocks_init`/`clock_run` de `_ambient.csc`, con husos por GMT.
  - `H15F_CLOCK=hh:mm:ss` fija la hora; `H15F_CLOCKS=0` los apaga.
  - Comprobado con 10:10 y con varios husos.
- **Luz giratoria del portal del laboratorio.** Al dar la corriente (mezcla en side1) aparece el modelo `spinModel` y gira `yaw0 + yawRate*t`.
  - El FX `test_spin_fx` (`env/light/fx_light_warning` en `tag_fx1`) se lanza fijo y no sigue el giro. En las capturas apenas se ve.
  - `H15F_SPIN=0` lo apaga.
  - Capturas: `t3_relojes_y_portal_*`, `t3_luz_portal_*`.
- **GlassShard.** `R_AllocModelLighting` da asas `0xF000|n` con su muestra del lightgrid, en lugar de la luz neutra. Las esquirlas quedan más oscuras y más cerca de la referencia t009.
  - `H15F_GLASSLIGHT=0` vuelve a lo anterior.
  - Captura: `t3_glassshard_*`.
- **Pantallas de la caja (client flags): NO las hice.** Son de la OLA 9 (`h9_video.cpp`: `box_indicator` por `H9V_SysState` y `H7E_ClientModelByTn`). Sus hunks en `h7e_light.cpp` siguen sin commitear, en su copia de trabajo.

## 4. LockRect vk y consultas de cubo

- **`g9::TexLock`** (`vk/vk_texture.cpp`). Sin `D3DLOCK_DISCARD` y con el nivel ya en GPU (layout ≠ UNDEFINED), ahora copia imagen → buffer host y espera a la GPU, como D3D9. La lectura es síncrona y cuenta en `sync_readbacks`.
  - `V9_LOCKREAD=0` vuelve al staging a cero.
  - **No leen de vuelta:**
    - los niveles DXT/ASTC ya materializados (`lazy`);
    - los formatos con conversión en CPU;
    - los niveles descartados por `V9_MAXTEX`.

    Siguen dando ceros.
  - Prueba: `H7E_LMTEST=1` pasa de dejar el lightmap a cero a dar una imagen idéntica a la normal (PSNR inf) y una luminancia media de 0,571.
  - Captura: `t4_lockrect_lmtest_normal_k1sinlectura_k05.jpg` (normal, k=1 sin lectura, k=0,5).
- **Cubo** (`harness2/trace.cpp`):
  - `GetLevelCount` devuelve los niveles.
  - `GetLevelDesc` devuelve formato, lado>>nivel, `D3DRTYPE_SURFACE`, usage y pool; con nivel fuera de rango, `D3DERR_INVALIDCALL`.
  - `GetCubeMapSurface(cara, nivel)` es nuevo y funciona como `GetSurfaceLevel`. Con vk, `g9::SurfFromTex(tex, cara, nivel)` es una vista 2D de una capa; con `D3DUSAGE_RENDERTARGET` sirve de render target.
  - **Para la OLA 9 (reflejos):**
    1. `CreateCubeTexture(e, niveles, D3DUSAGE_RENDERTARGET, fmt, D3DPOOL_DEFAULT)`.
    2. Por cada cara, `GetCubeMapSurface(f, 0)` → `SetRenderTarget(0, surf)`.
    3. Muestrear el cubo.

    `LockRect` de cubo gestionado ya devuelve el contenido actual.

## 5. Cielo, niebla y postproceso frente a las referencias

- **Cielo.** El único material de cielo del mapa (`wc/sky_night`) son 6 caras de una caja a ±130.000 unidades que sella el BSP. Desde dentro no se ve: Five es todo interior.
  - Tampoco se ve cielo en ningún fotograma de referencia del vídeo (`t5_referencia_video_sin_cielo_visible.jpg`).
  - Por eso `H4_SKY=1` no cambiaba las cámaras.
  - `H15F_SKYLOG=1` lista estas superficies. No se cambia nada.
- **Niebla.**
  - CS10 → `R_SetFogFromServer` → `R_SetFrameFog` original (H7C, desde la 7c).
  - Comprobé que el orden de campos coincide con `CG_ParseFog`/`R_SetFogFromServer` (`maxDensity = 100·density`, `color[3] = colorScale`, `sunFogColor[3] = maxOpacity`).
  - Actúa solo a distancia, por el inicio a 433 u: se ve el tinte verdoso a través de la cristalera (`t5_niebla_diferencia_x20_sala_conferencias.png`). En los primeros planos del laboratorio no hay diferencia (`t5_niebla_lab_*`).
  - El aspecto brumoso y brillante del laboratorio en la referencia (ronda 16, con corriente) viene de FX y luces dinámicas o sombras. Eso es de la OLA 9 y no se toca.
- **Bloom, película y curva S.** Vienen del vision set (`vision/zombie_pentagon.vision` + cambios por planta), ya portados en las olas 7g/7e.
- **DOF y viñeta.** El vision de Five no trae `r_dof*`, viñeta ni `r_sky*`. En el original el DOF solo sale al apuntar o por script, y la viñeta solo en `low_health`/`laststand`. No es una diferencia del render base.

## Rendimiento

| Prueba | Antes (`p3_antes`) | Después |
|---|---|---|
| Cámaras GFX, suma de 4, 5 tandas alternadas con REP 60/120, Mac cargado (load 6-8) | ~59,5 ms | ~58,3 ms |
| Draws | — | +1-3 % (DynEnts) |
| selftest de 3 min | — | sin cambio de memoria |

La diferencia en las cámaras está dentro del ruido: no empeora más de un 5 %.
