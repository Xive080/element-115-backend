# Diseño de controles táctiles en partida (decidido 2026-11-23)

Referencia: la APK oficial de BO1 Zombies para móvil. Capturas del usuario en ~/Downloads (call-of-duty-black-ops-zombies-23132-6/7.jpg, x20nwjmlnmnc1.png).

## Izquierda (movimiento)
- Stick virtual flotante en la mitad izquierda: caminar y esprintar (empujar al máximo hacia arriba).
- Número de ronda en rojo, esquina inferior izquierda.
- Pausa y puntuación, esquina superior izquierda.

## Derecha (cámara y acción)
- Mirar: arrastrar el dedo por el espacio libre de la mitad derecha.
- Disparo (bala), abajo a la derecha: mantener = fuego continuo.
- Mira (ADS), junto al disparo: **diferencia con el original de PC/consola: aquí es un interruptor.** Un toque activa la mira de forma permanente y otro toque la quita (no hay que mantener).
- Cuchillo (melé), cerca de disparo.
- Salto y agacharse, borde derecho inferior.

## Arriba a la derecha y contextuales
- Recuadro de arma y munición: tocar = recargar; deslizar = cambiar entre principal y secundaria.
- Granadas (fragmentación/táctica, mono bomba) con iconos separados junto al arma.
- Botón de Acción/Uso (mano): aparece solo cerca de puertas, ventanas (reparar), caja, perks, trampas.

## Cruceta (actionslots 1-4), añadido 2026-11-23 (OLA U2c)
Con mando, la cruceta lanza `+actionslot 1..4`. En táctil no había botón, así que el casco de Moon y las minas no se podían usar.
- **Qué hace cada slot.** Lo dice el GSC de los 10 mapas (`setactionslot`):
  - **1, arriba:** equipo. En Moon son el casco (`equip_gasmask_zm`) y el hacker (`equip_hacker_zm`), vía `_zombiemode_equipment` y `_zombiemode_equip_gasmask`.
  - **2, abajo:** nada en partida. `_zombiemode_money` (tirar puntos) lo usa, pero está comentado en `_zombiemode.gsc`.
  - **3, izquierda:** `altMode`, que pone `_loadout` (lanzagranadas acoplado).
  - **4, derecha:** la mina comprada en la pared. Es la Bouncing Betty en Nacht, Verrückt, Shi No Numa y Der Riese; la claymore en Kino, Five, Ascension, Call of the Dead y Moon; y la Spikemore en Shangri-La, que es la que se vende en su pared aunque el mapa también registra la claymore.
- **Botones.** Cuatro iconos redondos en cruz a la izquierda, entre la postura y el stick: el pulgar izquierdo, como la cruceta del mando. Cada uno tiene una flecha que indica su dirección.
- **Contextuales.** Un slot solo se ve si tiene acción, con el mismo criterio que `CG_ActionSlotIsUsable`: el arma del slot está en el inventario, o el modo alterno existe, o es visión nocturna. Si no hay acción, no se ve.
- **Iconos.** El icono de la cruceta del original (`WeaponVariantDef.dpadIcon`: casco, claymore, betty…) y la munición si el arma lleva más de una. El equipo sin munición sale atenuado.
- **Tocar = pulsar el slot.** Mientras se mantiene, se envían los bits 45-48 del usercmd (`actionslotXbuttonpressed`). Al pulsar, se hace lo mismo que `CG_ActionSlotDown_f`:
  - saca el arma del slot (el casco se pone, la mina pasa a la mano);
  - si ya está en la mano, vuelve a la principal (el casco se quita);
  - 250 ms mínimo entre usos.
- **Customize HUD.** Los cuatro botones se editan como los demás (`slot1`..`slot4` en `bo1_touch.cfg`): arrastrar, tamaño, restablecer, y distribuciones plegado y desplegado. En el editor salen todos, aunque no tengan acción.
- **Mono bomba y tácticas.** Mono, Gersh, QED, muñecas y granada santa van por el botón TÁCTICA (`+smoke`), como en el original: solo se lleva una táctica a la vez, así que no hace falta elegir.
- **Trampas.** Todas las trampas de pago usan un `trigger_use` con `SetCursorHint("HINT_NOICON")`, así que dan pista de uso y sale el botón USAR. Son:
  - las genéricas de `_zombiemode_traps` (Kino, Five, Ascension);
  - las eléctricas de Verrückt, Shi No Numa y Der Riese;
  - el péndulo y la tirolina de Shi No Numa;
  - la cascada y el tobogán de Shangri-La;
  - las piezas de la trampa de Five.

  Probado en Kino (vestíbulo) y Der Riese (almacén).

## Notas
- Fold plegado: como en la captura. Desplegado: botones en las esquinas, zona de mirar libre.
- Tamaños y posiciones configurables (pendiente de decidir tras probar en el Fold).
- Ola aparte tras U2 (menú en APK), salvo que el usuario diga otra cosa.

## Options > Controls > Customize HUD (original móvil, añadido 2026-11-23)
- Cada icono táctil (stick, disparo, mira, cuchillo, salto/agacharse, recuadro de arma, granadas, usar, pausa) se puede arrastrar a cualquier parte de la pantalla y cambiar de tamaño.
- Opción Auto-Aim: autoapuntado asistido al pulsar la mira.
- Distribuciones guardadas por usuario (separadas para Fold plegado y desplegado), con botón de restablecer. Ajustes en fichero de configuración de la app, no en el repo.
- Auto-Aim: cuidar la fidelidad con el original (asistencia leve al activar la mira, sin cambiar la física ni el daño).
