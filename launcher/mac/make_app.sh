#!/bin/bash
# make_app.sh: crea out/Element 115.app (extractor + arranque del juego), sin ninguna imagen del juego.
# E115_ENGINE = carpeta native/h0/harness2 con jugar_mac.sh (por defecto la del repo). Doble clic: si ya hay datos arranca el menu; si no, sale el extractor.
cd "$(dirname "$0")"; HERE=$PWD
ENGINE=${E115_ENGINE:-$(cd ../../h0/harness2 && pwd)}
./build_mac.sh || exit 1
APP="$HERE/out/Element 115 Setup.app"; rm -rf "$APP"; mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/catalog"
cp out/Element115Setup "$APP/Contents/Resources/Element115Setup"
# Catalogos (zombie_*.json) y descargador: salen de E115_MAPS (por defecto <motor>/maps). Si hay sanitize.sed junto a este script (ignorado por git)
# se aplica a cada fichero copiado, para que ningun texto del bundle nombre el origen del enlace.
MAPS=${E115_MAPS:-$ENGINE/maps}; SAN=(); [ -f "$HERE/sanitize.sed" ] && SAN=(-f "$HERE/sanitize.sed")
for j in "$MAPS"/zombie_*.json; do [ -f "$j" ] && sed "${SAN[@]}" "$j" > "$APP/Contents/Resources/catalog/$(basename "$j")"; done
[ -f "$MAPS/bo1maps.py" ] && sed "${SAN[@]}" "$MAPS/bo1maps.py" > "$APP/Contents/Resources/catalog/fetch.py"
# --- app del juego (plantilla): motor + MoltenVK dentro, datos en Application Support ---
BREW=$(brew --prefix); G="$APP/Contents/Resources/GameTemplate.app"
mkdir -p "$G/Contents/MacOS" "$G/Contents/Resources/lib"
cp "$ENGINE/out_vk_${OSUF:-p1}_h5/p3" "$G/Contents/Resources/p3"
cp -L "$BREW/lib/libMoltenVK.dylib" "$BREW/lib/libvulkan.1.dylib" "$G/Contents/Resources/lib/"
cat > "$G/Contents/Resources/icd.json" <<'EOI'
{"file_format_version":"1.0.0","ICD":{"library_path":"lib/libMoltenVK.dylib","api_version":"1.4.0","is_portability_driver":true}}
EOI
cat > "$G/Contents/MacOS/Element115" <<'EOG'
#!/bin/bash
R="$(cd "$(dirname "$0")/../Resources" && pwd)"
S="$HOME/Library/Application Support/Element 115"; DEST="${E115_DEST:-$S/gamedata}"; mkdir -p "$S/cache"
export VK_ICD_FILENAMES="$R/icd.json" DYLD_FALLBACK_LIBRARY_PATH="$R/lib" P3_GAMEDATA="$DEST" BO1_MAPS="$DEST/../gamedata_maps"
cd "$S"
export P3_TRACE=off V9_CACHE_DIR="$S/cache/v9" V9_SHADERCACHE="$S/cache/v9_shaders.spvc" V9_MAXTEX=512 V9_MAX_MB=1200 V9_RESMAX_MB=64 V9_VALIDATE=0 \
  P4_WINDOW=1 H10_MANUAL=1 H21_MENU=1 H5_MAP=zombie_pentagon H5_GAME=1 H5_PLAY=1 H5_VIEW=1 H5_PLAY_SHOT=0 H5_PLAY_SECONDS=1000000
