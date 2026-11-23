# Cómo jugar en el Mac (OLA P1)

Port nativo (Vulkan sobre MoltenVK) en una ventana Cocoa, con teclado y ratón, sonido real y la configuración por defecto del
selftest (topes de memoria incluidos). Sin modo dios y sin piloto automático: se juega hasta cerrar la ventana.

## Arranque

```
native/h0/harness2/jugar_mac.sh                 # menú principal en la ventana (OLA U1)
native/h0/harness2/jugar_mac.sh zombie_theater  # directo a un mapa
native/h0/harness2/jugar_mac.sh terminal        # el menú por terminal de antes
BUILD=1 native/h0/harness2/jugar_mac.sh         # compila antes el binario de ventana (out_vk_p1_h5/p3)
```

### Menú principal (OLA U1, `h21_menu.cpp`)

Dos pantallas como el front-end de zombies de vel.gg, con fondos, marco, imágenes y fuentes leídos en ejecución de los `.iwd`
del juego del usuario:

- **GAME SETUP**: YOUR NAME (hasta 16 letras, números, espacios o `. _ ' ! -`; clic o Intro para escribir, Intro/Esc para
  terminar), MODE (SINGLE PLAYER = solo; MULTIPLAYER = co-op local: eres anfitrión de la sala de la OLA C1; unirse a otra
  partida desde aquí aún no), GRAPHICS (HIGH/LOW = perfiles Alto/Bajo del menú de ajustes; se escriben en `players/config.cfg`
  al empezar) y el botón rojo CHOOSE MAP.
- **MISSION SELECT**: los 10 mapas con su imagen de carga original (`loadscreen_zombie_*`), nombre y descripción; BACK;
  HELL MODE se ve pero está «NOT AVAILABLE» (es un mod de vel.gg, no está en los datos del juego). Un mapa sin datos
  instalados sale en gris.

Ratón: pasar por encima elige, clic activa (en la lista, clic = empezar). Teclado: flechas, Tab, Intro, Esc (volver).
Táctil (Fold): el primer toque en un mapa lo elige y muestra su imagen; el segundo empieza. Al empezar, el proceso se relanza
con el mapa (`H5_MAP`, y `players/bo1_map.txt`); lo elegido se recuerda en `players/bo1_menu.txt`.

La primera vez hay que compilar (`BUILD=1`, o a mano:
`OSUF=p1 OPT=-O2 BACKEND=vk WIN=1 H5G=1 H5FX=1 ./build.sh` en `native/h0/harness2`). `WIN=1` es lo que añade la ventana;
el binario del selftest (sin `WIN`) sigue siendo fuera de pantalla.

Necesita MoltenVK de Homebrew (lo localiza `vk/run_vk.sh`). Ascension y Moon están en imágenes sparsebundle
(`bo1maps_m9`, `bo1maps_m10`): si no están montadas, el script las busca en `<disco>/bo1vk/` de cada volumen montado (o en
`BO1_IMAGENES=carpeta`) y las monta con `hdiutil attach -nobrowse`.

| Nº | Mapa | Zona |
|---|---|---|
| 1 | Five | zombie_pentagon (datos en native/gamedata) |
| 2 | Kino der Toten | zombie_theater |
| 3 | Nacht der Untoten | zombie_cod5_prototype |
| 4 | Verrückt | zombie_cod5_asylum |
| 5 | Der Riese | zombie_cod5_factory |
| 6 | Shi No Numa | zombie_cod5_sumpf |
| 7 | Shangri-La | zombie_temple |
| 8 | Call of the Dead | zombie_coast |
| 9 | Ascension | zombie_cosmodrome (sparsebundle bo1maps_m9) |
| 10 | Moon | zombie_moon (sparsebundle bo1maps_m10) |

Los mapas 2-10 viven en `native/gamedata_maps/<zona>`.

## Teclas (las del PC original)

