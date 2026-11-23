# OLA U2: menú original en el APK y controles táctiles en partida (2026-11-23)

Ramas `wip/menu-apk` de harness2 (commits `0c907bd`, `f88c81f`) y de nativeapp (`4a35125`, `3b3db5a`). Commits locales, sin push y sin tocar `main`. Se trabajó en árboles de trabajo (worktrees) dentro del scratchpad.

## Qué hace ahora la app

1. **Arranca en el menú original** (h21: GAME SETUP y MISSION SELECT). Solo entra directa a un mapa si el arranque anterior dejó `players/bo1_launch.txt`. Ese marcador es de un solo uso y lo escriben el menú al elegir mapa, «reiniciar nivel», aplicar resolución o girar. `debug.bo1.map=<zona>` y `debug.bo1.h21=0` fuerzan el comportamiento anterior.
2. **Selector de los 10 mapas** con las imágenes del juego (`iw_04/05/25`) y las descripciones de las zonas: 10 de 10.
   - Kino, Five y Ascension las sacan de `MENU_ZOMBIE_*_DESC`.
   - Los cuatro de WaW, de `WAW_MENU_ZOMBIE_*_DESC`, en el `en_patch.ff` más grande de las carpetas de mapas.
   - Coast, Shangri-La y Moon, del `en_patch` base.
   Con filas táctiles demasiado bajas (Fold plegado), MISSION SELECT pasa a dos columnas. Botón rojo START. La imagen del mapa también se puede tocar. Si el mapa no está instalado, START sale gris.
3. **Entrada táctil completa:**
   - toques y arrastre (el foco sigue al dedo);
   - Atrás del sistema: en MISSION SELECT vuelve a GAME SETUP; en GAME SETUP sale de la app;
   - teclado en pantalla solo mientras se edita el nombre (`adjustNothing`: sin reinicio por cambio de tamaño);
   - mando: cruceta, stick, A, B y START.
4. **Al elegir mapa** se escribe el marcador y la app se relanza (el motor no es reentrante). Entra con el vídeo h22 y el `tex.pkg`/pak de `<ext>/maps/<zona>`.
5. **Salir de la partida** vuelve al menú: Quit de la pausa, y MENÚ en el fin de partida.
6. **Rutas:** todas se calculan en ejecución (`externalDataPath`, `P3_GAMEDATA`). El APK no lleva ningún dato del juego (solo `libmain.so`, el manifest y los avisos de licencia).
7. **Cooperativo local:** aparece como hueco, «NOT AVAILABLE».
8. **Versión** 0.2.0 (versionCode 2) en el manifest. El serial del Fold está actualizado en los scripts (`<serie-adb>`).

## Controles táctiles en partida (h23_touch.cpp, según `docs/DISENO_TACTIL.md`)

Solo rellenan `H5PlayerInput`, los mismos botones que el mando y el teclado. No cambian física, daño ni red. Los usa la app en horizontal y sin capa DS; el interior en vertical sigue con la capa DS de antes.

- **Stick flotante** en la mitad izquierda. A tope hacia delante se esprinta (lo hace la capa de H4).
- **Mirar:** arrastrando por la zona libre de la derecha, y también con el dedo del disparo.
- **Disparo:** se mantiene para fuego continuo.
- **Mira (ADS): interruptor.** Un toque la activa y otro la quita. También se quita al cambiar de arma y al morir.
- **Cuchillo, salto y postura.** Postura: un toque agacha y mantener tumba. El icono `stance_*` es el original.
- **Recuadro de arma** arriba a la derecha, con el icono del arma (`hudIcon`), el cargador y la reserva. Tocarlo recarga; deslizarlo cambia de arma.
- **Granadas:** botón letal y botón táctico (mono), cada uno con el icono de su arma y las que quedan. Mantener cocina la granada y soltar la lanza. Solo aparecen si el jugador lleva esa granada.
- **USAR:** solo aparece cuando el servidor da una pista de uso (`ps.cursorHint`), es decir, cerca de puertas, ventanas, caja, perks o trampas.
- **Pausa y puntos** arriba a la izquierda. Mantener pulsados los puntos abre el marcador.
- **Ronda:** el número en rojo abajo a la izquierda lo pinta el HUD original (hudelem del GSC).
- **HUD original:** los puntos (menú `competitivemodescores`) y la munición (`ammoCounterHide`) se esconden porque ya van en los controles, como en la APK. `H23_HIDEHUD=0` los deja; ver la captura 15.
- **Distribución plegado** (exterior, lado corto menor de 1500 px): como las capturas de la APK. Postura a la izquierda, cuchillo abajo en el centro, mira circular de disparo abajo a la derecha, granada con número a la derecha.
- **Distribución desplegado:** los mismos botones en las esquinas y el centro libre para mirar.

