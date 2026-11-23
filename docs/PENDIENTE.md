# Pendiente del port BO1 Zombies (2026-11-23)

Lista consolidada tras las olas M1-M10, C1, S1, P1, U1, E1-E3, F1-F3. Estado de harness2: `main` en 072cead. Detalle por ola en `docs/decisions/2026-11-16-plan-armas-zombies-gsc.md` y `docs/evidencia/`.

## 1. Restos por mapa
- **Moon:** modo microondas de la Wave Gun y hinchado de zombis (arreglado, sin probar; `te.sh`); hacker y consola de la excavadora (`ta.sh`); radio 2 (guion corregido, `tc.sh`); radios 3-5 y datalogs 3-6 (`tpsee` no encuentra suelo); gas Nova 6 (`tf.sh`, sin ejecutar); Tierra tenue (comparar con captura del original); caída con Wave Gun dual: arreglada en S-selftest (6d19c11; no era el pool XAnimInfo sino el stub FS_FOpenTextFileWrite de missingasset.csv), falta verla en el Fold.
- **Ascension:** teléfonos rojos 2 y 3 (¿esperan cambio de ronda? leer `init_redphone_eggs`, probar con `round_next`); fuente 287 y cadena de Coast sin probar (ver abajo); virgo/denlo/libra solo cooperativo; rumble no-op (Mac no vibra).
- **Call of the Dead:** fuente 287 (bidón de playa) y cadena completa (hgd, aca, submarino, leo, entrega, capricorn): guion `guion_coast_cad.sh` con FIN=1, sin probar; gibs y congelador (faltan `character/clientscripts/*.csc` en el volcado).
- **Der Riese:** zombify sin efecto visible (nubes de partículas no dibujadas; en el original el servidor tampoco lo envía).
- **Shangri-La:** radios 2 y 4 (repetir en el Fold, el guion deja solo ~5 s); `zmb_napalm_step` (gancho en `PlayAIFootstep`); `r_flameScaler`, water sheeting, `r_poisonFX`, `r_exposureValue`, `setshaderconstant`, fxanim, ragdoll (sin soporte en el arnés); muñeco del géiser solo cooperativo.
- **Five:** teléfonos 2 y 3 no responden (causa abierta); enfriamiento de 20 s de portales, destello de teletransporte y efectos de la trampa del ascensor sin probar.
- **Kino:** cámara extra del proyector (el arnés no tiene segunda cámara de render).
- **Nacht (sin tocar código, sin probar):** huevo de los 3 triggers de daño, radio y su corte con la canción del huevo, armario de armas.
- **Verrückt (sin tocar código, sin probar):** sillón del dentista x3, megafonía y `the_numbers`, radio.
- **Radio KZMB con disparo real:** el modelo de servidor no recibe balas (hueco común); se prueba con `H19_NACHT_RADIO` / `H19_VERRUCKT_RADIO`.

## 2. Cerrar los mapas para el móvil
- Generar `tex.pkg` y paquete de sonido de los 10 mapas (validar antes el arreglo del mkdir de `texpkg` en un mapa pequeño y medir tiempo; secuencial, GPU).
- Selftests de 180 s de todos los mapas sobre `main`: hechos en el Mac (S-selftest, 10 PASA, `docs/evidencia/s_selftests`); falta pasarlos en el Fold.
- Desplegar en el Fold y probar cada mapa (en el móvil solo están Moon y Kino).
- OLA U2 hecha en `wip/menu-apk` (menú en el APK, controles táctiles h23, Customize HUD, Auto-Aim; `docs/evidencia/u2_menu_apk/`): falta probarla en el Fold con dedos reales, Auto-Aim con objetivo y fusionar a `main`.

## 3. Cooperativo local
- Vista del cliente que se une: render, HUD y táctil.
- Permiso INTERNET y MulticastLock en Android (solo direcciones privadas).
- Prueba por hotspot/PAN con el Fold; reconexión conservando puntuación; máximo 4 jugadores; sin unirse a mitad de partida.

## 4. Comunes
- Trazadores de bala (el cliente simula sus balas; el arnés no).
- Nubes de partículas (elemType 6) en el render común.
- FX de muerte por arma: ningún CSC los registra.
- Sonidos de caja y de armas (se dejaron al agente de sonido; sin hacer).
- Vídeo de carga: huecos sin imagen de hasta 0,4 s (Mac) y 0,6 s (Fold) antes de la primera lectura de zona y en `H4_Setup`; +0,3 s de carga con vídeo; salto con toque real en el Fold sin probar; Moon (vídeo de 60 s) sin probar.
- Refactor de vision/createfx/ambient entre `maps/h19_*.cpp` (cancelado por ahora).
- Hell Mode (no disponible).

## 5. Datos y publicación
- Importador de archivos originales del usuario, con idiomas (en desarrollo todo sale de vel.gg/bsz; en GitHub no se incluye ningún dato).
- Copiar los datos de Moon y Ascension al disco interno cuando el usuario lo diga (hoy en sparsebundle en <disco-externo> tras reiniciar: `hdiutil attach -nobrowse`).

## 6. Mantenimiento
- Reindexado de zdec en codebase-memory: se cuelga siempre tras extraer 2202 ficheros; índice vigente de 2026-11-18 12:45 (sin el arreglo F de `g_spawn_mp.cpp`).
- `cm_trace.cpp` de zdec con cambio sin commitear que no es nuestro.
- Galería (Artifact, versión 14): añadir fotos M1-M10.
- ADR cerca del tope de 8000 caracteres: condensar.
- Limpieza final del scratchpad.

## 7. Ideas futuras (tras el Fold)
- Viabilidad del multijugador competitivo (no zombis).
- Nuketown (BO2) con datos que aporte el usuario.
- Leer OpenBLOPS-NX y SevyW solo para ideas, sin copiar código.

## Nombre del proyecto (decidido 2026-11-23)
- **Element 115** (corto: **E115**). Guiño al juego sin nombrarlo ni usar marcas de Activision.
- Renombrar solo lo visible (nombre de la app, icono, README, repos públicos). Interior (`bo1`, `app.bo1native`) se queda; cambiar el identificador del paquete haría que Android lo trate como otra app y perdería los datos instalados: solo al publicar.
- Pendiente antes de publicar: comprobar si ya hay proyectos o marcas con ese nombre; descripción neutra («motor de reconstrucción que carga los archivos del propio usuario»), sin capturas con marcas.

- **Recordatorio (usuario, 2026-11-23):** aplicar el nombre Element 115 en la próxima compilación del APK (nombre visible de la app, título del menú, README); sin tocar `app.bo1native`.

## GitHub (publicado 2026-11-23)
- Públicos bajo Xive080: `element-115` (harness2), `element-115-android` (nativeapp), `element-115-zdec` (fork de MisaDev4/bo1-zombies-decompiled, rama por defecto android-arm64, con PROCEDENCIA.md).
- Los publicados salen de clones limpios en el scratchpad (`.../scratchpad/pub/{engine,app,zdec}`): historial reescrito (sin número de serie del Fold, sin rutas /Users/, sin `maps/bo1maps.py` ni `maps/zombie_*.json`, que apuntan a vel.gg). Los repos locales originales NO se tocaron y tienen hashes distintos: para subir cambios nuevos, aplicar al clon publicado (o repetir el filtrado con `git filter-repo`, venv en el scratchpad).
- harness2 solo no compila: el resto de native/h0 (backend Vulkan, compat, shaders) y docs/ no están publicados. Sin licencia elegida (todo reservado).
- Pendiente: decidir licencia, comprobar nombres/marcas, publicar o no el resto de h0.
