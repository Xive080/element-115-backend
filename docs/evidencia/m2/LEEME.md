# OLA M2: cliente de cada mapa en su propio fichero (refactor sin cambios de comportamiento)

Pruebas solo en el Mac, el 2026-11-18. No se tocó el Fold ni adb. Se compararon dos binarios con la misma carga del Mac:
- `out_vk_m1_h5/p3`: línea base, commit M1 6d05c42;
- `out_vk_m2_h5/p3`: harness2 5bf2e8a.

| Archivo | Qué demuestra |
|---|---|
| 01_kino_m1_t5700.jpg | Kino a los 5,7 s con el binario M1 |
| 02_kino_m2_t5700.jpg | lo mismo con M2: el PNG original es **idéntico byte a byte** al de M1 |
| 03_five_m1_t60200.jpg | Five a los 60 s con M1 |
| 04_five_m2_t60200.jpg | Five a los 60 s con M2: la partida ya diverge por el azar del juego (otra sala); la luz, los relojes y el HUD se ven bien |
| 05_kino_m2_t120200.jpg | Kino con M2 en la ronda 2 |

## selftest_mac.sh (180 s de juego, OSUF propio, KEEPLOG=1)

| | binario | resultado | reloj | ms/frame (reloj/10 800) | ronda | pico RSS | footprint/anon |
|---|---|---|---|---|---|---|---|
| Kino | M1 | PASA, 0 errores nuevos | 96 s | 8,9 | 2 | 744 MB | 1703 MB |
| Kino | M2 | PASA, 0 errores nuevos | 88 s | 8,1 | 3 | 747 MB | 1705 MB |
| Five | M1 | PASA, 0 errores nuevos | 104 s | 9,6 | 3 | 704 MB | 1674 MB |
| Five | M2 | PASA, 0 errores nuevos | 102 s | 9,4 | 3 | 704 MB | 1676 MB |

La ronda y los puntos cambian de una pasada a otra también con el mismo binario: M1 ya daba ronda 2–3 en Kino.

## Eventos de cliente

Se compararon las líneas `[H19]`, `[H9V]`, `[H15F]`, `[H7E] levelNotify/cliente` y `[H6A] sistemas` de los logs:

- **Selftest:** las secuencias coinciden. Solo cambian dos cosas, las dos esperadas:
  - Kino ya no imprime «sistemas de cliente: portal del pack NO…» ni «portal pack, energía no», que eran restos del código de Five;
  - la cuenta de `musicCmd` depende de la partida.
- **Prueba dirigida (60 s):** energía real (`H7E_POWER=5000`), notificaciones inyectadas (`H7E_NOTIFY` con trampas e1/f1, sip, ps1, dog_start/stop, pack_clock_start, teleport_ae_start con `H19_AE=3`, black_box, vis1–4 en Five) y `H6A_SYSTEST=1`:
  - la misma secuencia de acciones en M1 y M2: tablero de la caja, trampas, proyector, bobina, efecto «bw», pantallas de Five;
  - solo cambian el orden de un `tl7` del servidor y la ubicación aleatoria de la caja (4 frente a 5);
  - en Kino, **los dos binarios** acaban cayéndose en el servidor GSC por la energía a los 5 s. M1 cae en FS_FOpenTextFileWrite desde XAnimAllocInfoWithParent; M2 cae en SIGSEGV dentro de DynEntSv_GetClosestEntities, desde GScr_RadiusDamage. Es un problema previo a M2 y no tiene que ver con el cliente; está en Pendiente.
