# OLA M9: Ascension (zombie_cosmodrome) en el Mac

Capturas del port nativo: harness2, binario `out_vk_m9_h5/p3`, Vulkan/MoltenVK, 1280x720. Se tomaron el 2026-11-18 en el Mac, sin Fold.

Las partidas dirigidas usan:
- `H5_DEV=1`, el devgui original: `zombie_devgui money|power_on|open_sesame|monkey_round|fire_sale`;
- `H5_TIMED` para tpl, USE y capturas;
- `SCRIPT=0`.

| Archivo | Qué demuestra |
|---|---|
| 01_intro_lander_bajando.jpg | intro: el jugador baja dentro del lander (motores encendidos con la bandera 1 a los 1,75 s, apagados a los 12,3 s); visión `zombie_cosmodrome_begin` |
| 02_intro_lander_pozo.jpg | el lander en el pozo, al final de la bajada |
| 03_quick_revive_compra.jpg | compra real de Quick Revive (−500) con la corriente. Activa `perk_bought`, que hace falta para las rondas de monos. La máquina no se ve porque es un script_model de servidor (hueco común) |
| 04_ronda_monos_vision.jpg | ronda de monos: visión `zombie_cosmodrome_monkey` y niebla `monkey` del .csc (tono rojizo) |
| 05_trampa_fuego_f1.jpg | trampa de fuego f1 (−1000) encendida: los 3 `fire_trap_cosmo` en sus script_struct, con `zmb_firetrap_start/loop` |

## Notas

- **Perros: NO**, como el original. `level.dog_spawn_func` está definido, pero nadie llama a `enable_dog_rounds`.
- **Monos espaciales: SÍ y funcionan.**
  - `monkey_round_tracker` espera dos cosas: la corriente y la primera ventaja comprada en una máquina. La ventaja dada por devgui no activa `perk_bought`, así que `monkey_round` por sí solo no hace nada.
  - Con Quick Revive comprado, `monkey_round` lleva a la ronda 4, que es de monos. El cliente recibe `MRS` y `monkey_start` (visión monkey 4 y niebla monkey 3).
  - Cada mono cae en su lander (bandera 12: whoosh y estela). Al aterrizar: `monkey_spawn`, `zmb_ape_intro_land` y MLO/MLF (visión `flare` 0,5 s).
  - Los monos atacan la máquina (`zmb_monkey_attack_machine`) y se oyen sus voces.
- **Gorila cósmico: NO**, también en el original: `_zombiemode_ai_ape.gsc` está en el ff, pero ningún script lo inicia.
- **Lander:**
  - al encender la corriente se abren las estaciones (`CW_O`, `BE_O`, `S_O`) y llegan LL/LG;
  - L_R pone las luces rojas en las 8 puertas;
  - LACF pone el punto verde en las 4 pantallas del lander;
  - 12 puertas se mueven con sus script_struct.

  No se probó el viaje en el lander comprado.
- **Pantallas de la caja:** las 8 cambian de modelo con `box_indicator`:
  - `n`: off;
  - `0`: obsdeck;
  - `f`: fsale1/2 con `mus_fire_sale`.

  No se consiguió un encuadre limpio del monitor colgado.
- **Centrífuga:** la bandera 11 enciende las luces de aviso y las chispas. El vapor sale al segundo.
- **Corriente:** exploder 5401, visiones powerUP y luego powerON, pantallas del lander `_on`, y alarmas del gantry (31 sirenas y 5 campanas).
- **createfx:** se lanzan 203 efectos. Hay 25 de exploder repartidos en 7 números, y 53 bucles de `snd_play_auto_fx`.
- **La visión `flare`** existe en el ff pero tiene 0 dvars (`[H7E] VisionSetNaked flare: 0 dvars`), así que el destello no cambia nada visible.
- **No reproducido:**
  - `Earthquake`, `PlayRumbleOnEntity` y `snd_set_snapshot`: el harness no los tiene;
  - soul_pull y las chispas de No Man's Land: `nml_spark_pull` y `nml_build_sparks` no están en los datos, y el original también falla ahí;
  - ojos de mono por script;
  - parpadeo de luces de ventajas: `perksacola` solo tiene el struct del PaP.
- **No se ven** las máquinas, la caja ni el PaP: son script_model de servidor (hueco común, sin tocar).
- **Superficie lila sin textura** junto al monitor de la caja de la centrífuga (-632 514 -414), en las capturas de prueba (no guardadas aquí): no se investigó. Queda pendiente.
- **Guion:**
  - `tpl` durante la intro del lander no mueve al jugador; hay que esperar a t > 12,3 s.
  - Varios `tpl` a 200 u de un punto dejan al jugador fuera del mapa: no comprueban el suelo.
- **Datos:**
  - `fetch --video` (slug `ascension`) fue a una imagen APFS dispersa en el disco externo, `<disco-externo> montada en `/Volumes/bo1maps_m9`. Motivo: el disco interno estaba al 100 %.
  - `native/gamedata_maps/zombie_cosmodrome` es un enlace simbólico a esa imagen. Tras reiniciar hay que montarla de nuevo con `hdiutil attach -nobrowse`.
  - `check`: COMPLETO. `pak`: 1788 sonidos, 56,3 MB, 0 corruptos.
  - Faltan `shock/zombie_death.shock` y `shock/electrocution.shock` (se usa default.shock) y `tex.pkg` (solo afecta al Fold).

## Selftest

Duración: 180 s. Binario: `out_vk_m9_h5/p3`, el mismo para los tres mapas. ms/frame = reloj / 10800.

| Mapa | Resultado | Reloj | ms/frame | Pico RSS |
|---|---|---|---|---|
| Ascension | PASA, 0 errores nuevos | 126 s | 11,7 | 773 MB |
| Five | PASA | 101 s | 9,4 | 703 MB |
| Kino | PASA | 93 s | 8,6 | 745 MB |
