# Evidencia OLA S1: script_model del servidor en el render (2026-11-18)

Código común: `native/h0/harness2/h20_svmodels.cpp` (enganchado en `h5_game.cpp`). Binario `out_vk_s1_h5/p3`.

## Capturas

| Fichero | Qué muestra | Cómo se hizo |
|---|---|---|
| `five_recorrido_modelos.jpg` | Five: Pack-a-Punch, Quick Revive, Juggernog, Double Tap, caja y tapa, palanca de corriente, maneta de trampa, puertas del ascensor | `H20_TOUR=1500 H20_TOUR_MATCH=...`, jugador quieto |
| `kino_recorrido_modelos.jpg` | Kino: escombros de la caja, PaP, Speed Cola, Juggernog, Quick Revive, caja del escenario y tapa, Double Tap | `H20_TOUR=3000 H20_TOUR_N=8` |
| `derriese_recorrido_modelos.jpg` | Der Riese: PaP, Speed Cola, Juggernog, Quick Revive, caja y tapa, Double Tap, maneta del zapper | igual |
| `moon_recorrido_modelos.jpg` | Moon: Mule Kick, Speed Cola, PaP, Juggernog, Quick Revive, Stamin-Up, caja, Double Tap | igual |
| `verruckt_recorrido_modelos.jpg` | Verrückt: las máquinas existen pero las salas están a oscuras sin corriente (como en el original) | igual |
| `five_caja_usetn.jpg` | Five: compra de la caja con `usetn treasure_chest_use` (se cobran 950) y modelo del arma final | `H5_TIMED` + `H5_DEV=1` |

Recorrido: `H20_TOUR=ms` lleva al jugador delante de cada modelo de servidor distinto, de mayor a menor radio, y pide una captura. Filtros opcionales: `H20_TOUR_N`, `H20_TOUR_DT`, `H20_TOUR_MATCH=a,b`. Diagnóstico: `H20_LOG=1` (estadísticas y LOD), `H20_LOG=2` (estado de cada script mover), `H20_TRACE=ms` (trazas de bala), `H20_SVMODELS=0` (apaga S1).

## Selftest 180 s (`selftest_<zona>.txt`)

| Mapa | Resultado | Reloj | ms/frame | Pico RSS | Antes |
|---|---|---|---|---|---|
| Five | PASA, 0 errores nuevos | 111 s | 10,3 | 715 MB | 10,1 / 707 |
| Kino | PASA | 100 s | 9,3 | 737 MB | 9,7 / 744 |
| Der Riese | PASA | 95 s | 8,8 | 709 MB | 8,7 / 704 |
| Verrückt | PASA | 81 s | 7,5 | 666 MB | 11,7 / 650 |
| Moon (H5_PLAY_SHOT=45) | PASA | 117 s | 10,8 | 734 MB | 9,8 / 756 |

ms/frame = reloj / 10800 frames. Las diferencias están dentro del ruido de la máquina (había otras compilaciones en marcha).

## Notas

- El arma que gira dentro de la caja no es un modelo del servidor: el GSC pone `setclientflag(_ZOMBIE_SCRIPTMOVER_FLAG_BOX_RANDOM)` y la anima el CSC. Solo el arma final es un `script_model` (sí se dibuja).
- Colisión de bala: ya iba en el servidor (`DObjGeomTraceline` con los collSurfs del XModel). Los modelos sin collSurfs (maneta del zapper, cartel de espera, tag_origin) no reciben impactos, igual que en el original.
- El PaP de Five se ve muy claro en una sala oscura: pendiente de comparar con el original.
