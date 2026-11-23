# OLA U2b: teclado del nombre y «Loading shaders» en el menú (2026-11-23)

Arreglos de los dos fallos que el usuario encontró al probar el APK 0.2.0 en el Fold. Hay una rama `wip/ui-fix` en cada repo, con commits locales, sin push y sin tocar `main`:

- harness2: `071eb7e`
- nativeapp: `2ceb81f`

Se trabajó en árboles de trabajo dentro del scratchpad (`u2b/native/...`), igual que en la OLA U2.

## 1. El teclado en pantalla no salía al editar el nombre

**Causa (medida en el Fold).** El logcat del 0.2.0 (`log_fold_0.2.0_antes.txt`) muestra que la app sí pedía el teclado (`teclado en pantalla: si`), pero Android 17 lo rechazaba:

```
ImeTracker: onFailed at PHASE_CLIENT_VIEW_SERVED
InputMethodManager: Ignoring showSoftInput() as view=...NativeActivity$NativeContentView... is not served.
```

Android solo abre el teclado para una vista que sea un editor de texto y tenga el foco. La vista de NativeActivity no lo es. Por eso `ANativeActivity_showSoftInput` no funciona, y por el mismo motivo tampoco serviría llamar a `showSoftInput` por JNI sobre la DecorView.

**Arreglo.** Una sola clase Java, `java/app/bo1native/Ime.java`. La actividad sigue siendo `android.app.NativeActivity`.

- **Al empezar la edición** (`H21_EditingName()` pasa a verdadero):
  - pone un `EditText` de 1×1 px, transparente;
  - le da el foco y le pide el teclado, todo en el hilo de la interfaz;
  - el campo empieza con el nombre actual seleccionado, así que lo primero que se escribe lo sustituye, como hacía el menú.
- **Ajustes del campo:**
  - sin sugerencias (`VISIBLE_PASSWORD | NO_SUGGESTIONS`);
  - sin la vista de extracción a pantalla completa en horizontal (`IME_FLAG_NO_EXTRACT_UI | NO_FULLSCREEN`);
  - tope de 16 caracteres.
- **Lado nativo** (`src/ime_android.cpp`, por JNI con el ClassLoader de la actividad): en cada frame del menú copia el texto del campo a `H21_SetName`, que es nuevo en `h21_menu.cpp`. Ese setter filtra los caracteres con el mismo criterio que al teclear.
- **Terminar la edición.** «Listo» del teclado, Intro, Atrás y cerrar el teclado terminan como Intro. Si el usuario cierra el teclado, se detecta con `WindowInsets.isVisible(ime())` (API 30+). Tocar fuera del campo también termina. Al terminar se cierra el teclado, se quita el campo y se vuelve al modo inmersivo.
- **Teclas.** Mientras se edita, las letras y el borrar de un teclado físico o del IME se dejan pasar al campo (`return 0`), para que no se cuenten dos veces. Gboard manda el borrar como tecla DEL.
- **Respaldo.** Si la clase no estuviera en el APK, se usa la ruta antigua (`ANativeActivity_showSoftInput`).
- **Build.** `build.sh` compila la clase con `javac` (bytecode Java 8, contra `android.jar`) y `d8` (min-api 26) y mete `classes.dex` en el APK. El manifiesto pasa a `hasCode="true"`.

**Prueba en el emulador** (`v9test`, Android 17 / API 37 con Gboard), con el APK de prueba `tests/ime_test`. Usa la misma clase Java, el mismo `ime_android.cpp` y la misma actividad y modo de teclado que la app:

- Al tocar se abre el teclado: `showSoftInput aceptado`, `ImeTracker onShown`.
- Escribir con las teclas del Gboard (x i m o, borrar, 6) da `'xim6'`.
- «Listo» termina y el teclado se cierra (`mInputShown=false`).
- `adb shell input text` también funciona.
- Atrás lo cierra el propio teclado y se detecta («cerrado por el usuario»).
- Con los tamaños del Fold en horizontal (`wm size`), a 2092×1080 / 420 dpi y a 2208×1840 / 360 dpi:
  - el teclado se abre;
  - no sale la vista a pantalla completa;
  - el texto llega.

  Capturas 01 y 02, log en `log_emulador_teclado.txt`. En plegado el teclado tapa la mitad de abajo; el campo del nombre (arriba a la izquierda en GAME SETUP, captura 04) queda a la vista.

## 2. «Loading shaders» al abrir la app

**Causa (medida en el Fold).**

- **La barra se pintaba en el menú.** `H6_PrewarmPipelines` corría justo después de crear el backend, en cualquier proceso, incluido el del menú. En el Fold eran 432 pipelines en **4,77 s**, con barra, antes de que apareciera el menú: 7,4 s desde `android_main` hasta «menu listo».
- **El precompilado tardaba aunque la caché estuviera caliente.** En `files/v9cache`, la `VkPipelineCache` era del **17-11**. La caché solo se guarda en `g9::Shutdown`, y la app sale siempre con `_exit` (al relanzar con el mapa elegido y al salir). Así que los pipelines nuevos nunca llegaban a guardarse y el driver los recompilaba en cada arranque.

**Arreglo** (`h6_loading.cpp`, `main2.cpp`, `h18_maps.cpp`, `android_main.cpp`):

