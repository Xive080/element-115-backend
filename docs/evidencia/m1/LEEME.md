# OLA M1: Kino der Toten (zombie_theater) en el Mac

Capturas del port nativo (harness2, `out_vk_m1_h5/p3`, Vulkan/MoltenVK, 1280x720), tomadas el 2026-11-18 en el Mac (sin Fold).
Las partidas automáticas usan `H5_TIMED` (teletransporte, USE, disparo) y el devgui original del GSC (`H5_DEV=1`, `zombie_devgui money|dog_round`).

| Archivo | Qué demuestra |
|---|---|
| 01_kino_vestibulo_inicio.jpg | vestíbulo al empezar (encuadre de la referencia 01), ronda 1 |
| 02_palanca_energia_aviso.jpg | palanca de energía con el aviso «Hold USE to Turn On the Power» |
| 03_energia_encendida.jpg | tras usarla: chispas, ZPO del servidor |
| 04_vestibulo_con_energia.jpg | vestíbulo con la energía encendida (cambio a lámparas encendidas) |
| 05_juggernog_aviso.jpg | máquina Juggernog, 2500 |
| 06_quick_revive_aviso.jpg | Quick Revive, 500 (icono de Juggernog ya en el HUD) |
| 07_pap_recoger_arma.jpg | Pack-a-Punch: «take your upgraded weapon» |
| 08_pap_mustang_sally.jpg | arma mejorada m1911_upgraded_zm «Mustang & Sally» |
| 09_trampa_activa.jpg | trampa eléctrica del vestíbulo comprada (1000): «The trap is active.» |
| 10_teletransporte_enlace_pad.jpg | núcleo: «initiate link to pad» |
| 11_teletransporte_usar.jpg | núcleo enlazado: «use teleporter» |
| 12_teletransporte_black_box.jpg | fundido black_box durante el viaje |
| 13_sala_proyeccion.jpg | llegada a la sala de proyección |
| 14_ronda_perros_niebla_inicio.jpg | dog_start: empieza la transición de niebla (7 s) |
| 15_ronda_perros_niebla.jpg | niebla de ronda de perros ya aplicada |
| 16_selftest_kino.jpg | captura del selftest de Kino (PASA) |
| 17_selftest_five.jpg | captura del selftest de Five (PASA, sin regresión) |

## Notas

- La comparación con las referencias de vídeo se hizo fuera del repo; aquí no se guardan fotogramas ajenos. El encuadre del vestíbulo coincide con la referencia 01. Faltan los estandartes del vestíbulo porque el material `wc/decal_flag_nazi_theater` no está en los datos del usuario.
- No se ha usado el brillo ni la saturación como criterio: el juego original es oscuro y la exposición depende de la visión y de la niebla.
- El anillo del teletransportador muestra un punteado azul raro (10, 11). Está pendiente de investigar.
- Hay capturas a contraluz o con la cámara pegada a la pared porque el guion teletransporta a coordenadas fijas. Lo que demuestran son los avisos del HUD y los eventos de los logs.