### Customize HUD (Options > Controls)

La pestaña CONTROLS de las opciones originales ya no se quita: ahora ejecuta `h23_customize`.

- Cada icono se arrastra a donde se quiera.
- Tamaño: SIZE − / + sobre el icono seleccionado, o pellizco con dos dedos.
- RESET vuelve a la distribución por defecto.
- AUTO-AIM: ON/OFF.
- DONE (o Atrás) guarda y vuelve a la pausa.

Las distribuciones de plegado y desplegado se guardan por separado en `<datos>/players/bo1_touch.cfg`, con la ruta calculada en ejecución. Nada va en git.

**Auto-Aim** viene apagado. Al activar la mira, si hay un zombi visible a menos de 8° y 1200 u, la vista gira hacia su pecho en 0,12 s. Es el mismo giro que haría un dedo: no toca balas, daño ni física.

## Pruebas en el Mac (sin ventana, tamaños del Fold)

**Menú.** Con `h21_menu_test.sh` en los perfiles plegado, abierto, vertical y mac, todos los pasos pasaron:
- toques y arrastre;
- hueco co-op y aviso de Hell;
- Atrás;
- un segundo toque lanza «EMPIEZA zombie_moon».

**Controles en partida.** Con `h23_touch_test.sh` en plegado (2092x1080 a 420 dpi) y abierto (2208x1840 a 360 dpi), en Five:
- stick y mirar;
- fuego mantenido (gasta una bala de la M1911);
- mira on/off;
- recargar con un toque (tras el disparo, 8/24 → 8/23: el cargador se rellena de la reserva);
- cambiar de arma deslizando;
- postura, salto, cuchillo y pausa;
- Customize HUD: mover el disparo, SIZE +, AUTO-AIM, RESET y DONE, que guarda `bo1_touch.cfg` y vuelve a la pausa;
- recarga de la configuración al arrancar («22 posiciones, auto-aim si»);
- la granada aparece al darla el GSC (x2).

**Auto-Aim** está probado solo sin objetivo («sin objetivo en el cono»): en los 40 s de Five no llegó ningún zombi delante de la cámara.

| Captura | Qué muestra |
|---|---|
| 01-04 | Menú, Fold plegado: setup, co-op como hueco, MISSION SELECT en dos columnas, arrastre hasta Moon |
| 05 / 06 | MISSION SELECT, Fold abierto en horizontal / en vertical |
| 07 | Aviso de Hell Mode |
| 10 | Primera versión: puntos y munición del HUD original duplicados bajo el disparo (ya arreglado) |
| 11 / 12 | Partida plegado: controles; mira activa |
| 13 | Customize HUD (disparo movido al centro y agrandado; barra de tamaño, auto-aim, reset, listo) |
| 14 | Partida desplegado (botones en las esquinas) |
| 15 | `H23_HIDEHUD=0`: el HUD original sin esconder, para comparar |

## APK

`OSUF=f3fold native/nativeapp/build.sh` con JDK 21 y NDK 28.2. Instalado con `adb install -r` en el Fold, **sin lanzarlo**. Quedó versionCode 2 / versionName 0.2.0; los datos de `files/game` y `files/maps` siguen en su sitio.

| Fichero | Tamaño | SHA-256 |
|---|---|---|
| bo1native.apk (instalado) | 5 452 279 B | `820a7b4b89debdbc55d13bf2b17be5ef8d4d600424d892e2b87037f95ce011e9` |
| lib/arm64-v8a/libmain.so | 13 333 400 B | `f0fe0814668cc1f3b7c2f0f723b85dd568fc8f30e80f8bd3d7867e7c6c086820` |

El APK se firmó con el `debug.keystore` de `native/nativeapp`, el mismo del APK instalado. El del árbol de trabajo generaba una clave nueva y Android rechazaba la actualización; desinstalar habría borrado los datos.

## Sin probar en el móvil (lo prueba el usuario)

- El menú en el Fold real:
  - los toques con los insets reales;
  - el teclado en pantalla al editar el nombre;
  - Atrás;
  - el relanzamiento tras START y la entrada con el vídeo.
- Volver al menú desde la pausa y desde el fin de partida.
- Los controles h23 con dedos reales: varios dedos a la vez, la sensibilidad de mirar (50° por pulgada), los tamaños, el pellizco en Customize HUD y Atrás como LISTO.
- Auto-Aim con un zombi delante.
- **En el Fold solo hay instalados Moon y Kino.** Los otros 8 mapas salen con START en gris.
- El desplegado en vertical sigue con la capa DS antigua: h23 solo actúa en horizontal.