- **Menú** (`H21_MENU=1`): no se precompila nada. El menú crea al vuelo sus pocos pipelines y arranca enseguida. La barra ya no sale nunca en el menú.
- **Partida**: `main2` arranca primero el vídeo de carga (h22) y luego precompila *debajo* de él.
  - Entre pipeline y pipeline se bombea el vídeo (`g_h0LoadPump`, el mismo mecanismo de las lecturas de zona).
  - No se pinta ninguna barra encima. El original tampoco la tenía: solo la cinemática.
  - La barra solo queda si no hay vídeo (falta el `.webm`, no hay ventana o `H18_NOVIDEO`), y siempre al iniciar una partida.
- **Caché persistente** (`H6_SavePipelines`): escribe `VkPipelineCache` + `pipelines.keys` si hay pipelines nuevos (`g9::Stats::n_pipeline`). Se llama:
  - al acabar de precompilar;
  - al acabar la carga del mapa;
  - en la app, al pausar, al relanzar y al salir.

  Así, a partir del segundo arranque el precompilado sale de la caché.

**Medidas en el Mac** (M1, plegado 2092×1080, sin ventana, `../vk/run_vk.sh`). Segundos desde el arranque del proceso hasta «menu listo». Fichero: `medidas_mac_menu.txt`.

| Caché | Antes (0.2.0) | Después |
|---|---|---|
| Caliente (263 pipelines) | 0,71 / 0,72 s (precompilado de 65-72 ms) | 0,61 / 0,72 s |
| `pipelines.keys` sin `VkPipelineCache`, como en el Fold | **1,57 / 1,59 s, con barra** | **1,21 / 0,69 s, sin barra** |

En el Fold, lo que se quita del camino al menú son los 4,77 s medidos del precompilado. Falta medirlo allí: no se ha lanzado la app.

**Partida con vídeo** (`LAUNCH=1 H22_FORCE=1`):

- **Five, caché fría:** 263 pipelines en 460 ms bajo el vídeo, con `pantalla no (bajo el video de carga)`. Caché guardada en 6 ms. Ningún hueco de más de 100 ms durante el precompilado. El único hueco, de 417 ms, es de la carga de zonas, como antes.
- **Five, caché caliente:** 213 en 55 ms.
- **Kino:** 263 en 469 ms bajo el vídeo. Captura 03 a los 5 s. Log en `log_mac_kino_video_y_precompilado.txt`.
- La caché queda escrita en `v9/pipeline_cache_*.bin` justo después del precompilado.

## Pruebas que siguen pasando (Mac)

- `h21_menu_test.sh` con el piloto completo de la U2 (toques, nombre, co-op, Atrás, MISSION SELECT, arrastre y Hell) en plegado, abierto, vertical y mac. Con `COOP=0`, como el APK, lanza `EMPIEZA zombie_moon ... nombre 'Jugador1'` en plegado y abierto.
- `h23_touch_test.sh` en plegado (dos pasadas: sin `bo1_touch.cfg` y con él, «22 posiciones») y en abierto. Se probaron stick, mira, pausa, Customize HUD (AUTO-AIM, RESET y guardado) y el estado final. Las diferencias con los logs de la U2 vienen solo del config de partida.

## APK

`OSUF=f3fold native/nativeapp/build.sh` (JDK 21, NDK 28.2, firmado con el `debug.keystore` de `native/nativeapp`, el mismo certificado que el instalado: `76c42a50…4bd450c`).

Instalado con `adb install -r` en el Fold, **sin lanzarlo**. El APK quedó en versionCode 3 / versionName 0.2.1, y `files/game` y `files/maps` siguen en su sitio.

| Fichero | Tamaño | SHA-256 |
|---|---|---|
| bo1native.apk (instalado) | 5 460 552 B | `b6e450c7269373537cbaaebecdac7f4e21fb1d69eb45aa6612eb143465a41281` |
| lib/arm64-v8a/libmain.so | 13 345 072 B | `1e8b98b4af08a63d3cfcb901f06f42663c94b60881eaa74e3928d725d49930d1` |
| classes.dex | 7 648 B | (solo `app.bo1native.Ime` y sus clases anónimas) |

Aviso: el árbol de trabajo nuevo genera su propio `debug.keystore` (está en `.gitignore`). Hay que copiar el de `native/nativeapp` antes de firmar; si no, Android rechaza la actualización.

## Sin probar (lo prueba el usuario en el Fold)

- **El teclado con el menú real en el Fold:** plegado y desplegado, el Gboard real, Atrás y el gesto de ocultar. Se probó en el emulador con API 37 y un APK de prueba, no con la app entera.
- **Tiempo hasta el menú en el Fold.** Se espera que baje unos 4,8 s; no se ha medido.
- **El primer arranque de partida tras instalar.** Precompilará los 432 pipelines bajo el vídeo, porque la caché del Fold es vieja. Hay que ver si el vídeo da tirones mientras el driver compila; en el Mac no los hay.
- **Los arranques siguientes.** Que salgan de la caché guardada (`[H6] cache de pipelines guardada` en el logcat).
- **El aviso «Viewing full screen» de Android.** En el emulador salió al volver al modo inmersivo tras cerrar el teclado. En la app ya es inmersiva desde el arranque, así que no debería volver a salir.
