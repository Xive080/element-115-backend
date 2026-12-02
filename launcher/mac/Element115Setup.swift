// Element115Setup.swift: EXTRACTOR previo al menu (Mac). Pantalla del sistema (AppKit), sin ninguna imagen del juego: el motor no puede dibujar
// nada hasta tener sus zonas base, asi que esto va antes de arrancarlo.
//   Origen:  "Juego original" (carpeta del usuario: la de Steam con main/ y zone/) o "Enlace" (cadena que escribe el usuario; no se documenta ni nombra).
//   Accion:  copia lo que el motor necesita a la carpeta de datos (por defecto ~/Library/Application Support/Element 115/gamedata) y muestra la lista de archivos.
//   Idioma:  el motor lee hoy zone/english/en_* y main/localized_English_*: el idioma elegido se copia a esos nombres (zone/<Idioma>/<pfx>_X.ff -> zone/english/en_X.ff).
// Variables: E115_DEST (carpeta de datos), E115_CATALOG (carpeta con zombie_*.json, la lista de ficheros que necesita cada mapa),
//            E115_FETCH (bo1maps.py, solo modo enlace), E115_START (script que arranca el juego al terminar).
// Compilar: swiftc -O -o Element115Setup Element115Setup.swift   (build_mac.sh)
import AppKit

let fm = FileManager.default

struct Catalog {
    // rutas relativas del puerto que necesita algun mapa: "main/iw_00.iwd", "zone/Common/x.ff", "zone/english/en_x.ff", "main/localized_English_iw00.iwd"
    var paths: [String] = []
    var zones: [String] = []
    var perZone: [String: [String]] = [:]   // zona -> rutas main/ y zone/ que necesita
    static func load(_ dir: String) -> Catalog {
        var c = Catalog(); var set = Set<String>()
        for f in ((try? fm.contentsOfDirectory(atPath: dir)) ?? []).sorted() where f.hasPrefix("zombie_") && f.hasSuffix(".json") {
            guard let d = fm.contents(atPath: dir + "/" + f), let j = try? JSONSerialization.jsonObject(with: d) as? [String: Any] else { continue }
            let z = j["zone"] as? String; if let z = z { c.zones.append(z) }
            for e in (j["files"] as? [[String: Any]]) ?? [] { if let p = e["path"] as? String, p.hasPrefix("main/") || p.hasPrefix("zone/") || p == "localization.txt" { set.insert(p); if let z = z { c.perZone[z, default: []].append(p) } } }
        }
        c.paths = set.sorted(); return c
    }
}

func humanSize(_ n: Int64) -> String { ByteCountFormatter.string(fromByteCount: n, countStyle: .file) }

final class Extractor {
    var catalog: Catalog
    var log: (String) -> Void
    var progress: (Double) -> Void
    var cancelled = false
    init(catalog: Catalog, log: @escaping (String) -> Void, progress: @escaping (Double) -> Void) { self.catalog = catalog; self.log = log; self.progress = progress }

    // Idiomas que trae la carpeta del usuario: zone/<Idioma>/ (menos Common)
    static func languages(in src: String) -> [String] {
        ((try? fm.contentsOfDirectory(atPath: src + "/zone")) ?? []).filter { $0 != "Common" && !$0.hasPrefix(".") && fm.fileExists(atPath: src + "/zone/" + $0 + "/") }.sorted()
    }
    static func looksLikeGame(_ src: String) -> Bool { fm.fileExists(atPath: src + "/main") && fm.fileExists(atPath: src + "/zone/Common") }

    // (origen, destino) de cada fichero que hace falta y existe en la carpeta del usuario
    func plan(src: String, lang: String) -> [(String, String)] {
        var out: [(String, String)] = []
        // prefijo de los .ff localizados del idioma (sp_, fr_, ...): el de los ficheros que haya en zone/<Idioma>
        let zl = src + "/zone/" + lang
        let pfx = ((try? fm.contentsOfDirectory(atPath: zl)) ?? []).compactMap { f -> String? in
            guard f.hasSuffix(".ff"), let i = f.firstIndex(of: "_") else { return nil }; return String(f[..<i]) }.first ?? "en"
        for p in catalog.paths {
            if p.hasPrefix("zone/english/en_") {
                let name = String(p.dropFirst("zone/english/en_".count)); let s = zl + "/" + pfx + "_" + name
                if fm.fileExists(atPath: s) { out.append((s, p)) }
            } else if p.hasPrefix("main/localized_English_") {
                let s = src + "/main/" + p.dropFirst("main/".count).replacingOccurrences(of: "localized_English_", with: "localized_" + lang + "_")
                if fm.fileExists(atPath: s) { out.append((s, p)) }
            } else {
                let s = src + "/" + p; if fm.fileExists(atPath: s) { out.append((s, p)) }
            }
        }
        return out
    }

