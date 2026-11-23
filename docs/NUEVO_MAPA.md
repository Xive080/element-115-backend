# Añadir un mapa nuevo al port nativo (harness2)

Guía corta desde la OLA M2. El servidor es siempre el GSC original sin tocar. Lo único que se escribe por mapa es su **cliente**, es decir, lo que hacen sus `.csc` (no hay VM de CSC). Ese cliente va en **un fichero propio**.

## Estructura

| Fichero | Qué es | ¿Se toca al añadir un mapa? |
|---|---|---|
| `native/h0/harness2/h19_mapcl.h` | Struct `H19MapCl` con los ganchos del mapa y los ayudantes comunes (FX, modelos de cliente, mezcladores, entidades falsas de sonido). | **No.** Recompila todo. Solo se toca para añadir un gancho nuevo, al final del struct. |
| `native/h0/harness2/h19_mapcl.cpp` | Tabla `kTable` (una línea por mapa), `H19_Map()` según `mapname` y ayudantes de FX y entidades. | Solo si el mapa no está ya en la tabla. Los 10 del catálogo ya están. |
| `native/h0/harness2/maps/h19_<zona>.cpp` | **Todo** el cliente del mapa: estado propio en un namespace anónimo y `extern const H19MapCl kH19_<zona>`. | **Sí: es tu fichero.** |
| `h7e_light.cpp`, `h5_audio_cl.cpp`, `h9_video.cpp`, `h8_doors.cpp` | Comunes. Llevan lo genérico (`_lights.csc`, `_ambient.csc`, `_ambientpackage.csc`, `_load.csc`, `_music.csc`) y solo llaman a los ganchos. | No. |

`build.sh` compila `maps/h19_*.cpp` con un comodín. Un fichero nuevo entra solo, sin tocar `build.sh`.

Ejemplos completos:
- `maps/h19_zombie_theater.cpp` (Kino): niebla, tablero de la caja, trampas, proyector, teletransporte, reloj del PaP y sonido.
- `maps/h19_zombie_pentagon.cpp` (Five): visión por planta, pantallas de la caja, ascensores y portales.

Los otros ocho ficheros son **plantillas**: todos los ganchos están a `nullptr`, así que el mapa usa solo lo genérico.

## Ganchos (`H19MapCl`)

- **Gráfico** (frame de render, `h7e_light.cpp`; solo con `H7E_CLIENT` distinto de 0):
  - `init(ents)`;
  - `levelNotify(ev, now)`: si devuelve `true`, el evento se consume y no pasa a los mezcladores genéricos;
  - `sysState(sys, st, now)`: recibe cualquier `'9'` de ClientSysSetState; con `true` se consume. Desde OLA M6 también recibe los exploders de cliente: el `'@ <id>'` de `ActivateClientExploder` llega como `sysState("@exploder", "<id>")` (id negativo = `DeactivateClientExploder`; el id es el orden de primera aparición del número de exploder en el createfx, desde 1). Un mapa que no los quiera devuelve `false` y no pasa nada;
  - `frame(now)`;
  - `clockHand(tn, hora, &add)`: agujas con targetname propio;
  - `screensFrame()`: pantallas, desde `h9_shadow.cpp`;
  - `levelEffect(key)`: `level._effect[key]` de `<zona>_fx.csc`.
- **Sonido** (frame de servidor, `h5_audio_cl.cpp`; solo con H6SND, dentro de `#ifdef H6SND`):
  - `audioStart()`, `audioNotify(n)`, `audioSys(sys, st)`, `audioFrame(testFlag)`;
  - `audioStatus(out)`: texto extra para el log `[H6A] cliente`.
- **Servidor** (solo diagnóstico): `doorEnt(tn, sn, cn)` añade puertas con nombre propio al log `[H8D]`. Puertas, barricadas y trampas las lleva el GSC original. Los comunes `h8_doors.cpp` y `h12_barrier.cpp` son genéricos (`zombie_door`, `zombie_debris`, `exterior_goal`).

**Reglas:**
- Un mapa **no** instala su propio `g_h0ServerCmdHook`. La cadena audio → h7e → h13 la montan los comunes una sola vez; sustituirla pierde ganchos (lección de M1). Los comandos llegan ya decodificados por `levelNotify`, `sysState`, `audioNotify` y `audioSys`.
- Para cifras aleatorias del cliente gráfico, usa `H19_Rand01()`: es la misma secuencia que `fire_flicker`.
- Nada de rutas absolutas.
- Variables: `H19_MAPCL=0` apaga todos los clientes de mapa, y la `offEnv` de cada uno (p. ej. `H19_KINO=0`) apaga solo el suyo.

## Pasos

1. **Datos** (fuera de git; no se distribuyen):
   - `python3 native/h0/harness2/maps/bo1maps.py fetch <zona>` baja de vel.gg/bsz a `native/gamedata_maps/<zona>`;
   - `bo1maps.py check --map <zona> --deep` valida sha y CRC, y `bo1maps.py stamp --map <zona>` deja el veredicto para el selector.
2. **Datos derivados:**
   - `native/h0/harness2/maps/map_pipeline.sh pak <zona>` genera el sonido (`h6a/wma_adpcm.pak`);
   - `... texpkg <zona>` genera las texturas ASTC para el Fold;
   - `... all <zona>` hace los dos y la validación.
3. **Scripts de cliente del mapa:**
   - `H6A_DUMPRAW=<dir fuera del repo>` vuelca los rawfiles (`clientscripts/<zona>*.csc`) y `mapents.txt`;
   - `H7E_RAWLIST=clientscripts/` los lista;
   - `H7E_ENTS=<fichero>` vuelca las entidades.
4. **Cliente:**
   - rellena `maps/h19_<zona>.cpp`: descomenta los ganchos que hagan falta y apúntalos en `kH19_<zona>`, en el orden del struct;
   - copia los números del `.csc` y cita en un comentario la función del `.csc` que reproduces;
   - si el mapa no estaba en el catálogo, copia una plantilla, cambia la zona y añade **una** línea a `kTable` en `h19_mapcl.cpp`.
5. **Compilar** con tu propio sufijo para no pisar otras salidas: `cd native/h0/harness2 && OSUF=<tuyo> OPT=-O2 BACKEND=vk H5G=1 H5FX=1 JOBS=4 nice -n 10 ./build.sh`.
6. **Selftest** del mapa y de los que no deben cambiar:
   - `OSUF=<tuyo> KEEPLOG=1 MAP=<zona> ./selftest_mac.sh <salida fuera del repo>`;
   - repítelo sin `MAP` (Five) y con `MAP=zombie_theater`;
   - tiene que salir `RESULTADO: PASA`, y el log tiene que decir `[H19] cliente de mapa '<zona>': registrado`;
   - si salen errores nuevos benignos, van a `selftest_conocidos.txt` con su motivo.
7. **Commit** local solo de tus ficheros (`git add maps/h19_<zona>.cpp ...`), sin push y sin atribución de IA. Los resultados van al plan (`docs/decisions/2026-11-16-plan-armas-zombies-gsc.md`) y la evidencia a `docs/evidencia/<ola>/`.
