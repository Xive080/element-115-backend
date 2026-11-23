# OLA 15C: sonido restante de Pentagon (continúa la OLA 14), 2026-11-17

Todo se probó en el Mac (binario `out_vk_s15_h5`, `OSUF=s15 BACKEND=vk OPT=-O2 H5G=1 H5FX=1`). El Fold no se tocó.
Lo que dice «medido» se comprobó con logs, números o capturas; nadie lo ha **escuchado** (no hay oídos en el agente). Para
escucharlo hay un recorte en `wav3min/compra_puerta_76s-88s.opus`.

## Hallazgo importante: la lentitud de la OLA 14 no era la carga de la máquina

Los 0,4 fps de vk de la OLA 14 venían de **`P3_TRACE` encendido**: con el registro de trace cada `DrawIndexedPrimitive` busca el
nombre de la textura (`trace.cpp TexTag → NameOf → DB_EnumXAssets_FastFile`), y eso va en el hilo principal. El muestreo de `sample`
lo deja claro. Con `P3_TRACE=off`, vk va a velocidad normal (40 s de juego en menos de 90 s de reloj) y el backend trace va a ritmo
real con `H6A_PACE=1`. Sin `P3_TRACE=off`, una partida de 185 s de juego tardó 18 minutos y el WAV salió de 1085 s.

## Ficheros de esta carpeta

| Fichero | Qué demuestra |
|---|---|
| `rand_fx_antes_izq_despues_der.jpg` | Mismo guion (`H5_PLAY_SCRIPT=1`) y mismo efecto (`H5FX_TEST=weapon/freeze_gun/fx_freezegun_shatter`), a 4,2 s y 4,7 s. Izquierda: s14 (rand de libc). Derecha: s15 (`Com_RandMsvc`). Las partículas salen con el mismo reparto. El «Round» y el HUD distinto de la derecha son de otras olas. |
| `impactos_whizby.txt` | Impactos por superficie (`prj_bullet_impact_small_flesh/metal/exit...`, rebotes y escombros) en vk y ahora también en trace. Whizby `prj_whizby` ×19 con la prueba **inyectada** `H6A_WHIZTEST`. |
| `voces_sin_fichero.tsv` | Los 1288 alias de stream cuyo fichero no está en los .iwd del usuario: alias, fichero, `exists` del ff y si está en algún iwd. |
| `menu_sonido_completo.jpg`, `menu_sonido_antes_arriba_despues_abajo.jpg` | El menú SOUND ORIGINAL (`options_sound`) con sus deslizadores. Abajo, después de un toque de dedo (down/up) en MUSIC y un clic en MASTER. |
| `volumenes.txt` | `snd_menu_*` del config.cfg aplicados al mezclador, medidos en el WAV, y la config.cfg que escribió el menú. |
| `memoria_audio.txt` | RSS y residente del pak (vmmap) antes y después de los recortes. |
| `wav3min/` | Partida de 3 min grabada: `resumen.txt`, `por_segundo.csv`, `espectrograma.png`, `onda.png` y el recorte de la compra de la puerta. |

## Tareas

1. **rand() con rango de MSVC: hecho y medido.**
   - Commit zdec `fe182ec`: `src/universal/com_rand_msvc.h` con `Com_RandMsvc() = rand() & 0x7FFF`.
   - Se aplica en ui_utils, r_buffers, DynEntity_pieces, fx_system (semilla `479*rand()/0x8000`, que además desbordaba), fx_update, cg_view_mp, cg_main (CG_irand/flrand/rand), cg_sp_servercmds, cg_weapons (wizby falso), cg_scr_main (trazadoras) y bg_wind.
   - Los `rand() % n` se dejan: su rango ya es correcto.
   - Captura antes/después: las partículas siguen bien.
