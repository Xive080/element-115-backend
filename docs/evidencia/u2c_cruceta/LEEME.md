# Evidencia OLA U2c: cruceta táctil (actionslots), mono y trampas

Ramas `wip/touch-actionslots`, solo locales y sin push:
- harness2: `e2b6d15` y `35e44cb`, sobre `c698947`;
- nativeapp: `c22efb6`, sobre `e074b94`.

Probado en el Mac con harness2 (OSUF=u2c, Vulkan/MoltenVK), sin ventana y al tamaño del Fold:
- plegado: 2092x1080 a 420 dpi;
- desplegado: 2208x1840 a 360 dpi.

Los toques los simula `H23_PILOT`. Los datos de partida los pone `H5_TIMED` con el devgui (`H5_DEV=1`): dinero, corriente, casco y mono.

## 1. Qué hace cada `+actionslot` (GSC de los 10 mapas)

Los rawfiles se volcaron con `H6A_DUMPRAW` (10 mapas, de 239 a 285 ficheros cada uno, fuera del repo).

| Slot | Cruceta | Quién lo pone | Mapas y cuándo |
|---|---|---|---|
| 1 | arriba | `_zombiemode_equipment::equipment_give` → `setactionslot(1,"weapon",equipo)`; `_zombiemode_equip_gasmask` | **Moon**: casco (`equip_gasmask_zm`) y hacker (`equip_hacker_zm`). Se rellena al coger el equipo y se vacía al perderlo. |
| 2 | abajo | `_zombiemode_money::money_dump` (`actionslottwobuttonpressed`) | Ninguno: `_zombiemode_money::init` está comentado en `_zombiemode.gsc` (función de desarrollo). |
| 3 | izquierda | `_loadout`: `SetActionSlot(3,"altMode")` | Todos. Cambia al modo alterno si el arma lo tiene (lanzagranadas acoplado); si no, no hace nada. |
| 4 | derecha | `_zombiemode_claymore` / `_betty` / `_spikemore` → `setactionslot(4,"weapon",mina)` | La mina de pared, al comprarla: **Bouncing Betty** en Nacht, Verrückt, Shi No Numa y Der Riese; **claymore** en Kino, Five, Ascension, Call of the Dead y Moon; **Spikemore** en Shangri-La. |

Visión nocturna (`SetActionSlot(4,"nightvision")`) solo sale en `living_battlefield`, que no es un mapa zombi. No hay `notifyonplayercommand` en ningún script.

### Cómo llega al servidor

**En el original.**
1. `+actionslot N` llama a `CG_ActionSlotDown_f` (`cgame/cg_weapons.cpp`).
2. Esa función pone el bit 45+N-1 en `extraButton_bits`. El GSC lo lee con `actionslotXbuttonpressed`, en `g_client_script_cmd_mp.cpp`.
3. Además ejecuta la acción de `ps.actionSlotType[N-1]`:
   - `SPECIFYWEAPON`: `CG_SelectWeaponIndex` del arma del slot, o vuelta a la primaria si ya está en la mano;
   - `ALTWEAPONTOGGLE`: `ToggleWeaponAltMode`;
   - `NIGHTVISION`: bit 18.

El casco no tiene código propio de cruceta. El GSC lo pone o lo quita cuando el arma activa pasa a ser `equip_gasmask_zm`.

**En el arnés, antes de la U2c,** no había ningún camino: ni bits 45-48 ni selección del arma del slot (`h5_play.cpp`, `H5P_CmdButtons`).

**En el arnés, ahora:**
- `h5_input.h` define `H5IN_SLOT1..4`.
- `h5_play.cpp`, en `H5P_ActionSlot`, envía los bits 45-48 mientras se mantiene el botón. Al pulsarlo hace lo mismo que `CG_ActionSlotDown_f`, con las puertas de `ActionSlotUsageAllowed` (rama zombies) y 250 ms entre usos.
- `h23_touch.cpp` añade cuatro botones contextuales.

## 2. Pruebas

| Prueba | Resultado |
|---|---|
| **Moon, casco**: `give_gasmask`, tocar la cruceta 1 | `cruceta 1 (tipo 1) -> equip_gasmask_zm`, `arma m1911_zm -> equip_gasmask_zm`, sonidos `evt_gasmask_on_start` / `evt_gasmask_on` / `evt_gasmask_loop`, se vuelve a la M1911 con el visor puesto (02). Otro toque: `lower_equip_gasmask_zm` y `evt_gasmask_off`, casco quitado (03). Igual en desplegado (13, 14). |
| **Kino, claymore** (cruceta 4) | Comprada en la pared con USAR (la pista sale: `trigger_use claymore_purchase`, -1000). Aparece el botón con su icono y «2» (05). Un toque la saca (06). FUEGO la planta («1»). Otro toque vuelve a la M1911. |
| **Der Riese, Bouncing Betty** (cruceta 4) | Comprada con USAR (-1000), el botón sale con «2», un toque la saca (10) y otro vuelve a la M1911. |
| **Mono bomba** (Kino) | `give_monkey`: sale en el botón TÁCTICA (`zombie_cymbal_monkey`, x3). Un toque lo lanza: viewmodel del mono (07), sonidos `zmb_monkey_anim_cymb`, `zmb_monkey_land_*` y `zmb_monkey_song`. El contador siguió en 3 después de lanzarlo; no se ha investigado si es cosa del devgui. Moon no tiene mono: allí la táctica es Gersh o QED, que ya se probaron por el bit 15 en la E3a. |
| **Trampa de Kino** (vestíbulo, eléctrica, `_zombiemode_traps`) | Con corriente: pista de uso `trigger_use foyer_room_trap`, sale USAR (08). Un toque: `levelNotify 'e11'`, trampa `e1` encendida, `zmb_elec_*`, -1000 (09). |
| **Trampa de Der Riese** (almacén, `electric_trap_think`) | Con corriente y `open_sesame`: pista `trigger_use warehouse_electric_trap` (11). USAR: `levelNotify 'warehouse_trap'`, trampa encendida (4 FX), «The trap is active.», -1000 (12). |
| Customize HUD | Los cuatro slots salen en el editor con su flecha, y la dirección va dentro si no hay icono (04 plegado, 15 desplegado). La configuración guardada recarga «30 posiciones» (15 controles × 2 perfiles). Un `bo1_touch.cfg` antiguo, sin `slot*`, deja la cruceta en su sitio por defecto. |
| Selftests | `h21_menu_test.sh` en plegado, abierto, vertical y mac: los cuatro con código 0 y `EMPIEZA zombie_moon`. `h23_touch_test.sh` (piloto completo de la U2b) en plegado (dos pasadas, sin cfg y con cfg) y en abierto: código 0; Customize HUD (AUTO-AIM, RESET, DONE) guarda y recarga. |

