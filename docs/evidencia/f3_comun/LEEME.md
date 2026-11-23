# Evidencia OLA F3 (motor común), 2026-11-23

Rama `wip/checkpoint-f1` de harness2; el código está en el commit a14d056. Binarios: `out_vk_f3a_h5` (antes de las optimizaciones de CPU) y `out_vk_f3c_h5` (árbol actual).

## 1. Emisores de sonido de cliente (_audio.csc)
Código común en `maps/h19_snd_emitters.cpp`, con los enganches en `h5_audio_cl.cpp`. Lee random, looper y line_emitter de los script_struct del mapa. `H19_SNDEMIT=0` lo apaga.
- `log_coast.txt`: 368 random, 54 looper, 14 line. Al final de la partida hay 68 bucles sonando y 2414 aleatorios sonados.
- `log_temple.txt`: Shangri-La, para comprobar que no hay regresión. 82 random, 3 looper, 41 line, con los notifies de los géiseres. Hay 42 bucles y 2833 aleatorios.
- `log_kino_despues.txt`: 35 random, 28 looper, 3 line. Hay 31 bucles y 706 aleatorios.
- `log_moon_despues.txt`: 56 looper, 12 line, con el notify power_on. Hay 39 bucles.
- Der Riese se probó antes de la pausa: 137 emisores, 106 bucles y 306 aleatorios.

## 2. Vídeo de carga
El vídeo es `<zona>_load.webm` de los datos del juego; no está en el repo ni en el APK. Se decodifica con `h22_codec.cpp` (demuxer WebM propio, libvpx y libopus) y se reproduce con `h22_video.cpp`.
- `video_kino_05s.jpg` y `video_kino_10s.jpg`: reproducción en el juego, con H22_FORCE=1 y H22_SHOT.
- `video_moon_decodificador_f300.jpg`: el decodificador suelto con el vídeo de Moon.
- Cuando no hay vídeo, no hay ventana o el proceso es el del menú (H21_MENU=1), se salta el vídeo y la partida sigue. Los selftest dan PASA.

## 3. CPU (selftest de 180 s; sample de 30 s tomado con t >= 20 s de juego)
| Mapa | H4_Frame antes | H4_Frame después | getenv | FmtName | h0_stub_log |
|---|---|---|---|---|---|
| Kino | 8,89 ms | 7,89 ms | 628 → 17 | 322 → 0 | 127 → 21 |
| Moon | 9,02 ms | 7,95 ms | 494 → 38 | 234 → 0 | 75 → 18 |

Las columnas getenv, FmtName y h0_stub_log son muestras en 30 s. SV_Frame no cambia (0,28 y 0,53 ms). Datos en `log_*_antes.txt`, `log_*_despues.txt` y `sample_resumen_*.txt`. Los `selftest_*.txt` dan PASA en los seis casos, entre 550 y 680 MB de rss.

## 4. Refactor vision/createfx/ambient
Aplazado: los agentes de mapa siguen editando `maps/h19_*.cpp`.

## 5. F3b (2026-11-23): vídeo DURANTE la carga y libvpx/opus desde fuentes
Commits: harness2 b351449 (rama `wip/checkpoint-f1`) y nativeapp 3d5d0a1.
- `f3b_kino_video_durante_carga_05s.jpg` y `f3b_kino_partida_tras_video.jpg`: Mac, Kino con H22_FORCE=1. El vídeo suena mientras carga el mapa y la partida sale bien después. Selftest PASA.
- `f3b_log_kino.txt` y `f3b_log_kino2.txt`: en Kino la carga dura 2,0-2,3 s y el vídeo sigue hasta los 30 s. Hay 879 imágenes, 6 de ellas presentadas desde el hilo presentador. Con H22_GAPLOG=1 se ven dos huecos sin imagen de unos 400 ms: antes de la primera lectura de zona y en H4_Setup.
- `f3b_log_kino_novid.txt` (H18_NOVIDEO=1): referencia sin vídeo. Las zonas cargan en 1384 ms, frente a 1700 ms con vídeo; presentar el vídeo en el hilo principal añade unos 0,3 s.
- `fold_video_durante_carga.txt`: Fold con el APK de esta ola. La carga dura 2,9 s, el vídeo 30,1 s de 30 y se ven 871 imágenes con una decodificación de 11,8 ms por imagen. El hueco mayor es de 591 ms. Las capturas salieron negras porque el móvil estaba bloqueado, así que la prueba es solo por log.
- `fold_video_primer_intento_salto_espurio.txt`: en el primer intento, un evento que no era del jugador saltó el vídeo. Ahora solo lo saltan un toque en pantalla o una tecla real; las teclas del sistema no.