2. **Impactos de bala y whizby: hechos.**
   - Impactos: la tabla de impactos (`ASSET_TYPE_IMPACT_FX`) se carga en `InitSound` aunque no haya FX. Antes en trace salían 0; ahora salen 33 en 60 s, y en vk 12-22 en 40 s. Medido con log, sin escucharlo.
   - Whizby: solo lo provocan balas de otro jugador (co-op). Se probó con `H6A_WHIZTEST=<ms>`: una bala sintética con el arma del jugador que pasa a 24 u de la cámara, por `CG_SoundWhizby` ORIGINAL (`refdef.vieworg` = cámara). Sonó `prj_whizby` ×19. Esto es **inyectado**: el camino real del co-op sigue sin probarse.
3. **WAV de 3 minutos: hecho y medido** (`wav3min/resumen.txt`).
   - Partida trace a ritmo real (`P3_TRACE=off H6A_PACE=1 H5_REALTIME=1`) con piloto y `H6A_BUYTEST="75:@zombie_door;@weapon_upgrade"`. Es **entrada guionizada**, no estados inyectados: a los 75 s el jugador camina a la puerta más cercana (rodea obstáculos), mantiene USAR, y luego va a la compra de pared.
   - Resultado de la compra: la puerta de 750 se compró de verdad por los GSC (puntos 1240 → 490). Sonaron `zmb_wooden_door_fall` ×2 y `zmb_cha_ching`, y el ascensor arrancó `mus_elevator_muzak`. En la pared (M14, 500) con 490 puntos sonó `zmb_no_cha_ching` ×3, la negativa original.
   - Números del WAV: 184,8 s, pico -0,91 dBFS, **0 muestras recortadas** y ningún segundo en silencio (<-60 dBFS). RMS por segundo entre -45,3 y -15,4 dBFS (mediana -30,7) y balance L/R medio -1,65 dB.
   - Reproducciones: 2266 de 48 alias. Música de ronda (round_start/over ×3/×2 y underscore), potenciadores de ventaja, barricadas (137 tablas), cuchillo, impactos, pasos de IA, ambiente (`amb_pig`, `amb_office_bg`, `evt_thief_alarm`) y jingle de Quick Revive.
   - Sincronía: en 6 de 32 disparos se localizó el ataque en la onda, con un retardo de **40-60 ms** (mediana 50 ms), que es el quantum de 10 ms más el SND_Frame y el periodo. En los demás disparos no se encontró el ataque porque hay demasiado sonido encima.
   - No hubo potenciadores, así que tampoco anunciador en esta partida (sí en la OLA 14). La caja no se usó porque no hubo puntos.
4. **Volúmenes: hechos y medidos.**
   - Las cvars ORIGINALES `snd_menu_master/music/sfx/voice/cinematic` ya existían, y snd.cpp las aplica al cuadrado por grupo.
   - El menú de ajustes ORIGINAL de la ola 10 ya trae el apartado **SOUND** (`options_sound`) con sus deslizadores. Funciona con el dedo y con el ratón, y `save` los escribe en config.cfg. No hizo falta añadir ningún menú.
   - Faltaba que se cargaran al arrancar: la ola 10 solo recargaba sus claves. Se añadió `H10_CfgApplySound()` en h10_settings.cpp, que h5_audio_cl.cpp llama tras `SND_Init`.
   - Medido en el WAV:
     - `snd_menu_master 0.5` → -12,06 dB RMS (0,5² = -12,04).
     - `snd_menu_music 0` → -1,8 dB, es decir, la música desaparece.
     - Picos idénticos.