Una primera pasada de h23 plegado coincidió con el disco lleno: el log salió sin pasos y la segunda pasada se cayó con SIGNAL 11 al arrancar, probablemente por la caché de shaders a medio escribir. Repetida en un directorio limpio, pasó. No es un fallo del código.

### Trampas de los 10 mapas (revisión de los GSC)

Todas las trampas de pago usan un `trigger_use` con `SetCursorHint("HINT_NOICON")` y su `SetHintString`. `Player_UpdateCursorHints` (`player_use_mp.cpp`) les pone `cursorHint` = 1, así que **el botón USAR sale y funciona en todas sin cambiar nada**:

| Mapa | Trampas |
|---|---|
| Nacht | No hay trampas de pago. |
| Verrückt | Eléctricas (`electric_trap_think`). |
| Shi No Numa | Eléctricas (`zombie_cod5_sumpf_trap_perk_electric`), péndulo/flogger (`trap_pendulum`) y tirolina (`initZipline`). |
| Der Riese | Eléctricas: almacén, Wunderfizz y puente (`electric_trap_think`). |
| Kino | 4 eléctricas y 1 de fuego (`_zombiemode_traps`). |
| Five | 2 eléctricas (`_zombiemode_traps`), más arreglar o recoger las piezas (`pentagon_traps`, también HINT_NOICON). |
| Ascension | 2 de fuego (`_zombiemode_traps`). |
| Call of the Dead | No hay trampas de pago: el flinger está en el GSC, pero su `flinger_activate` no existe en las entidades del mapa. La tirolina es HINT_NOICON. |
| Shangri-La | Cascada (`waterfall_trap_init`) y tobogán (`waterslide_main`), HINT_NOICON. Los pinchos saltan al pisarlos, sin USAR. |
| Moon | No hay trampas. Las consolas de las excavadoras van con el hacker en la mano (cruceta 1) y USAR. |

Mientras una trampa está activa o enfriándose, el script pone el texto de la pista vacío o «cooldown». La pista sigue y USAR sigue visible, pero no hace nada, igual que en el original.

## 3. APK

`OSUF=f3fold native/nativeapp/build.sh`, firmado con `native/nativeapp/debug.keystore`. Instalado con `adb install -r` en el Fold, sin lanzarlo:
- `pidof` vacío: la app no está corriendo;
- quedó **versionCode 5 / versionName 0.2.3** («Element 115»);
- `files/game` y `files/maps` siguen en su sitio.

| Fichero | Tamaño | SHA-256 |
|---|---|---|
| bo1native.apk (instalado) | 5 464 648 B | `8f0c6890556c3bd13c8f07bf054b1691aa9328ea81381fc278f34014a5019be1` |
| lib/arm64-v8a/libmain.so | 13 349 776 B | `76fe7b49ac865dcfd62e496ace9a8d6196d406d75e6c4b9bebbf3659c3ca0aaf` |

## Capturas

| Fichero | Qué muestra |
|---|---|
| 01 | Moon plegado: casco en la cruceta arriba (solo sale ese slot) |
| 02 / 03 | Casco puesto (visor) y quitado con la cruceta |
| 04 | Customize HUD plegado con la cruceta (UP con el casco, DOWN, LEFT y RIGHT) |
| 05 / 06 | Kino: claymore en la cruceta derecha («2») y en la mano |
| 07 | Kino: mono bomba lanzado con TÁCTICA |
| 08 / 09 | Kino: pista de la trampa del vestíbulo y trampa encendida |
| 10 | Der Riese: Bouncing Betty en la mano |
| 11 / 12 | Der Riese: pista de la trampa del almacén y «The trap is active.» |
| 13 / 14 / 15 | Moon desplegado: cruceta, casco puesto y Customize HUD |

En `log_moon.txt`, `log_kino.txt` y `log_factory.txt` están las líneas del piloto, el estado, la cruceta, los cambios de arma y las trampas.

## Sin probar (lo prueba el usuario en el Fold)

- La cruceta con dedos reales, el tamaño de los botones en el Fold y su sitio junto al stick flotante. Un toque que empieza sobre un botón de la cruceta no mueve el stick.
- El hacker de Moon: va por el mismo camino que el casco (slot 1, `SPECIFYWEAPON`), pero no se probó con un hackeo.
- El modo alterno por la cruceta 3: ningún arma inicial lo tiene, así que el botón no aparece.
- **El mando en Android:** la app sigue usando la cruceta del mando para los menús y para `g_nextMenu`; en partida no la pasa a los slots. Queda para otra ola si se quiere.
