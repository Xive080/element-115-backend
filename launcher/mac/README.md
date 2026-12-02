# Instalador de Element 115 para Mac

Ventana previa al juego, sin imagenes del juego. Elige el origen (carpeta de un Black Ops propio o un enlace), el idioma
y copia lo que el motor necesita a `~/Library/Application Support/Element 115/`. Al terminar crea
`~/Applications/Element 115.app` (motor + MoltenVK dentro) y la abre.

- `build_mac.sh`: compila el instalador (`swiftc`).
- `make_app.sh`: monta `out/Element 115 Setup.app` con la plantilla de la app del juego. Variables: `E115_ENGINE`
  (carpeta del motor con el binario `p3`), `E115_MAPS` (catalogos `zombie_*.json` y descargador para el modo enlace).
- Cada mapa queda en `gamedata_maps/<zona>/` con enlaces duros a lo ya copiado.

No incluye datos del juego.
