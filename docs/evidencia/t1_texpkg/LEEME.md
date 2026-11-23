# Evidencia OLA T1: tex.pkg y paquete de sonido de los 10 mapas (2026-11-23)

Hecho en el Mac (M1, 16 GB) con harness2 `main` (072cead + 5d922a9), binario propio `OSUF=t1` (`out_vk_t1_h5/p3`, 86 s de build),
Vulkan/MoltenVK. Un mapa cada vez bajo el candado de GPU. Temporales (grabaciones de ~2,5 GB) en el disco externo vía `TMPDIR`,
borrados al acabar cada mapa. Los datos derivados se quedan en la carpeta de cada mapa (`native/gamedata_maps/<zona>`, y Five en la
base `native/gamedata`). Esas carpetas no están en ningún repo git, y además `harness2/.gitignore` ignora `*.pkg` y `*.pak`.

## Método

- `map_pipeline.sh pak <zona>`: `h6a_pak.sh build`. Es determinista: Nacht da el mismo md5 que el pak del 18-11.
- `map_pipeline.sh texpkg <zona>`: partida de 100 s grabando con `V9_TEXREC`, seguida de `texcache_build` (preset thorough, suelo de 30 dB).
- `map_pipeline.sh verify <zona>` (nuevo): dos partidas de 120 s con la configuración del Fold (perfil Alto: maxTex 2048, picmip 0,
  `V9_MAX_MB` 1024):
  - la primera con `tex.pkg`, grabando también;
  - la segunda sin paquete.

  `maps/texpkg_cover.py` compara lo grabado con el índice del paquete.
- **Criterio de cobertura**: niveles DXT pedidos en la partida de verificación que no están en el paquete = 0, y texturas que caen a
  RGBA8 = 0. Basta un nivel ausente para que la textura entera caiga a RGBA8 (`Materialize`, allHit).
- **Recorrido** (`TOUR`, `H5_TIMED` con `H5_DEV=1`):
  - `power_on` y `open_sesame`;
  - `tpdmg` por `zombie_vending`, `treasure_chest_use`, `zombie_door` y `zombie_debris` (índices 0-8);
  - en la verificación, el mismo recorrido en orden inverso y desplazado 3 s.

  Solo 5-8 paradas por mapa encuentran sitio. Las demás no existen en ese mapa, o son puertas ya abiertas. Ver
  `<carpeta>/tex_rec_guion.txt`.

## Resultados

| Mapa | zona | pak (s) | texpkg (s) | verify (s) | pak (B) | tex.pkg (B) | niveles | faltan niveles / texturas | texturas con / sin tex.pkg (MB) | RSS Mac con / sin (MB) |
|---|---|---|---|---|---|---|---|---|---|---|
| Five | zombie_pentagon (base) | 28 | 182 | 167 | 56.376.268 | 230.620.432 | 19873 | 0 / 0 | 276 / 781 | 826 / 654 |
| Kino | zombie_theater | 28 | 140 | 161 (sin guion) | 62.727.468 | 208.932.176 | 16899 | 0 / 0 | 257 / 747 | 859 / 670 |
| Nacht | zombie_cod5_prototype | 31 | 98 | 75 | 70.567.916 | 179.119.152 | 12043 | 0 / 0 | 217 / 727 | 710 / 589 |
| Verrückt | zombie_cod5_asylum | 33 | 122 | 122 | 76.979.244 | 186.363.408 | 13351 | 0 / 0 | 228 / 734 | 760 / 598 |
| Der Riese | zombie_cod5_factory | 37 | 138 | 128 | 83.630.476 | 175.296.048 | 12461 | 0 / 0 | 216 / 711 | 750 / 739 |
| Shi No Numa | zombie_cod5_sumpf | 34 | 135 | 169 | 74.285.676 | 176.024.848 | 12630 | 0 / 0 | 217 / 714 | 780 / 634 |
| Shangri-La | zombie_temple | 30 | 143 | 180 | 61.044.716 | 205.774.016 | 15490 | 0 / 0 | 251 / 747 | 850 / 669 |
| Call of the Dead | zombie_coast | 32 | 152 | 128 | 60.513.100 | 218.713.184 | 15975 | 0 / 0 | 268 / 753 | 825 / 715 |
| Ascension | zombie_cosmodrome | 32 | 148 | 208 | 59.016.076 | 210.285.200 | 16519 | 0 / 0 | 254 / 752 | 835 / 701 |
| Moon | zombie_moon | 34 | 137 | 205 | 57.864.780 | 204.755.680 | 15497 | 0 / 0 | 248 / 745 | 785 / 650 |

Cómo leer las columnas:
- **Tiempos**: de reloj, en el M1. `texpkg` incluye de 51 a 70 s de codificación ASTC con 8 hilos.
- **Texturas**: pico de `bytes_texture` del backend (`V9_CSV`). Es la memoria de texturas que se ahorra: entre 470 y 505 MB por
  mapa, es decir, de 2,8 a 3,4 veces menos.
- **Sin paquete**: el respaldo RGBA8 subido en la partida suma entre 680 y 753 MB por mapa. Con paquete es 0 MB, y hay 0 relocks sin
  acierto en todos los mapas.