| Acción | Tecla |
|---|---|
| Moverse | W A S D |
| Mirar | ratón (capturado y oculto mientras se juega) |
| Disparar | clic izquierdo |
| Apuntar | clic derecho (mantener) |
| Recargar | R |
| Usar / comprar / reparar barricada | F (mantener) |
| Cuchillo | V o E |
| Saltar / levantarse | Espacio |
| Agacharse | C (mantener = tumbarse) |
| Tumbarse | Ctrl o Z |
| Correr | Mayúsculas |
| Granada | G |
| Táctica (mono, etc.) | Q |
| Cambiar de arma | rueda del ratón, 1, 2 o 3 |
| Marcador | Tab (mantener) |
| Menú de pausa | Esc (libera el ratón; el menú original se maneja con el ratón) |
| Salir | cerrar la ventana, Cmd+Q o "Quit" en el menú de pausa |

## Opciones

- `SENS=0.11` sensibilidad del ratón en grados por punto (0,11 = sensitivity 5 del original). `INVERT=1` invierte la vista vertical.
- `AUDIO=0` sin sonido. `P4_W=1920 P4_H=1080` tamaño de la ventana (por defecto 1280x720; la resolución interna sale de los ajustes).
- `OSUF=x` usa otro binario `out_vk_x_h5/p3`. El log queda en `native/h0/harness2/jugar_out/juego.log` (o `LOG=fichero`).
- Cualquier `VAR=valor` al final se pasa al juego.

## Cómo funciona

`h10_macin.mm` (ya recibía ratón y teclado para el menú de ajustes) guarda, con `H10_MANUAL=1`, el estado bruto de teclas y
ratón y se instala como proveedor de entrada del bucle (`g_h5pInputProvider`, `h5_input.h`): la misma ruta que usan los toques
de la app Android, que no cambia. Con el menú abierto (o la ventana sin foco) el proveedor devuelve entrada vacía y suelta el ratón.

"Restart level" (con su confirmación original) relanza el proceso con el mismo mapa; "Maps" cambia de mapa relanzando
(h18_maps.cpp) y "Quit" sale. Al morir sale GAME OVER: Esc → Restart level para otra partida.

Pruebas automáticas sin robar el foco a quien use el Mac: `jugar_mac.sh <zona> H10_MANUAL=2 P4_NOACTIVATE=1` (la ventana va
detrás y acepta eventos enviados al proceso con `CGEventPostToPid`; capturas con `screencapture -l <id de ventana>`).

## Verificación (2026-11-18, binario out_vk_p1_h5)

- Five: ventana 1280x720 con imagen y HUD; W 2,5 s mueve al jugador (-498,2583) → (-553,2404); 1000 puntos de ratón a la
  derecha giran la vista exactamente 110° (yaw -163,9 → 86,1); ratón arriba mira al techo; clic dispara (8 → 7 balas);
  R recarga (7/24 → 8/23); Esc abre el pausedmenu original; Cmd+Q cierra con código 0; Restart level relanza y vuelve a jugar.
- Moon: arranca en No Man's Land, se mueve y gira; RSS 784 MB. Sin modo dios, en No Man's Land se muere a los ~20 s si no
  se hace nada (GAME OVER), como en el original.

## Límites conocidos

- Al lanzarlo, la ventana se pone delante y toma el teclado (es lo normal para jugar); no lanzarlo mientras otro usa el Mac.
- `P4_NOACTIVATE` vive en `vk/tests/t_window_win.mm`, que no está en ningún git (vk no es repo).
- Cambiar de arma solo va a la siguiente (1/2/3 no eligen una ranura concreta todavía).
- Sin barra de menús ni pantalla completa; la ventana se puede redimensionar pero la imagen se escala.
- Sin guardado de partida (como el original). Co-op local: ver docs/decisions/2026-11-17-coop-red.md.
- Los límites de cada mapa (script_model del servidor sin dibujar, etc.) son los del ADR.
