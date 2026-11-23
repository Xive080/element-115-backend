# OLA M3: Nacht der Untoten (zombie_cod5_prototype) en el Mac

Capturas del port nativo (harness2, `out_vk_m3_h5/p3`, Vulkan/MoltenVK, 1280x720), tomadas el 2026-11-18 en el Mac (sin Fold).
La partida de mecánicas usa `H5_DEV=1` (devgui original del GSC: `zombie_devgui money|dog_round`) y `H5_TIMED` (tp, USE y disparo).

| Archivo | Qué demuestra |
|---|---|
| 00_inicio_antes_sin_vision.jpg | búnker de inicio ANTES del cliente de M3: sin visión `zombie_prototype` (ramas del árbol quemadas, sin bloom/postfx) |
| 01_nacht_inicio_vision.jpg | mismo encuadre con el cliente M3: visión del servidor (CS 1550) aplicada, postfx encendido |
| 02_pared_kar98k_aviso.jpg | arma de pared: «Hold USE to buy Kar98k [Cost: 200]» |
| 03_pared_kar98k_comprada.jpg | Kar98k en mano (100500 → 100300) |
| 04_caja_cambiar_arma.jpg | caja (950): «Hold USE to trade Weapons»; se recogió `hs10_zm` |
| 05_puerta_aviso.jpg | puerta a la sala de ayuda: «Hold USE to Open Door [Cost: 1000]» (comprada) |
| 06_escombros_aviso.jpg | escombros de la escalera: «Hold USE to Clear Debris [Cost: 1000]» |
| 07_escombros_abiertos_polvo.jpg | escombros retirados, con el polvo del FX y los puntos descontados |
| 08_dog_round_devgui_sin_perros.jpg | 7 s después de `zombie_devgui dog_round`: no sale ningún perro (Nacht no tiene perros) |
| 09_selftest_nacht.jpg | captura del selftest de Nacht (PASA): planta baja con la niebla y el humo de los 112 `oneshotfx` de createfx |
| 10_selftest_five.jpg | captura del selftest de Five (PASA, sin regresión) |
| 11_selftest_kino.jpg | captura del selftest de Kino (PASA, sin regresión) |

## Notas

- **Perros: NO.** El GSC de Nacht no llama a `enable_dog_rounds` y el mapa no trae `zombie_dog_spawner`. El devgui `dog_round` sale sin hacer nada, como en el original (`level.dogs_enabled` sin definir).
- Compras de la partida: 4 (Kar98k 200, caja 950, puerta 1000, escombros 1000). 100500 − 3150 = 97350 puntos, que es lo que da el log.
- La radio KZMB se probó disparándole (`fire 300`): `clientflag 14` → «static» y canción 0 `wtf`. Con `H19_NACHT_RADIO=15000,26000` suenan `wtf` y luego `abra_macabre` tras el fundido de 1 s.
- **No se ven** la caja, su arma flotante, la radio ni la mesa del PaP de Kino. Son `script_model` del SERVIDOR, y el harness solo dibuja actores, cuerpos, el jugador, brushmodels y los `script_model` de cliente. Afecta a todos los mapas y es un hueco común, no de M3. La caja funciona igual: se ve el aviso y se recoge el arma.
- El cielo no se dibuja (se omite a propósito en world_h4). El azul oscuro del fondo es el color de borrado.
- Las capturas son oscuras porque el mapa original lo es. No se usó el brillo como criterio.

## Selftest (180 s de juego = 10800 frames, OSUF=m3, Mac)

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Nacht | PASA | 54 s | 5,0 | 585 MB |
| Five | PASA | 107 s | 9,9 | 706 MB |
| Kino | PASA | 96 s | 8,9 | 748 MB |
