# Evidencia OLA U1: menú principal (GAME SETUP + MISSION SELECT)

Binario `out_vk_u1_h5/p3` (OSUF=u1, WIN=1, H5G, H5FX, -O2), Mac M1, ventana Cocoa sin foco (`H10_MANUAL=2 P4_NOACTIVATE=1`).
Base de datos aislada en el scratchpad (enlaces a `gamedata/main` y `zone`, `players/` propio) para no tocar el `config.cfg` real.

| Fichero | Qué muestra |
|---|---|
| 1_game_setup.jpg | GAME SETUP al arrancar (fondo `menu_background_press_start` de iw_05.iwd, fuentes bigFont/normalFont/smallFont del juego) |
| 2_game_setup_coop_low_nombre.jpg | Tras clic en el nombre y teclear `Ximo_2!` (eventos reales CGEventPostToPid), LOW y MULTIPLAYER con su aviso |
| 3_mission_select_der_riese_raton.jpg | MISSION SELECT, ratón encima de DER RIESE: `loadscreen_zombie_factory` (iw_25.iwd) y marco `menu_zombie_lobby_frame_outer_ingame` |
| 4_mission_select_teclado.jpg | Flecha abajo: foco y selección en NACHT DER UNTOTEN |
| 5_hell_mode_no_disponible.jpg | HELL MODE con foco: gris, «NOT AVAILABLE» y la explicación |
| 6_fold_1104x920_setup.jpg / 7_..._moon.jpg | Proporción del Fold interior, márgenes seguros `H10_SAFE=0.05,0.03,0.05,0.03`, `H10_DPI=180`, toques (`tapid`): filas de 54 px = 0,30 pulgadas |
| log_raton_teclado_five_low.txt | Recorrido con ratón y teclado; clic en «FIVE» → `EMPIEZA ... graficos LOW` → relanza → `ajustes: calidad 0, escala 67%` (perfil Bajo, no PERSONALIZADO), 25 s de partida, salida limpia |
| log_tactil_coop_five_high.txt | Toques: primer toque en un mapa solo lo elige, el segundo arranca; MULTIPLAYER → `bo1_net.txt host 4` → sala de la OLA C1 «Kyr», empieza al agotar la espera; HIGH → `calidad 2` |

Las capturas contienen arte del juego del usuario: solo están aquí (docs/ no está en git) como evidencia.