exec "$R/p3" > "$S/juego.log" 2>&1
EOG
chmod +x "$G/Contents/MacOS/Element115"
# start.sh del extractor: crea la app del juego en ~/Applications y la abre
cat > "$APP/Contents/Resources/start.sh" <<'EOS'
#!/bin/bash
R="$(cd "$(dirname "$0")" && pwd)"; A="${E115_APPS:-$HOME/Applications}"; mkdir -p "$A"
rm -rf "$A/Element 115.app"; cp -R "$R/GameTemplate.app" "$A/Element 115.app"
exec open "$A/Element 115.app"
EOS
chmod +x "$APP/Contents/Resources/start.sh"
cat > "$APP/Contents/MacOS/Element115" <<'EOS'
#!/bin/bash
R="$(cd "$(dirname "$0")/../Resources" && pwd)"
DEST="${E115_DEST:-$HOME/Library/Application Support/Element 115/gamedata}"
if [ -d "$HOME/Applications/Element 115.app" ] && [ -z "$E115_FORCE" ]; then exec open "$HOME/Applications/Element 115.app"; fi
export E115_START="$R/start.sh" E115_CATALOG="$R/catalog" E115_FETCH="$R/catalog/fetch.py"
exec "$R/Element115Setup"
EOS
chmod +x "$APP/Contents/MacOS/Element115"
# icono: luna sobre cuadrado oscuro, dibujado aqui (sin imagenes del juego)
ICS=$(mktemp -d)/i.iconset; mkdir -p "$ICS"
cat > "$ICS/../icon.swift" <<'EOS'
import AppKit
let out = CommandLine.arguments[1]
for s in [16,32,64,128,256,512,1024] {
  let img = NSImage(size: NSSize(width: s, height: s)); img.lockFocus()
  let r = NSRect(x: 0, y: 0, width: s, height: s).insetBy(dx: CGFloat(s)*0.06, dy: CGFloat(s)*0.06)
  let p = NSBezierPath(roundedRect: r, xRadius: CGFloat(s)*0.22, yRadius: CGFloat(s)*0.22)
  NSGradient(colors: [NSColor(red: 0.10, green: 0.14, blue: 0.12, alpha: 1), NSColor(red: 0.02, green: 0.04, blue: 0.03, alpha: 1)])!.draw(in: p, angle: -90)
  let a: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: CGFloat(s)*0.42, weight: .heavy), .foregroundColor: NSColor(red: 0.45, green: 1, blue: 0.55, alpha: 1)]
  let t = NSAttributedString(string: "115", attributes: a); let z = t.size()
  t.draw(at: NSPoint(x: (CGFloat(s)-z.width)/2, y: (CGFloat(s)-z.height)/2))
  img.unlockFocus()
  let rep = NSBitmapImageRep(data: img.tiffRepresentation!)!
  try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: "\(out)/s\(s).png"))
}
EOS
swiftc -O -o "$ICS/../icon" "$ICS/../icon.swift" && "$ICS/../icon" "$ICS"
cd "$ICS"; for s in 16 32 128 256 512; do cp s$s.png icon_${s}x${s}.png; cp s$((s*2)).png icon_${s}x${s}@2x.png; done
rm -f s*.png; iconutil -c icns "$ICS" -o "$APP/Contents/Resources/AppIcon.icns"
cat > "$APP/Contents/Info.plist" <<'EOS'
<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>CFBundleName</key><string>Element 115</string><key>CFBundleDisplayName</key><string>Element 115</string>
<key>CFBundleExecutable</key><string>Element115</string><key>CFBundleIdentifier</key><string>es.element115.launcher</string>
<key>CFBundleIconFile</key><string>AppIcon</string><key>CFBundlePackageType</key><string>APPL</string><key>CFBundleVersion</key><string>0.1.0</string>
<key>CFBundleShortVersionString</key><string>0.1.0</string><key>NSHighResolutionCapable</key><true/><key>LSMinimumSystemVersion</key><string>12.0</string></dict></plist>
EOS
cp "$APP/Contents/Resources/AppIcon.icns" "$G/Contents/Resources/"
sed -e 's#es.element115.launcher#es.element115.game#' -e 's#<string>0.1.0</string>#<string>0.2.0</string>#g' "$APP/Contents/Info.plist" > "$G/Contents/Info.plist"
codesign --force --deep -s - "$G" 2>/dev/null; codesign --force --deep -s - "$APP" 2>/dev/null
echo "listo: $APP"