5. **Memoria del audio: hecho, poco que ganar.**
   - La caché de streams pasa a 20 MB por defecto (antes 64). Se usan 5,9 MB en 100 s y los streams que suenan no se expulsan.
   - El pak lleva `MADV_RANDOM` al abrir y `MADV_DONTNEED` cada `H6A_PAKTRIM_S` segundos (10 por defecto; 0 = nunca).
   - Medido en el Mac con vmmap: la parte residente del pak es de solo **1,5-3,5 MB** a los 30-90 s, con o sin recorte. En el Mac no se nota y el RSS total queda igual (572-574 MB en trace).
   - En vk el RSS por `ps` es muy ruidoso: con sonido viejo/nuevo, máximo 709/712 MB; sin sonido, 702 MB.
   - **Conclusión:** el sonido no es lo que lleva el Fold a 1797 MB. Son, como mucho, 6 MB de caché, unos 4 MB de pak tocado y 875 KB de mezclador. Lo que se aplica en Linux/Android (`MADV_DONTNEED` sobre páginas de fichero) está **sin medir en el Fold**.
6. **Voces: hecho (diagnóstico y ruta).**
   - De los 2292 alias de stream, 1288 no tienen fichero: `vox_plr` 1268/1300 (plr0-3 de zombie_pentagon), `zmb_vox` 17/26 (pentagon_ann: level_start, defcon, thief, power_on…; announcer: firesale, bonfire_sale y death_machine) y `vox_temp` 3/3. Todos están bajo `english/sound/vox/scripted/`.
   - El usuario solo tiene `localized_English_iw00/01/05`. Los que faltan deberían estar en los demás `localized_English_iwNN.iwd`.
   - Ruta: `native/h0/harness2/h6a_voces.sh faltan|check <iwd>|install <iwd>`. `install` comprueba que el .iwd sea «stored», que es lo que lee iwd.cpp.
   - Sin voces no falla. El aviso sale una vez por fichero, y después solo un recuento cada 64 fallos.
7. **Otros mapas: hecho (sin ejecutar, porque no hay otros mapas).**
   - `h6a_pak.sh maps` lista las zonas disponibles; hoy solo está zombie_pentagon.
   - `h6a_pak.sh add <mapa...>` rehace el pak con los mapas que ya tiene (`h6a/maps.txt`, que escribe `build`) más los nuevos, sin duplicados.

## Variables nuevas

| Variable | Efecto |
|---|---|
| `H6A_PAKTRIM_S` | Segundos entre `MADV_DONTNEED` del pak (10; 0 = nunca). |
| `H6A_STREAMAUDIT=<tsv>` | Con `H6A_SURVEY=1`: censo de alias de stream sin fichero. La línea `[H6A] streams:` sale siempre con el censo. |
| `H6A_WHIZTEST=<ms>` | Bala sintética por `CG_SoundWhizby`. Es inyectado. |
| `H6A_BUYTEST="T:x,y;@targetname;..."` | Entrada guionizada encima del piloto: ir a cada punto, o a la entidad más cercana con ese targetname, y pulsar USAR. |
| `H6A_CACHE_MB` | Ahora 20 por defecto. |

`g_h5pInputOverride` es un gancho nuevo en h5_play.cpp: un tramo guionizado que se aplica encima del piloto. En modo 0 (`H5_PLAY_SCRIPT=0`), el tiempo del guion ahora avanza, así que `H5_PLAY_SHOT` captura con la cámara quieta.

## Falta / avisos

- Si el menú SOUND se abre **antes** de que arranque el sonido (por ejemplo, `H10_OPEN` en el primer frame), las cvars aún no existen y los deslizadores se ven a 0. Abierto durante la partida va bien.
- El texto `PATCH_LAPTOP_OR_SMALL_SPEAKERS_CAPS` (configuración de altavoces) no tiene localización en las zonas cargadas.
- Whizby del co-op real, caja y ventajas compradas en partida, potenciadores en la grabación de 3 min, y la prueba en el Fold (pak, `MADV_DONTNEED`, `dumpsys meminfo`).
- No se compiló H13 ni NDK en esta ola: eso lo lleva la 15A. Los cambios usan solo POSIX/NDK (madvise, std::find) y un símbolo weak.

## Copias

`harness2/*.bak_s15c` guarda el estado antes de esta ola para h5_audio.cpp, h5_audio_cl.cpp, h10_settings.cpp, h6a_pak.sh y h5_play.cpp.