    func extract(src: String, lang: String, dest: String, done: @escaping (Bool) -> Void) {
        DispatchQueue.global(qos: .userInitiated).async {
            let items = self.plan(src: src, lang: lang)
            if items.isEmpty { self.ui("No encuentro ningun archivo del juego en esa carpeta."); DispatchQueue.main.async { done(false) }; return }
            var total: Int64 = 0
            for (s, _) in items { total += ((try? fm.attributesOfItem(atPath: s))?[.size] as? Int64) ?? 0 }
            self.ui("\(items.count) archivos, \(humanSize(total)). Destino: \(dest)")
            var copied: Int64 = 0, ok = 0, skipped = 0, failed = 0
            for (s, rel) in items {
                if self.cancelled { self.ui("Cancelado."); break }
                let d = dest + "/" + rel
                let size = ((try? fm.attributesOfItem(atPath: s))?[.size] as? Int64) ?? 0
                if let a = try? fm.attributesOfItem(atPath: d), (a[.size] as? Int64) == size { skipped += 1; copied += size; self.ui("YA ESTA   \(rel)"); self.progress(Double(copied) / Double(max(total, 1))); continue }
                try? fm.createDirectory(atPath: (d as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
                self.ui("COPIANDO  \(rel)  (\(humanSize(size)))")
                if self.copyFile(s, d, &copied, total) { ok += 1 } else { failed += 1; self.ui("ERROR     \(rel)") }
            }
            self.ui("Terminado: \(ok) copiados, \(skipped) ya estaban, \(failed) con error.")
            if failed == 0 && !self.cancelled { self.linkMaps(dest: dest) }
            DispatchQueue.main.async { done(failed == 0 && !self.cancelled) }
        }
    }

    // Con el enlace los mapas quedan en <gamedata_maps>/<zona>/ y falta la carpeta base (donde esta Five): el motor arranca desde ella.
    // Se crea con enlaces duros a la carpeta de Five (no ocupa espacio de mas).
    func ensureBase(dest: String) {
        if fm.fileExists(atPath: dest + "/zone/Common/code_pre_gfx_mp.ff") { return }
        let five = ((dest as NSString).deletingLastPathComponent) + "/gamedata_maps/zombie_pentagon"
        guard fm.fileExists(atPath: five + "/zone") else { ui("No encuentro Five para crear la carpeta base."); return }
        try? fm.createDirectory(atPath: dest, withIntermediateDirectories: true)
        let p = Process(); p.executableURL = URL(fileURLWithPath: "/bin/cp"); p.arguments = ["-Rl", five + "/.", dest]
        do { try p.run(); p.waitUntilExit() } catch { ui("No se pudo crear la carpeta base."); return }
        ui("Carpeta base lista (Five).")
    }

    // Cada mapa vive en <gamedata_maps>/<zona>/ con la misma estructura que la base. Los ficheros son enlaces duros a los ya copiados
    // (no ocupan espacio de mas). Five se queda en la base. Solo se crea la carpeta de un mapa si estan TODOS sus ficheros.
    func linkMaps(dest: String) {
        let root = ((dest as NSString).deletingLastPathComponent) + "/gamedata_maps"
        for z in catalog.zones.sorted() where z != "zombie_pentagon" {
            let paths = catalog.perZone[z] ?? []
            let missing = paths.filter { !fm.fileExists(atPath: dest + "/" + $0) }
            if !missing.isEmpty { ui("MAPA SIN DATOS  \(z)  (faltan \(missing.count) ficheros)"); continue }
            var n = 0
            for p in paths {
                let d = root + "/" + z + "/" + p
                try? fm.createDirectory(atPath: (d as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
                try? fm.removeItem(atPath: d)
                do { try fm.linkItem(atPath: dest + "/" + p, toPath: d); n += 1 } catch { if (try? fm.copyItem(atPath: dest + "/" + p, toPath: d)) != nil { n += 1 } }
            }
            ui("MAPA LISTO     \(z)  (\(n) ficheros)")
        }
    }

    // copia por trozos para poder mostrar el progreso; se escribe a .part y se renombra al terminar
    func copyFile(_ s: String, _ d: String, _ copied: inout Int64, _ total: Int64) -> Bool {
        guard let inp = FileHandle(forReadingAtPath: s) else { return false }
        let part = d + ".part"; fm.createFile(atPath: part, contents: nil)
        guard let out = FileHandle(forWritingAtPath: part) else { return false }
        defer { try? inp.close(); try? out.close() }
        while true {
            if cancelled { try? fm.removeItem(atPath: part); return false }
            let chunk = inp.readData(ofLength: 4 << 20); if chunk.isEmpty { break }
            out.write(chunk); copied += Int64(chunk.count); progress(Double(copied) / Double(max(total, 1)))
        }
        try? out.synchronize(); try? fm.removeItem(atPath: d)
        do { try fm.moveItem(atPath: part, toPath: d) } catch { return false }
        return true
    }

    // Modo enlace: el descargador del repo (bo1maps.py fetch) con la base que escribio el usuario. Nada de aqui nombra el sitio.
    func fetch(link: String, dest: String, done: @escaping (Bool) -> Void) {
        guard let script = ProcessInfo.processInfo.environment["E115_FETCH"], fm.fileExists(atPath: script) else { ui("Este enlace no se puede usar en esta instalacion."); done(false); return }
        DispatchQueue.global(qos: .userInitiated).async {
            var good = true
            for (i, z) in self.catalog.zones.enumerated() {
                if self.cancelled { break }
                self.ui("MAPA      \(z)")
                let p = Process(); p.executableURL = URL(fileURLWithPath: "/usr/bin/env")
                p.arguments = ["python3", script, "fetch", z, "--root", dest + "/../gamedata_maps"]
                var env = ProcessInfo.processInfo.environment; env["E115_BASE"] = link; p.environment = env
                let pipe = Pipe(); p.standardOutput = pipe; p.standardError = pipe
                pipe.fileHandleForReading.readabilityHandler = { h in
                    if let t = String(data: h.availableData, encoding: .utf8) { for l in t.split(separator: "\n") { self.ui(String(l)) } } }
                do { try p.run(); p.waitUntilExit() } catch { good = false }
                pipe.fileHandleForReading.readabilityHandler = nil
                if p.terminationStatus != 0 { good = false; self.ui("Se para: el enlace no ha funcionado."); break }
                self.progress(Double(i + 1) / Double(max(self.catalog.zones.count, 1)))
            }
            if good && !self.cancelled { self.ensureBase(dest: dest) }
            DispatchQueue.main.async { done(good && !self.cancelled) }
        }
    }
    func ui(_ s: String) { DispatchQueue.main.async { self.log(s) } }
}

final class App: NSObject, NSApplicationDelegate, NSWindowDelegate {
    var win: NSWindow!
    let mode = NSSegmentedControl(labels: ["Juego original", "Enlace"], trackingMode: .selectOne, target: nil, action: nil)
    let field = NSTextField(), lang = NSPopUpButton(), dest = NSTextField(labelWithString: "")
    let choose = NSButton(title: "Elegir carpeta…", target: nil, action: nil), go = NSButton(title: "Extraer", target: nil, action: nil)
    let bar = NSProgressIndicator(), logView = NSTextView(), status = NSTextField(labelWithString: "")
    var extractor: Extractor!
    var running = false
    let destDir: String = ProcessInfo.processInfo.environment["E115_DEST"] ?? (NSHomeDirectory() + "/Library/Application Support/Element 115/gamedata")

    func applicationDidFinishLaunching(_ n: Notification) {
        let catDir = ProcessInfo.processInfo.environment["E115_CATALOG"] ?? (Bundle.main.resourcePath ?? ".") + "/catalog"
        extractor = Extractor(catalog: Catalog.load(catDir), log: { [weak self] s in self?.append(s) }, progress: { [weak self] p in DispatchQueue.main.async { self?.bar.doubleValue = p * 100 } })
        win = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 720, height: 560), styleMask: [.titled, .closable, .miniaturizable], backing: .buffered, defer: false)
        win.title = "Element 115"; win.center(); win.delegate = self
        let title = NSTextField(labelWithString: "Element 115"); title.font = .systemFont(ofSize: 26, weight: .semibold)
        let sub = NSTextField(wrappingLabelWithString: "Antes de empezar hay que preparar los datos del juego. Elige de donde salen."); sub.textColor = .secondaryLabelColor
        mode.selectedSegment = 0; mode.target = self; mode.action = #selector(modeChanged)
        field.placeholderString = "Carpeta de Black Ops (la que contiene main y zone)"; field.lineBreakMode = .byTruncatingMiddle
        choose.target = self; choose.action = #selector(pick); go.target = self; go.action = #selector(start); go.keyEquivalent = "\r"
        lang.target = self; dest.stringValue = "Destino: " + destDir; dest.textColor = .secondaryLabelColor; dest.lineBreakMode = .byTruncatingMiddle
        bar.isIndeterminate = false; bar.minValue = 0; bar.maxValue = 100
        logView.isEditable = false; logView.font = .monospacedSystemFont(ofSize: 11, weight: .regular); logView.backgroundColor = NSColor(white: 0.1, alpha: 1); logView.textColor = NSColor(white: 0.85, alpha: 1)
        let scroll = NSScrollView(); scroll.documentView = logView; scroll.hasVerticalScroller = true; scroll.heightAnchor.constraint(greaterThanOrEqualToConstant: 220).isActive = true
        let row1 = NSStackView(views: [field, choose]); row1.spacing = 8
        let row2 = NSStackView(views: [NSTextField(labelWithString: "Idioma:"), lang, NSView(), go]); row2.spacing = 8
        let stack = NSStackView(views: [title, sub, mode, row1, row2, dest, bar, status, scroll])
        stack.orientation = .vertical; stack.alignment = .leading; stack.spacing = 10; stack.edgeInsets = NSEdgeInsets(top: 22, left: 24, bottom: 22, right: 24)
        for v in [row1, row2, bar, scroll, field] as [NSView] { v.translatesAutoresizingMaskIntoConstraints = false; v.widthAnchor.constraint(equalTo: stack.widthAnchor, constant: v === field ? -100 : -48).isActive = true }
        win.contentView = stack; win.makeKeyAndOrderFront(nil); NSApp.activate(ignoringOtherApps: true)
        lang.addItem(withTitle: "(se detecta al elegir la carpeta)"); lang.isEnabled = false
        detect()
        if let pre = ProcessInfo.processInfo.environment["E115_SRC"] { field.stringValue = pre; fillLanguages(); if ProcessInfo.processInfo.environment["E115_AUTO"] != nil { DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) { self.start() } } }   // pruebas
        append("Catalogo: \(extractor.catalog.paths.count) archivos de \(extractor.catalog.zones.count) mapas.")
    }
    func windowWillClose(_ n: Notification) { extractor.cancelled = true; NSApp.terminate(nil) }

    func append(_ s: String) { logView.textStorage?.append(NSAttributedString(string: s + "\n", attributes: [.font: NSFont.monospacedSystemFont(ofSize: 11, weight: .regular), .foregroundColor: NSColor(white: 0.85, alpha: 1)])); logView.scrollToEndOfDocument(nil) }

    @objc func modeChanged() {
        let orig = mode.selectedSegment == 0
        field.placeholderString = orig ? "Carpeta de Black Ops (la que contiene main y zone)" : "Enlace"
        field.stringValue = ""; choose.isHidden = !orig; lang.isEnabled = orig
    }
    @objc func pick() {
        let p = NSOpenPanel(); p.canChooseDirectories = true; p.canChooseFiles = false; p.prompt = "Elegir"
        if p.runModal() == .OK, let u = p.url { field.stringValue = u.path; fillLanguages() }
    }
    // busca el juego en las rutas habituales de Steam y en los volumenes montados
    func detect() {
        let home = NSHomeDirectory(); var cands = [home + "/Library/Application Support/Steam/steamapps/common/Call of Duty Black Ops"]
        for v in (try? fm.contentsOfDirectory(atPath: "/Volumes")) ?? [] { cands.append("/Volumes/" + v + "/Call of Duty Black Ops"); cands.append("/Volumes/" + v + "/SteamLibrary/steamapps/common/Call of Duty Black Ops") }
        if let f = cands.first(where: { Extractor.looksLikeGame($0) }) { field.stringValue = f; fillLanguages(); append("Encontrado: " + f) }
    }
    func fillLanguages() {
        let src = field.stringValue; lang.removeAllItems()
        if Extractor.looksLikeGame(src) {
            let l = Extractor.languages(in: src); lang.addItems(withTitles: l.isEmpty ? ["English"] : l); lang.isEnabled = true
            if let e = l.firstIndex(of: "English") { lang.selectItem(at: e) }
        } else { lang.addItem(withTitle: "(carpeta no valida)"); lang.isEnabled = false }
    }
    @objc func start() {
        if running { extractor.cancelled = true; return }
        extractor.cancelled = false; running = true; go.title = "Cancelar"; bar.doubleValue = 0
        let finish: (Bool) -> Void = { [weak self] ok in
            guard let self = self else { return }
            self.running = false; self.go.title = "Extraer"; self.status.stringValue = ok ? "Listo." : "No se pudo terminar."
            if ok, let s = ProcessInfo.processInfo.environment["E115_START"] { self.append("Arrancando el juego…"); let p = Process(); p.executableURL = URL(fileURLWithPath: "/bin/bash"); p.arguments = [s]; try? p.run(); NSApp.terminate(nil) }
        }
        if mode.selectedSegment == 0 {
            let src = field.stringValue
            guard Extractor.looksLikeGame(src) else { append("Esa carpeta no es la del juego (falta main o zone/Common)."); finish(false); return }
            extractor.extract(src: src, lang: lang.titleOfSelectedItem ?? "English", dest: destDir, done: finish)
        } else {
            let link = field.stringValue.trimmingCharacters(in: .whitespaces)
            guard !link.isEmpty else { append("Escribe el enlace."); finish(false); return }
            extractor.fetch(link: link, dest: destDir, done: finish)
        }
    }
}

let app = NSApplication.shared; let delegate = App(); app.delegate = delegate; app.setActivationPolicy(.regular); app.run()