- **RSS del Mac**: no sirve para comparar. Con paquete sale más alto porque el `tex.pkg` está mapeado en memoria y sus páginas cuentan
  como residentes, mientras que la memoria de MoltenVK no entra en el RSS. En el Fold, en cambio, la memoria del driver sí cuenta en
  VmRSS (OLA 18), así que allí manda la columna de texturas.

**Validación del arreglo f25ea29 (mkdir de la carpeta rec)**: funciona. En Nacht se graban 12043 niveles únicos, cuando antes del
arreglo no se grababa nada. El tex.pkg se carga (`[v9] paquete de texturas ...: abierto`), ninguna textura cae a RGBA8 y las texturas
ocupan 217 MB frente a 727 MB sin paquete.

## Hallazgos

1. **La grabación depende de la carga, no del recorrido.** `Materialize` graba cada textura DXT cuando están todos sus niveles, es
   decir, al cargar la zona y las imágenes de los .iwd, no cuando se dibuja. Pruebas:
   - Nacht a 60 s sin recorrido y a 100 s con recorrido da exactamente el mismo conjunto de 12043 niveles;
   - en cada mapa, la verificación (con otro orden de paradas y, en Kino, incluso sin guion) graba el mismo número de niveles que el
     paquete.

   Las texturas de huevos, trampas, armas y exploders van en los fastfiles del mapa, así que entran solas.
2. **El pipeline no grababa los mips grandes.** La partida de grabación leía el `players/config.cfg` de la carpeta del mapa
   (`h10_maxTex` 1024), y `V9_MAXTEX=512` del pipeline no tenía efecto (H10 lo pisa). El perfil Alto del Fold usa 2048, así que
   cualquier textura de 2048 caería entera a RGBA8. Ahora el pipeline graba con un `config.cfg` propio (`H10_CFG`: maxTex 2048,
   picmip 0) y un presupuesto de 8000 MB. Con menos, la degradación por presupuesto quita mips antes de grabarlos.
   - En estos mapas no apareció ningún nivel de 2048 nuevo: el número de niveles no cambió.
3. **Con `P3_GAMEDATA` apuntando a la carpeta del mapa, `h18_maps` toma esa carpeta por base y no fija `V9_TEXPKG`.** Por eso
   `verify` lo pasa explícito. En la app no pasa: allí la base es `game/` y los mapas cuelgan de `maps/`.
4. **Kino cae con el piloto** (`H5_PLAY_SCRIPT=2`) en 3 de 5 partidas con guion: dos con recorrido completo y una solo con el devgui. Las dos que se midieron cayeron a los 21 y a los 25 s de
   partida. Es un abort en
   `FS_FOpenTextFileWrite` (stub), desde `XAnimAllocInfoWithParent` y `GScr_SetAnimKnobInternal`
   (`kino_xaniminfo_abort.txt`). Es el mismo agotamiento del pool XAnimInfo (4096) ya visto en Moon con la Wave Gun, pero aquí sale
   sin ella. No tiene relación con `tex.pkg`: cae igual con paquete y sin él. La verificación de Kino se hizo sin guion
   (`TOUR= TOUR_NOSTOPS=1`), y la del recorrido con paquete (`tex_verify_kino_tour.txt`) también dio 0 faltas.
5. `deploy_data.sh` copia los `.DS_Store` de `native/gamedata/zone/`. Se borró a mano el que llegó al Fold.

## Fold (solo copia, sin lanzar la app; la app no estaba en marcha)

`deploy_data.sh --push` con `FOLD=<nombre mDNS>`. Se comprobaron el tamaño y el md5 en el móvil y en el Mac:

| Destino en el Fold | Bytes | md5 |
|---|---|---|
| files/tex.pkg (Five) | 230620432 | f30dc646d5a43e886527ec3e0220eade |
| files/game/h6a/wma_adpcm.pak | 56376268 | 9704b8da4e73b080ac9fcfc88456775b (igual que el que había) |
| files/maps/zombie_theater/tex.pkg | 208932176 | dd7c29c713f36625642af6aa1ee60301 |
| files/maps/zombie_theater/h6a/wma_adpcm.pak | 62727468 | 17c711fbee126815d611b83ee7ff8c86 (igual) |
| files/maps/zombie_moon/tex.pkg | 204755680 | 3da7460129b0bbef0b74698ffc51a13e |
| files/maps/zombie_moon/h6a/wma_adpcm.pak | 57864780 | ce5fe148d358b4e56933a5ee2451a2e3 (igual) |

El `files/tex.pkg` anterior de Five (pkg_pent7g, 226 MB) se sustituyó. Queda una copia en `<disco-externo>

## Reproducir

```
cd native/h0/harness2
OSUF=t1 OPT=-O2 BACKEND=vk H5G=1 H5FX=1 JOBS=6 nice -n 10 ./build.sh
export P3=$PWD/out_vk_t1_h5/p3 TMPDIR=<disco con ~3 GB libres>
maps/map_pipeline.sh pak <zona>; maps/map_pipeline.sh texpkg <zona>; maps/map_pipeline.sh verify <zona>
MAPDIR=../../gamedata maps/map_pipeline.sh texpkg zombie_pentagon   # Five en la base
```

Ojo: si no se pasa `P3`, el pipeline usa por defecto `out_vk_m0_h5/p3`, que es del 17-11.
