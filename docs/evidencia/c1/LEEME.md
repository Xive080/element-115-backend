# OLA C1: co-op solo en red local (Mac, dos o más procesos por loopback)

Binario: `native/h0/harness2/out_vk_c1_h5/p3`, del 2026-11-18. No se ha probado en el Fold.

## Capturas (menú «LOCAL CO-OP», con el menú de pausa original)

| Archivo | Qué se ve |
|---|---|
| `j_h10_busca.jpg` | El que se une: la búsqueda encuentra «JOIN PARTIDA - NACHT DER UNTOTEN (1/2)». |
| `j_h10_foco.jpg` | La misma fila, con el foco puesto. Al pulsarla, el proceso se relanza como cliente. |
| `h_h10_sala.jpg` | El anfitrión, recién creada la partida (arranque con `players/bo1_net.txt` = `host 2 zombie_cod5_prototype`). |
| `h_h10_juego2.jpg` | El anfitrión, en «HOSTING: 1/2 PLAYERS» con el juego detrás. |
| `h_h10_juego.jpg` | Ya hay 2/2 y la partida empieza. El HUD muestra las puntuaciones de los dos jugadores (500 / 500). |

Detalle estético pendiente: el rectángulo del foco tiene un ancho fijo, heredado de la fila clonada, y no cubre los textos largos.

## Logs (`logs/`, extractos de las líneas [H11] y [H11C])

- `nacht1/` (Nacht, 1 cliente, guion 3 «apunta al zombi más cercano, dispara y recarga»):
  - 1940 snapshots, 1939 en delta, 0 ilegibles;
  - 20 snapshots/s;
  - puntos del remoto: 500 → 540.
- `five4/` (Five, el anfitrión y 3 clientes, es decir, 4 jugadores):
  - la sala espera a 4 y luego dice «empieza la partida con 4 jugador(es) (estan todos)»;
  - cada cliente recibe 2479 snapshots (2478 en delta), 20/s;
  - RTT de 0,8 a 1,2 ms;
  - unos 2 KB/s de bajada y 1,3 KB/s de subida por cliente;
  - puntos de los remotos: 580, 530 y 500;
  - recargan con normalidad hasta gastar la reserva de la M1911.
- `nacht_red/` (red simulada: 5 % de pérdida, 40 ms de retardo y 20 ms de jitter, en los dos lados):
  - 1837 snapshots, 0 ilegibles, 133 paquetes perdidos a propósito;
  - RTT medio de 110 ms;
  - el remoto pasa de 500 a 580 puntos.
- `nacht_corte/` (corte de 5 s del cliente y reconexión):
  - vuelve a conectar por sí solo (1 reconexión) y sigue recibiendo 20 snapshots/s;
  - el juego lo trata como un jugador nuevo, que vuelve con 0 puntos (ver Pendiente).
- `ui3/` (flujo completo por menús):
  - el anfitrión se crea desde `bo1_net.txt`;
  - el otro jugador busca, ve la partida, se une y el proceso se relanza;
  - la sala dice «estan todos» y al final la desconexión es limpia.
- `*/lsof.txt`: cada proceso tiene **un solo socket UDP**, sin TCP ni conexiones salientes. El anfitrión usa `*:3174`; los clientes, un puerto efímero.

## Errores encontrados y corregidos en esta ola

- Abortos del anfitrión con clientes remotos de verdad (sin `H0_STUB_SOFT`):
  - `CG_SP_NetTraceServerSnap`, `LiveSteam_Server_ClientSteamDisconnect` y `Steam_OnClientDropped` eran stubs que abortaban; ahora no hacen nada;
  - `MSG_WriteAnimCommand` era un stub; ahora se compila `qcommon/msg_anim_commands`.
- El menú de la sala pausaba el servidor, y el jugador local nunca llegaba a conectar (0/2). Ahora el anfitrión sigue corriendo `SV_Frame` aunque esté en pausa.
- Con dos o más clientes en la misma máquina, todos tenían el mismo qport, porque `rand()` no tenía semilla, y el servidor contestaba `EXE_ERR_QPORT`. Ahora el qport sale del pid y el reloj.
- Si se perdía el `connectResponse`, el reintento chocaba con el propio hueco del cliente (`EXE_ERR_QPORT`). Ahora el cliente sigue como conectado.
- SIGSEGV del anfitrión cuando la traza del piloto de pruebas (`G_SP_HeadlessFightCommand`) daba en otro jugador: `bgs` es nulo fuera de `G_RunFrame`. Se ha corregido en `h5_play.cpp`.

## Regresión en solitario

`logs/selftest/`: con `OSUF=c1`, 180 s:

- Five PASA (ronda 3, 3380 puntos, pico RSS 708 MB);
- Kino PASA (ronda 2, 746 MB);
- ninguno da SIGNAL ni errores nuevos.
