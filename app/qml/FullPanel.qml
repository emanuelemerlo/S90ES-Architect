import QtQuick
import QtQuick.Controls

// Pannello completo dello strumento (specifica 09). Stessa disposizione del prototipo sulla
// tela: coordinate in un riquadro 2000 × 600 ricavato dalle foto, con la zona dei comandi
// allargata (×1,45) e alzata (×1,6) per non sovrapporre le scritte.
Item {
    id: root
    implicitWidth: 1400
    implicitHeight: width * 0.3
    readonly property real u: width / 2000      // pixel per unità

    // Stato del pannello
    property string mode: "VOICE"
    property string group: "PAN/SEND"
    property int bank: 0          // indice in presets.banks
    property int program: 0
    // Ogni modo ricorda il suo programma (bug 4, 7): passando a PERFORM il display mostra la
    // Performance, non la Voice di prima
    property var modePrograms: ({ "VOICE": 0, "PERFORM": 0, "MASTER": 0, "MULTI/SEQPLAY": 0 })
    // Dopo un cambio di modo, finché lo strumento non dice che cosa ha scelto: niente programma ricordato
    // dall'app (sarebbe un'altra selezione, senza motivo apparente), ma «Lettura dallo strumento…»
    property bool readingMode: false
    function startReading() { readingMode = true; liveName = qsTr("Reading from the instrument…") }
    readonly property int modeCode: mode === "PERFORM" ? 0x40 : mode === "MASTER" ? 0x7F : mode === "MULTI/SEQPLAY" ? 0x41 : 0
    // Master: il modo che la memoria richiama (Voice, Performance o Multi), se la libreria lo sa (bug 3)
    readonly property string masterRecall: { librarian.modified; librarian.fileName; librarian.mirrorRevision; return mode === "MASTER" ? librarian.masterMode(program) : "" }
    readonly property string masterRecallText: { librarian.modified; librarian.fileName; librarian.mirrorRevision; return mode === "MASTER" ? librarian.masterRecallText(program) : "" }
    // Nome letto dallo strumento quando la posizione in memoria non si è trovata (allineamento all'avvio)
    property string liveName: ""
    function displayName() {
        presets.revision; librarian.modified; librarian.fileName; librarian.mirrorRevision
        if (liveName !== "") return liveName
        if (mode === "VOICE") return presets.name(bank, program)
        var n = librarian.instrumentLabel(modeCode, program)   // copia dello strumento, poi libreria aperta
        var label = mode === "PERFORM" ? "PERF" : mode === "MASTER" ? "MASTER" : "MULTI"
        return n !== "" ? n : label + " " + String(program + 1).padStart(3, "0")
    }
    readonly property bool arpeggio: midi.arpeggio   // Arp Switch della patch scelta sullo strumento
    property bool bypass: false
    property bool mute: false
    // TRACK SELECT (PAN-40): i tasti 1-16 scelgono il canale della tastiera (in MULTI la parte da suonare);
    // esclude MUTE, come sullo strumento
    property bool trackSelect: false
    property string hint: ""
    // Modo EDIT: il pannello lavora sull'editor del tipo in uso (stato condiviso con la scheda Editor)
    property bool editing: false
    readonly property var editor: mode === "PERFORM" ? perfEditor : mode === "MASTER" ? masterEditor
                                : mode === "MULTI/SEQPLAY" ? multiEditor
                                : mode === "VOICE" ? (presets.isDrum(bank) ? drumEditor : voiceEditor) : null
    readonly property var ef: editor ? editor.editFocus : ({})
    onEditorChanged: editing = false
    // INFORMATION in EDIT: il display spiega il parametro scelto; qualsiasi altro tasto lo chiude
    property bool info: false
    onEditingChanged: info = false
    // Pagine di INFORMATION (20/12/2026): la prima con parametro e valori, le altre con la descrizione;
    // data dial e DEC/INC girano pagina, le frecce passano a un altro parametro con le informazioni aperte
    property int infoPage: 0
    property int infoPages: 1
    onInfoChanged: infoPage = 0
    onParamInfoChanged: infoPage = 0
    function infoTurn(d) { infoPage = Math.max(0, Math.min(infoPages - 1, infoPage + (d > 0 ? 1 : -1))) }
    readonly property var paramInfo: { if (!info || !editor) return ({}); editor.revision; editor.selected
        return editor.selected ? editor.paramInfo(editor.selected, editor.instanceIndex, appSettings.effectiveLanguage) : ({}) }
    // SF1-SF5 fuori da EDIT: i cinque tipi di arpeggio assegnati alla Voice, Performance o Multi
    // (ARP SF1-SF5 Assign Type); premere un SF lo rende il tipo in uso (ARP Type), come sullo strumento
    readonly property string arpBase: !editor ? "" : ({ voice: "4070", drum: "4670", performance: "3000", multi: "3600" })[editor.kind] || ""
    function arpType(v) { return v >= 8192 && v <= 8447 ? 1787 + v - 8192 : v >= 0 && v <= 1786 ? v : -1 }   // assegnato → tipo in uso
    readonly property var arpSlots: {
        if (arpBase === "" || !editor.hasVoice) return []
        editor.revision
        var main = editor.paramInfo(arpBase + "14", 0, "").value, r = []
        for (var i = 0; i < 5; i++) {
            var t = arpType(editor.paramInfo(arpBase + (0x2A + 2 * i).toString(16).toUpperCase(), 0, "").value)
            r.push({ type: t, current: t >= 0 && t === main })
        }
        return r
    }
    property var sliders: ({ "PAN/SEND": [64, 0, 0, 64], "TONE": [64, 64, 64, 64], "ASSIGN": [64, 64, 64, 64],
                             "ARP FX": [64, 64, 64, 64], "MEF": [64, 64, 64, 64], "EQ": [64, 64, 64, 64], "VOLUME": [100, 100, 100, 100] })
    property int slidersVersion: 0
    // Valori noti: letti dalla patch, mossi sullo strumento o nell'app. Gli altri si vedono attenuati:
    // l'app non può sapere dove sono gli slider fisici (non motorizzati), e i valori iniziali erano
    // presi per la posizione vera (prove dell'8/12/2026)
    property var sliderKnown: ({})
    function markKnown(g, i) { var k = sliderKnown; k[g + i] = true; sliderKnown = k }

    readonly property int grp: Math.floor(program / 16)
    readonly property int num: program % 16

    // Control Change dei Control slider dove è documentato; null = Parameter Change da verificare (PAN-05).

    Connections {
        target: midi
        function onNoteEvent(note, on, source) { keys.setNote(note, on, source) }
        function onPitchBendEvent(v, source) { pb.value = v }
        function onModulationEvent(v, source) { mod.value = v }
        function onProgramEvent(b, p, source) {
            if (source === "app") return
            // In MASTER lo strumento trasmette il programma che il master richiama: decide l'allineamento
            if (root.mode === "MASTER" && source === "instrument") return
            root.liveName = ""
            // In PERFORM lo strumento manda solo programmi del modo (63/64): una voce vuol dire che è tornato in VOICE
            // (anche da UTILITY: un programma suonato vuol dire che si è tornati a suonare in VOICE)
            if (root.mode === "PERFORM" || root.mode === "UTILITY") onModeEvent("VOICE")
            root.bank = b; root.program = p
            // Il programma è appena arrivato: niente «Lettura dallo strumento…» lasciata da onModeEvent
            root.readingMode = false; root.liveName = ""
        }
        // Slider mossi sullo strumento
        function onSliderEvent(g, i, v) { root.sliders[g][i] = v; root.markKnown(g, i); root.slidersVersion++ }
        // Patch letta dallo strumento: gli slider legati a un parametro mostrano il valore della patch
        function onCurrentPatchRead() {
            for (var g in root.sliders)
                for (var i = 0; i < 4; i++) { var v = midi.sliderValue(g, i); if (v >= 0) { root.sliders[g][i] = v; root.markKnown(g, i) } }
            root.slidersVersion++
        }
        function onModeProgramEvent(m, p) {
            if (root.mode === "MASTER") return   // vedi sopra: in MASTER decide l'allineamento
            onModeEvent(m); root.program = p; root.liveName = ""; root.readingMode = false
        }
        // All'avvio l'app si allinea allo strumento: modo e programma scelti lì
        function onInstrumentCurrent(m, b, n, name) {
            var changed = m !== root.mode || n !== root.program || root.readingMode
            root.readingMode = false
            if (m !== root.mode) {
                var mp = root.modePrograms; mp[root.mode] = root.program; root.modePrograms = mp
                root.mode = m
            }
            if (m === "VOICE" && b >= 0) root.bank = b
            if (n >= 0) root.program = n
            root.liveName = n >= 0 ? "" : name
            if (changed || n < 0) root.say(n >= 0 ? qsTr("Aligned with the instrument: %1 %2").arg(m).arg(root.displayName())
                            : librarian.mirrorInfo().positions === 0
                              ? qsTr("Aligned with the instrument: %1 “%2”. To see the position, read the instrument's memory once (click the data dial, or the ⋯ button in the Librarian)").arg(m).arg(name)
                              : qsTr("Aligned with the instrument: %1 “%2” (position not found)").arg(m).arg(name))
        }
        function onSyncFailed(reason) {
            if (!root.readingMode) return
            root.readingMode = false
            root.liveName = qsTr("Not read from the instrument")
            root.say(qsTr("%1: could not read what is chosen on the instrument (%2). Choose a program, or use Align with the instrument.").arg(root.mode).arg(reason))
        }
        // Modo cambiato dall'app fuori dal pannello (il player passa a MULTI): il pannello lo segue subito.
        // Durante il brano lo strumento non si rilegge, quindi il nome arriva allo Stop
        function onModeRequested(m) {
            if (m === root.mode) return
            var mp = root.modePrograms; mp[root.mode] = root.program; root.modePrograms = mp
            root.mode = m; root.program = root.modePrograms[m] || 0
            // Mentre un brano suona lo strumento non si rilegge: il nome arriva allo Stop
            if (player.state === "playing") { root.readingMode = false; root.liveName = qsTr("Read when the song stops") }
            else if (midi.online) root.startReading()
            root.say(qsTr("Mode changed by the app: %1").arg(m))
        }
        // Modo cambiato dai tasti dello strumento, se lo strumento lo trasmette (bug 6)
        function onModeEvent(m) {
            if (m === root.mode) return
            var mp = root.modePrograms; mp[root.mode] = root.program; root.modePrograms = mp
            root.mode = m; root.program = root.modePrograms[m] || 0; root.liveName = ""
            if (midi.online) root.startReading()
            root.say(qsTr("Mode changed on the instrument: %1").arg(m))
        }
    }

    // EDIT acceso prima che la voce arrivi dallo strumento: appena c'è, un parametro già scelto
    Connections {
        target: root.editor
        ignoreUnknownSignals: true
        function onVoiceChanged() { if (root.editing && root.editor.hasVoice && !root.ef.param) root.editor.moveSelection(1) }
    }

    signal browseRequested()
    signal instrumentSettingsRequested()   // [UTILITY]: impostazioni dello strumento
    signal categorySearchRequested(string category)   // finestra Category Search (bug 2)   // vista con tutti i suoni del banco (SoundGrid, nella finestra principale)
    function select(b, p) {
        if (b < 0 || mode === "UTILITY") return
        liveName = ""
        readingMode = false
        // PERFORM, MASTER, MULTI: memorie USER del modo (128, 128, 64), ognuna con il suo messaggio
        if (mode !== "VOICE") {
            var m = mode === "MULTI/SEQPLAY" ? 64 : 128
            program = ((p % m) + m) % m
            midi.selectModeProgram(mode, program, displayName())
            return
        }
        var n = Math.max(1, presets.size(b))
        bank = b
        program = ((p % n) + n) % n
        midi.selectProgram(bank, program, "panel")
    }
    function bankIndex(name) { return presets.banks.indexOf(name) }
    function say(t) { hint = t }

    // ---- Geometria (come Pannello.dc.html) ----
    readonly property var zones: ({ A: [640, 75, 260 / 789, 210 / 636], B: [895, 120, 345 / 1044, 155 / 468], C: [1230, 75, 370 / 1119, 200 / 606] })
    readonly property real kx: 1.45
    readonly property real ky: 1.6
    readonly property real fs: kx / 1.35
    function at(z, cx, cy) {
        var q = zones[z]
        return [250 + (q[0] + cx * q[2] - 640) * kx, 50 + (q[1] + cy * q[3] - 75) * ky]
    }

    readonly property var layout: build(mode, group, bank, program, arpeggio, bypass, mute || trackSelect, editing,
                                        editor ? editor.instanceIndex : 0, editor ? editor.instancePage : false,
                                        editor ? editor.silenced : [])
    // MUTE: sullo strumento il tasto non trasmette niente (prove del 4/12/2026), quindi l'app fa da sé:
    // con MUTE acceso i tasti numerici accendono e spengono le parti (PERFORM 1-4, MULTI 1-16) mandando
    // il volume della parte a 0 e poi al valore della patch. Il LED acceso = parte che suona.
    readonly property int muteParts: mode === "PERFORM" ? 4 : mode === "MULTI/SEQPLAY" ? 16 : 0
    function partMuted(n) { return editor && editor.muted.indexOf(n) >= 0 }

    function build() {
        var texts = [], buttons = [], leds = [], boxes = [], syms = []
        const orange = "#ff8f2a"
        var red = "#6b2a31", dim = "#b4b5b9", line = "#d4d5d8"
        function T(z, cx, cy, s, c, f) { var p = at(z, cx, cy); texts.push({ x: p[0], y: p[1], s: s, c: c || "#d6d7da", f: (f || 0.31) * fs }) }
        function B(z, cx, cy, title, action, o) {
            o = o || {}
            var p = at(z, cx, cy), w = (o.w || 19) * kx, h = (o.h || 12) * ky
            buttons.push({ x: p[0] - w / 2, y: p[1] - h / 2, w: w, h: h, title: title, action: action || "", off: !!o.off,
                           lit: !!o.lit, light: !!o.light, ghost: !!o.ghost })
        }
        // Due colori come sullo strumento: verde (modi, banchi, gruppi) e arancione (tutti gli altri: MASTER,
        // UTILITY, FILE, EDIT, JOB, STORE, REMOTE, EFFECT BYPASS, ARPEGGIO, CATEGORY SEARCH, TRACK SELECT,
        // MUTE/SOLO, tasti 1-16). Di serie arancione.
        function L(z, cx, cy, on, color) { var p = at(z, cx, cy); leds.push({ x: p[0], y: p[1], on: on, c: color || orange }) }
        function BOX(z, cx, cy, cw, ch, c) { var p = at(z, cx, cy), q = zones[z]; boxes.push({ x: p[0], y: p[1], w: cw * q[2] * kx, h: ch * q[3] * ky, c: c }) }

        // Serigrafie dei connettori posteriori lungo il bordo dietro, a sinistra (foto del 20/12/2026): solo
        // estetica. Posizioni in unità del pannello, dalle proporzioni della foto; riga del gruppo, nome del
        // gruppo, poi i connettori (sotto SUSTAIN, separato da una riga, FOOT PEDAL)
        function RT(x, y, s, f) { texts.push({ x: x, y: y, s: s, c: "#d6d7da", f: (f || 0.27) * fs }) }
        function RL(x0, x1, y) { boxes.push({ x: x0, y: y, w: x1 - x0, h: 0.9, c: line }) }
        function px(v) { return 70 + (v - 740) * 0.524 }   // dalla foto al pannello
        ;[["FOOT CONTROLLER", 740, 900, [["1", 762], ["2", 870]]], ["FOOT SWITCH", 908, 1045, [["SUSTAIN", 936], ["ASSIGNABLE", 1020]]],
          ["", 0, 0, [["BREATH", 1125]]], ["MIDI", 1205, 1560, [["IN", 1265], ["OUT", 1390], ["THRU", 1505]]],
          ["USB", 1580, 1795, [["TO HOST", 1640], ["TO DEVICE", 1742]]]].forEach(function(g) {
            if (g[0] !== "") { RL(px(g[1]), px(g[2]), 14); RT((px(g[1]) + px(g[2])) / 2, 21.5, g[0]) }
            g[3].forEach(function(c) { RT(px(c[1]), 30, c[0]) })
        })
        RL(px(936) - 11, px(936) + 11, 34.8); RT(px(936), 39.5, "FOOT PEDAL")

        // Zona A: Control function e Control slider
        var groups = { "PAN/SEND": [["PAN", "REVERB", "CHORUS", "TEMPO"], [43]], "ASSIGN": [["ASSIGN A", "ASSIGN B", "ASSIGN 1", "ASSIGN 2"], [43, 113]],
                       "TONE": [["CUTOFF", "RESONANCE", "ATTACK", "RELEASE"], [113]], "ARP FX": [["SWING", "GATETIME", "VELOCITY", "UNIT MULTIPLY"], [185]],
                       "MEF": [["MEF 1", "MEF 2", "MEF 3", "MEF 4"], [185, 258]], "EQ": [["LOW", "LOW MID", "HIGH MID", "HIGH"], [258]],
                       "VOLUME": [["VOLUME 1", "VOLUME 2", "VOLUME 3", "VOLUME 4"], [297]] }
        var rowY = { "PAN/SEND": 43, "ASSIGN": 77, "TONE": 113, "ARP FX": 185, "MEF": 222, "EQ": 258, "VOLUME": 297 }
        ;[["PAN/SEND", 43], ["TONE", 113], ["ARP FX", 185], ["EQ", 258]].forEach(function(g) { BOX("A", 35, g[1] - 11, 120, 22, red); T("A", 95, g[1], g[0]) })
        T("A", 95, 77, "ASSIGN", null, 0.3); T("A", 95, 222, "MEF", null, 0.3)
        // Come sullo strumento (foto frontale): dalla scritta una linea orizzontale arriva a un'asta verticale
        // centrata sui due tasti, con una punta di freccia verso ciascun tasto. ASSIGN e MEF si scelgono
        // premendo i due tasti insieme; nell'app si clicca la scritta o la linea.
        ;[[43, 113, 77], [185, 258, 222]].forEach(function(r) {
            var top = r[0] + 22, bot = r[1] - 22, mid = (top + bot) / 2, bx = 190
            BOX("A", 124, mid - 1.3, bx - 124, 2.6, line)             // dalla scritta all'asta
            BOX("A", bx - 1.1, top + 4, 2.2, bot - top - 8, line)     // asta tra i due tasti
            ;[1.6, 3.6, 5.6, 7.6].forEach(function(w, k) {            // punte: verso l'alto e verso il basso
                BOX("A", bx - 0.6 - w / 2, top + k * 1.6, w, 1.7, line)
                BOX("A", bx - 0.6 - w / 2, bot - k * 1.6 - 1.7, w, 1.7, line)
            })
            B("A", 150, mid, r[2] === 77 ? qsTr("ASSIGN: PAN/SEND and TONE together") : qsTr("MEF: ARP FX and EQ together"),
              "group:" + (r[2] === 77 ? "ASSIGN" : "MEF"), { w: 44, h: 9, ghost: true })
        })
        ;[["PAN/SEND", 43], ["TONE", 113], ["ARP FX", 185], ["EQ", 258]].forEach(function(g) { B("A", 190, g[1], g[0], "group:" + g[0], { w: 18 }) })
        BOX("A", 685, 211, 60, 22, red); T("A", 713, 222, "VOLUME"); B("A", 713, 258, "VOLUME", "group:VOLUME", { w: 18 })
        BOX("A", 713, 280, 2, 18, line); BOX("A", 668, 296, 47, 2, line)
        var lit = groups[group][1]
        ;[43, 113, 185, 258].forEach(function(y) { L("A", 252, y, lit.indexOf(y) >= 0, "#c8f04a") })   // verdi, come sullo strumento
        L("A", 252, 297, lit.indexOf(297) >= 0, "#c8f04a")
        // Parentesi bordeaux che uniscono i LED di PAN/SEND–TONE e di ARP FX–EQ
        ;[[43, 113], [185, 258]].forEach(function(r) { BOX("A", 232, r[0], 1.6, r[1] - r[0], red); BOX("A", 232, r[0], 10, 1.6, red); BOX("A", 232, r[1], 10, 1.6, red) })
        Object.keys(groups).forEach(function(g) {
            groups[g][0].forEach(function(s, i) {
                if (g === "VOLUME") BOX("A", 265 + i * 103, 287, 95, 21, red)
                T("A", 312 + i * 103, rowY[g], s, group === g ? "#ffffff" : dim, 0.28)
            })
        })
        ;["MASTER VOLUME", "ZONE 1", "ZONE 2", "ZONE 3", "ZONE 4"].forEach(function(s, i) {
            if (i) BOX("A", 265 + (i - 1) * 103, 600, 95, 24, red)
            T("A", i ? 312 + (i - 1) * 103 : 155, 612, s)
        })
        // Scale stampate come sullo strumento: prima e ultima riga più spesse, le altre sottili;
        // i cursori VOLUME 1–4 hanno le tacche solo a sinistra, con tre righe lunghe in comune
        for (var i = 0; i < 16; i++) BOX("A", 35, 335 + i * 15.5, 225, i === 0 || i === 15 ? 2.6 : 1.2, "#c9cacd")
        ;[[345, 2.6], [438, 1.2], [530, 2.6]].forEach(function(r) { BOX("A", 265, r[0], 405, r[1], "#c9cacd") })
        for (var z = 0; z < 4; z++) {
            for (var t = 1; t < 12; t++) if (t !== 6) BOX("A", 280 + z * 103, 345 + t * 15.4, 22, 1.2, "#b4b5b9")
            BOX("A", 360 + z * 103, 300, 1.6, 300, "#6b2a31")   // cornice bordeaux della zona
        }

        // Zona B: display, F e SF, data dial
        ;["SF1", "SF2", "SF3", "SF4", "SF5", "INFORMATION"].forEach(function(s, i) { var x = 200 + i * 88; T("B", x, 290, s, null, i === 5 ? 0.25 : 0.31); B("B", x, 320, s, "app:" + s) })
        ;["F1", "F2", "F3", "F4", "F5", "F6"].forEach(function(s, i) {
            var x = 157 + i * 88
            BOX("B", x - 42, 352, 84, 45, red)
            BOX("B", x - 1, 188, 1.6, 164, red)
            T("B", x, 366, s); B("B", x, 398, s, "app:" + s)
        })
        T("B", 60, 352, "◐", "#d6d7da", 0.5)
        T("B", 805, 205, "DEC/NO"); B("B", 805, 238, "DEC/NO", "dec")
        T("B", 958, 205, "INC/YES"); B("B", 958, 238, "INC/YES", "inc")
        B("B", 882, 278, qsTr("Cursor up"), "cursor:-1", { w: 16 }); B("B", 805, 318, qsTr("Cursor left"), "cursor:-1", { w: 16 })
        B("B", 958, 318, qsTr("Cursor right"), "cursor:1", { w: 16 }); B("B", 882, 356, qsTr("Cursor down"), "cursor:1", { w: 16 })
        T("B", 882, 240, "▲"); T("B", 882, 395, "▼"); T("B", 755, 318, "◀"); T("B", 1008, 318, "▶")
        T("B", 805, 362, "EXIT"); B("B", 805, 398, "EXIT", "app:EXIT"); T("B", 958, 362, "ENTER"); B("B", 958, 398, "ENTER", "app:ENTER"); T("B", 958, 428, "EXECUTE")

        // Zona C: MODE e PROGRAM
        T("C", 145, 35, "MODE", null, 0.42); T("C", 680, 35, "PROGRAM", null, 0.42); BOX("C", 25, 45, 1065, 2, "#7a2f37")
        function modeBtn(s, x, y) {
            var m = s.replace("\n", "")
            // In MASTER restano accesi anche VOICE, PERFORM o MULTI secondo la memoria richiamata
            var on = mode === m || (mode === "MASTER" && masterRecall === m)
            T("C", x + 8, y, s, null, 0.28); L("C", x - 30, y, on, s === "UTILITY" || m === "MASTER" ? orange : "#c8f04a")
            B("C", x, y + 35, m, "mode:" + m, { lit: on })
        }
        modeBtn("VOICE", 78, 190); modeBtn("PERFORM", 152, 190); modeBtn("MASTER", 227, 190)
        // Strisce dei comandi di riproduzione: simboli disegnati come percorsi (Canvas), non caratteri: su
        // Windows ⏮ diventava un'emoji, e fatti di rettangoli si rompevano all'arrotondamento dei pixel
        function SYM(z, cx, cy, k) { var p = at(z, cx, cy), w = (k === "rew" || k === "ff" || k === "top") ? 9 : 5.4; syms.push({ x: p[0] - w / 2, y: p[1] - 2.7, w: w, h: 5.4, k: k }) }
        BOX("C", 36, 252, 232, 18, "#c9cacd")
        SYM("C", 78, 261, "stop"); SYM("C", 153, 261, "play"); SYM("C", 227, 261, "rec")
        modeBtn("MULTI/\nSEQPLAY", 78, 293)
        T("C", 160, 293, "FILE", null, 0.28); L("C", 122, 293, false); B("C", 152, 328, qsTr("FILE: not needed, files are the computer's"), "", { off: true })
        modeBtn("UTILITY", 227, 293)
        BOX("C", 36, 356, 232, 18, "#c9cacd")
        SYM("C", 78, 365, "top"); SYM("C", 153, 365, "rew"); SYM("C", 227, 365, "ff")
        // Linea verticale a sinistra: parte dalla prima striscia, tocca la seconda e finisce verso REMOTE
        BOX("C", 25, 261, 2, 238, line)
        BOX("C", 25, 260, 11, 2, line); BOX("C", 25, 364, 11, 2, line); BOX("C", 25, 497, 11, 2, line)
        ;[["EDIT", 78], ["JOB", 152], ["STORE", 227]].forEach(function(e) { T("C", e[1], 397, e[0]); if (e[0] === "EDIT") L("C", 48, 397, editing); B("C", e[1], 432, e[0], "app:" + e[0], { lit: e[0] === "EDIT" && editing }) })
        T("C", 78, 463, "COMPARE")
        // LED e scritta di ogni pulsante restano nei 75 punti tra un pulsante e l'altro, senza toccare
        // il LED del pulsante accanto (misurato sulle scritte: REMOTE e BYPASS circa 52, ARPEGGIO circa 70)
        T("C", 86, 497, "REMOTE", null, 0.25); L("C", 47, 497, false); B("C", 78, 533, qsTr("REMOTE: controls external software, not this application"), "", { off: true, light: true })
        T("C", 162, 497, "EFFECT\nBYPASS", null, 0.25); L("C", 122, 497, bypass); B("C", 152, 533, qsTr("EFFECT BYPASS: only on the instrument (it sends nothing and has no MIDI message)"), "", { off: true })
        T("C", 250, 497, "ARPEGGIO", null, 0.25); L("C", 204, 497, arpeggio); B("C", 227, 533, "ARPEGGIO", "arpeggio", { lit: arpeggio })
        var bname = presets.banks[bank] || ""
        // Ogni banco ha la sua targhetta bordeaux; il tasto ne copre la parte bassa
        ;[["USER 1", 422, "USER1"], ["USER 2", 497, "USER2"]].forEach(function(e) { BOX("C", e[1] - 34, 75, 67, 62, red); T("C", e[1] + 6, 88, e[0]); L("C", e[1] - 30, 88, bname === e[2], "#c8f04a"); B("C", e[1], 122, e[0], "bank:" + e[2], { lit: bname === e[2] }) })
        // Linee da DRUM KITS, come sullo strumento: il tronco sale dal riquadro di DRUM KITS fino all'altezza
        // del tasto USER 1 e arriva di fianco al riquadro USER; un ramo più in basso scende su PRE 1 e GM
        BOX("C", 320, 121, 2, 54, line)
        BOX("C", 320, 121, 68, 2, line)
        BOX("C", 320, 165, 402, 2, line); BOX("C", 420, 165, 2, 10, line); BOX("C", 720, 165, 2, 10, line)
        // DRUM KITS nel suo riquadro bordeaux, unito in basso a quello di PRE 1 – GM
        BOX("C", 283, 175, 84, 62, red); BOX("C", 366, 223, 23, 14, red)
        var drum = presets.isDrum(bank)
        T("C", 330, 190, "DRUM\nKITS"); L("C", 295, 185, drum, "#c8f04a"); B("C", 325, 228, "DRUM KITS", "drum", { lit: drum }); T("C", 325, 262, "FAVORITES")
        ;[["PRE 1", "PRE1"], ["PRE 2", "PRE2"], ["PRE 3", "PRE3"], ["PRE 4", "PRE4"], ["GM", "GM"], ["PLG 1", ""], ["PLG 2", ""], ["PLG 3", ""]].forEach(function(e, i) {
            var x = 422 + i * 74.3, on = bname === e[1] || (drum && e[1] === "PRE1" && bname === "DR PRE") || (drum && e[1] === "GM" && bname === "DR GM")
            BOX("C", x - 34, 175, 67, 62, red)
            T("C", x + 6, 192, e[0]); L("C", x - 28, 192, on, "#c8f04a")
            B("C", x, 228, "Bank " + e[0], e[1] ? "bank:" + e[1] : "", { lit: on, off: !e[1] })
        })
        ;["A. PIANO", "KEYBOARD", "ORGAN", "GUITAR/\nPLUCKED", "BASS", "STRINGS", "BRASS", "REED/PIPE"].forEach(function(s, i) { T("C", 422 + i * 74.3, 265, s, dim, 0.26) })
        ;["SLOT 1", "SLOT 2", "SLOT 3"].forEach(function(s, i) { var x = 795 + i * 74; T("C", x + 6, 125, s); L("C", x - 28, 125, false, "#c8f04a"); BOX("C", x, 135, 2, 40, line) })
        T("C", 1038, 190, "CATEGORY\nSEARCH"); L("C", 1038, 160, false); B("C", 1038, 228, "CATEGORY SEARCH", "app:CATEGORY SEARCH")
        BOX("C", 980, 262, 58, 2, line); BOX("C", 1036, 246, 2, 18, line); BOX("C", 995, 262, 2, 98, line); BOX("C", 980, 358, 17, 2, line)
        "ABCDEFGH".split("").forEach(function(s, i) { var x = 422 + i * 74.3; T("C", x + 6, 297, s, "#e8e8ea", 0.44); L("C", x - 28, 297, i === grp, "#c8f04a"); B("C", x, 330, "Group " + s, "group#" + i, { lit: i === grp }) })
        ;["SYN LEAD", "SYN PAD/\nCHOIR", "SYN COMP", "CHROMATIC\nPERCUSSION", "DRUM/\nPERCUSSION", "SE", "MUSICAL FX", "COMBI"].forEach(function(s, i) { T("C", 422 + i * 74.3, 366, s, dim, 0.24) })
        for (var n = 0; n < 16; n++) {
            var x = 422 + (n % 8) * 74.3, y = n < 8 ? 398 : 500
            T("C", x + 6, y, String(n + 1), "#e8e8ea", 0.44)
            var on = trackSelect && !editing ? n === midi.trackChannel - 1
                   : mute && !editing ? (n < muteParts && editor && editor.hasVoice && editor.silenced.indexOf(n) < 0)
                   : editing && editor ? (editor.instancePage && n - 8 === editor.instanceIndex) : n === num
            L("C", x - 28, y, on); B("C", x, y + 34, "Number " + (n + 1), "number#" + n, { lit: on })
        }
        // COMMON non ha un tasto suo: in EDIT lo fa DRUM KITS, come dice la linea bordeaux che li unisce
        BOX("C", 324, 272, 1.6, 180, red)
        BOX("C", 290, 452, 70, 22, red); T("C", 325, 463, "COMMON")
        BOX("C", 360, 462, 82, 1.6, red); BOX("C", 630, 462, 90, 1.6, red)
        T("C", 535, 463, "ELEMENT / PERF. PART / ZONE"); BOX("C", 380, 475, 600, 2, line)
        T("C", 1046, 400, "TRACK\nSELECT"); L("C", 1010, 400, trackSelect); B("C", 1038, 432, "TRACK SELECT", "trackselect", { lit: trackSelect })
        T("C", 1046, 500, "MUTE"); L("C", 1010, 500, mute); B("C", 1038, 535, "MUTE", "mute", { lit: mute }); T("C", 1038, 568, "SOLO")
        BOX("C", 985, 432, 2, 95, line)

        var contrast = at("B", 60, 398)
        var lcdA = at("B", 110, 25), lcdB = at("B", 645, 185), dA = at("B", 800, 25), dB = at("B", 962, 25)
        var sfX = [0, 1, 2, 3, 4].map(function(i) { return at("B", 200 + i * 88, 0)[0] })   // centri dei tasti SF1-SF5
        return { texts: texts, buttons: buttons, leds: leds, boxes: boxes, syms: syms, sfX: sfX,
                 lcd: { x: lcdA[0], y: lcdA[1], w: lcdB[0] - lcdA[0], h: lcdB[1] - lcdA[1] },
                 dial: { x: dA[0], y: dA[1], w: dB[0] - dA[0] }, contrast: { x: contrast[0], y: contrast[1] },
                 // Corsa dei cursori: la riga del cappuccio va dalla riga spessa in basso (0) a quella in alto (127)
                 sliderX: [190, 312, 415, 518, 620].map(function(cx, i) { var t = at("A", cx, i ? 346.3 : 336.3), b = at("A", cx, i ? 531.3 : 568.8); return { x: t[0], top: t[1], bottom: b[1] } }) }
    }

    function act(a, title) {
        if (a === "") { say(title); return }
        var p = a.split(/[:#]/)
        if (a !== "app:INFORMATION" && !(info && (a === "dec" || a === "inc" || p[0] === "cursor"))) info = false
        if (editAct(a, p)) return
        if (p[0] === "group" && a.indexOf("group:") === 0) {
            // Ogni tasto sceglie il suo gruppo; ASSIGN e MEF (i due tasti insieme) dalla scritta tra i tasti
            group = p[1]
            say(qsTr("Control sliders: %1").arg(group))
        } else if (a.indexOf("group#") === 0) {
            select(bank, Number(p[1]) * 16 + num)
        } else if (a.indexOf("number#") === 0 && trackSelect) {
            var kc = Number(p[1]) + 1
            midi.setKeyboardChannel(kc)
            // Con un brano aperto nel player la tastiera mostra le note di quel canale (17/12/2026)
            if (player.loaded) player.keyboardChannel = kc - 1
            // In MULTI la parte da suonare: il mixer la evidenzia. Se la parte riceve su un altro canale
            // suona quella che riceve su questo, come avvisa il manuale dello strumento
            var rx = ""
            if (mode === "MULTI/SEQPLAY" && editor && editor.hasVoice) {
                editor.instanceIndex = kc - 1
                var ps = editor.partSummary().filter(function(q) { return q.index === kc - 1 })[0]
                if (ps && ps.channel && !isNaN(Number(ps.channel)) && Number(ps.channel) !== kc) rx = qsTr(" Part %1 receives on channel %2: the part that receives on %3 plays.").arg(kc).arg(ps.channel).arg(kc)
            }
            // Solo la tastiera dell'app: lo strumento tiene il suo TRACK SELECT (18/12/2026)
            // Fuori da MULTI lo strumento ascolta solo il canale di base: la tastiera resta lì (18/12/2026)
            say((mode === "MULTI/SEQPLAY" ? qsTr("TRACK SELECT: part %1, the app's keyboard plays on channel %1.").arg(kc)
                                          : qsTr("TRACK SELECT: channel %1 is used in MULTI. In %2 the instrument listens only to its basic channel, so the app's keyboard stays on channel %3.").arg(kc).arg(mode).arg(midi.channel))
                + rx)
        } else if (a.indexOf("number#") === 0 && mute) {
            var part = Number(p[1])
            if (muteParts === 0) say(qsTr("MUTE: in VOICE mode it is not available yet; in PERFORM and MULTI the number buttons mute the parts"))
            else if (part >= muteParts) say(qsTr("MUTE: this mode has %1 parts").arg(muteParts))
            else if (!midi.online) say(qsTr("MUTE: the instrument is not connected"))
            else if (!editor.live) say(qsTr("MUTE: turn on Live in the editor, so the changes reach the instrument"))
            else if (!editor.hasVoice) { editor.receive(); say(qsTr("MUTE: reading the %1 from the instrument, press the button again").arg(mode === "PERFORM" ? "performance" : "multi")) }
            else {
                editor.setMute(part, !partMuted(part))
                say(partMuted(part) ? qsTr("Part %1 muted").arg(part + 1) : qsTr("Part %1 audible").arg(part + 1))
            }
        } else if (a.indexOf("number#") === 0) {
            select(bank, grp * 16 + Number(p[1]))
        } else if (p[0] === "bank") {
            var b = bankIndex(p[1])
            if (presets.isDrum(bank) && p[1] === "PRE1") b = bankIndex("DR PRE")
            if (presets.isDrum(bank) && p[1] === "GM") b = bankIndex("DR GM")
            if (presets.isDrum(bank) && p[1].indexOf("USER") === 0) b = bankIndex("DR USER")
            select(b, program)
        } else if (a === "drum") {
            select(presets.isDrum(bank) ? bankIndex("PRE1") : bankIndex("DR PRE"), 0)
        } else if (a === "dec") {
            select(bank, program - 1)
        } else if (a === "inc") {
            select(bank, program + 1)
        } else if (p[0] === "mode") {
            var mp = modePrograms
            mp[mode] = program
            modePrograms = mp
            mode = p[1]
            program = modePrograms[mode] || 0   // solo offline si vede: online arriva quello dello strumento
            // UTILITY: impostazioni generali dello strumento, senza programmi e senza un messaggio MIDI di
            // cambio modo. Niente da leggere: prima restava «Lettura dallo strumento…» per sempre.
            if (mode === "UTILITY") {
                // Come sullo strumento: le impostazioni generali. Il modo non si invia (non ha un
                // messaggio MIDI); si apre il pannello delle impostazioni dello strumento
                readingMode = false; liveName = qsTr("Instrument settings")
                say(qsTr("UTILITY: the instrument's settings are in the window that opens; choose another mode to go back to playing."))
                instrumentSettingsRequested()
                return
            }
            if (midi.online) startReading(); else liveName = ""
            midi.modeChange(mode)
            say(midi.online ? qsTr("Mode: %1. Reading what is chosen on the instrument…").arg(mode) : qsTr("Mode: %1").arg(mode))
        } else if (a === "arpeggio") {
            var err = midi.setArpeggio(!arpeggio)
            say(err !== "" ? qsTr("ARPEGGIO: %1").arg(err) : (midi.arpeggio ? qsTr("ARPEGGIO on") : qsTr("ARPEGGIO off")))
        } else if (a === "bypass") {
            bypass = !bypass; say(qsTr("EFFECT BYPASS: to be verified on the instrument, not sent"))
        } else if (a === "trackselect") {
            trackSelect = !trackSelect
            if (trackSelect) mute = false
            say(trackSelect ? qsTr("TRACK SELECT: the number buttons choose the keyboard's channel (in MULTI, the part you play)") : qsTr("TRACK SELECT off"))
        } else if (a === "mute") {
            mute = !mute
            if (mute) trackSelect = false
            say(!mute ? qsTr("MUTE off") : muteParts ? qsTr("MUTE: the number buttons mute and unmute the parts (lit = audible)")
                                                     : qsTr("MUTE: in VOICE mode it is not available yet; in PERFORM and MULTI the number buttons mute the parts"))
        } else if (a === "common") {
            say(qsTr("COMMON: works in EDIT mode"))
        } else if (p[0] === "cursor") {
            say(qsTr("%1: works in EDIT mode, press EDIT").arg(qsTr("Cursor")))
        } else if (a === "app:CATEGORY SEARCH") {
            categorySearchRequested(presets.name(bank, program).substring(0, 2))
        } else if (/^app:F[1-6]$/.test(a)) {
            // Fuori da EDIT i tasti F non fanno niente sullo strumento: si spiega a cosa servono, senza
            // entrare in EDIT da soli (un clic per sbaglio non deve cambiare modo, 19/12/2026)
            say(qsTr("%1: in EDIT it chooses the page; the page titles appear at the bottom of the display. Press EDIT to start.").arg(p[1]))
        } else if (/^app:SF[1-5]$/.test(a) && arpBase !== "") {
            var sn = Number(p[1].substr(2))
            if (!midi.online) say(qsTr("ARP%1: the instrument is not connected").arg(sn))
            else if (!editor.hasVoice) { editor.receive(); say(qsTr("ARP%1: reading the arpeggio types from the instrument, press the button again").arg(sn)) }
            else if (arpSlots[sn - 1].type < 0) say(qsTr("ARP%1: no arpeggio type is assigned to this button (it is assigned in the editor, Arpeggio page)").arg(sn))
            else {
                editor.setPlayValue(arpBase + "14", arpSlots[sn - 1].type)
                say(qsTr("ARP%1: %2").arg(sn).arg(editor.display(arpBase + "14", arpSlots[sn - 1].type))
                    + (arpeggio ? "" : "  " + qsTr("(ARPEGGIO is off)")))
            }
        } else if (/^app:SF[1-5]$/.test(a)) {
            say(qsTr("%1: in EDIT it chooses the group of parameters on the page; outside EDIT, in VOICE, PERFORM and MULTI, it chooses arpeggio type ARP%2.").arg(p[1]).arg(p[1].substr(2)))
        } else if (a === "app:INFORMATION") {
            say(qsTr("INFORMATION: in EDIT the display explains the chosen parameter (range, default value, description)."))
        } else if (p[0] === "app") {
            say(editor ? qsTr("%1: works in EDIT mode, press EDIT").arg(p[1])
                       : qsTr("%1: works in EDIT mode, with a patch of this mode").arg(p[1]))
        }
    }

    // Azioni in modo EDIT; restituisce true se l'azione è stata gestita
    function editAct(a, p) {
        if (a === "app:EDIT") {
            if (!editor) { say(qsTr("EDIT: the %1 editor is not ready yet").arg(mode)); return true }
            if (editing && (editor.canCompare || editor.comparing)) {   // come sullo strumento: EDIT durante la modifica = COMPARE
                editor.compare(!editor.comparing)
                say(editor.comparing ? qsTr("COMPARE: you hear the version before the changes") : qsTr("COMPARE off"))
                return true
            }
            editing = !editing
            if (editing && !editor.hasVoice && midi.online) editor.receive()
            // Subito un parametro scelto, come sullo strumento: il display mostra nome e valore e il
            // data dial lo cambia (prima restava «cursore: scegli un parametro» e non si capiva che fare)
            if (editing && editor.hasVoice && !root.ef.param) editor.moveSelection(1)
            var kindName = editor.kind === "drum" ? "Drum Kit" : editor.kind === "performance" ? "Performance"
                         : editor.kind === "multi" ? "Multi" : editor.kind === "master" ? "Master" : "Voice"
            say(editing ? qsTr("EDIT %1: cursor buttons choose the parameter, the data dial and DEC/INC change its value, F1–F6 change page, EDIT again compares with the original. The same changes appear in the Editor tab.").arg(kindName) : qsTr("EDIT off"))
            return true
        }
        if (a === "app:STORE") {
            if (editor && editor.hasVoice) editor.requestStore()
            else say(qsTr("STORE: nothing open in the editor"))
            return true
        }
        if (a === "app:JOB") { say(qsTr("JOB: New, copy and swap are in the editor")); return true }
        if (!editing || !editor) return false
        if (a === "app:EXIT") { if (editor.comparing) editor.compare(false); else editing = false; return true }
        if (a === "app:ENTER") return true
        if (a === "app:INFORMATION") {
            info = !info && editor.selected !== ""
            if (!info && editor.selected === "") say(qsTr("INFORMATION: choose a parameter with the cursor buttons first"))
            return true
        }
        if (/^app:F[1-6]$/.test(a)) { editor.selectPageAt(Number(a.substr(5)) - 1); return true }
        if (/^app:SF[1-5]$/.test(a)) { editor.selectGroupAt(Number(a.substr(6)) - 1); return true }
        if (p[0] === "cursor") { editor.moveSelection(Number(p[1])); return true }
        if (a === "dec") { if (info) infoTurn(-1); else editor.nudge(-1); return true }
        if (a === "inc") { if (info) infoTurn(1); else editor.nudge(1); return true }
        if (a === "common" || a === "drum") { editor.selectLevel(-1); return true }   // in EDIT, DRUM KITS fa da COMMON
        if (a.indexOf("number#") === 0 && Number(p[1]) >= 8 && Number(p[1]) < 8 + Math.min(4, editor.instanceLabels.length)) {
            editor.selectLevel(Number(p[1]) - 8)   // fila inferiore: ELEMENT / PERF. PART / ZONE 1-4
            return true
        }
        return false
    }

    // ---- Disegno ----
    // Vernice nera opaca, un po' calda, con la luce che arriva dall'alto e una grana leggera
    Rectangle {
        anchors.fill: parent
        radius: 8 * root.u
        gradient: Gradient {
            GradientStop { position: 0; color: "#242221" }
            GradientStop { position: 0.35; color: "#1b1a19" }
            GradientStop { position: 0.64; color: "#141313" }
            GradientStop { position: 1; color: "#0c0b0b" }
        }
    }
    Image { anchors.fill: parent; fillMode: Image.Tile; source: "qrc:/qt/qml/S90ES/resources/panel/grain.png"; opacity: 0.45 }
    // Riflesso morbido sulla parte alta del pannello
    Rectangle {
        x: 26 * root.u; width: parent.width - 52 * root.u; y: 15.6 * root.u; height: parent.height * 0.3
        gradient: Gradient { GradientStop { position: 0; color: "#14ffffff" } GradientStop { position: 1; color: "#00ffffff" } }
    }
    // Fascia posteriore (dove stanno le prese) con il bordo che prende luce
    Rectangle { x: 26 * root.u; width: parent.width - 52 * root.u; height: 15.6 * root.u; color: "#2a2827"
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: Math.max(1, 1.2 * root.u); color: "#3c3a38" } }
    // Fiancate in legno bordeaux: piano piatto e opaco, con gli spigoli appena smussati (foto dello strumento
    // del 30/12/2026); prima un gradiente da scuro a chiaro le faceva sembrare bombate
    component Cheek: Rectangle {
        property bool isLeft: true
        readonly property real bevel: Math.max(1, Math.round(1.6 * root.u))
        width: Math.round(26 * root.u); height: parent.height; radius: 1.5 * root.u  // larghezza intera: niente mezzo pixel dopo lo smusso
        color: "#5f1d24"
        Image { anchors.fill: parent; fillMode: Image.Tile; source: "qrc:/qt/qml/S90ES/resources/panel/wood.png"; opacity: 0.35 }
        // Smussi lungo i due spigoli: prendono un po' più luce del piano. Niente filo scuro dentro il legno:
        // a 125% cadeva su un pixel intero e sembrava una riga nera nella fiancata (30/12/2026)
        Rectangle { x: 0; width: parent.bevel; height: parent.height; color: "#742830" }
        Rectangle { x: parent.width - parent.bevel; width: parent.bevel; height: parent.height; color: "#742830" }
        // Smusso della testata in alto
        Rectangle { width: parent.width; height: parent.bevel; radius: parent.radius; color: "#7a2c33" }
    }
    Cheek { x: 0; isLeft: true }
    Cheek { x: Math.floor(parent.width) - width; isLeft: false }
    // Bordo tra pannello e tastiera: ombra e il filo di luce sul labbro
    Rectangle { x: 26 * root.u; width: parent.width - 52 * root.u; y: 386 * root.u; height: 1.2 * root.u; color: "#3a3836" }
    Rectangle { x: 26 * root.u; width: parent.width - 52 * root.u; y: 387.2 * root.u; height: 3.4 * root.u; color: "#050505" }

    Repeater {
        model: root.layout.boxes
        // Allineate ai pixel: le righe sottili restano tutte uguali invece di cadere a cavallo di due pixel
        delegate: Rectangle {
            required property var modelData
            x: Math.round(modelData.x * root.u); y: Math.round(modelData.y * root.u)
            width: Math.max(1, Math.round(modelData.w * root.u)); height: Math.max(1, Math.round(modelData.h * root.u))
            color: modelData.c
        }
    }
    // Simboli dei comandi di riproduzione stampati sulle strisce chiare
    Repeater {
        model: root.layout.syms
        delegate: Canvas {
            required property var modelData
            x: modelData.x * root.u; y: modelData.y * root.u
            width: modelData.w * root.u; height: modelData.h * root.u
            onWidthChanged: requestPaint()
            onPaint: {
                var c = getContext("2d"), w = width, h = height, k = modelData.k
                c.reset(); c.fillStyle = "#222"
                function tri(x0, x1) { c.beginPath(); c.moveTo(x0, 0); c.lineTo(x1, h / 2); c.lineTo(x0, h); c.closePath(); c.fill() }
                if (k === "stop") c.fillRect(w * 0.1, h * 0.1, w * 0.8, h * 0.8)
                else if (k === "play") tri(w * 0.1, w)
                else if (k === "rec") { c.beginPath(); c.arc(w / 2, h / 2, Math.min(w, h) * 0.45, 0, 2 * Math.PI); c.fill() }
                else if (k === "top") { c.fillRect(w * 0.1, 0, w * 0.14, h); tri(w * 0.9, w * 0.24) }
                else if (k === "rew") { tri(w * 0.5, 0); tri(w, w * 0.5) }
                else if (k === "ff") { tri(0, w * 0.5); tri(w * 0.5, w) }
            }
        }
    }
    Repeater {
        model: root.layout.texts
        delegate: Text {
            required property var modelData
            x: modelData.x * root.u - width / 2; y: modelData.y * root.u - height / 2
            text: modelData.s; color: modelData.c
            font.family: "Roboto Condensed"; font.bold: true; font.pixelSize: Math.max(5, modelData.f * root.width / 100)
            horizontalAlignment: Text.AlignHCenter; lineHeight: 0.95
        }
    }
    Image {
        x: 0.862 * root.width; y: 0.196 * root.height; width: 0.092 * root.width
        fillMode: Image.PreserveAspectFit; sourceSize.width: width * 2
        source: "qrc:/qt/qml/S90ES/resources/s90es_logo.svg"
    }
    Column {
        anchors.right: parent.right; anchors.rightMargin: 0.14 * root.width; y: 0.212 * root.height
        Text { anchors.right: parent.right; text: "MUSIC SYNTHESIZER"; color: "#d6d7da"; font.bold: true; font.pixelSize: 0.0038 * root.width }
        Text { anchors.right: parent.right; text: "Modular Synthesis Plug-in System"; color: "#d6d7da"; font.bold: true; font.pixelSize: 0.0031 * root.width }
    }
    Repeater {
        model: root.layout.leds
        // Spenti: la cupola colorata si vede appena (verde oliva o ambra); accesi: nucleo chiaro e alone
        delegate: Item {
            id: led
            required property var modelData
            readonly property bool green: modelData.c === "#c8f04a"
            width: 7 * root.u; height: width
            x: modelData.x * root.u - width / 2; y: modelData.y * root.u - height / 2
            Repeater {
                model: led.modelData.on ? [[3.4, 0.08], [2.4, 0.16], [1.6, 0.32]] : []
                delegate: Rectangle {
                    required property var modelData
                    anchors.centerIn: parent; width: led.width * modelData[0]; height: width; radius: width / 2
                    color: led.modelData.c; opacity: modelData[1]
                }
            }
            Rectangle {   // incavo nel pannello
                anchors.centerIn: parent; width: parent.width * 1.14; height: width; radius: width / 2; color: "#0a0909"
            }
            Rectangle {
                anchors.fill: parent; radius: width / 2
                gradient: Gradient {
                    GradientStop { position: 0; color: led.modelData.on ? Qt.lighter(led.modelData.c, 1.5) : (led.green ? "#c4b88e" : "#a8622a") }
                    GradientStop { position: 1; color: led.modelData.on ? led.modelData.c : (led.green ? "#6c6248" : "#5a2c12") }
                }
            }
            Rectangle {   // riflesso
                x: parent.width * 0.22; y: parent.height * 0.16; width: parent.width * 0.32; height: width; radius: width / 2
                color: "#ffffff"; opacity: led.modelData.on ? 0.85 : 0.35
            }
        }
    }
    Repeater {
        model: root.layout.buttons
        delegate: AbstractButton {
            id: btn
            required property var modelData
            x: modelData.x * root.u; y: modelData.y * root.u; width: modelData.w * root.u; height: modelData.h * root.u
            opacity: modelData.off ? 0.4 : 1
            Accessible.name: modelData.title
            ToolTip.visible: hovered; ToolTip.delay: 600; ToolTip.text: modelData.title
            onClicked: root.act(modelData.action, modelData.title)
            // Tasto in gomma: ombra sotto, faccia superiore più chiara, bordo scuro; premuto scende un poco
            background: Item {
                // Area senza tasto (scritta ASSIGN o MEF con la sua linea): solo un velo al passaggio del mouse
                Rectangle { visible: modelData.ghost; anchors.fill: parent; radius: 3 * root.u; color: "#ffffff"; opacity: btn.hovered ? (btn.down ? 0.16 : 0.08) : 0 }
                Rectangle {   // ombra
                    visible: !modelData.ghost
                    x: 0.6 * root.u; y: 2 * root.u; width: parent.width; height: parent.height; radius: 2.6 * root.u
                    color: "#000000"; opacity: 0.7
                }
                Rectangle {
                    visible: !modelData.ghost
                    y: btn.down ? 1.2 * root.u : 0
                    width: parent.width; height: parent.height; radius: 2.6 * root.u
                    border.color: "#050505"; border.width: Math.max(1, 0.6 * root.u)
                    gradient: Gradient {
                        GradientStop { position: 0; color: modelData.light ? "#f2f2ee" : (btn.down ? "#3a3a3e" : "#55555a") }
                        GradientStop { position: 0.18; color: modelData.light ? "#e2e2dd" : (btn.down ? "#2c2c30" : "#404044") }
                        GradientStop { position: 1; color: modelData.light ? "#b9b9b4" : "#1e1e21" }
                    }
                    Rectangle {   // filo di luce sul bordo alto
                        x: parent.radius; width: parent.width - 2 * parent.radius; y: Math.max(1, 0.6 * root.u); height: Math.max(1, 0.7 * root.u)
                        color: "#ffffff"; opacity: modelData.light ? 0.6 : 0.18
                    }
                }
            }
        }
    }

    // Manopola del contrasto del display, sotto il simbolo ◐
    Rectangle {
        width: 13 * root.u; height: width; radius: width / 2
        x: root.layout.contrast.x * root.u - width / 2; y: root.layout.contrast.y * root.u - height / 2
        border.color: "#3a3836"; border.width: Math.max(1, 0.6 * root.u)
        gradient: Gradient { GradientStop { position: 0; color: "#2a2928" } GradientStop { position: 1; color: "#050505" } }
        Rectangle { x: parent.width * 0.3; y: parent.height * 0.12; width: Math.max(1, 0.8 * root.u); height: parent.height * 0.35; color: "#8a8885"; rotation: -30 }
    }
    // Display: cornice nera incassata, retroilluminazione giallo-verde più forte al centro
    Rectangle {
        x: lcd.x - 3.5 * root.u; y: lcd.y - 3.5 * root.u; width: lcd.width + 7 * root.u; height: lcd.height + 7 * root.u
        radius: 3 * root.u; color: "#070707"
        border.color: "#2e2c2a"; border.width: Math.max(1, 0.8 * root.u)
    }
    Rectangle {
        id: lcd
        x: root.layout.lcd.x * root.u; y: root.layout.lcd.y * root.u; width: root.layout.lcd.w * root.u; height: root.layout.lcd.h * root.u
        radius: 1.2 * root.u
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: "#a6e02c" }
            GradientStop { position: 0.5; color: "#c9f646" }
            GradientStop { position: 1; color: "#a6e02c" }
        }
        Rectangle {   // ombra interna in alto, il vetro è un poco incassato
            width: parent.width; height: parent.height * 0.14
            gradient: Gradient { GradientStop { position: 0; color: "#40000000" } GradientStop { position: 1; color: "#00000000" } }
        }
        Accessible.role: Accessible.StaticText
        Accessible.name: qsTr("Display: %1").arg((presets.revision, presets.name(root.bank, root.program)))
        readonly property real cq: root.width / 100
        // Modo EDIT: pagina, parametro scelto e titoli di F1-F6, come sullo strumento
        // INFORMATION: spiegazione del parametro scelto al posto della pagina, in pagine che stanno intere
        Item {
            id: infoView
            visible: root.editing && root.info && root.paramInfo.name !== undefined
            anchors.fill: parent; anchors.leftMargin: 0.35 * lcd.cq; anchors.rightMargin: 0.35 * lcd.cq; anchors.topMargin: 0.1 * lcd.cq; anchors.bottomMargin: 0.15 * lcd.cq
            readonly property var pi: root.paramInfo
            // l'intervallo «da… a…» solo per i valori numerici: per elenchi e interruttori non dice nulla
            readonly property bool numeric: /^[-+]?\d/.test(pi.minText || "") && /^[-+]?\d/.test(pi.maxText || "")
            readonly property string desc: pi.description || ""
            readonly property int descPages: desc === "" ? 0 : Math.max(1, Math.ceil(descText.lineCount / descView.lines))
            Binding { target: root; property: "infoPages"; value: 1 + infoView.descPages; when: infoView.visible }
            // intestazione: INFORMATION, dove sta il parametro (accorciato dall'inizio) e la pagina
            Item {
                id: infoHead
                width: parent.width; height: 0.8 * lcd.cq
                Rectangle { id: infoTag; color: Theme.panelLcdText; width: infoTagText.implicitWidth + 0.4 * lcd.cq; height: parent.height
                    Text { id: infoTagText; anchors.centerIn: parent; text: "INFORMATION"; color: Theme.panelLcd; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq } }
                Text { id: infoPageText; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                    visible: root.infoPages > 1
                    text: (root.infoPage + 1) + "/" + root.infoPages + (root.infoPage < root.infoPages - 1 ? " \u25B6" : "")
                    color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
                Text { x: infoTag.width + 0.5 * lcd.cq; width: (infoPageText.visible ? infoPageText.x - 0.5 * lcd.cq : parent.width) - x
                    anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideLeft
                    text: infoView.pi.section || ""; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
            }
            // pagina 1: nome e valore su righe separate, poi il valore di prima e, per i numeri, l'intervallo
            Column {
                visible: root.infoPage === 0
                y: infoHead.height + 0.15 * lcd.cq; width: parent.width; spacing: 0.05 * lcd.cq
                Text { width: parent.width; elide: Text.ElideRight
                    text: infoView.pi.name || ""; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 1.0 * lcd.cq }
                Text { width: parent.width; elide: Text.ElideRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 0.7 * lcd.cq
                    text: "= " + (infoView.pi.text || ""); color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 1.0 * lcd.cq }
                Text { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight
                    readonly property var pi: infoView.pi
                    text: [pi.originalText !== undefined ? qsTr("before %1").arg(pi.originalText) : "",
                           infoView.numeric ? qsTr("%1 to %2").arg(pi.minText).arg(pi.maxText) : "",
                           pi.defaultText !== undefined ? qsTr("default %1").arg(pi.defaultText) : ""].filter(function(x) { return x !== "" }).join("  ·  ")
                    color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.75 * lcd.cq }
                Text { visible: infoView.desc === ""; width: parent.width; elide: Text.ElideRight
                    text: qsTr("No description for this parameter yet."); color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.75 * lcd.cq }
            }
            // pagine seguenti: la descrizione, a righe intere (il riquadro è alto un numero esatto di righe)
            Item {
                id: descView
                visible: root.infoPage > 0
                y: infoHead.height + 0.2 * lcd.cq; width: parent.width
                readonly property real lineH: descText.lineCount > 0 ? descText.contentHeight / descText.lineCount : 0.8 * lcd.cq
                readonly property int lines: Math.max(1, Math.floor((parent.height - y) / lineH))
                height: lines * lineH
                clip: true
                Text { id: descText; width: parent.width; wrapMode: Text.Wrap
                    y: -(Math.max(1, root.infoPage) - 1) * descView.lines * descView.lineH
                    text: infoView.desc; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
            }
        }
        Column {
            visible: root.editing && root.editor !== null && !(root.info && root.paramInfo.name !== undefined)
            anchors.fill: parent; anchors.leftMargin: 0.35 * lcd.cq; anchors.rightMargin: 0.35 * lcd.cq; anchors.topMargin: 0.1 * lcd.cq
            spacing: 0
            Item {
                width: parent.width; height: 0.8 * lcd.cq
                Rectangle { color: Theme.panelLcdText; width: et.implicitWidth + 0.4 * lcd.cq; height: parent.height
                    Text { id: et; anchors.centerIn: parent; text: (root.ef.tag || "") + (root.editor && root.editor.comparing ? " COMPARE" : ""); color: Theme.panelLcd; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq } }
                Text { x: et.implicitWidth + 0.9 * lcd.cq; text: (root.ef.level || "") + (root.ef.instance ? " " + root.ef.instance : "") + "  " + (root.ef.pageTitle || ""); color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
                Text { anchors.right: parent.right; text: root.editor && root.editor.modified ? "E" : ""; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
            }
            Text {
                width: parent.width; elide: Text.ElideRight
                text: root.editor && root.editor.hasVoice ? root.editor.name + (root.ef.group ? "  ·  " + root.ef.group : "") : qsTr("nothing open: EDIT reads the instrument")
                color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.9 * lcd.cq
            }
            // Nome a sinistra e valore a destra non si sovrappongono: un valore lungo (tipo di arpeggio,
            // waveform) prende al massimo metà riga, poi rimpicciolisce e si accorcia; il nome usa il resto
            Item {
                width: parent.width; height: 1.7 * lcd.cq
                Text { id: efName; anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
                    width: Math.max(0, parent.width - efValue.width - 0.6 * lcd.cq); elide: Text.ElideRight
                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 0.8 * lcd.cq
                    text: root.ef.param || qsTr("◀ ▶ choose a parameter"); color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 1.45 * lcd.cq }
                Text { id: efValue; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(efValueFull.implicitWidth, parent.width * (efName.text.length > 0 ? 0.55 : 1))
                    horizontalAlignment: Text.AlignRight; elide: Text.ElideRight
                    fontSizeMode: Text.HorizontalFit; minimumPixelSize: 0.8 * lcd.cq
                    text: root.ef.value !== undefined ? root.ef.value : ""; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 1.55 * lcd.cq }
                Text { id: efValueFull; visible: false; text: efValue.text; font: efValue.font }
            }
            Row {
                width: parent.width
                Repeater {
                    model: 6
                    delegate: Text {
                        required property int index
                        width: parent.width / 6; horizontalAlignment: Text.AlignHCenter
                        readonly property string t: (root.ef.pages || [])[index] || ""
                        text: t; color: t === root.ef.pageTitle ? Theme.panelLcd : Theme.panelLcdText
                        // un titolo lungo (MASTER EQ) rimpicciolisce nella sua casella invece di invadere le vicine
                        leftPadding: 0.1 * lcd.cq; rightPadding: 0.1 * lcd.cq
                        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 0.45 * lcd.cq; elide: Text.ElideRight
                        font.family: "VT323"; font.pixelSize: 0.68 * lcd.cq
                        Rectangle { z: -1; anchors.fill: parent; color: Theme.panelLcdText; visible: parent.t !== "" && parent.t === root.ef.pageTitle }
                    }
                }
            }
        }
        Column {
            visible: !(root.editing && root.editor !== null)
            anchors.fill: parent; anchors.leftMargin: 0.35 * lcd.cq; anchors.rightMargin: 0.35 * lcd.cq; anchors.topMargin: 0.1 * lcd.cq
            spacing: 0
            Item {
                width: parent.width; height: 0.8 * lcd.cq
                Rectangle { color: Theme.panelLcdText; width: mt.implicitWidth + 0.4 * lcd.cq; height: parent.height
                    Text { id: mt; anchors.centerIn: parent; text: presets.isDrum(root.bank) ? "DRUM" : root.mode.replace("PERFORM", "PERFORM").replace("MULTI/SEQPLAY", "MULTI"); color: Theme.panelLcd; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq } }
                // In MASTER, come sullo strumento: che cosa richiama il master (Voice o Performance e posizione)
                Text { anchors.right: parent.right; text: root.mode === "MASTER" && root.masterRecallText !== "" ? root.masterRecallText : "TCH=" + midi.keyboardChannel; color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.8 * lcd.cq }
            }
            Text {
                // VOICE: banco e posizione; PERFORM e MULTI: USER e posizione; MASTER: solo la posizione (come sullo strumento)
                readonly property string grpCode: "(" + "ABCDEFGH"[root.grp] + String(root.num + 1).padStart(2, "0") + ")"
                text: root.liveName !== "" ? "---:---"   // posizione non trovata nell'allineamento
                      : root.mode === "MASTER" ? String(root.program + 1).padStart(3, "0") + grpCode
                      : root.mode === "PERFORM" ? "USER:" + String(root.program + 1).padStart(3, "0") + grpCode
                      : root.mode === "MULTI/SEQPLAY" ? "USER:" + String(root.program + 1).padStart(2, "0") + grpCode
                      : (presets.banks[root.bank] || "") + ":" + String(root.program + 1).padStart(3, "0")
                        + (presets.size(root.bank) >= 128 ? grpCode : "")
                color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.9 * lcd.cq
            }
            // Il nome sta sempre nel display: i testi lunghi («Lettura dallo strumento…») si rimpiccioliscono
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: root.displayName(); color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 1.55 * lcd.cq
                   fontSizeMode: Text.HorizontalFit; minimumPixelSize: 0.8 * lcd.cq; elide: Text.ElideRight }
            Text {
                visible: !midi.online
                width: parent.width; horizontalAlignment: Text.AlignHCenter
                text: qsTr("offline: not sent")
                color: Theme.panelLcdText; font.family: "VT323"; font.pixelSize: 0.68 * lcd.cq
            }
            // Come sullo strumento: la nota segna i tasti con un tipo assegnato, quello in uso è evidenziato;
            // ogni scritta sta sopra il suo tasto SF
            Item {
                visible: midi.online
                width: parent.width; height: arpRef.implicitHeight
                Text { id: arpRef; visible: false; text: "ARP1"; font.family: "VT323"; font.pixelSize: 0.68 * lcd.cq }
                Repeater {
                    model: 5
                    delegate: Text {
                        required property int index
                        readonly property var slot: root.arpSlots[index]
                        x: (root.layout.sfX[index] - root.layout.lcd.x) * root.u - 0.35 * lcd.cq - arpRef.implicitWidth / 2   // centrato sulla scritta, la nota sporge
                        text: "ARP" + (index + 1) + (slot && slot.type >= 0 ? "\u266A" : " ")
                        color: slot && slot.current ? Theme.panelLcd : Theme.panelLcdText
                        font.family: "VT323"; font.pixelSize: 0.68 * lcd.cq
                        Rectangle { z: -1; anchors.fill: parent; anchors.margins: -0.1 * lcd.cq; color: Theme.panelLcdText; visible: !!(parent.slot && parent.slot.current) }
                    }
                }
            }
        }
    }

    DataDial {
        x: root.layout.dial.x * root.u; y: root.layout.dial.y * root.u
        width: root.layout.dial.w * root.u; height: width
        value: root.program
        count: root.mode === "VOICE" ? Math.max(1, presets.size(root.bank)) : root.mode === "MULTI/SEQPLAY" ? 64 : 128
        nameOf: function(i) {
            if (root.mode === "VOICE") return presets.name(root.bank, i)
            var n = librarian.instrumentLabel(root.modeCode, i)
            return n !== "" ? n : String(i + 1).padStart(3, "0")
        }
        free: root.editing && root.editor !== null
        clickOpens: appSettings.dialOpens
        onBrowse: root.browseRequested()
        onChanged: function(v) { root.select(root.bank, v) }
        onTurned: function(d) { if (root.info) root.infoTurn(d); else root.editor.nudge(d) }
    }

    // Control slider (il primo è MASTER VOLUME: solo informativo)
    Repeater {
        model: root.layout.sliderX
        delegate: Item {
            id: sl
            required property var modelData
            required property int index
            readonly property bool master: index === 0
            readonly property int value: { root.slidersVersion; return master ? 100 : root.sliders[root.group][index - 1] }
            // Messaggio dello slider nel modo scelto sullo strumento: {cc}, {id, label} o {} se non ne ha
            readonly property var target: { root.slidersVersion; root.mode; midi.deviceNumber /* settingsChanged: numeri ASSIGN dalle impostazioni */; return master ? ({}) : (midi.sliderMap(root.group)[index - 1] || ({})) }
            readonly property bool sends: target.cc !== undefined || target.id !== undefined
            // MASTER VOLUME non si sa mai (non trasmette niente); gli altri finché non arriva un valore
            readonly property bool known: { root.slidersVersion; return !master && root.sliderKnown[root.group + (index - 1)] === true }
            x: modelData.x * root.u - 14 * root.u; width: 28 * root.u
            y: modelData.top * root.u; height: (modelData.bottom - modelData.top) * root.u
            // Feritoia
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 5 * root.u; y: -14 * root.u; height: parent.height + 28 * root.u; radius: 2.5 * root.u; color: "#020202"
                border.color: "#2b2a29"; border.width: Math.max(1, 0.5 * root.u) }
            // Cappuccio nero rigato, con i fianchi incavati e la riga bianca (rossa sul MASTER VOLUME) al centro
            Item {
                width: parent.width; height: 30 * root.u
                y: (1 - sl.value / 127) * parent.height - height / 2
                // Cappuccio sempre pieno (attenuato sembrava un difetto, prove dell'8/12/2026): un valore non
                // ancora noto ha la riga centrale grigia invece che bianca, e il suggerimento lo spiega
                Rectangle { x: 1 * root.u; y: 2.4 * root.u; width: parent.width; height: parent.height; radius: 2 * root.u; color: "#000"; opacity: 0.6 }
                Rectangle {
                    anchors.fill: parent; radius: 2 * root.u
                    border.color: "#000"; border.width: Math.max(1, 0.5 * root.u)
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0; color: "#121212" }
                        GradientStop { position: 0.3; color: "#2c2c2e" }
                        GradientStop { position: 0.7; color: "#232325" }
                        GradientStop { position: 1; color: "#0c0c0c" }
                    }
                }
                Repeater {   // righe del cappuccio
                    model: 9
                    delegate: Rectangle {
                        required property int index
                        x: 2 * root.u; width: parent.width - 4 * root.u; height: Math.max(1, 0.6 * root.u)
                        y: (2.5 + index * 3.1) * root.u; color: "#3b3b3e"; opacity: index === 4 ? 0 : 0.9
                    }
                }
                Rectangle { x: -0.6 * root.u; width: 1.6 * root.u; height: parent.height * 0.4; anchors.verticalCenter: parent.verticalCenter; radius: 1 * root.u; color: "#141414" }
                Rectangle { anchors.right: parent.right; anchors.rightMargin: -0.6 * root.u; width: 1.6 * root.u; height: parent.height * 0.4; anchors.verticalCenter: parent.verticalCenter; radius: 1 * root.u; color: "#141414" }
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: Math.max(1, 1.4 * root.u); color: sl.master ? "#e0464a" : sl.known ? "#ececea" : "#6d6d70" }
            }
            MouseArea {
                anchors.fill: parent
                enabled: !sl.master
                cursorShape: Qt.SizeVerCursor
                hoverEnabled: true
                ToolTip.visible: containsMouse
                ToolTip.delay: 600
                ToolTip.text: sl.master ? qsTr("MASTER VOLUME: only on the instrument, its position is not known")
                            : (!sl.known ? qsTr("Value not known yet: the instrument's sliders are not motorised, the application learns the value when the sound is read or the slider is moved") + "\n"
                               : qsTr("Value of the sound: %1. The slider on the instrument may be in another position until you move it.").arg(sl.value) + "\n")
                              + (sl.target.cc !== undefined ? qsTr("Control Change %1").arg(sl.target.cc)
                               : sl.target.id !== undefined ? qsTr("Parameter Change %1 (%2)").arg(sl.target.id).arg(sl.target.label)
                               : qsTr("%1: in this mode the slider has no MIDI message").arg(root.group))
                              + "\n" + qsTr("Double-click: back to the middle")
                function set(y) { setValue(Math.round(Math.max(0, Math.min(127, (1 - y / height) * 127)))) }
                // Doppio clic o doppio tocco: il cursore torna a metà (64)
                onDoubleClicked: setValue(64)
                function setValue(v) {
                    root.sliders[root.group][sl.index - 1] = v
                    root.markKnown(root.group, sl.index - 1)
                    root.slidersVersion++
                    if (sl.sends) midi.moveSlider(root.group, sl.index - 1, v)
                    else root.say(qsTr("%1: in this mode the slider has no MIDI message, only the instrument uses it").arg(root.group))
                }
                onPressed: function(m) { set(m.y) }
                onPositionChanged: function(m) { if (pressed) set(m.y) }
            }
        }
    }

    Wheel {
        id: pb; name: qsTr("Pitch bend"); spring: true; minimum: -8192; maximum: 8191
        x: 0.062 * root.width; y: 0.70 * root.height; width: 0.0125 * root.width; height: 0.21 * root.height
        onMoved: function(v) { midi.pitchBend(v) }
    }
    Wheel {
        id: mod; name: qsTr("Modulation")
        x: 0.0875 * root.width; y: 0.70 * root.height; width: 0.0125 * root.width; height: 0.21 * root.height
        onMoved: function(v) { midi.modulation(v) }
    }
    Keyboard {
        id: keys
        x: 0.123 * root.width; width: root.width * (1 - 0.123 - 0.047)
        y: 0.652 * root.height; height: root.height * (1 - 0.652 - 0.014)
        showLabels: false
        onNotePressed: function(n, v) { midi.noteOn(n, v) }
        onNoteReleased: function(n) { midi.noteOff(n) }
    }
}
