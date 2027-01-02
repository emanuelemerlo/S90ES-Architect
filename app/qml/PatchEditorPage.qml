import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Base comune degli editor (Voice, specifica 04; Drum Kit, specifica 05): pagine come sullo strumento,
// controlli dal catalogo dei parametri, modifica dal vivo, annulla e ripeti, A/B, lettura e scrittura.
Item {
    id: page
    required property var editor
    readonly property bool drum: editor.kind === "drum"
    // Pagina, istanza e parametro scelto stanno nel controller: li condivide con il pannello
    readonly property string pageKey: editor.page
    // Viste per obiettivo (prova del 22/12/2026)
    readonly property var goalList: { editor.revision; return editor.goals() }
    // Solo le aree (23/12/2026: «Per pagina» tolto). Una pagina dello strumento chiesta da altrove
    // (pannello, ricerca, tasti) si apre nell'area che la contiene: ci pensa il controller.
    readonly property bool byGoal: true
    // Tolto l'ultimo parametro dalla propria scheda, si torna al primo obiettivo
    onGoalListChanged: if (editor.page === "goal:custom" && !goalList.some(function(x) { return x.key === "goal:custom" })) setByGoalPage()
    function setByGoalPage() { var g = goalList.filter(function(x) { return x.key !== "goal:custom" }); editor.page = g.length ? g[0].key : (editor.pages.length ? editor.pages[0].key : "general") }
    // Tutti gli Element insieme (prova del 23/12/2026): colonne per area; gli inviluppi come miniature
    readonly property var tableColumns: editor.kind !== "voice" ? (partColumns[editor.kind] || {})[pageKey] || [] : (({
        "goal:source": [{ kind: "range", low: "41xx0C", high: "41xx0D", label: qsTr("Key range") },
                        { kind: "range", low: "41xx0E", high: "41xx0F", label: qsTr("Velocity range") },
                        { kind: "value", id: "42xx00" }, { kind: "value", id: "42xx01" },
                        { kind: "value", id: "41xx20" }, { kind: "value", id: "41xx08" }],
        "goal:tone": [{ kind: "value", id: "43xx00", sec: "Filter", w: 2 }, { kind: "value", id: "43xx01", sec: "Filter" }, { kind: "value", id: "43xx05", sec: "Filter" },
                      { kind: "value", id: "43xx07", sec: "Filter" }, { kind: "env", page: "filter", group: "FEG", label: "FEG", sec: "Filter" },
                      { kind: "value", id: "44xx00", sec: "EQ", w: 1.6 }, { kind: "value", id: "44xx04", sec: "EQ" }, { kind: "value", id: "44xx07", sec: "EQ" }],
        // Come la finestra Sensitivity degli editor storici: Pitch, Filter e Amp affiancati
        "goal:dynamics": [{ kind: "range", low: "41xx0E", high: "41xx0F", label: qsTr("Velocity range"), sec: "Element" },
                          { kind: "value", id: "42xx02", label: "Pitch", sec: "Pitch" }, { kind: "value", id: "42xx17", label: qsTr("PEG level"), sec: "Pitch" }, { kind: "value", id: "42xx16", label: qsTr("PEG time"), sec: "Pitch" },
                          { kind: "value", id: "43xx03", label: "Cutoff", sec: "Filter" }, { kind: "value", id: "43xx06", label: "Reso", sec: "Filter" },
                          { kind: "value", id: "43xx20", label: qsTr("FEG level"), sec: "Filter" }, { kind: "value", id: "43xx1F", label: qsTr("FEG time"), sec: "Filter" },
                          { kind: "value", id: "41xx21", label: qsTr("Level"), sec: "Amp" }, { kind: "value", id: "41xx22", label: qsTr("Curve"), sec: "Amp", w: 1.3 }, { kind: "value", id: "41xx2E", label: qsTr("AEG time"), sec: "Amp" }],
        "goal:keyboard": [{ kind: "value", id: "42xx19", label: "Pitch", sec: "Pitch" }, { kind: "value", id: "42xx1A", label: qsTr("Center"), sec: "Pitch" },
                          { kind: "value", id: "43xx22", label: "Cutoff", sec: "Filter" }, { kind: "value", id: "43xx2F", label: "HPF", sec: "Filter" }, { kind: "value", id: "43xx30", label: qsTr("FEG time"), sec: "Filter" },
                          { kind: "scale", notes: ["43xx23", "43xx24", "43xx25", "43xx26"], offs: ["43xx27", "43xx29", "43xx2B", "43xx2D"], label: qsTr("Scaling"), sec: "Filter" },
                          { kind: "value", id: "41xx2F", label: qsTr("Level"), sec: "Amp" }, { kind: "value", id: "41xx3C", label: qsTr("AEG time"), sec: "Amp" },
                          { kind: "scale", notes: ["41xx30", "41xx31", "41xx32", "41xx33"], offs: ["41xx34", "41xx36", "41xx38", "41xx3A"], label: qsTr("Scaling"), sec: "Amp" }],
        // LFO dell'Element e, come i «box» degli editor storici, l'LFO comune: per ogni box destinazione e
        // profondità sopra, e per ogni Element se lo riceve e in che misura
        "goal:movement": [{ kind: "value", id: "44xx40", label: qsTr("Wave"), sec: qsTr("Element LFO"), w: 1.4 }, { kind: "value", id: "44xx43", label: qsTr("Speed"), sec: qsTr("Element LFO") },
                          { kind: "value", id: "44xx42", label: qsTr("Delay"), sec: qsTr("Element LFO") }, { kind: "value", id: "44xx47", label: qsTr("Fade in"), sec: qsTr("Element LFO") },
                          { kind: "value", id: "44xx45", label: "PMod", sec: qsTr("Element LFO") }, { kind: "value", id: "44xx46", label: "FMod", sec: qsTr("Element LFO") }, { kind: "value", id: "44xx44", label: "AMod", sec: qsTr("Element LFO") },
                          { kind: "switch", id: "41xx1A.0", label: qsTr("On"), sec: qsTr("Common LFO · Box %1").arg(1), tip: page.boxTip, w: 0.6, common: [{ kind: "value", id: "40060A", label: qsTr("Destination") }, { kind: "value", id: "40060B", label: qsTr("Depth") }] },
                          { kind: "value", id: "44xx51", label: qsTr("Ratio"), sec: qsTr("Common LFO · Box %1").arg(1), tip: page.boxTip },
                          { kind: "switch", id: "41xx1A.1", label: qsTr("On"), sec: qsTr("Common LFO · Box %1").arg(2), tip: page.boxTip, w: 0.6, common: [{ kind: "value", id: "40060D", label: qsTr("Destination") }, { kind: "value", id: "40060E", label: qsTr("Depth") }] },
                          { kind: "value", id: "44xx52", label: qsTr("Ratio"), sec: qsTr("Common LFO · Box %1").arg(2), tip: page.boxTip },
                          { kind: "switch", id: "41xx1A.2", label: qsTr("On"), sec: qsTr("Common LFO · Box %1").arg(3), tip: page.boxTip, w: 0.6, common: [{ kind: "value", id: "400610", label: qsTr("Destination") }, { kind: "value", id: "400611", label: qsTr("Depth") }] },
                          { kind: "value", id: "44xx53", label: qsTr("Ratio"), sec: qsTr("Common LFO · Box %1").arg(3), tip: page.boxTip },
                          { kind: "value", id: "44xx50", label: qsTr("Phase"), sec: qsTr("Common LFO"), common: [{ kind: "value", id: "400601", label: qsTr("Wave") }, { kind: "value", id: "400602", label: qsTr("Speed") }] }],
        // I sei Control Set come matrice: sorgente, destinazione e profondità sopra, gli Element sotto
        "goal:play": [1, 2, 3, 4, 5, 6].map(function(n) {
            var base = 0x500 + (n - 1) * 5, hex = function(v) { return ("400" + v.toString(16).toUpperCase()).slice(-6) }
            return { kind: "switch", id: "41xx18." + (n - 1), label: qsTr("Element"), sec: qsTr("Set %1").arg(n),
                     common: [{ kind: "value", id: hex(base), label: qsTr("Source") }, { kind: "value", id: hex(base + 1), label: qsTr("Destination") }, { kind: "value", id: hex(base + 3), label: qsTr("Depth") }] }
        }),
        "goal:time": [{ kind: "env", page: "amp", group: "AEG", label: "AEG" },
                      { kind: "env", page: "filter", group: "FEG", label: "FEG" },
                      { kind: "env", page: "pitch", group: "PEG", label: "PEG" }]
    })[pageKey] || [])
    // Parti, zone e tasti: le stesse tabelle, con il prefisso dei parametri di ogni editor
    function partCols(p) {
        return {
            "goal:parts": [{ kind: "value", id: p + "0D", label: qsTr("Volume") }, { kind: "value", id: p + "0E", label: "Pan" },
                           { kind: "value", id: p + "12", label: "Reverb" }, { kind: "value", id: p + "13", label: "Chorus" }, { kind: "value", id: p + "15", label: qsTr("Dry Level") }]
                          .concat(p === "37xx" ? [{ kind: "value", id: "37xx03", label: qsTr("Channel") }] : []),
            "goal:source": [{ kind: "range", low: p + "07", high: p + "08", label: qsTr("Key range") }, { kind: "range", low: p + "05", high: p + "06", label: qsTr("Velocity range") },
                            { kind: "value", id: p + "16", label: qsTr("Note shift") }, { kind: "value", id: p + "10", label: qsTr("Detune") }, { kind: "value", id: p + "04", label: qsTr("Mono/Poly") }],
            "goal:tone": [{ kind: "value", id: p + "17", label: "Cutoff", sec: "Filter" }, { kind: "value", id: p + "18", label: "Reso", sec: "Filter" }, { kind: "value", id: p + "2C", label: qsTr("FEG depth"), sec: "Filter" },
                          { kind: "value", id: p + "30", label: "Low", sec: "EQ" }, { kind: "value", id: p + "34", label: "Mid", sec: "EQ" }, { kind: "value", id: p + "38", label: "High", sec: "EQ" }],
            // Scostamenti ADSR della parte: la miniatura come per gli Element della voce, si modifica sotto la riga
            "goal:time": [{ kind: "env", page: "output", group: "Amp", label: "AEG" }, { kind: "env", page: "tone", group: "Filter", label: "FEG" }, { kind: "value", id: p + "2C", label: qsTr("FEG depth") },
                          { kind: "value", id: p + "0B", label: qsTr("Depth"), sec: "Velocity" }, { kind: "value", id: p + "0C", label: qsTr("Offset"), sec: "Velocity" }]
        }
    }
    readonly property var partColumns: ({
        performance: partCols("31xx"),
        multi: partCols("37xx"),
        master: {
            "goal:zones": [{ kind: "switch", id: "32xx00.5", label: qsTr("Tone generator"), w: 0.8 }, { kind: "switch", id: "32xx00.4", label: qsTr("MIDI out"), w: 0.8 },
                           { kind: "value", id: "32xx00.0", label: qsTr("Channel") }, { kind: "range", low: "32xx03", high: "32xx04", label: qsTr("Key range") },
                           { kind: "value", id: "32xx01", label: qsTr("Octave") }, { kind: "value", id: "32xx02", label: qsTr("Semitone") },
                           { kind: "value", id: "32xx07", label: qsTr("Volume") }, { kind: "value", id: "32xx08", label: "Pan" }],
            "goal:zonectl": [{ kind: "value", id: "32xx0E", label: qsTr("Slider") }, { kind: "value", id: "32xx0F", label: qsTr("Knob") },
                             { kind: "switch", id: "32xx0C.0", label: qsTr("Volume"), w: 0.7 }, { kind: "switch", id: "32xx0C.1", label: "Pan", w: 0.7 },
                             { kind: "switch", id: "32xx0C.2", label: "Sustain", w: 0.7 }, { kind: "switch", id: "32xx0C.6", label: "Pitch Bend", w: 0.7 },
                             { kind: "switch", id: "32xx0D.4", label: qsTr("Mod wheel"), w: 0.7 }, { kind: "switch", id: "32xx0C.5", label: "Aftertouch", w: 0.7 },
                             { kind: "switch", id: "32xx0C.3", label: "Bank Select", w: 0.7 }, { kind: "switch", id: "32xx0C.4", label: "Program Change", w: 0.7 }]
        },
        drum: {
            "goal:key": [{ kind: "value", id: "48xx00", label: "Coarse", sec: "Pitch" }, { kind: "value", id: "48xx01", label: "Fine", sec: "Pitch" },
                         { kind: "value", id: "49xx01", label: "Cutoff", sec: "Filter" }, { kind: "value", id: "49xx04", label: "Reso", sec: "Filter" },
                         { kind: "value", id: "47xx20", label: qsTr("Level"), sec: "Amp" }, { kind: "value", id: "47xx0B", label: "Pan", sec: "Amp" },
                         { kind: "value", id: "47xx0E", label: "Reverb", sec: qsTr("Sends") }, { kind: "value", id: "47xx0F", label: "Chorus", sec: qsTr("Sends") },
                         { kind: "value", id: "47xx05", label: qsTr("Alt group") }]
        }
    })
    // Colonna fissa con il nome di ciascuna riga: onda, voce della parte o della zona
    readonly property var tableName: ({ voice: { id: "41xx03", page: "osc", header: qsTr("Element · wave") },
                                        performance: { id: "31xx00", page: "voice", header: qsTr("Part · voice") },
                                        multi: { id: "37xx00", page: "voice", header: qsTr("Part · voice") },
                                        master: { id: "32xx09", page: "zone", header: qsTr("Zone · voice") },
                                        drum: { id: "47xx06", page: "osc", header: qsTr("Key · wave") } })[editor.kind] || {}
    // Nome di una riga: per le voci delle parti e delle zone serve anche banco e numero, presi dai gruppi
    function rowName(inst) {
        editor.revision
        var gs = editor.groups(tableName.page, inst)
        for (var i = 0; i < gs.length; i++) for (var k = 0; k < gs[i].params.length; k++) {
            var q = gs[i].params[k]
            if (q.id === tableName.id) return q
        }
        return editor.paramInfo(tableName.id, inst, "")
    }
    function openRowName(inst) {
        if (editor.kind === "voice") { openWave(inst); return }
        var q = rowName(inst)
        if (editor.kind === "drum") {
            listPicker.paramId = "47xx06"; listPicker.table = "DrumWaveList"; listPicker.inst = inst
            listPicker.openWith(qsTr("Wave of key %1").arg(editor.instanceLabels[inst]), editor.tableLabels("DrumWaveList"),
                                editor.tableIndex("DrumWaveList", q.value), optionHelp.key("DrumWaveList", "Wave"))
            return
        }
        page.choosePartVoiceRequested(tableName.id, inst, q.bank, q.number)
    }
    // Box dell'LFO comune (nome della Data List Yamaha): spiegato nel suggerimento della sezione
    readonly property string boxTip: qsTr("The common LFO of the voice can modulate up to three destinations at once; each one is a box. Above: what the box modulates and by how much. Below, for each Element: whether it receives this box and how much of the depth reaches it (127 = all).")
    readonly property string kindWord: ({ performance: qsTr("performance"), multi: qsTr("multi"), master: qsTr("master"), drum: qsTr("drum kit") })[editor.kind] || qsTr("voice")
    // Leggere dallo strumento: risponde solo per l'edit buffer del modo in cui si trova. Se è in un altro
    // modo lo si dice prima, e si offre di cambiarlo e leggere (23/12/2026: prima il pannello restava
    // vuoto e arrivava solo l'avviso di tempo scaduto)
    property bool readAfterMode: false
    function readFromInstrument() {
        var here = midi.instrumentMode
        if (here !== "" && here !== editor.mode) { modeAsk.open(); return }
        editor.receive()
    }
    Connections {
        target: midi
        enabled: page.readAfterMode
        function onCurrentPatchRead() {
            if (midi.instrumentMode === editor.mode) { page.readAfterMode = false; modeReadTimer.restart() }
        }
    }
    // il tempo di cambiare modo e caricare la patch dalla memoria
    Timer { id: modeReadTimer; interval: 700; onTriggered: editor.receive() }
    Timer { id: modeGiveUp; interval: 4000; onTriggered: if (page.readAfterMode) { page.readAfterMode = false; editor.receive() } }
    readonly property bool showTable: byGoal && tableColumns.length > 0 && editor.tableView
    function openWave(inst) {
        var inf = editor.paramInfo("41xx03", inst, "")
        listPicker.paramId = "41xx03"; listPicker.table = "WaveList"; listPicker.inst = inst
        listPicker.openWith(qsTr("Wave of Element %1").arg(editor.instanceLabels[inst]), editor.tableLabels("WaveList"),
                            editor.tableIndex("WaveList", inf.value), optionHelp.key("WaveList", "Wave"))
    }
    function isElementPage(key) { for (var i = 0; i < editor.pages.length; i++) if (editor.pages[i].key === key) return editor.pages[i].element; return false }
    function goalInfo(key) {
        // Testi propri degli editor con parti, zone o tasti al posto degli Element
        var own = ({
            performance: {
                "goal:quick": { title: qsTr("Quick Edit"), hint: qsTr("The performance's offsets for all parts together: volume, envelopes, filter, EQ and category.") },
                "goal:parts": { title: qsTr("Parts"), hint: qsTr("Voice, level, pan and sends of each part.") },
                "goal:source": { title: qsTr("Layers and split"), hint: qsTr("Key and velocity ranges, modes and tuning of each part.") },
                "goal:tone": { title: qsTr("Filter and EQ"), hint: qsTr("Filter offsets and EQ of each part.") },
                "goal:time": { title: qsTr("Envelopes"), hint: qsTr("Envelope and velocity offsets of each part.") },
                "goal:play": { title: qsTr("Controllers"), hint: qsTr("Controller assignments, knobs, portamento and what each part receives.") },
                "goal:space": { title: qsTr("Effects"), hint: qsTr("Sends, reverb, chorus, insertion and master effects, master EQ.") },
                "goal:arp": { title: qsTr("Arpeggiator"), hint: qsTr("Type, timing and ranges of the arpeggio.") }
            },
            multi: {
                "goal:quick": { title: qsTr("Quick Edit"), hint: qsTr("The multi's knob and master EQ offsets.") },
                "goal:parts": { title: qsTr("Parts"), hint: qsTr("Voice, channel, level, pan and sends of each part.") },
                "goal:source": { title: qsTr("Layers and split"), hint: qsTr("Key and velocity ranges, modes and tuning of each part.") },
                "goal:tone": { title: qsTr("Filter and EQ"), hint: qsTr("Filter offsets and EQ of each part.") },
                "goal:time": { title: qsTr("Envelopes"), hint: qsTr("Envelope and velocity offsets of each part.") },
                "goal:play": { title: qsTr("Controllers"), hint: qsTr("Controller assignments and what each part receives.") },
                "goal:space": { title: qsTr("Effects"), hint: qsTr("Sends, reverb, chorus, insertion and master effects, master EQ.") },
                "goal:arp": { title: qsTr("Arpeggiator"), hint: qsTr("Type, timing and ranges of the arpeggio.") }
            },
            master: {
                "goal:program": { title: qsTr("Program"), hint: qsTr("What the master recalls and whether the zones are used.") },
                "goal:zones": { title: qsTr("Zones"), hint: qsTr("Channel, range, transposition, level and sound of each zone.") },
                "goal:zonectl": { title: qsTr("Zone controllers"), hint: qsTr("Knobs, sliders and the messages each zone transmits.") }
            },
            drum: {
                "goal:quick": { title: qsTr("Kit"), hint: qsTr("Volume, sends, pan, pitch bend, category and offsets of the whole kit.") },
                "goal:key": { title: qsTr("Key"), hint: qsTr("Wave, tuning, filter, level, EQ and sends of the key chosen on the left.") },
                "goal:play": { title: qsTr("Controllers"), hint: qsTr("The six control sets.") },
                "goal:space": { title: qsTr("Effects"), hint: qsTr("Insertion, reverb and chorus.") },
                "goal:arp": { title: qsTr("Arpeggiator"), hint: qsTr("Type, timing and ranges of the arpeggio.") }
            }
        })[editor.kind]
        if (own && own[key]) return own[key]
        return ({
            "goal:custom": { title: qsTr("My tab"), hint: qsTr("The groups you chose: add or remove them with ⋯ next to the title of a group.") },
            "goal:quick": { title: qsTr("Quick Edit"), hint: qsTr("The voice's offsets for all Elements together, as with the knobs on the panel: brightness, resonance, envelopes, EQ, volume and sends.") },
            "goal:source": { title: qsTr("Oscillators / Layers and split"), hint: qsTr("Which waves sound, on which keys and velocities, tuning, level and pan of each Element.") },
            "goal:tone": { title: qsTr("Filter and EQ"), hint: qsTr("Filter, its envelope and the Element's EQ.") },
            "goal:time": { title: qsTr("Envelopes"), hint: qsTr("The three envelopes side by side: amplitude, filter and pitch.") },
            "goal:dynamics": { title: qsTr("Velocity"), hint: qsTr("How the sound responds to velocity: level, filter, pitch, envelope times and velocity ranges.") },
            "goal:keyboard": { title: qsTr("Key tracking"), hint: qsTr("How the sound changes from low to high keys: key follow and scaling of filter, amplitude and pitch.") },
            "goal:movement": { title: qsTr("Modulation (LFO)"), hint: qsTr("The Element LFO and the common LFO, with their destinations.") },
            "goal:play": { title: qsTr("Controllers"), hint: qsTr("Control sets, assignable knobs, pitch bend, portamento and key modes.") },
            "goal:space": { title: qsTr("Effects"), hint: qsTr("Pan, sends, insertion effects, reverb and chorus.") },
            "goal:arp": { title: qsTr("Arpeggiator"), hint: qsTr("Type, timing and ranges of the arpeggio.") }
        })[key] || { title: key, hint: "" }
    }
    // Mixer delle parti (Performance, Multi): vista d'insieme al posto delle pagine (bug 5)
    signal chooseVoiceRequested()
    signal choosePartVoiceRequested(string id, int index, int bank, int number)
    // PRF-12, MIX-14, MST-02: aprire nel suo editor la patch di una parte o zona; kind: voice, drum, performance, multi
    signal openPatchRequested(string kind, int bank, int number, string label)
    signal catalogRequested()   // EDC-19: «Nuovo suono › Dal Catalogo suoni»   // voce di una parte o zona dalla griglia dei suoni
    property bool mixer: false
    readonly property bool hasMixer: editor.kind === "multi" || editor.kind === "performance"
    readonly property bool elementPage: editor.instancePage
    readonly property int element: editor.instanceIndex
    property bool followNotes: true
    // I gruppi si ricreano solo quando cambia la struttura (pagina, tipo di effetto, categoria...).
    // Quando cambiano solo i valori si aggiorna «live»: i controlli restano gli stessi e un
    // trascinamento in corso non si interrompe (prima ogni valore ricreava tutti i cursori).
    readonly property var rawGroups: { editor.revision; return editor.groups(pageKey, element) }
    // Effetto aperto sotto lo schema: insA, insB, chorus, reverb, master; "" = tutti affiancati
    property string fxFocus: "insA"
    // l'effetto scelto, o il primo che c'è (Performance e Multi non hanno le insertion qui)
    function fxEffective(all) {
        var order = ["insA", "insB", "chorus", "reverb", "master"], have = {}
        for (var i = 0; i < all.length; i++) have[fxKeyOf(all[i], all)] = true
        if (have[fxFocus]) return fxFocus
        for (var j = 0; j < order.length; j++) if (have[order[j]]) return order[j]
        return ""
    }
    function fxKeyOf(grp, all) {
        var ps = grp.params
        for (var i = 0; i < ps.length; i++) {
            var t = ps[i].table
            if (t === "INSFX_TYPES") {
                // la prima insertion che compare è A, la seconda B
                for (var j = 0; j < all.length; j++)
                    for (var k = 0; k < all[j].params.length; k++)
                        if (all[j].params[k].table === "INSFX_TYPES") return all[j] === grp ? "insA" : "insB"
            }
            if (t === "CHORUS_TYPES") return "chorus"
            if (t === "REVERB_TYPES") return "reverb"
            if (t === "MASTER_FX_TYPES") return "master"
        }
        for (var n = 0; n < ps.length; n++) if (ps[n].table === "INSERT_CONNECT1") return "ins"
        return ""
    }
    property var groups: []
    property var live: ({})
    property string structure: ""
    function signatureOf(g) {
        var s = []
        for (var i = 0; i < g.length; i++) {
            s.push(g[i].name + (g[i].envelope ? "~" : ""))
            for (var k = 0; k < g[i].params.length; k++) {
                var q = g[i].params[k]
                s.push([q.id, q.name, q.widget, q.control, q.table, q.min, q.max, q.status, q.stage, q.role, (q.labels || []).join("/")].join("|"))
            }
        }
        return s.join("\n")
    }
    function liveOf(g) {
        var m = {}
        for (var i = 0; i < g.length; i++)
            for (var k = 0; k < g[i].params.length; k++) {
                var q = g[i].params[k]
                m[q.id] = { value: q.value, text: q.text, bank: q.bank, number: q.number }
                if (q.low) m[q.low.id] = { value: q.low.value, text: q.low.text }
                if (q.high) m[q.high.id] = { value: q.high.value, text: q.high.text }
            }
        return m
    }
    // Parametro con i valori attuali
    function current(q) {
        if (!q) return q
        var o = Object.assign({}, q), l = live[q.id]
        if (l) { o.value = l.value; o.text = l.text; o.bank = l.bank; o.number = l.number }
        if (q.low && live[q.low.id]) o.low = Object.assign({}, q.low, live[q.low.id])
        if (q.high && live[q.high.id]) o.high = Object.assign({}, q.high, live[q.high.id])
        if (q.low && q.high) o.text = o.low.text + " – " + o.high.text
        return o
    }
    function currentAll(list) { var r = []; for (var i = 0; i < list.length; i++) r.push(current(list[i])); return r }
    Component.onCompleted: rebuildGroups()
    onRawGroupsChanged: rebuildGroups()
    function rebuildGroups() {
        live = liveOf(rawGroups)
        var sg = signatureOf(rawGroups)
        if (sg !== structure) { structure = sg; groups = rawGroups }
    }

    // Testi che cambiano con il tipo di patch
    readonly property var texts: ({
        voice: {
            none: qsTr("No voice open"), read: qsTr("Reads the voice in the edit buffer of the instrument"),
            send: qsTr("Sends the whole voice to the edit buffer: nothing is stored"), fromLib: qsTr("Opens the voice selected in the Librarian"),
            compare: qsTr("Compare with the voice as it was opened (COMPARE on the instrument)"),
            open: qsTr("Open a voice: read it from the instrument, take it from the Librarian or the Sound catalogue, or start a new one."),
            neu: qsTr("New voice"), instances: "ELEMENT",
            replaced: qsTr("The voice in %1 is replaced; afterwards it is read back and checked.")
        },
        drum: {
            none: qsTr("No drum kit open"), read: qsTr("Reads the drum kit in the edit buffer of the instrument"),
            send: qsTr("Sends the whole drum kit to the edit buffer: nothing is stored"), fromLib: qsTr("Opens the drum kit selected in the Librarian"),
            compare: qsTr("Compare with the drum kit as it was opened (COMPARE on the instrument)"),
            open: qsTr("Open a drum kit: read it from the instrument, take it from the Librarian or the Sound catalogue, or start a new one."),
            neu: qsTr("New drum kit"), instances: "KEY",
            replaced: qsTr("The drum kit in %1 is replaced; afterwards it is read back and checked.")
        },
        master: {
            none: qsTr("No master open"), read: qsTr("Reads the master in the edit buffer of the instrument"),
            send: qsTr("Sends the whole master to the edit buffer: nothing is stored"), fromLib: qsTr("Opens the master selected in the Librarian"),
            compare: qsTr("Compare with the master as it was opened (COMPARE on the instrument)"),
            open: qsTr("Open a master: read it from the instrument, take it from the Librarian, or start a new one."),
            neu: qsTr("New master"), instances: "ZONE",
            replaced: qsTr("The master in %1 is replaced; afterwards it is read back and checked.")
        },
        multi: {
            none: qsTr("No multi open"), read: qsTr("Reads the multi in the edit buffer of the instrument"),
            send: qsTr("Sends the whole multi to the edit buffer: nothing is stored"), fromLib: qsTr("Opens the multi selected in the Librarian"),
            compare: qsTr("Compare with the multi as it was opened (COMPARE on the instrument)"),
            open: qsTr("Open a multi: read it from the instrument, take it from the Librarian, or start a new one."),
            neu: qsTr("New multi"), instances: "PART",
            replaced: qsTr("The multi in %1 is replaced; afterwards it is read back and checked.")
        },
        performance: {
            none: qsTr("No performance open"), read: qsTr("Reads the performance in the edit buffer of the instrument"),
            send: qsTr("Sends the whole performance to the edit buffer: nothing is stored"), fromLib: qsTr("Opens the performance selected in the Librarian"),
            compare: qsTr("Compare with the performance as it was opened (COMPARE on the instrument)"),
            open: qsTr("Open a performance: read it from the instrument, take it from the Librarian, or start a new one."),
            neu: qsTr("New performance"), instances: "PART",
            replaced: qsTr("The performance in %1 is replaced; afterwards it is read back and checked.")
        }
    })[editor.kind]
    readonly property string tNone: texts.none
    readonly property string tRead: texts.read
    readonly property string tSend: texts.send
    readonly property string tFromLib: texts.fromLib
    readonly property string tCompare: texts.compare
    readonly property string tOpen: texts.open
    readonly property string tNew: texts.neu
    readonly property string tInstances: texts.instances

    // STORE dal pannello dello strumento
    Connections {
        target: editor
        function onStoreRequested() { storeVoice.open() }
    }

    // Drum Kit: il tasto suonato sullo strumento o sul pannello sceglie il Key (come sullo strumento)
    Connections {
        target: midi
        enabled: page.drum && page.followNotes && page.visible
        function onNoteEvent(note, on, source) {
            if (!on || source === "player") return
            var i = note - editor.firstNote
            if (i >= 0 && i < editor.instanceLabels.length) editor.instanceIndex = i
        }
    }

    component Btn: Button {
        id: b
        Accessible.name: b.text.length <= 2 && b.tip !== undefined && b.tip !== "" ? b.tip : b.text
        property bool primary: false
        property string tip: ""
        implicitHeight: 30
        leftPadding: 10; rightPadding: 10
        ToolTip.visible: hovered && tip !== ""; ToolTip.text: tip; ToolTip.delay: 500
        property string iconName: ""
        property int fontSize: 13
        contentItem: IconText { text: b.text; icon: b.iconName; allowStack: false; dark: b.primary; iconOpacity: 1; color: b.primary ? Theme.accentText : Theme.text; bold: b.primary || b.checked; fontSize: b.fontSize; opacity: b.enabled ? 1 : 0.4 }
        background: Rectangle { radius: 6; color: b.primary ? Theme.accent : (b.checked ? Theme.selected : (b.down ? Theme.borderStrong : Theme.surface2)); border.color: b.checked ? Theme.accent : (b.primary ? Theme.accent : Theme.borderStrong); opacity: b.enabled ? 1 : 0.6 }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        // ---- Barra della voce ----
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: bar.implicitHeight + 16
            radius: 8; color: Theme.surface; border.color: Theme.border
            RowLayout {
                id: bar
                anchors.fill: parent; anchors.margins: 8; spacing: 8
                TextField {
                    id: nameField
                    Layout.preferredWidth: 140
                    enabled: editor.hasVoice
                    text: editor.name
                    maximumLength: 10
                    font.family: Theme.mono; font.pixelSize: 18; font.bold: true
                    color: Theme.text
                    background: Rectangle { radius: 6; color: Theme.surface2; border.color: nameField.activeFocus ? Theme.accent : Theme.borderStrong }
                    onEditingFinished: editor.setName(text)
                }
                ColumnLayout {
                    Layout.preferredWidth: 120; Layout.minimumWidth: 60; Layout.alignment: Qt.AlignVCenter
                    spacing: 0
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: editor.hasVoice ? editor.source : page.tNone; color: Theme.textSoft; font.pixelSize: 12
                        ToolTip.visible: srcMa.containsMouse && truncated; ToolTip.text: text
                        MouseArea { id: srcMa; anchors.fill: parent; hoverEnabled: true } }
                    Text {
                        Layout.fillWidth: true; elide: Text.ElideRight
                        text: !editor.hasVoice ? "" : editor.confirmed ? (editor.modified ? qsTr("Changes sent live to the instrument") : qsTr("Values confirmed by the instrument")) : (midi.online ? qsTr("Values of the application: not yet in the instrument") : qsTr("Offline: values of the application"))
                        color: editor.confirmed ? Theme.ok : Theme.warn; font.pixelSize: 12
                    }
                }
                // Comandi a gruppi, come nel Librarian: la patch, lo strumento, la libreria, il confronto.
                // Ogni gruppo va a capo intero quando la finestra è stretta (linee guida UI §7.1)
                Flow {
                    Layout.fillWidth: true
                    spacing: 8
                // Patch: scegliere, crearne una nuova, chiudere
                ToolGroup {
                    Btn {
                        visible: editor.kind === "voice" || editor.kind === "drum"
                        text: qsTr("Choose…")
                        iconName: "onda"
                        enabled: midi.online
                        tip: (editor.kind === "drum" ? qsTr("Choose a kit…") : qsTr("Choose a voice…")) + " " + qsTr("Puts the instrument in VOICE mode on the chosen program and reads it into the editor")
                        onClicked: page.guardClose(function() { page.chooseVoiceRequested() })
                    }
                    // Performance, Multi e Master: la posizione su cui lavorare, senza passare dal pannello
                    Btn {
                        visible: editor.kind === "performance" || editor.kind === "multi" || editor.kind === "master"
                        text: qsTr("Choose…")
                        iconName: "onda"
                        tip: page.tChooseMemory + " " + (midi.online ? qsTr("Puts the instrument in %1 mode on the chosen position and reads it into the editor").arg(editor.mode)
                                         : qsTr("Offline: opens the position from the library open in the Librarian"))
                        onClicked: memoryPicker.openWith(page.tChooseMemory.replace("…", ""), editor.memoryLabels(), -1)
                    }
                    Btn { id: newBtn; text: page.tNew + " ▾"; onClicked: newMenu.popup(newBtn, 0, newBtn.height); tip: qsTr("From scratch, from a preset, from the library or from the Sound catalogue; Undo goes back to the previous one") }
                    // Chiudere il patch (bug 14): con modifiche si chiede prima
                    Btn {
                        text: qsTr("Close"); enabled: editor.hasVoice
                        tip: qsTr("Closes the patch being edited; if there are changes you can save them first")
                        onClicked: page.guardClose(function() { editor.closePatch() })
                    }
                }
                // Strumento: leggere, inviare, dal vivo, Store
                ToolGroup {
                    Btn { text: qsTr("Read"); iconName: "ricevi"; enabled: midi.online; onClicked: page.readFromInstrument(); tip: page.tRead }
                    Btn { text: qsTr("Send"); iconName: "invia"; enabled: midi.online && editor.hasVoice; onClicked: editor.send(); tip: page.tSend }
                    Check { text: qsTr("Live"); checked: editor.live; onToggled: editor.live = checked; ToolTip.visible: hovered; ToolTip.text: qsTr("Every change is sent at once to the instrument (Parameter Change)") }
                    Btn { text: qsTr("Store…"); iconName: "store"; primary: true; enabled: midi.online && editor.hasVoice; onClicked: storeVoice.open() }
                }
                // Libreria aperta nel Librarian: un pulsante con il menu, così la barra sta su una riga a 1080p
                // (23/12/2026; prima erano tre pulsanti)
                ToolGroup {
                    Btn {
                        id: libBtn
                        text: qsTr("Library") + " ▾"; iconName: "librarian"
                        tip: qsTr("Open the selected patch of the library, put this one back, or save it in a position of your choice")
                        onClicked: libMenu.popup(libBtn, 0, libBtn.height)
                    }
                    Menu {
                        id: libMenu
                        MenuItem { text: qsTr("From the library"); enabled: { librarian.bank; return librarian.current >= 0 && editor.libraryHasMine(librarian.current) } onTriggered: editor.editLibrarySlot(librarian.current); ToolTip.visible: hovered; ToolTip.text: page.tFromLib; ToolTip.delay: 500 }
                        MenuItem { text: qsTr("Back to the library"); enabled: { editor.revision; return editor.fromLibrary() } onTriggered: editor.backToLibrary() }
                        MenuItem {
                            text: qsTr("Save in the library…"); enabled: editor.hasVoice
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("Puts the patch in a position of your choice in the library open in the Librarian (works offline too)")
                            onTriggered: page.saveToLibrary(null)
                        }
                        MenuSeparator {}
                        MenuItem {
                            text: qsTr("Save to a file (SysEx)…"); enabled: editor.hasVoice
                            ToolTip.visible: hovered; ToolTip.delay: 500
                            ToolTip.text: qsTr("Saves the patch as a SysEx file (.syx), the edit buffer dump as the instrument sends it")
                            onTriggered: { saveSoundFile.selectedFile = saveSoundFile.currentFolder + "/" + editor.fileBaseName() + ".syx"; saveSoundFile.open() }
                        }
                    }
                }
                // Modifiche e confronto: annulla, A/B, reset
                ToolGroup {
                    Btn { text: "↶"; fontSize: 20; leftPadding: 8; rightPadding: 8; tip: qsTr("Undo"); enabled: editor.canUndo; onClicked: editor.undo(); Accessible.name: qsTr("Undo") }
                    Btn { text: "↷"; fontSize: 20; leftPadding: 8; rightPadding: 8; tip: qsTr("Redo"); enabled: editor.canRedo; onClicked: editor.redo(); Accessible.name: qsTr("Redo") }
                    // A/B con due fotografie (bug 13): A e B mostrano cosa contengono e quale è caricata;
                    // «Fotografa» mette i valori attuali nello slot scelto
                    Rectangle {
                        implicitWidth: abRow.implicitWidth + 8; implicitHeight: 34
                        radius: 7; color: "transparent"
                        border.color: editor.abDirty ? Theme.warn : "transparent"
                        RowLayout {
                            id: abRow
                            anchors.centerIn: parent; spacing: 4
                            Repeater {
                                model: ["A", "B"]
                                delegate: AbstractButton {
                                    id: ab
                                    required property string modelData
                                    readonly property bool full: modelData === "A" ? editor.hasA : editor.hasB
                                    readonly property bool loaded: editor.abLoaded === modelData
                                    readonly property bool target: editor.abSelected === modelData
                                    enabled: editor.hasVoice && (modelData === "A" || editor.canUseB)
                                    implicitWidth: 34; implicitHeight: 28
                                    onClicked: page.abChoose(modelData)
                                    Accessible.name: qsTr("Snapshot %1").arg(modelData) + (full ? "" : " " + qsTr("(empty)")) + (loaded ? " " + qsTr("(loaded)") : "")
                                    ToolTip.visible: hovered; ToolTip.delay: 400
                                    ToolTip.text: !full ? qsTr("%1 is empty: select it, then press Snapshot").arg(modelData)
                                                : loaded ? qsTr("The current values are those of %1").arg(modelData)
                                                : qsTr("Load the values of %1").arg(modelData)
                                    contentItem: Text { text: ab.modelData; color: ab.loaded ? Theme.accentText : Theme.text; font.bold: true; font.pixelSize: 14; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: ab.enabled ? 1 : 0.35 }
                                    background: Rectangle {
                                        radius: 5
                                        color: ab.loaded ? Theme.accent : (ab.down ? Theme.borderStrong : Theme.surface2)
                                        border.color: ab.full ? Theme.accent : Theme.borderStrong
                                        border.width: ab.full ? 2 : 1
                                        // slot di destinazione della prossima fotografia
                                        Rectangle { visible: ab.target; anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottomMargin: 2; width: 14; height: 3; radius: 1.5; color: ab.loaded ? Theme.accentText : Theme.accent }
                                    }
                                }
                            }
                            Btn {
                                // Solo l'icona, per tenere la barra su una riga (23/12/2026): il testo è nel suggerimento
                                text: ""
                                iconName: "confronta"
                                enabled: editor.hasVoice
                                implicitHeight: 28; leftPadding: 6; rightPadding: 6; fontSize: 17
                                tip: qsTr("Snapshot %1").arg(editor.abSelected) + ": " + qsTr("Puts the current values in %1").arg(editor.abSelected)
                                onClicked: page.abShoot()
                            }
                            Text {
                                visible: editor.abDirty
                                text: qsTr("modified"); color: Theme.warn; font.pixelSize: 12; font.italic: true; rightPadding: 4
                                Accessible.name: qsTr("The current values are not in A nor in B")
                            }
                        }
                    }

                    Btn {
                        text: qsTr("Reset"); enabled: editor.modified
                        onClicked: editor.reset()
                        tip: qsTr("Back to the starting values, as opened or last stored (Undo brings the changes back)")
                    }
                }
                }
            }
        }

        // Lo strumento è in un altro modo: le modifiche vanno all'edit buffer giusto ma non si sentono
        // (prove del 15/12/2026, G4 e G6: mixer e GM Reset in VOICE). Cambiare modo da soli ricaricherebbe
        // dalla memoria: lo fa il pulsante, che poi rimanda il contenuto dell'editor.
        Rectangle {
            id: modeBar
            Layout.fillWidth: true
            readonly property string here: midi.instrumentMode
            // In MULTI e in MASTER la voce della parte o della zona si sente anche dall'editor Voice
            // Anche senza patch aperta (23/12/2026): si vede appena si apre la scheda che lo strumento è in un
            // altro modo, e il pulsante per cambiarlo sta qui (prima era in mezzo ai comandi)
            readonly property bool hearsAnyway: (editor.kind === "voice" || editor.kind === "drum") && (here === "MULTI/SEQPLAY" || here === "MASTER")
            visible: midi.online && here !== "" && here !== editor.mode && (!editor.hasVoice || (editor.live && !hearsAnyway))
            implicitHeight: modeRow.implicitHeight + 12
            radius: 6; color: Theme.warnBg; border.color: Theme.warnEdge
            RowLayout {
                id: modeRow
                anchors.fill: parent; anchors.margins: 6; anchors.leftMargin: 10
                spacing: 10
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 12
                    text: !editor.hasVoice
                          ? qsTr("The instrument is in %1 mode: to read the %2 from it or to hear it, the instrument has to be in %3.")
                            .arg(modeBar.here).arg(page.kindWord).arg(editor.mode)
                          : qsTr("The instrument is in %1 mode: what you change here goes to its %2 but is not heard until the instrument is in %3.")
                          .arg(modeBar.here).arg(editor.kind === "performance" ? qsTr("performance") : editor.kind === "multi" ? qsTr("multi")
                                                   : editor.kind === "master" ? qsTr("master") : qsTr("voice")).arg(editor.mode)
                }
                Btn {
                    text: qsTr("Switch the instrument to %1").arg(editor.mode)
                    primary: !editor.hasVoice
                    onClicked: editor.hasVoice ? editor.resumeOnInstrument() : midi.modeChange(editor.mode)
                    tip: qsTr("Changes mode on the instrument and sends what is in the editor again (changing mode reloads from the memory)")
                }
            }
        }

        // PRF-11: voci utente usate dalle parti. Il file della performance (o del multi) non le contiene:
        // se nella libreria mancano o sono diverse da quelle dello strumento, altrove suonerebbe diversa
        Rectangle {
            id: userVoicesBar
            Layout.fillWidth: true
            property var list: []
            function refresh() { list = (editor.kind === "performance" || editor.kind === "multi") && editor.hasVoice ? editor.userVoices() : [] }
            Connections { target: editor; function onVoiceChanged() { userVoicesBar.refresh() } }
            Connections { target: librarian; function onMirrorChanged() { userVoicesBar.refresh() } }
            Component.onCompleted: refresh()
            readonly property int missing: list.filter(function(v) { return v.status === "missing" || v.status === "unknown-missing" }).length
            readonly property int different: list.filter(function(v) { return v.status === "different" }).length
            readonly property int copyable: list.filter(function(v) { return v.status === "missing" || v.status === "different" }).length
            visible: list.length > 0
            implicitHeight: uvRow.implicitHeight + 12
            radius: 6
            color: missing + different > 0 ? Theme.warnBg : Theme.surface
            border.color: missing + different > 0 ? Theme.warnEdge : Theme.border
            RowLayout {
                id: uvRow
                anchors.fill: parent; anchors.margins: 6; anchors.leftMargin: 10
                spacing: 10
                Text {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text; font.pixelSize: 12
                    text: {
                        var l = userVoicesBar.list, names = []
                        for (var i = 0; i < l.length && i < 4; i++) names.push(l[i].label + (l[i].name ? " «" + l[i].name + "»" : ""))
                        var s = qsTr("Uses %n user voice(s): ", "", l.length) + names.join(", ") + (l.length > 4 ? "…" : "") + "."
                        if (userVoicesBar.missing) s += " " + qsTr("%n missing in the open library.", "", userVoicesBar.missing)
                        if (userVoicesBar.different) s += " " + qsTr("%n different from the instrument.", "", userVoicesBar.different)
                        var unknown = l.filter(function(v) { return v.status === "unknown" }).length
                        if (userVoicesBar.missing + userVoicesBar.different === 0)
                            s += " " + (unknown ? qsTr("The instrument's memory has not been read: the library cannot be compared with it.")
                                                : qsTr("The open library has the same voices as the instrument."))
                        else s += " " + qsTr("Elsewhere it would sound different: keep the voices with it.")
                        return s
                    }
                }
                Btn {
                    visible: userVoicesBar.copyable > 0
                    text: qsTr("Copy the voices into the library")
                    tip: qsTr("Copies the missing or different voices from the instrument's copy into the open library (one Undo in the Librarian)")
                    onClicked: { editor.copyUserVoicesToLibrary(); userVoicesBar.refresh() }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            spacing: 10

            // ---- Pagine ----
            // Pagine in due schede separate: la parte comune e quella di Element/Key/Part/Zone
            Item {
                Layout.preferredWidth: 224; Layout.fillHeight: true
                // La colonna scorre quando le pagine e le parti non ci stanno (Multi: 16 parti)
                Flickable {
                    id: pagesFlick
                    anchors.fill: parent
                    clip: true
                    contentHeight: pagesCol.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { policy: pagesFlick.contentHeight > pagesFlick.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
                ColumnLayout {
                    id: pagesCol
                    width: pagesFlick.width - (pagesFlick.contentHeight > pagesFlick.height ? 10 : 0); spacing: 10
                    // Ricerca dei parametri (EDC-12)
                    TextField {
                        id: paramSearch
                        Layout.fillWidth: true
                        implicitHeight: appSettings.touchMode ? 40 : 30
                        visible: editor.hasVoice
                        placeholderText: qsTr("Find a parameter…")
                        color: Theme.text; placeholderTextColor: Theme.textDim; selectByMouse: true
                        background: Rectangle { radius: 6; color: Theme.surface; border.color: paramSearch.activeFocus ? Theme.accent : Theme.border }
                        Accessible.name: qsTr("Find a parameter")
                        property var results: []
                        onTextChanged: { results = page.searchParams(text); if (text.trim().length >= 2) searchPop.open(); else searchPop.close() }
                        Keys.onDownPressed: if (searchPop.opened) { searchList.forceActiveFocus(); searchList.currentIndex = 0 }
                        Keys.onReturnPressed: if (results.length) page.goToParam(results[0])
                        Keys.onEscapePressed: { text = ""; page.forceActiveFocus() }
                        Popup {
                            id: searchPop
                            y: paramSearch.height + 2
                            width: Math.max(paramSearch.width, 460)
                            height: Math.max(44, Math.min(420, searchList.contentHeight + 12))
                            padding: 6
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            background: Rectangle { radius: 8; color: Theme.dialog; border.color: Theme.dialogBorder }
                            contentItem: ListView {
                                id: searchList
                                clip: true
                                model: paramSearch.results
                                keyNavigationEnabled: true
                                Keys.onReturnPressed: if (currentIndex >= 0) { searchPop.close(); page.goToParam(paramSearch.results[currentIndex]) }
                                Keys.onEscapePressed: { searchPop.close(); paramSearch.forceActiveFocus() }
                                delegate: AbstractButton {
                                    id: sr
                                    required property var modelData
                                    required property int index
                                    width: searchList.width
                                    implicitHeight: srCol.implicitHeight + 8
                                    onClicked: { searchPop.close(); page.goToParam(sr.modelData) }
                                    background: Rectangle { radius: 5; color: sr.hovered || searchList.currentIndex === sr.index ? Theme.surface2 : "transparent" }
                                    contentItem: Column {
                                        id: srCol
                                        leftPadding: 6; topPadding: 4
                                        Text { text: sr.modelData.label + (sr.modelData.label !== sr.modelData.name ? "  <font color='" + Theme.textDim + "'>" + sr.modelData.name + "</font>" : ""); textFormat: Text.StyledText; color: Theme.text; font.pixelSize: 13 }
                                        Text { text: sr.modelData.where; color: Theme.textSoft; font.pixelSize: 11 }
                                        Text { text: sr.modelData.path; color: Theme.textDim; font.pixelSize: 10; font.family: Theme.mono }
                                    }
                                }
                                Text {
                                    anchors.centerIn: parent; visible: searchList.count === 0
                                    text: qsTr("No parameter with this name"); color: Theme.textDim; font.pixelSize: 12
                                }
                            }
                        }
                    }
                    Rectangle {
                        visible: editor.hasVoice && page.goalList.length > 0
                        Layout.fillWidth: true; implicitHeight: goalCol.implicitHeight + 16
                        radius: 8; color: Theme.surface; border.color: Theme.border
                        Column {
                            id: goalCol
                            x: 8; y: 8; width: parent.width - 16; spacing: 2
                            Text { text: qsTr("Areas").toUpperCase(); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                            Repeater {
                                model: page.goalList
                                delegate: AbstractButton {
                                    id: gb
                                    required property var modelData
                                    readonly property bool on: page.pageKey === modelData.key && !page.mixer
                                    readonly property var info: page.goalInfo(modelData.key)
                                    width: goalCol.width
                                    implicitHeight: gbc.implicitHeight + 8
                                    onClicked: { page.mixer = false; editor.page = modelData.key }
                                    Accessible.name: info.title; Accessible.description: info.hint
                                    ToolTip.visible: hovered; ToolTip.delay: 700; ToolTip.text: info.hint
                                    contentItem: Column {
                                        id: gbc
                                        leftPadding: 8; topPadding: 4
                                        Text { text: gb.info.title + (gb.modelData.key === "goal:custom" ? "  (" + (gb.modelData.count || 0) + ")" : ""); color: gb.on ? Theme.text : Theme.textSoft; font.bold: gb.on }
                                        Text { visible: gb.on; width: gb.width - 16; text: gb.info.hint; color: Theme.textDim; font.pixelSize: 11; wrapMode: Text.WordWrap }
                                    }
                                    background: Rectangle { radius: 6; color: gb.on ? Theme.selected : (gb.hovered ? Theme.surface2 : "transparent") }
                                }
                            }
                        }
                    }
                    Rectangle {
                    visible: page.hasMixer || page.drum
                    Layout.fillWidth: true; implicitHeight: commonCol.implicitHeight + 16
                    radius: 8; color: Theme.surface; border.color: Theme.border
                    ColumnLayout {
                    id: commonCol
                    x: 8; y: 8; width: parent.width - 16; spacing: 4
                    Text { text: qsTr("Common").toUpperCase(); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                    AbstractButton {
                        id: mixBtn
                        visible: page.hasMixer || page.drum
                        Layout.fillWidth: true; implicitHeight: 30
                        onClicked: page.mixer = true
                        contentItem: Text { text: page.drum ? qsTr("Key list") : qsTr("Mixer"); color: page.mixer ? Theme.text : Theme.textSoft; font.bold: page.mixer; leftPadding: 8; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 6; color: page.mixer ? Theme.selected : (mixBtn.hovered ? Theme.surface2 : "transparent") }
                    }
                    }
                    }
                    Rectangle {
                    Layout.fillWidth: true; implicitHeight: elemCol.implicitHeight + 16
                    radius: 8; color: Theme.surface; border.color: Theme.border
                    ColumnLayout {
                    id: elemCol
                    x: 8; y: 8; width: parent.width - 16; spacing: 4
                    Text { text: page.tInstances; color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.8 }
                    // Voice: 4 Element con la spia di accensione
                    Flow {
                        Layout.fillWidth: true
                        visible: !page.drum
                        spacing: 4
                        Repeater {
                            model: page.drum ? 0 : editor.instanceLabels.length
                            delegate: AbstractButton {
                                id: eb
                                required property int index
                                readonly property bool hasSwitch: editor.instanceSwitches.length > 0
                                implicitWidth: (editor.instanceLabels[index].length > 2 ? 52 : 28) + (hasSwitch ? 14 : 0); implicitHeight: appSettings.touchMode ? 40 : 30
                                readonly property bool on: editor.instanceSwitches.length === 0 || editor.instanceSwitches[index] === true
                                readonly property bool isLinked: editor.linked.indexOf(index) >= 0
                                // Clic: si modifica questa istanza. Pressione lunga (tocco, penna), clic destro o la spia:
                                // accende o spegne l'istanza senza cambiare quella in modifica (segnalazione di un utente)
                                MouseArea {
                                    id: ebm; anchors.fill: parent; hoverEnabled: true
                                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                                    pressAndHoldInterval: 500
                                    onClicked: function(m) { if (m.button === Qt.RightButton) { if (eb.hasSwitch) editor.toggleInstanceSwitch(eb.index) } else page.pickInstance(eb.index, m.modifiers) }
                                    onPressAndHold: function(m) { if (eb.hasSwitch && m.button === Qt.LeftButton) editor.toggleInstanceSwitch(eb.index); else m.accepted = false }
                                }
                                // La spia è un interruttore: zona da toccare più grande del pallino
                                MouseArea {
                                    visible: eb.hasSwitch
                                    anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
                                    width: appSettings.touchMode ? 24 : 18
                                    onClicked: editor.toggleInstanceSwitch(eb.index)
                                }
                                Keys.onSpacePressed: if (eb.hasSwitch) editor.toggleInstanceSwitch(eb.index)
                                ToolTip.visible: ebm.containsMouse; ToolTip.delay: 700
                                ToolTip.text: page.tInstances + " " + editor.instanceLabels[index] + " — " + (eb.hasSwitch ? qsTr("the light (or a right click, or a long press) switches it on and off.") + " " : "") + qsTr("Ctrl+click or Shift+click to edit several together.")
                                Accessible.name: page.tInstances + " " + editor.instanceLabels[index] + (eb.hasSwitch ? " · " + (eb.on ? qsTr("on") : qsTr("off")) : "") + (isLinked ? " · " + qsTr("edited together") : "")
                                contentItem: Text { rightPadding: eb.hasSwitch ? 14 : 0; text: editor.instanceLabels[eb.index]; color: eb.on ? Theme.text : Theme.textDim; font.strikeout: !eb.on; font.bold: page.element === eb.index; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                background: Rectangle { radius: 6; color: page.element === eb.index ? Theme.selected : eb.isLinked ? Theme.linkedBg : Theme.surface2; border.color: page.element === eb.index ? Theme.accent : eb.isLinked ? Theme.linked : Theme.borderStrong; border.width: eb.isLinked ? 2 : 1
                                    Rectangle { visible: eb.hasSwitch; width: 9; height: 9; radius: 4.5; anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 6; color: eb.on ? Theme.ok : "transparent"; border.color: eb.on ? Theme.ok : Theme.textDim; border.width: 1.5 } }
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: { editor.revision; return !editor.instanceVerifiable(page.element) }
                        text: qsTr("PLG part: supported from the documentation only, it could not be tested on an instrument with boards.")
                        color: Theme.warn; font.pixelSize: 12; wrapMode: Text.WordWrap
                    }
                    // Drum Kit: tasto scelto, precedente e successivo; la tastiera sopra i parametri
                    RowLayout {
                        visible: page.drum
                        spacing: 4
                        Btn { text: "◀"; enabled: page.element > 0; onClicked: editor.instanceIndex = page.element - 1; Accessible.name: qsTr("Previous key") }
                        Text {
                            Layout.fillWidth: true
                            text: editor.instanceLabels[page.element] || ""
                            color: Theme.text; font.family: Theme.mono; font.pixelSize: 16; font.bold: true; horizontalAlignment: Text.AlignHCenter
                        }
                        Btn { text: "▶"; enabled: page.element < editor.instanceLabels.length - 1; onClicked: editor.instanceIndex = page.element + 1; Accessible.name: qsTr("Next key") }
                    }
                    Check {
                        visible: page.drum
                        text: qsTr("Follow played notes"); checked: page.followNotes; onToggled: page.followNotes = checked
                        ToolTip.visible: hovered; ToolTip.text: qsTr("The key played on the instrument or on the panel becomes the key being edited")
                    }
                    // Copia, incolla e scambio (EDC-20) su una riga, in tre parti uguali; Ctrl+clic o Maiusc+clic
                    // per modificarne più insieme (DRM-10) sta nel suggerimento dei pulsanti 1–4
                    RowLayout {
                        Layout.fillWidth: true; spacing: 4
                        visible: editor.hasVoice
                        Btn {
                            text: qsTr("Copy"); implicitHeight: 26; Layout.fillWidth: true; Layout.preferredWidth: 1; leftPadding: 4; rightPadding: 4
                            tip: editor.linked.length > 1 ? qsTr("Copies the %n selected", "", editor.linked.length) : qsTr("Copies %1 %2").arg(page.tInstance).arg(editor.instanceLabels[page.element] || "")
                            onClicked: editor.copyInstances(editor.linked.length > 1 ? editor.linked : [page.element])
                        }
                        Btn {
                            text: qsTr("Paste"); implicitHeight: 26; Layout.fillWidth: true; Layout.preferredWidth: 1; leftPadding: 4; rightPadding: 4
                            enabled: { editor.revision; return editor.instanceClip !== "" && editor.canPasteInstances(page.element) }
                            tip: editor.instanceClip !== "" ? qsTr("Pastes %1 from %2 %3 on").arg(editor.instanceClip).arg(page.tInstance).arg(editor.instanceLabels[page.element] || "") : qsTr("Copy first")
                            onClicked: editor.pasteInstances(page.element)
                        }
                        Btn {
                            text: qsTr("Swap…"); implicitHeight: 26; Layout.fillWidth: true; Layout.preferredWidth: 1; leftPadding: 4; rightPadding: 4
                            tip: qsTr("Swaps %1 %2 with another one").arg(page.tInstance).arg(editor.instanceLabels[page.element] || "")
                            onClicked: swapPicker.openWith(qsTr("Swap %1 %2 with…").arg(page.tInstance).arg(editor.instanceLabels[page.element] || ""), editor.instanceLabels, page.element)
                        }
                    }
                    Text {
                        visible: editor.linked.length > 1
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                        color: Theme.linked
                        text: qsTr("Edited together: %1. Numbers change by the same amount, lists and switches take the same value.").arg(editor.linked.map(function(i) { return editor.instanceLabels[i] }).join(", "))
                    }
                    Btn {
                        visible: editor.linked.length > 1; implicitHeight: 26
                        text: qsTr("Edit one at a time"); onClicked: editor.clearLinked()
                    }
                    Text {
                        visible: editor.instanceClip !== "" || editor.groupClip !== ""
                        Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12; color: Theme.textDim
                        text: qsTr("Clipboard: %1").arg([editor.instanceClip, editor.groupClip].filter(function(x) { return x !== "" }).join(" · "))
                    }
                    }
                    }
                }
                }
            }

            // ---- Parametri ----
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                radius: 8; color: Theme.surface; border.color: Theme.border
                DrumKeyList {
                    anchors.fill: parent; anchors.margins: 10
                    visible: page.mixer && page.drum && editor.hasVoice
                    editor: page.editor
                    onOpenKey: function(i) {
                        page.mixer = false
                        editor.instanceIndex = i
                        var el = editor.pages.filter(function(p) { return p.element })
                        if (el.length && !page.elementPage) editor.page = el[0].key
                    }
                }
                PartMixer {
                    anchors.fill: parent; anchors.margins: 10
                    visible: page.mixer && page.hasMixer && editor.hasVoice
                    editor: page.editor
                    onChooseVoice: function(id, i, b, n) { page.choosePartVoiceRequested(id, i, b, n) }
                    onOpenPart: function(i) {
                        page.mixer = false
                        editor.instanceIndex = i
                        var el = editor.pages.filter(function(p) { return p.element })
                        if (el.length && !page.elementPage) editor.page = el[0].key
                    }
                }
                // Parte, zona o element in modifica sempre in evidenza (bug 5)
                Rectangle {
                    id: partBanner
                    visible: !page.mixer && editor.hasVoice && page.elementPage && !page.drum && editor.kind !== "voice"
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                    height: visible ? bannerCol.implicitHeight + 10 : 0
                    radius: 6; color: Theme.selectedSoft; border.color: Theme.accent
                    readonly property var part: {
                        editor.revision
                        var l = page.hasMixer ? editor.partSummary() : []
                        for (var i = 0; i < l.length; i++) if (l[i].index === page.element) return l[i]
                        return null
                    }
                    Column {
                        id: bannerCol
                        anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.leftMargin: 10
                        Text {
                            width: parent.width; elide: Text.ElideRight; color: Theme.text; font.pixelSize: 14; textFormat: Text.StyledText
                            text: qsTr("Editing %1 <b>%2</b>").arg(page.tInstances.toLowerCase()).arg(editor.instanceLabels[page.element] || "")
                                  + (partBanner.part ? "  ·  <b>" + partBanner.part.voice + "</b>" + (partBanner.part.channel ? "  ·  " + qsTr("ch %1").arg(partBanner.part.channel) : "") : "")
                        }
                        Text {
                            visible: editor.kind === "multi"
                            width: parent.width; wrapMode: Text.WordWrap; color: Theme.textDim; font.pixelSize: 12
                            text: qsTr("On the instrument, in Multi mode only Normal Voices of the parts can be edited (not Drum Kits nor Plug-in voices), and they are stored as User Voices.")
                        }
                    }
                }
                KeyStrip {
                    id: strip
                    visible: page.drum && editor.hasVoice && page.elementPage
                    anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 10
                    height: visible ? 54 : 0
                }
                // Striscia informativa del parametro scelto (bug 17): sempre visibile, anche al tocco,
                // al posto dei tooltip. L'indirizzo SysEx solo in modalità di debug.
                Rectangle {
                    id: legend
                    visible: editor.hasVoice && !page.mixer
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                    anchors.margins: 8
                    height: infoCol.implicitHeight + 12
                    radius: 6; color: Theme.surface2; border.color: Theme.border
                    readonly property var info: { editor.revision; editor.selected; return editor.selected ? editor.paramInfo(editor.selected, page.element, appSettings.effectiveLanguage) : ({}) }
                    Column {
                        id: infoCol
                        anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 2
                        Text {
                            width: parent.width; elide: Text.ElideRight; textFormat: Text.StyledText; font.pixelSize: 12; color: Theme.textSoft
                            visible: !!legend.info.name
                            text: "<b>" + (legend.info.name || "") + "</b>  <font color='" + Theme.textDim + "'>" + (page.instrumentPath(page.pageKey, page.groupOf(editor.selected)) || legend.info.section || "") + "</font>"
                                  + "  ·  " + qsTr("value %1").arg(legend.info.text || "")
                                  + "  ·  " + qsTr("range %1 … %2").arg(legend.info.minText || "").arg(legend.info.maxText || "")
                                  + (legend.info.defaultText !== undefined ? "  ·  " + qsTr("default %1").arg(legend.info.defaultText) : "")
                                  + (appSettings.showAddresses ? "  ·  <font color='" + Theme.warn + "'>" + (legend.info.address || "") + " · " + (legend.info.datalist || "") + (legend.info.sysex ? " · " + legend.info.sysex : "") + "</font>" : "")
                        }
                        Text {
                            width: parent.width; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; font.pixelSize: 12; color: Theme.text
                            text: !legend.info.name ? qsTr("Choose a parameter to see what it does. Double-click a value to type it; the ⋯ button has default, starting value and centre.")
                                : (legend.info.description || qsTr("No description yet for this parameter."))
                                  + (legend.info.status ? "  " + qsTr("“?”: only one source describes it or the sources disagree; to be checked on the instrument.") : "")
                        }
                    }
                }
                // Tastiera con gli intervalli di Element, parti e zone (VCE-21, MST-12)
                RangeKeyboard {
                    id: rangeKb
                    visible: editor.hasVoice && !page.drum && !page.mixer
                    editor: page.editor
                    collapsed: editor.kind === "multi"
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: legend.top
                    anchors.leftMargin: 10; anchors.rightMargin: 10; anchors.bottomMargin: 6
                    height: visible ? implicitHeight : 0
                }
                // Un Element alla volta o tutti insieme (solo nelle aree che lo prevedono): fuori dalla parte che
                // scorre, così resta sempre a portata
                Item {
                    id: tableBar
                    visible: editor.hasVoice && !page.mixer && page.byGoal && page.tableColumns.length > 0
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.top: strip.visible ? strip.bottom : partBanner.visible ? partBanner.bottom : parent.top
                    anchors.leftMargin: 10; anchors.rightMargin: 10; anchors.topMargin: visible ? 10 : 0
                    height: visible ? tableSwitch.implicitHeight : 0
                    RowLayout {
                        id: tableSwitch
                        width: Math.min(parent.width, appSettings.touchMode ? 420 : 340)
                        spacing: 4
                            Repeater {
                                model: ({ drum: [{ on: false, label: qsTr("One key") }, { on: true, label: qsTr("Keys in use") }], master: [{ on: false, label: qsTr("One zone") }, { on: true, label: qsTr("All zones") }], performance: [{ on: false, label: qsTr("One part") }, { on: true, label: qsTr("All parts") }], multi: [{ on: false, label: qsTr("One part") }, { on: true, label: qsTr("All parts") }] })[editor.kind] || [{ on: false, label: qsTr("One Element") }, { on: true, label: qsTr("All Elements") }]
                                delegate: AbstractButton {
                                    id: tv
                                    required property var modelData
                                    readonly property bool chosen: editor.tableView === modelData.on
                                    Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: appSettings.touchMode ? 40 : 28
                                    checkable: true; checked: chosen
                                    onClicked: editor.tableView = modelData.on
                                    Accessible.name: modelData.label
                                    contentItem: Text { text: tv.modelData.label; color: tv.chosen ? Theme.accentText : Theme.text; font.pixelSize: 12; font.bold: tv.chosen; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    background: Rectangle { radius: 6; color: tv.chosen ? Theme.accent : (tv.hovered ? Theme.surface2 : Theme.surface); border.color: tv.chosen ? Theme.accent : Theme.border }
                                }
                            }
                    }
                }
                ScrollView {
                    id: sv
                    anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: rangeKb.visible ? rangeKb.top : legend.top
                    anchors.top: tableBar.visible ? tableBar.bottom : strip.visible ? strip.bottom : partBanner.visible ? partBanner.bottom : parent.top
                    anchors.margins: 10
                    contentWidth: availableWidth
                    visible: editor.hasVoice && !page.mixer
                    // Gruppi su colonne bilanciate: ogni gruppo va nella colonna più corta, così non
                    // restano buchi sotto i gruppi brevi
                    Column {
                    width: sv.availableWidth
                    spacing: 10
                    ElementTable {
                        id: elementTable
                        visible: page.showTable
                        width: parent.width; height: visible ? implicitHeight : 0
                        editor: page.editor
                        host: page
                        columns: visible ? page.tableColumns : []
                        onOpenElement: function(i) { editor.instanceIndex = i; editor.tableView = false }
                        nameHeader: page.tableName.header || ""
                        onWaveRequested: function(i) { page.openRowName(i) }
                    }
                    // Master EQ: le cinque bande in una curva sola (bug 15)
                    ResponseCurve {
                        visible: page.pageKey === "meq" && page.groups.length > 0
                        width: parent.width; height: visible ? 150 : 0
                        editor: page.editor
                        mode: "meq"
                        instance: 0
                        bands: visible ? page.groups.map(function(g) { return { title: g.title, params: page.currentAll(g.params) } }) : []
                    }
                    EffectChain {
                        width: parent.width
                        editor: page.editor
                        groups: page.rawGroups
                        selectedFx: page.fxFocus === "" ? "" : page.fxEffective(page.rawGroups)
                        onPicked: function(key) { page.fxFocus = key }
                        onRoutingRequested: routingCard.flash()
                        sourceLabel: ({ voice: qsTr("Voice"), drum: qsTr("Drum Kit"), performance: qsTr("Parts"), multi: qsTr("Parts"), master: qsTr("Master") })[editor.kind] || ""
                    }
                    // Routing della voce (24/12/2026): sempre visibile sotto lo schema, qualunque effetto sia aperto.
                    // Collegamento A/B e Chorus → Reverb sopra; per ogni Element dove entra e quanto manda.
                    Rectangle {
                        id: routingCard
                        readonly property bool voice: editor.kind === "voice"
                        readonly property bool parts: editor.kind === "performance" || editor.kind === "multi"
                        readonly property bool shown: (voice || parts) && page.pageKey === "goal:space" && !page.showTable && editor.hasVoice
                        visible: shown
                        width: parent.width; height: shown ? routingCol.implicitHeight + 16 : 0
                        radius: 8; color: Theme.surface2; border.color: flashT.running ? Theme.accent : Theme.border; border.width: flashT.running ? 2 : 1
                        function flash() { flashT.restart() }
                        Timer { id: flashT; interval: 900 }
                        Column {
                            id: routingCol
                            x: 10; y: 8; width: parent.width - 20; spacing: 4
                            Text { text: qsTr("Routing"); color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.6 }
                            // Performance e Multi: quali parti usano le insertion della loro voce (Insertion Part Sw,
                            // al massimo otto insieme; 26/12/2026)
                            Flow {
                                id: insFlow
                                visible: routingCard.parts
                                width: parent.width; spacing: 6
                                readonly property var items: { editor.revision; return routingCard.parts ? editor.insertionParts() : [] }
                                readonly property int count: { var n = 0; for (var i = 0; i < items.length; i++) if (items[i].on) n++; return n }
                                Text {
                                    height: appSettings.touchMode ? 40 : 28; verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Insertion effects on (%1 of 8):").arg(insFlow.count)
                                    color: Theme.textSoft; font.pixelSize: 13
                                }
                                Repeater {
                                    model: insFlow.items
                                    delegate: AbstractButton {
                                        id: ip
                                        required property var modelData
                                        readonly property bool full: !modelData.on && insFlow.count >= 8
                                        implicitWidth: Math.max(implicitHeight, ipt.implicitWidth + 16); implicitHeight: appSettings.touchMode ? 40 : 28
                                        hoverEnabled: true
                                        onClicked: editor.setInsertionPart(modelData.index, !modelData.on)  // l'ottava in più resta spenta: lo dice il suggerimento
                                        Accessible.role: Accessible.CheckBox; Accessible.checked: modelData.on
                                        Accessible.name: qsTr("Insertion effects of part %1").arg(modelData.label)
                                        ToolTip.visible: hovered; ToolTip.delay: 500
                                        ToolTip.text: (modelData.on ? qsTr("Part %1 uses the insertion effects of its voice.") : qsTr("Part %1 without insertion effects.")).arg(modelData.label)
                                                      + (ip.full ? "\n" + qsTr("Already eight on: turn one off first.") : "")
                                                      + (modelData.plg ? "\n" + qsTr("PLG part: from the documentation, not verified.") : "")
                                        background: Rectangle { radius: 6; color: ip.modelData.on ? Theme.accent : (ip.hovered ? Theme.surface2 : Theme.surface); border.color: ip.modelData.on ? Theme.accent : Theme.borderStrong; opacity: ip.full ? 0.5 : 1 }
                                        contentItem: Text { id: ipt; text: ip.modelData.label; color: ip.modelData.on ? Theme.accentText : Theme.text; font.pixelSize: 13; font.bold: ip.modelData.on; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                    }
                                }
                            }
                            ElementTable {
                                visible: routingCard.voice
                                width: parent.width; height: routingCard.shown && routingCard.voice ? implicitHeight : 0
                                editor: page.editor
                                host: page
                                columns: routingCard.shown && routingCard.voice ? [
                                    { kind: "value", id: "41xx16", label: qsTr("Goes into"), sec: qsTr("Insertion"),
                                      common: [{ kind: "value", id: "400040", label: qsTr("A and B") }] },
                                    { kind: "value", id: "41xx13", label: qsTr("Reverb send"), sec: qsTr("Reverb and chorus"),
                                      common: [{ kind: "value", id: "400224", label: qsTr("Chorus → Reverb") }] },
                                    { kind: "value", id: "41xx14", label: qsTr("Chorus send"), sec: qsTr("Reverb and chorus") }] : []
                                onOpenElement: function(i) { editor.instanceIndex = i }
                                onWaveRequested: function(i) { page.openRowName(i) }
                            }
                        }
                    }
                    Row {
                        id: columnsRow
                        spacing: 10
                        visible: !page.showTable
                        readonly property int count: Math.max(1, Math.min(4, Math.floor((sv.availableWidth + 10) / 330)))
                        readonly property real colWidth: (sv.availableWidth - (count - 1) * 10) / count
                        // Pagina degli effetti: le colonne seguono lo schema da sinistra a destra
                        // (Insertion, poi Chorus, poi Reverb), non l'altezza
                        function effectKind(grp) {
                            var ps = grp.params
                            for (var i = 0; i < ps.length; i++) {
                                var t = ps[i].table
                                if (t === "INSERT_CONNECT1" || t === "INSFX_TYPES") return "ins"
                                if (t === "CHORUS_TYPES") return "chorus"
                                if (t === "REVERB_TYPES") return "reverb"
                            }
                            return ""
                        }
                        function effectColumns(g) {
                            var ins = [], ch = [], rv = [], rest = []
                            for (var i = 0; i < g.length; i++) {
                                var k = effectKind(g[i])
                                if (k === "ins") ins.push(g[i]); else if (k === "chorus") ch.push(g[i]); else if (k === "reverb") rv.push(g[i]); else rest.push(g[i])
                            }
                            var slots = []
                            // Con 4 colonne Insertion B ha la sua; altrimenti A e B stanno insieme, come in parallelo
                            if (ins.length > 2 && count >= 4) { slots.push(ins.slice(0, ins.length - 1)); slots.push([ins[ins.length - 1]]) }
                            else if (ins.length) slots.push(ins)
                            if (ch.length) slots.push(ch)
                            if (rv.length) slots.push(rv)
                            var cols = []
                            for (var c = 0; c < count; c++) cols.push([])
                            for (var j = 0; j < slots.length; j++) cols[Math.min(j, count - 1)] = cols[Math.min(j, count - 1)].concat(slots[j])
                            // Il resto (Master Effect...) nella colonna più corta
                            for (var r = 0; r < rest.length; r++) {
                                var best = 0
                                for (var c2 = 1; c2 < count; c2++) if (cols[c2].length < cols[best].length) best = c2
                                cols[best].push(rest[r])
                            }
                            return cols
                        }
                        readonly property var columns: {
                            var g = page.groups
                            var fx = false
                            for (var e = 0; e < g.length; e++) if (effectKind(g[e]) === "chorus" || effectKind(g[e]) === "reverb") fx = true
                            // Un effetto alla volta (24/12/2026): quello scelto nello schema, più i riquadri che non
                            // sono di un effetto (mandate e pan); «Tutti» li mostra affiancati come prima
                            if (fx && page.fxFocus === "") return effectColumns(g)
                            if (fx) { var all = g, f = page.fxEffective(all); g = g.filter(function(x) { var k = page.fxKeyOf(x, all); return k === "" || k === f || (k === "ins" && (f === "insA" || f === "insB")) }) }
                            var cols = [], h = []
                            for (var c = 0; c < count; c++) { cols.push([]); h.push(0) }
                            for (var i = 0; i < g.length; i++) {
                                var est = 34 + (g[i].envelope ? 140 : 0) + (curveKind(g[i]) !== "" ? 128 : 0) + (g[i].graph ? 120 : 0)
                                for (var k = 0; k < g[i].params.length; k++) est += (g[i].params[k].control === "patch" ? 54 : 28) + 4
                                var best = 0
                                for (var j = 1; j < count; j++) if (h[j] < h[best] - 1) best = j
                                cols[best].push(g[i]); h[best] += est + 10
                            }
                            return cols
                        }
                        Repeater {
                            model: columnsRow.columns
                            delegate: Column {
                                id: column
                                required property var modelData
                                width: columnsRow.colWidth
                                spacing: 10
                                Repeater {
                                    model: column.modelData
                                    delegate: Rectangle {
                                        id: card
                                        required property var modelData
                                        width: column.width
                                        height: col.implicitHeight + 16
                                        radius: 8; color: Theme.surface2; border.color: Theme.border
                                        Column {
                                            id: col
                                            x: 10; y: 8; width: parent.width - 20; spacing: 4
                                            RowLayout {
                                                width: col.width; spacing: 4
                                                Text { Layout.fillWidth: true; text: card.modelData.title; color: Theme.textDim; font.pixelSize: 12; font.bold: true; font.letterSpacing: 0.6; bottomPadding: 2; elide: Text.ElideRight }
                                                // Da quale pagina dello strumento (e del manuale) viene il gruppo: un riferimento, non un
                                                // pulsante, ora che non c'è più la vista per pagina (23/12/2026)
                                                Control {
                                                    id: srcChip
                                                    visible: (card.modelData.page || "") !== ""
                                                    readonly property bool isElem: page.isElementPage(card.modelData.page || "")
                                                    implicitHeight: appSettings.touchMode ? 30 : 22; implicitWidth: srcT.implicitWidth + 16
                                                    hoverEnabled: true
                                                    Accessible.role: Accessible.StaticText; Accessible.name: srcT.text
                                                    ToolTip.visible: hovered; ToolTip.delay: 500
                                                    ToolTip.text: (isElem ? qsTr("Parameter of the Element chosen on the left.") : qsTr("Common parameter: it applies to the whole voice.")) + " " + qsTr("On the instrument and in the manual it is on this page.")
                                                    contentItem: Text { id: srcT; text: (srcChip.isElem ? page.tInstance + " " + (editor.instanceLabels[page.element] || "") + " · " : qsTr("Common") + " · ") + page.pageLabel(card.modelData.page || "", ""); color: Theme.textSoft; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                                    background: Rectangle { radius: height / 2; color: srcChip.isElem ? Theme.selectedSoft : Theme.surface2; border.color: Theme.borderStrong }
                                                }
                                                AbstractButton {
                                                    id: gmb
                                                    implicitWidth: appSettings.touchMode ? 44 : 32; implicitHeight: appSettings.touchMode ? 36 : 24
                                                    onClicked: page.openGroupMenu(card.modelData.title, gmb, card.modelData.page, card.modelData.params)
                                                    Accessible.name: qsTr("Copy and paste %1").arg(card.modelData.title)
                                                    contentItem: Text { text: "⋯"; color: gmb.hovered ? Theme.accent : Theme.textSoft; font.pixelSize: 20; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                                                    background: Rectangle { radius: 5; color: gmb.hovered || gmb.down ? Theme.surface : "transparent"; border.color: gmb.hovered ? Theme.borderStrong : Theme.border }
                                                }
                                            }
                                            Envelope {
                                                visible: card.modelData.envelope === true
                                                width: col.width; height: visible ? implicitHeight : 0
                                                editor: page.editor
                                                params: page.currentAll(card.modelData.params)
                                                instance: page.element
                                            }
                                            // Curva del filtro o dell'EQ (bug 15): teorica, con i punti da trascinare
                                            ResponseCurve {
                                                readonly property string kindOf: page.curveKind(card.modelData)
                                                visible: kindOf !== ""
                                                width: col.width; height: visible ? implicitHeight : 0
                                                editor: page.editor
                                                mode: kindOf || "filter"
                                                params: visible ? page.currentAll(card.modelData.params) : []
                                                instance: page.element
                                            }
                                            // LFO: andamento nel tempo, forma, inviluppo, passi dell'onda utente
                                            LfoGraph {
                                                visible: (card.modelData.graph || "") !== ""
                                                width: col.width; height: visible ? implicitHeight : 0
                                                editor: page.editor
                                                mode: card.modelData.graph || "lfo-common"
                                                instance: page.element
                                            }
                                            Repeater {
                                                model: card.modelData.params
                                                delegate: ParamRow { required property var modelData; param: modelData; width: col.width }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    }
                }
                Column {
                    anchors.centerIn: parent; spacing: 12
                    visible: !editor.hasVoice
                    Text { text: page.tOpen; color: Theme.textDim; width: 460; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
                    Row {
                        anchors.horizontalCenter: parent.horizontalCenter; spacing: 8
                        Btn { text: qsTr("Read from the instrument"); enabled: midi.online; onClicked: editor.receive() }
                        Btn { id: newBtn2; text: page.tNew + " ▾"; onClicked: newMenu.popup(newBtn2, 0, newBtn2.height) }
                // Chiudere il patch (bug 14): con modifiche si chiede prima
                Btn {
                    text: qsTr("Close"); enabled: editor.hasVoice
                    tip: qsTr("Closes the patch being edited; if there are changes you can save them first")
                    onClicked: page.guardClose(function() { editor.closePatch() })
                }
                    }
                }
            }
        }
    }


    // Tastiera dei 73 tasti del Drum Kit (C0-C6): il tasto scelto è evidenziato, un clic lo sceglie
    // e lo fa sentire, come premere il tasto sullo strumento.
    component KeyStrip: Item {
        id: ks
        readonly property int first: editor.firstNote
        readonly property int count: editor.instanceLabels.length
        function isBlack(n) { var k = n % 12; return k === 1 || k === 3 || k === 6 || k === 8 || k === 10 }
        function whiteIndex(n) { var c = 0; for (var i = first; i < n; i++) if (!isBlack(i)) c++; return c }
        readonly property int whites: whiteIndex(first + count)
        readonly property real kw: width / Math.max(1, whites)
        Repeater {
            model: ks.count
            delegate: Rectangle {
                id: k
                required property int index
                readonly property int note: ks.first + index
                readonly property bool black: ks.isBlack(note)
                readonly property bool sel: page.element === index
                readonly property bool on: editor.instanceSwitches[index] !== false
                x: black ? ks.whiteIndex(note) * ks.kw - ks.kw * 0.32 : ks.whiteIndex(note) * ks.kw
                z: black ? 2 : 1
                width: black ? ks.kw * 0.64 : ks.kw - 1
                height: black ? ks.height * 0.6 : ks.height
                radius: 2
                readonly property bool isLinked: editor.linked.indexOf(index) >= 0
                color: sel ? Theme.accent : isLinked ? (black ? "#4b3d8a" : Theme.linked) : (black ? (on ? "#1c1c1e" : "#3a3a3c") : (on ? "#eeeeea" : "#8f8f8c"))
                border.color: black ? "#000" : "#9a9a96"
                Rectangle { visible: k.sel; width: parent.width; height: 3; color: Theme.felt }
                Text {
                    visible: !k.black && (k.note % 12 === 0 || k.sel)
                    text: editor.instanceLabels[k.index]
                    anchors.bottom: parent.bottom; anchors.bottomMargin: 2; anchors.horizontalCenter: parent.horizontalCenter
                    font.pixelSize: Math.max(8, Math.min(11, ks.kw * 0.45)); color: k.sel ? Theme.accentText : "#6a6d74"
                }
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("Key %1").arg(editor.instanceLabels[k.index]) + (k.on ? "" : " · " + qsTr("off"))
                MouseArea {
                    anchors.fill: parent
                    onPressed: function(m) { page.pickInstance(k.index, m.modifiers); if (midi.online) midi.noteOn(k.note, 100) }
                    onReleased: if (midi.online) midi.noteOff(k.note)
                }
            }
        }
    }

    // Nomi chiari delle pagine; il nome dello strumento resta accanto (GENERAL, ARP, CTL SET…)
    // Percorso sullo strumento (EDC-12): «VOICE ▸ EDIT ▸ ELEMENT 2 ▸ [F3] FILTER ▸ gruppo»
    function instrumentPath(pageKey, group) {
        var pg = null, same = [], i
        for (i = 0; i < editor.pages.length; i++) if (editor.pages[i].key === pageKey) pg = editor.pages[i]
        if (!pg) return ""
        for (i = 0; i < editor.pages.length; i++) if (editor.pages[i].element === pg.element) same.push(editor.pages[i].key)
        var n = same.indexOf(pageKey) + 1
        var mode = ({ voice: "VOICE", drum: "VOICE", performance: "PERFORM", multi: "MULTI", master: "MASTER" })[editor.kind] || ""
        var level = pg.element ? (page.tInstances + " " + (editor.instanceLabels[page.element] || "")) : qsTr("Common").toUpperCase()
        var f = n >= 1 && n <= 6 && pg.title !== "OTHER" ? "[F" + n + "] " : ""
        return mode + " ▸ EDIT ▸ " + level + " ▸ " + f + pg.title + (group ? " ▸ " + group : "")
    }
    function groupOf(id) {
        for (var i = 0; i < page.groups.length; i++)
            for (var k = 0; k < page.groups[i].params.length; k++) if (page.groups[i].params[k].id === id) return page.groups[i].title
        return ""
    }
    // Ricerca dei parametri per nome (EDC-12): nome chiaro, nome dello strumento, pagina e gruppo
    function searchParams(q) {
        q = q.trim().toLowerCase()
        if (q.length < 2) return []
        var out = []
        for (var i = 0; i < editor.pages.length && out.length < 40; i++) {
            var pg = editor.pages[i], gs = editor.groups(pg.key, page.element)
            for (var g = 0; g < gs.length; g++)
                for (var k = 0; k < gs[g].params.length; k++) {
                    var prm = gs[g].params[k], friendly = page.labelOf(prm)
                    var hay = [friendly, prm.name, gs[g].title, pg.title, page.pageLabel(pg.key, pg.title)].join(" ").toLowerCase()
                    if (hay.indexOf(q) < 0) continue
                    out.push({ id: prm.id, page: pg.key, label: friendly, name: prm.name, path: page.instrumentPath(pg.key, gs[g].title),
                               where: page.pageLabel(pg.key, pg.title) + " › " + gs[g].title })
                    if (out.length >= 40) break
                }
        }
        return out
    }
    function testFind(t) { paramSearch.text = t }
    // Prova di EDC-31: arma il primo intervallo di tasti della pagina e suona due note
    function testChooseMemory() { memoryPicker.openWith(page.tChooseMemory.replace("…", ""), editor.memoryLabels(), -1) }
    function testLearn() {
        for (var g = 0; g < page.groups.length; g++)
            for (var k = 0; k < page.groups[g].params.length; k++) {
                var q = page.groups[g].params[k]
                if (q.widget === "range" && learnKind(q) === "note") {
                    armLearn(q, page.element); midi.noteIn(48, 100, "test"); midi.noteIn(36, 90, "test")
                    console.log("LEARN", editor.paramInfo(q.low.id, page.element, "").text, editor.paramInfo(q.high.id, page.element, "").text); return
                }
            }
    }
    function goToParam(r) {
        page.mixer = false
        editor.page = r.page
        editor.selected = r.id
        paramSearch.text = ""
        page.forceActiveFocus()
    }
    function pageLabel(key, title) {
        var names = {
            general: qsTr("General page"), arp: qsTr("Arpeggio"), ctlset: qsTr("Controllers"), lfo: qsTr("Common LFO"),
            effect: qsTr("Effects"), other: qsTr("Other parameters"), meq: qsTr("Master EQ"), adin: qsTr("Audio input"),
            osc: qsTr("Wave and key range"), pitch: qsTr("Pitch"), filter: qsTr("Filter"), amp: qsTr("Volume and envelope"),
            elfo: qsTr("LFO"), eq: qsTr("Equalizer"), eother: qsTr("Other parameters"), keffect: qsTr("Effects"),
            kother: qsTr("Other parameters"), voice: qsTr("Voice and notes"), output: qsTr("Volume and pan"),
            tone: qsTr("Pitch and filter"), peq: qsTr("Equalizer"), rcvsw: qsTr("Received controllers"),
            pother: qsTr("Other parameters"), zone: qsTr("Zone"), transmit: qsTr("Transmitted controllers"), zother: qsTr("Other parameters")
        }
        return names[key] || title
    }

    // Gruppo di comandi (bordo leggero, senza titolo), come nel Librarian
    component ToolGroup: Rectangle {
        default property alias content: tgRow.data
        width: tgRow.implicitWidth + 10; height: tgRow.implicitHeight + 8
        radius: 8; color: "transparent"; border.color: Theme.border
        Row { id: tgRow; x: 5; y: 4; spacing: 4 }
    }

    component ParamRow: Item {
        id: row
        property var param
        readonly property var p: page.current(param)
        readonly property int inst: page.element
        height: param.control === "patch" ? 54 : (appSettings.touchMode ? 44 : 28)
        readonly property bool chosen: editor.selected === param.id
        readonly property string off: page.unavailable(param, inst)
        opacity: off !== "" ? 0.4 : 1
        // Parametro scelto: è quello che mostrano il display e la manopola del pannello
        Rectangle {
            anchors.fill: parent; anchors.margins: -3
            radius: 5; color: row.chosen ? Theme.selectedSoft : "transparent"; border.color: row.chosen ? Theme.accent : "transparent"
        }
        MouseArea {
            anchors.fill: parent; acceptedButtons: Qt.LeftButton | Qt.RightButton
            onPressed: function(m) {
                editor.selected = row.param.id
                page.forceActiveFocus()
                if (m.button === Qt.RightButton) { page.openParamMenu(row, row); m.accepted = true } else m.accepted = false
            }
            pressAndHoldInterval: 600
            onPressAndHold: page.openParamMenu(row, row)
        }
        RowLayout {
            anchors.fill: parent; spacing: 6
            Text {
                Layout.preferredWidth: 130
                // Nome comprensibile (OptionHelp), con il nome dello strumento nel suggerimento
                readonly property string friendly: { editor.revision; return page.labelOf(row.param) }
                text: friendly; color: Theme.textSoft; font.pixelSize: 12; elide: Text.ElideRight
                ToolTip.visible: nameMa.containsMouse; ToolTip.delay: 400
                ToolTip.text: (row.off !== "" ? row.off + "\n" : "") + (friendly !== row.param.name ? qsTr("On the instrument: %1").arg(row.param.name) + "\n" : "")
                              + (appSettings.showAddresses ? row.param.datalist + " · " + row.param.address + "\n" : "")
                              + qsTr("Click to select; the description is in the strip at the bottom.")
                              + (row.param.status === "verify" ? "\n" + qsTr("Sources disagree: to be checked") : row.param.status === "single" ? "\n" + qsTr("Single source") : "")
                MouseArea { id: nameMa; anchors.fill: parent; hoverEnabled: true }
            }
            Text { visible: row.param.status !== ""; text: "?"; color: Theme.warn; font.bold: true }
            Loader {
                Layout.fillWidth: true
                enabled: row.off === ""
                // Forma del controllo decisa dal controller (UX-30)
                sourceComponent: ({ "switch": sw, "patch": patchPick, "segments": segments, "steps": steps,
                                    "picker": pickerButton, "combo": combo, "bipolar": bipolar, "range": range,
                                    "slider": slider })[row.param.widget] || slider
            }
            // EDC-31: la nota (o la velocity) suonata diventa il valore
            AbstractButton {
                id: learnBtn
                visible: page.learnKind(row.param) !== ""
                readonly property bool armed: page.learn !== null && page.learn.key === row.param.id + ":" + row.inst
                Layout.preferredWidth: appSettings.touchMode ? 44 : 30; Layout.fillHeight: true
                enabled: midi.online || midi.auxIn !== ""
                onClicked: page.armLearn(row.param, row.inst)
                Accessible.name: armed ? qsTr("Waiting for a key: play it, or press again to cancel") : (page.learnKind(row.param) === "note" ? qsTr("Set by playing a key") : qsTr("Set by the velocity of a key"))
                ToolTip.visible: hovered || armed; ToolTip.delay: armed ? 0 : 500
                ToolTip.text: armed ? (page.learn.high ? (page.learn.first < 0 ? qsTr("Play the first end of the range…") : qsTr("Now play the other end…")) : qsTr("Play a key on the instrument or on the external keyboard…"))
                            : page.learnKind(row.param) === "note" ? qsTr("Play a key: it becomes the value (a range takes two keys)") : qsTr("Play a key: its velocity becomes the value (a range takes two keys)")
                contentItem: Text { text: "🎹"; font.pixelSize: 14; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: learnBtn.enabled ? 1 : 0.35 }
                background: Rectangle { radius: 4; color: learnBtn.armed ? Theme.accent : (learnBtn.hovered ? Theme.hover : "transparent"); border.color: learnBtn.armed ? Theme.accent : Theme.border }
            }
            // Tap tempo (EDC-35): si battono i quarti; anche con la barra spaziatrice sul parametro scelto
            AbstractButton {
                id: tapBtn
                visible: page.isTempo(row.param)
                Layout.preferredWidth: appSettings.touchMode ? 56 : 40; Layout.fillHeight: true
                onPressed: { editor.selected = row.param.id; page.tapTempo(row.param.id, row.inst) }
                Accessible.name: qsTr("Tap tempo")
                ToolTip.visible: hovered; ToolTip.delay: 500
                ToolTip.text: qsTr("Tap the beats (at least two); with the parameter chosen the space bar works too")
                contentItem: Text { text: "Tap"; color: tapBtn.pressed ? Theme.accentText : Theme.text; font.pixelSize: 11; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 4; color: tapBtn.pressed ? Theme.accent : Theme.surface; border.color: Theme.borderStrong }
            }
            Text {
                id: valueText
                Layout.preferredWidth: row.param.widget === "range" ? 96 : 64
                visible: ["slider", "bipolar", "steps", "range"].indexOf(row.param.widget) >= 0
                text: row.p.text; elide: Text.ElideRight; color: vma.containsMouse ? Theme.accent : Theme.text; font.family: Theme.mono; font.pixelSize: 12; horizontalAlignment: Text.AlignRight
                font.underline: vma.containsMouse
                // Doppio clic (o tocco sul valore in modalità tocco): inserimento del valore esatto (linee guida §3.2)
                MouseArea {
                    id: vma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.IBeamCursor
                    onClicked: { editor.selected = row.param.id; if (appSettings.touchMode) page.typeValue(row, valueText) }
                    onDoubleClicked: page.typeValue(row, valueText)
                }
            }
            // Menu del parametro: inserimento, predefinito, valore iniziale, centro (linee guida §3.2, §8)
            AbstractButton {
                id: more
                // Bersaglio largo e sempre visibile (prima 20 px e quasi trasparente: difficile col mouse,
                // impossibile col dito; segnalazione del 22/12/2026)
                Layout.preferredWidth: appSettings.touchMode ? 44 : 28; Layout.fillHeight: true
                visible: row.param.widget !== "patch"
                opacity: row.chosen || hovered || appSettings.touchMode ? 1 : 0.6
                onClicked: { editor.selected = row.param.id; page.openParamMenu(row, more) }
                Accessible.name: qsTr("Options of %1").arg(page.a11yName(row.param))
                contentItem: Text { text: "⋯"; color: more.hovered ? Theme.accent : Theme.textSoft; font.pixelSize: 20; font.bold: true; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                background: Rectangle { radius: 5; color: more.hovered || more.down ? Theme.surface : "transparent"; border.color: more.hovered ? Theme.borderStrong : "transparent" }
            }
        }
        // Voce di una parte: banco e numero, con il nome del preset
        Component {
            id: patchPick
            GridLayout {
                columns: 2; rowSpacing: 2; columnSpacing: 4
                // Master in modo PERFORM o MULTI: memoria utente e numero, nome dalla libreria aperta
                Text {
                    visible: row.p.memory !== undefined && row.p.memory !== ""
                    Layout.preferredWidth: 96; text: row.p.memory || ""; color: Theme.textSoft; font.pixelSize: 12
                }
                NumSpin {
                    visible: row.p.memory !== undefined && row.p.memory !== ""
                    Layout.preferredWidth: 120
                    from: 1; to: Math.max(1, row.p.memSize || 1); editable: true
                    value: row.p.number + 1
                    onValueModified: editor.setValue(row.p.programId, row.inst, value - 1)
                }
                ComboBox {
                    id: bankBox
                    visible: !row.p.memory
                    implicitHeight: 26; Layout.preferredWidth: 96
                    model: presets.banks
                    currentIndex: row.p.bank
                    onActivated: function(i) { editor.setPartVoice(row.param.id, row.inst, i, row.p.number) }
                    contentItem: Text { leftPadding: 6; text: bankBox.displayText; color: Theme.text; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                    background: Rectangle { radius: 5; color: Theme.surface; border.color: Theme.borderStrong }
                }
                NumSpin {
                    visible: !row.p.memory
                    Layout.preferredWidth: 120
                    from: 1; to: Math.max(1, presets.size(row.p.bank)); editable: true
                    value: row.p.number + 1
                    onValueModified: editor.setPartVoice(row.param.id, row.inst, row.p.bank, value - 1)
                }
                RowLayout {
                    Layout.columnSpan: 2; Layout.fillWidth: true; spacing: 6
                    Text {
                        Layout.fillWidth: true
                        text: { presets.revision; return row.p.memory ? row.p.text.replace(/^\S+ \d+\s+/, "") : row.p.bank >= 0 ? presets.name(row.p.bank, row.p.number) : row.p.text }
                        color: Theme.text; font.pixelSize: 12; elide: Text.ElideRight
                    }
                    // Aprire la voce (o la performance o il multi del master) nel suo editor, poi tornare qui
                    Btn {
                        implicitHeight: 26
                        visible: row.p.memory ? true : row.p.bank >= 0
                        text: qsTr("Edit")
                        tip: qsTr("Opens it in its editor; a bar there brings you back here")
                        onClicked: {
                            var kind = row.p.memory ? (row.p.memory === "PERFORMANCE" ? "performance" : "multi") : (presets.isDrum(row.p.bank) ? "drum" : "voice")
                            var label = page.instanceLabelText() + " · " + (row.p.memory ? row.p.text : presets.name(row.p.bank, row.p.number))
                            page.openPatchRequested(kind, row.p.memory ? -1 : row.p.bank, row.p.number, label)
                        }
                    }
                    // La stessa scelta dalla griglia dei suoni (categorie, ricerca, preferiti)
                    Btn {
                        visible: !row.p.memory
                        implicitHeight: 26
                        text: qsTr("Choose…"); iconName: "onda"
                        onClicked: page.choosePartVoiceRequested(row.param.id, row.inst, row.p.bank, row.p.number)
                    }
                }
            }
        }
        Component {
            id: sw
            Check { checked: row.p.value !== 0; text: row.p.text; onToggled: editor.setValue(row.param.id, row.inst, checked ? 1 : 0)
                    Accessible.name: page.a11yName(row.param); Accessible.description: page.a11yValue(row.p) }
        }
        Component {
            id: combo
            ComboBox {
                id: cb
                implicitHeight: 26
                model: editor.tableLabels(row.param.table)
                currentIndex: editor.tableIndex(row.param.table, row.p.value)
                onActivated: function(i) { editor.setValue(row.param.id, row.inst, editor.tableValue(row.param.table, i)) }
                Accessible.name: page.a11yName(row.param) + ": " + cb.displayText
                Accessible.description: helpKey !== "" ? (optionHelp.item(helpKey, cb.displayText).text || "") : ""
                contentItem: Text { leftPadding: 8; text: cb.currentIndex >= 0 ? cb.displayText : (row.p.text !== "" ? row.p.text : "—"); color: Theme.text; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
                background: Rectangle { radius: 5; color: Theme.surface; border.color: Theme.borderStrong }
                // Tendina con i colori dell'app (lo stile di base la fa nera)
                // Spiegazioni delle voci (OptionHelp): seconda riga e disegnino nella tendina, suggerimento sul controllo
                readonly property string helpKey: optionHelp.key(row.param.table, row.param.name)
                hoverEnabled: true
                ToolTip.visible: hovered && !popup.visible && helpKey !== "" && (optionHelp.item(helpKey, cb.displayText).text || "") !== ""
                ToolTip.delay: 600
                ToolTip.text: helpKey !== "" ? (optionHelp.item(helpKey, cb.displayText).text || "") : ""
                delegate: ItemDelegate {
                    id: cbi
                    required property int index
                    required property var modelData
                    readonly property var inf: cb.helpKey !== "" ? optionHelp.item(cb.helpKey, modelData) : ({})
                    width: Math.max(cb.width, cb.helpKey !== "" ? 340 : 0); height: (inf.text || "") !== "" ? 44 : 28
                    highlighted: cb.highlightedIndex === index
                    contentItem: RowLayout {
                        spacing: 8
                        OptionIcon { kind: cbi.inf.icon || "" }
                        ColumnLayout {
                            Layout.fillWidth: true; spacing: 0
                            Text { Layout.fillWidth: true; text: cbi.modelData; color: cbi.index === cb.currentIndex ? Theme.accent : Theme.text; font.pixelSize: 12; elide: Text.ElideRight }
                            Text { visible: text !== ""; Layout.fillWidth: true; text: cbi.inf.text || ""; color: Theme.textDim; font.pixelSize: 11; elide: Text.ElideRight }
                        }
                    }
                    background: Rectangle { color: parent.highlighted ? Theme.borderStrong : Theme.surface }
                }
                popup.width: Math.max(cb.width, helpKey !== "" ? 340 : 0)
                popup.background: Rectangle { color: Theme.surface; border.color: Theme.borderStrong; radius: 6 }
                WheelHandler { onWheel: function(w) { var i = Math.max(0, Math.min(cb.count - 1, cb.currentIndex + (w.angleDelta.y > 0 ? -1 : 1))); editor.setValue(row.param.id, row.inst, editor.tableValue(row.param.table, i)) } }
            }
        }
        // Liste brevi: tutte le voci come pulsanti affiancati
        Component {
            id: segments
            Row {
                id: seg
                spacing: 2
                // Etichette dal controller (sottocategoria) o dalla tabella del parametro
                readonly property bool own: row.param.labels !== undefined && row.param.labels.length > 0
                readonly property var labels: own ? row.param.labels : editor.tableLabels(row.param.table)
                readonly property int cur: own ? row.p.value : editor.tableIndex(row.param.table, row.p.value)
                Repeater {
                    model: seg.labels
                    delegate: AbstractButton {
                        id: sb
                        required property string modelData
                        required property int index
                        width: (seg.parent.width - (seg.labels.length - 1) * 2) / seg.labels.length; height: 24
                        onClicked: editor.setValue(row.param.id, row.inst, seg.own ? index : editor.tableValue(row.param.table, index))
                        Accessible.role: Accessible.RadioButton; Accessible.name: page.a11yName(row.param) + " " + modelData
                        Accessible.checked: sb.index === seg.cur; Accessible.description: help.text || ""
                        // Spiegazione della voce (OptionHelp): disegnino accanto al nome e suggerimento
                        readonly property var help: optionHelp.item(optionHelp.key(row.param.table, row.param.name), sb.modelData)
                        ToolTip.visible: sb.hovered && (help.text || "") !== ""; ToolTip.delay: 400; ToolTip.text: help.text || ""
                        contentItem: Row {
                            spacing: 4
                            OptionIcon {
                                anchors.verticalCenter: parent.verticalCenter
                                kind: sb.help.icon || ""; width: visible ? 26 : 0; height: 16
                                ink: sb.index === seg.cur ? Theme.accentText : Theme.accent
                            }
                            Text {
                                width: sb.width - (sb.help.icon ? 30 : 0) - 8
                                anchors.verticalCenter: parent.verticalCenter
                                text: sb.modelData; color: sb.index === seg.cur ? Theme.accentText : Theme.textSoft; font.pixelSize: 12; font.bold: sb.index === seg.cur; horizontalAlignment: sb.help.icon ? Text.AlignLeft : Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                            }
                        }
                        background: Rectangle { radius: 4; color: sb.index === seg.cur ? Theme.accent : (sb.hovered ? Theme.borderStrong : Theme.surface); border.color: sb.index === seg.cur ? Theme.accent : Theme.borderStrong }
                    }
                }
            }
        }
        // Tabelle numeriche (tempi, frequenze): slider a passi sulle voci della tabella
        Component {
            id: steps
            Slider {
                id: st
                readonly property int count: editor.tableLabels(row.param.table).length
                from: 0; to: Math.max(1, count - 1); stepSize: 1; snapMode: Slider.SnapAlways
                value: editor.tableIndex(row.param.table, row.p.value)
                onMoved: editor.setValue(row.param.id, row.inst, editor.tableValue(row.param.table, Math.round(value)))
                WheelStep { onStep: function(n) { editor.setValue(row.param.id, row.inst, editor.tableValue(row.param.table, Math.max(0, Math.min(st.count - 1, Math.round(st.value) + n)))) } }
                Accessible.name: page.a11yName(row.param); Accessible.description: page.a11yValue(row.p)
                background: Rectangle { x: st.leftPadding; y: st.topPadding + st.availableHeight / 2 - 2; width: st.availableWidth; height: 4; radius: 2; color: Theme.track
                    Rectangle { width: st.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent } }
                handle: Rectangle { x: st.leftPadding + st.visualPosition * (st.availableWidth - width); y: st.topPadding + st.availableHeight / 2 - 7; width: 14; height: 14; radius: 7; color: st.pressed ? Theme.text : Theme.textSoft }
            }
        }
        // Liste lunghe: pulsante con la voce attuale; apre la schermata di scelta
        Component {
            id: pickerButton
            AbstractButton {
                id: pb
                implicitHeight: 26
                readonly property var labels: editor.tableLabels(row.param.table)
                readonly property int cur: editor.tableIndex(row.param.table, row.p.value)
                onClicked: {
                    listPicker.paramId = row.param.id; listPicker.table = row.param.table; listPicker.inst = row.inst
                    listPicker.openWith(row.param.name, pb.labels, pb.cur, optionHelp.key(row.param.table, row.param.name))
                }
                Accessible.role: Accessible.Button
                Accessible.name: page.a11yName(row.param) + ": " + (pb.labels[pb.cur] || row.p.text || "").split("|").slice(-1)[0]
                Accessible.description: qsTr("Opens the list to choose from")
                contentItem: RowLayout {
                    spacing: 4
                    Text { Layout.fillWidth: true; leftPadding: 8; text: (pb.labels[pb.cur] || row.p.text).split("|").slice(-2).join(" · "); color: Theme.text; font.pixelSize: 12; elide: Text.ElideRight }
                    Text { text: "▦"; color: Theme.textDim; font.pixelSize: 12; rightPadding: 6 }
                }
                background: Rectangle { radius: 5; color: pb.hovered ? Theme.surface2 : Theme.surface; border.color: pb.hovered ? Theme.accent : Theme.borderStrong }
                WheelHandler { onWheel: function(w) { var i = Math.max(0, Math.min(pb.labels.length - 1, pb.cur + (w.angleDelta.y > 0 ? -1 : 1))); editor.setValue(row.param.id, row.inst, editor.tableValue(row.param.table, i)) } }
            }
        }
        // Valori con segno e pan: la barra parte dal centro
        Component {
            id: bipolar
            Slider {
                id: bp
                from: row.param.min; to: row.param.max; stepSize: 1
                value: row.p.value
                onMoved: editor.setValue(row.param.id, row.inst, Math.round(value))
                WheelStep { onStep: function(n) { editor.setValue(row.param.id, row.inst, Math.max(row.param.min, Math.min(row.param.max, Math.round(bp.value) + n))) } }
                Accessible.name: page.a11yName(row.param); Accessible.description: page.a11yValue(row.p)
                readonly property real zero: row.param.table === "PAN" ? 0.5 : Math.max(0, Math.min(1, (-row.param.offset - row.param.min) / Math.max(1, row.param.max - row.param.min)))
                background: Rectangle { x: bp.leftPadding; y: bp.topPadding + bp.availableHeight / 2 - 2; width: bp.availableWidth; height: 4; radius: 2; color: Theme.track
                    Rectangle { x: Math.min(bp.zero, bp.visualPosition) * parent.width; width: Math.abs(bp.visualPosition - bp.zero) * parent.width; height: 4; radius: 2; color: Theme.accent }
                    Rectangle { x: bp.zero * parent.width - 1; y: -3; width: 2; height: 10; color: Theme.textDim } }
                handle: Rectangle { x: bp.leftPadding + bp.visualPosition * (bp.availableWidth - width); y: bp.topPadding + bp.availableHeight / 2 - 7; width: 14; height: 14; radius: 7; color: bp.pressed ? Theme.text : Theme.textSoft }
            }
        }
        // Coppie low/high: un solo controllo a due maniglie
        Component {
            id: range
            RangeSlider {
                id: rs
                from: row.p.low.min; to: row.p.low.max; stepSize: 1
                first.value: row.p.low.value
                second.value: row.p.high.value
                first.onMoved: editor.setValue(row.p.low.id, row.inst, Math.round(first.value))
                second.onMoved: editor.setValue(row.p.high.id, row.inst, Math.round(second.value))
                Accessible.name: page.a11yName(row.param); Accessible.description: page.a11yValue(row.p)
                background: Rectangle { x: rs.leftPadding; y: rs.topPadding + rs.availableHeight / 2 - 2; width: rs.availableWidth; height: 4; radius: 2; color: Theme.track
                    Rectangle { x: rs.first.visualPosition * parent.width; width: (rs.second.visualPosition - rs.first.visualPosition) * parent.width; height: 4; radius: 2; color: Theme.accent } }
                first.handle: Rectangle { x: rs.leftPadding + rs.first.visualPosition * (rs.availableWidth - width); y: rs.topPadding + rs.availableHeight / 2 - 7; width: 14; height: 14; radius: 7; color: rs.first.pressed ? Theme.text : Theme.textSoft }
                second.handle: Rectangle { x: rs.leftPadding + rs.second.visualPosition * (rs.availableWidth - width); y: rs.topPadding + rs.availableHeight / 2 - 7; width: 14; height: 14; radius: 7; color: rs.second.pressed ? Theme.text : Theme.textSoft }
            }
        }
        Component {
            id: slider
            Slider {
                id: sl
                from: row.param.min; to: row.param.max; stepSize: 1
                value: row.p.value
                live: true
                onMoved: editor.setValue(row.param.id, row.inst, Math.round(value))
                WheelStep { onStep: function(n) { editor.setValue(row.param.id, row.inst, Math.max(row.param.min, Math.min(row.param.max, Math.round(sl.value) + n))) } }
                Accessible.name: page.a11yName(row.param); Accessible.description: page.a11yValue(row.p)
                background: Rectangle { x: sl.leftPadding; y: sl.topPadding + sl.availableHeight / 2 - 2; width: sl.availableWidth; height: 4; radius: 2; color: Theme.track
                    Rectangle { width: sl.visualPosition * parent.width; height: 4; radius: 2; color: Theme.accent } }
                handle: Rectangle { x: sl.leftPadding + sl.visualPosition * (sl.availableWidth - width); y: sl.topPadding + sl.availableHeight / 2 - 7; width: 14; height: 14; radius: 7; color: sl.pressed ? Theme.text : Theme.textSoft }
            }
        }
    }

    function testTablePop(el, col) { elementTable.testPop(el, col) }
    function testTableOpen(el, col) { elementTable.testOpen(el, col) }
    // Solo per le prove automatiche: apre la schermata di scelta su una tabella
    function testPick(table, title, cur) {
        listPicker.table = table
        listPicker.openWith(title || table, editor.tableLabels(table), cur || 0, optionHelp.key(table, title || ""))
    }

    // Tipo di curva di un gruppo: filtro dell'Element o del tasto, EQ dell'Element, del tasto o della parte
    // Nome del parametro come lo spiega OptionHelp («Vibrato (intonazione)» per «PitchMod»); %1, %2… sono
    // i valori di altri parametri (la destinazione del box dell'LFO comune, sorgente e destinazione del Control Set)
    // Accessibilità (EDC-41): nome comprensibile del parametro e valore attuale per lo screen reader
    function a11yName(q) { return labelOf(q) }
    function a11yValue(p) { return p && p.text !== undefined ? String(p.text) : "" }
    function labelOf(q) {
        if (q.id === "43xx05" && filterType(page.element) === "BPFw") return qsTr("Width")
        var l = optionHelp.label(q.id)
        if (!l.text) return q.name
        var s = l.text, refs = l.refs || []
        for (var i = 0; i < refs.length; i++) s = s.replace("%" + (i + 1), editor.paramInfo(refs[i], page.element, "").text || "?")
        return s
    }
    // Parametri che il tipo di filtro dell'Element non usa (manuale, Voice Edit → FILTER → TYPE): restano
    // visibili ma spenti, con il motivo nel suggerimento (segnalazione di un utente, 21/12/2026)
    function filterType(inst) { return editor.kind === "voice" ? String(editor.paramInfo("43xx00", inst, "").text || "") : "" }
    function unavailable(q, inst) {
        if (editor.kind !== "voice" || !q || String(q.id).indexOf("43xx") !== 0) return ""
        editor.revision
        var t = filterType(inst)
        if (t === "") return ""
        var thru = t === "thru"
        if (thru && ["43xx01", "43xx03", "43xx05", "43xx06", "43xx07", "43xx0A", "43xx22", "43xx2F"].indexOf(q.id) >= 0)
            return qsTr("Not used: the filter is bypassed (thru).")
        if ((q.id === "43xx07" || q.id === "43xx2F") && t !== "LPF12" && t !== "LPF6")
            return qsTr("Used only with the LPF12 and LPF6 filter types.")
        if (q.id === "43xx0A" && t.indexOf("Dual") !== 0 && t !== "LPF12+BPF6")
            return qsTr("Used only with the Dual filter types and LPF12+BPF6.")
        if ((q.id === "43xx05" || q.id === "43xx06") && t === "LPF6")
            return qsTr("The LPF6 filter has no resonance.")
        return ""
    }
    // Valori dalla tastiera MIDI (EDC-31): 🎹 accanto a un campo di nota o di velocity, poi si suona un tasto
    // sullo strumento o sulla tastiera esterna. Per un intervallo il primo tasto è un estremo, il secondo l'altro.
    property var learn: null   // {kind: "note"|"velocity", low: {id, inst}, high: {id, inst}|null, first: -1, key}
    function learnKind(q) {
        var p = q.widget === "range" ? q.low : q
        if (!p) return ""
        if (p.table === "NOTENAME") return "note"
        if (String(p.name).indexOf("Velocity") >= 0 || String(q.name).indexOf("Velocity") >= 0) return "velocity"
        return ""
    }
    function armLearn(q, inst) {
        var k = learnKind(q)
        if (!k) return
        var key = q.id + ":" + inst
        if (learn && learn.key === key) { learn = null; return }   // secondo clic: annulla
        learn = { kind: k, key: key, first: -1,
                  low: { id: q.widget === "range" ? q.low.id : q.id, inst: inst },
                  high: q.widget === "range" ? { id: q.high.id, inst: inst } : null }
    }
    Connections {
        target: midi
        enabled: page.learn !== null && page.visible
        function onNoteIn(note, velocity, source) {
            var l = page.learn, v = l.kind === "note" ? note : velocity
            if (!l.high) { editor.setValue(l.low.id, l.low.inst, v); page.learn = null; return }
            if (l.first < 0) { l.first = v; editor.setValue(l.low.id, l.low.inst, v); editor.setValue(l.high.id, l.high.inst, v); page.learn = l; return }
            editor.setValue(l.low.id, l.low.inst, Math.min(l.first, v))
            editor.setValue(l.high.id, l.high.inst, Math.max(l.first, v))
            page.learn = null
        }
    }
    Keys.onEscapePressed: function(e) { if (page.learn) { page.learn = null; e.accepted = true } else e.accepted = false }

    // Tap tempo (EDC-35): media tra il primo e l'ultimo tocco; dopo 2 secondi senza tocchi si ricomincia
    function isTempo(q) { return q && q.datalist === "ARP Tempo MSB" }
    property var taps: []
    function tapTempo(id, inst) {
        var now = Date.now(), t = taps
        if (t.length && now - t[t.length - 1] > 2000) t = []
        t.push(now)
        if (t.length > 8) t.shift()
        taps = t
        if (t.length < 2) return
        var bpm = Math.round(60000 * (t.length - 1) / (t[t.length - 1] - t[0]))
        editor.setFromText(id, inst, String(Math.max(1, Math.min(300, bpm))))
    }
    function curveKind(g) {
        var ps = g.params, hasCut = false, hasReso = false
        for (var i = 0; i < ps.length; i++) {
            if (ps[i].table === "FILTERS") return "filter"
            if (ps[i].table === "EQFrequency") return "eq"
            if (ps[i].name === "Cutoff") hasCut = true
            if (ps[i].name === "Reso") hasReso = true
        }
        return page.drum && hasCut && hasReso ? "filter" : ""
    }
    // Riconnessione (MIDI-13): lo strumento ha una versione diversa da quella dell'app
    Connections {
        target: page.editor
        function onReconnectDiffers(unsaved) { reconDlg.unsaved = unsaved; reconDlg.open() }
    }
    function testRecon() { reconDlg.unsaved = true; reconDlg.open() }
    Dialog {
        id: reconDlg
        property bool unsaved: false
        anchors.centerIn: parent
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        // Mai negativa: alla creazione della pagina page.width è ancora 0 e il testo a capo con
        // larghezza negativa creava un ciclo su implicitHeight (log 4/12/2026)
        width: Math.max(280, Math.min(520, page.width - 40))
        leftPadding: 16; rightPadding: 16
        title: qsTr("Reconnected: the instrument has something different")
        background: DialogFrame {}
        header: Item {
            implicitWidth: 200; implicitHeight: reconTitle.implicitHeight
            Text { id: reconTitle; width: reconDlg.width; text: reconDlg.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4; wrapMode: Text.WordWrap }
        }
        contentItem: Item {
            implicitWidth: 200; implicitHeight: reconText.implicitHeight
            Text {
                id: reconText
                // larghezza dal dialogo, non dal contenitore: Popup ridimensiona il contenuto e il testo a
                // capo tornava a cambiare l'altezza del dialogo (ciclo su implicitHeight nel log)
                width: Math.max(100, reconDlg.width - reconDlg.leftPadding - reconDlg.rightPadding)
                wrapMode: Text.WordWrap; color: Theme.textSoft
                text: (reconDlg.unsaved ? qsTr("While the connection was lost, the edit buffer of the instrument changed, and the application has changes that are not saved.")
                                        : qsTr("While the connection was lost, the edit buffer of the instrument changed."))
                      + " " + qsTr("Restore the application's version on the instrument, or keep the instrument's?")
            }
        }
        // Pulsanti allineati a destra che vanno a capo se non stanno (testi lunghi, scala 125%):
        // prima andavano oltre il bordo destro (prova F5, 23/12/2026)
        footer: Item {
            implicitWidth: 200; implicitHeight: reconBtns.implicitHeight + 28
            Flow {
                id: reconBtns
                x: 16; y: 12
                width: Math.max(100, reconDlg.width - 32)
                spacing: 8
                layoutDirection: Qt.RightToLeft
                Btn { text: qsTr("Restore on the instrument"); primary: true; onClicked: { reconDlg.close(); page.editor.restoreToInstrument() } }
                Btn { text: qsTr("Keep the instrument's"); onClicked: { reconDlg.close(); page.editor.keepInstrument() } }
            }
        }
    }

    // Scelta dell'istanza: clic, Ctrl+clic (aggiunge o toglie dal gruppo modificato insieme), Maiusc+clic (intervallo)
    function pickInstance(i, mods) {
        if (mods === undefined) mods = 0
        if (mods & Qt.ControlModifier) { editor.toggleLinked(i); return }
        if (mods & Qt.ShiftModifier) { editor.linkRange(page.element, i); return }
        editor.instanceIndex = i
    }
    readonly property string tInstance: ({ voice: qsTr("Element"), drum: qsTr("key"), performance: qsTr("part"), multi: qsTr("part"), master: qsTr("zone") })[editor.kind] || ""
    readonly property string tChooseMemory: ({ performance: qsTr("Choose a performance…"), multi: qsTr("Choose a multi…"), master: qsTr("Choose a master…") })[editor.kind] || ""
    ListPicker {
        id: memoryPicker
        onChosen: function(i) { page.guardClose(function() { editor.openMemory(i) }) }
    }
    ListPicker {
        id: swapPicker
        onChosen: function(i) { editor.swapInstances(page.element, i) }
    }
    // Menu del gruppo: copia e incolla di inviluppi, effetti, EQ... (VCE-11, VCE-14, DRM-08)
    function openGroupMenu(title, anchor, srcPage, params) {
        groupMenu.groupTitle = title
        groupMenu.srcPage = srcPage || page.pageKey
        groupMenu.ids = (params || []).map(function(q) { return q.low ? q.low.id : q.id })
        groupMenu.canPaste = editor.canPasteGroup(groupMenu.srcPage, title)
        groupMenu.popup(anchor, 0, anchor.height)
    }
    function allInstances() { var l = []; for (var i = 0; i < editor.instanceLabels.length; i++) l.push(i); return l }
    Menu {
        id: groupMenu
        property string groupTitle: ""
        property string srcPage: ""
        property var ids: []
        property bool canPaste: false
        MenuItem { text: qsTr("Copy “%1”").arg(groupMenu.groupTitle); onTriggered: editor.copyGroup(groupMenu.srcPage, page.element, groupMenu.groupTitle) }
        MenuItem {
            text: editor.groupClip ? qsTr("Paste “%1” here").arg(editor.groupClip) : qsTr("Paste")
            enabled: groupMenu.canPaste
            onTriggered: editor.pasteGroup(groupMenu.srcPage, groupMenu.groupTitle, [page.element])
        }
        MenuItem {
            visible: page.elementPage && editor.linked.length > 1; height: visible ? implicitHeight : 0
            text: qsTr("Paste into the %n edited together", "", editor.linked.length)
            enabled: groupMenu.canPaste
            onTriggered: editor.pasteGroup(groupMenu.srcPage, groupMenu.groupTitle, editor.linked)
        }
        MenuItem {
            visible: page.elementPage; height: visible ? implicitHeight : 0
            text: page.drum ? qsTr("Paste into all keys") : editor.kind === "voice" ? qsTr("Paste into all Elements") : editor.kind === "master" ? qsTr("Paste into all zones") : qsTr("Paste into all parts")
            enabled: groupMenu.canPaste
            onTriggered: editor.pasteGroup(groupMenu.srcPage, groupMenu.groupTitle, page.allInstances())
        }
        MenuSeparator {}
        MenuItem {
            readonly property bool all: { editor.revision; return groupMenu.ids.length > 0 && groupMenu.ids.every(function(id) { return editor.inCustom(id) }) }
            text: all ? qsTr("Remove “%1” from My tab").arg(groupMenu.groupTitle) : qsTr("Add “%1” to My tab").arg(groupMenu.groupTitle)
            onTriggered: all ? editor.removeCustom(groupMenu.ids) : editor.addCustom(groupMenu.ids)
        }
    }

    // Scelta da liste lunghe: una sola schermata per la pagina
    ListPicker {
        id: listPicker
        property string paramId: ""
        property string table: ""
        property int inst: 0
        editorRef: page.editor
        // ▶ fa sentire la voce: si imposta dal vivo e si suona una nota (un accordo per gli arpeggi)
        previewable: !stayOpen && table !== "CATEGORIES" && table !== "CONTROLLERS" && table !== "FOOT_SWITCH"
        stayOpen: table === "WaveList" || table === "DrumWaveList"
        previewHint: !midi.online ? qsTr("To listen, connect the instrument.") : !editor.live ? qsTr("To listen, turn on Live.") : ""
        onChosen: function(i) { editor.setValue(paramId, inst, editor.tableValue(table, i)) }
        onPreviewRequested: function(i) {
            editor.setValue(paramId, inst, editor.tableValue(table, i))
            page.previewSound(table === "ARPType")
        }
        onReverted: function(i) { if (i >= 0) editor.setValue(paramId, inst, editor.tableValue(table, i)) }
    }
    // Ascolto della scelta: il tasto in modifica per i drum kit, altrimenti un Do centrale o, per gli
    // arpeggi, un accordo tenuto con l'arpeggio acceso
    property var previewNotes: []
    function previewSound(arp) {
        previewStop.stop(); previewStop.triggered()
        var notes = editor.kind === "drum" ? [editor.firstNote + editor.instanceIndex] : arp ? [60, 64, 67] : [60]
        if (arp) midi.setArpeggio(true)
        for (var i = 0; i < notes.length; i++) midi.noteOn(notes[i], 100)
        previewNotes = notes
        previewStop.interval = arp ? 3000 : 1200
        previewStop.start()
    }
    Timer {
        id: previewStop
        onTriggered: { for (var i = 0; i < page.previewNotes.length; i++) midi.noteOff(page.previewNotes[i]); page.previewNotes = [] }
    }

    // ---- Valore esatto e menu del parametro (linee guida UI §3, §8) ----
    property var menuRow: null
    function typeValue(r, anchor) {
        menuRow = r
        var pt = anchor.mapToItem(page, 0, 0)
        valueEdit.x = Math.max(0, Math.min(page.width - valueEdit.width, pt.x + anchor.width - valueEdit.width))
        valueEdit.y = pt.y - 4
        valueField.text = r.p.text
        valueField.bad = false
        valueEdit.open()
    }
    function openParamMenu(r, anchor) {
        menuRow = r
        paramMenu.info = editor.paramInfo(r.param.id, page.element, appSettings.effectiveLanguage)
        var pt = anchor.mapToItem(page, anchor.width, anchor.height)
        paramMenu.popup(page, Math.min(pt.x, page.width - paramMenu.width), pt.y)
    }
    Popup {
        id: valueEdit
        parent: page
        width: 170; padding: 4
        focus: true
        background: Rectangle { radius: 6; color: Theme.surface; border.color: valueField.bad ? Theme.warn : Theme.accent }
        contentItem: ColumnLayout {
            spacing: 2
            TextField {
                id: valueField
                property bool bad: false
                Layout.fillWidth: true
                font.family: Theme.mono; color: Theme.text; selectByMouse: true
                inputMethodHints: Qt.ImhPreferNumbers
                background: Rectangle { radius: 4; color: Theme.surface2 }
                Component.onCompleted: selectAll()
                onAccepted: {
                    if (page.menuRow && editor.setFromText(page.menuRow.param.id, page.menuRow.inst, text)) valueEdit.close()
                    else bad = true
                }
                Keys.onEscapePressed: valueEdit.close()
            }
            Text { text: valueField.bad ? qsTr("Not a valid value") : qsTr("Enter to confirm, Esc to cancel"); color: valueField.bad ? Theme.warn : Theme.textDim; font.pixelSize: 11 }
        }
        onOpened: { valueField.forceActiveFocus(); valueField.selectAll() }
        onClosed: page.forceActiveFocus()
    }
    Menu {
        id: paramMenu
        property var info: ({})
        MenuItem {
            text: qsTr("Type the value…")
            enabled: page.menuRow && ["slider", "bipolar", "steps", "range", "combo", "picker", "segments"].indexOf(page.menuRow.param.widget) >= 0
            onTriggered: page.typeValue(page.menuRow, page.menuRow)
        }
        MenuItem {
            text: paramMenu.info.defaultText !== undefined ? qsTr("Default value (%1)").arg(paramMenu.info.defaultText) : qsTr("Default value (not known)")
            enabled: paramMenu.info.defaultRaw !== undefined
            onTriggered: editor.setValue(page.menuRow.param.id, page.menuRow.inst, paramMenu.info.defaultRaw)
        }
        MenuItem {
            text: paramMenu.info.originalText !== undefined ? qsTr("Starting value (%1)").arg(paramMenu.info.originalText) : qsTr("Starting value")
            enabled: paramMenu.info.originalRaw !== undefined && paramMenu.info.originalRaw !== paramMenu.info.value
            onTriggered: editor.setValue(page.menuRow.param.id, page.menuRow.inst, paramMenu.info.originalRaw)
        }
        MenuItem {
            visible: paramMenu.info.centerRaw !== undefined
            height: visible ? implicitHeight : 0
            text: qsTr("Centre (0)")
            enabled: paramMenu.info.centerRaw !== paramMenu.info.value
            onTriggered: editor.setValue(page.menuRow.param.id, page.menuRow.inst, paramMenu.info.centerRaw)
        }
        MenuSeparator {}
        // EDC-21: il messaggio che l'editor invia per questo valore
        MenuItem {
            text: qsTr("Copy the SysEx (Parameter Change)")
            enabled: (paramMenu.info.sysex || "") !== ""
            onTriggered: editor.copyParamSysex(page.menuRow.param.id, page.menuRow.inst)
        }
    }

    // Tastiera (linee guida §3.2): ↑↓ parametro precedente/successivo, ←→ uno step, Maiusc dieci,
    // Invio per scrivere il valore, Pagina su/giù un quarto dell'escursione, Inizio e Fine minimo e massimo
    focus: true
    Keys.onPressed: function(e) {
        if (!editor.hasVoice) return
        const big = (e.modifiers & Qt.ShiftModifier) ? 10 : 1
        if (e.key === Qt.Key_Up) { editor.moveSelection(-1); e.accepted = true }
        else if (e.key === Qt.Key_Down) { editor.moveSelection(1); e.accepted = true }
        else if (e.key === Qt.Key_Left) { editor.nudge(-big); e.accepted = true }
        else if (e.key === Qt.Key_Right) { editor.nudge(big); e.accepted = true }
        // EDC-63: un quarto dell'escursione, minimo e massimo (come i cursori di ES Tools)
        else if (e.key === Qt.Key_PageUp && e.modifiers === Qt.NoModifier) { editor.nudgeRange(1); e.accepted = true }
        else if (e.key === Qt.Key_PageDown && e.modifiers === Qt.NoModifier) { editor.nudgeRange(-1); e.accepted = true }
        else if (e.key === Qt.Key_Home && e.modifiers === Qt.NoModifier) { editor.nudgeRange(-2); e.accepted = true }
        else if (e.key === Qt.Key_End && e.modifiers === Qt.NoModifier) { editor.nudgeRange(2); e.accepted = true }
        else if (e.key === Qt.Key_Space && e.modifiers === Qt.NoModifier && isTempo(editor.paramInfo(editor.selected, page.element, ""))) { tapTempo(editor.selected, page.element); e.accepted = true }
        // Ctrl+Maiusc+C: SysEx del parametro scelto negli appunti (EDC-21)
        else if (e.key === Qt.Key_C && (e.modifiers & Qt.ControlModifier) && (e.modifiers & Qt.ShiftModifier)) { editor.copyParamSysex("", page.element); e.accepted = true }
    }

    // ---- A/B (bug 13) ----
    function abChoose(slot) {
        var full = slot === "A" ? editor.hasA : editor.hasB
        // Caricare uno slot quando i valori attuali non sono in nessuno dei due: si avvisa prima
        if (full && editor.abDirty) { abConfirm.ask("load", slot); return }
        editor.abSelect(slot)
    }
    function abShoot() {
        var full = editor.abSelected === "A" ? editor.hasA : editor.hasB
        if (full && editor.abLoaded !== editor.abSelected) { abConfirm.ask("shoot", editor.abSelected); return }
        editor.abSnapshot()
    }
    Dialog {
        id: abConfirm
        property string action: ""
        property string slot: ""
        function ask(a, s) { action = a; slot = s; open() }
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true; width: 440
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: action === "load" ? qsTr("Load %1?").arg(slot) : qsTr("Replace snapshot %1?").arg(slot)
        background: DialogFrame {}
        header: Text { text: abConfirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: abConfirm.action === "load"
                  ? qsTr("The current values are not in A nor in B: loading %1 replaces them (Undo brings them back).").arg(abConfirm.slot)
                  : qsTr("%1 already holds a snapshot: it will be replaced by the current values.").arg(abConfirm.slot)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: abConfirm.close() }
            Btn {
                text: abConfirm.action === "load" ? qsTr("Load") : qsTr("Replace"); primary: true
                onClicked: { abConfirm.close(); if (abConfirm.action === "load") editor.abSelect(abConfirm.slot); else editor.abSnapshot() }
            }
            Item { implicitWidth: 6; implicitHeight: 50 }
        }
    }

    // File SysEx del suono (EDC-62): anche i file di una sola patch di ES Tools
    FileDialog {
        id: openSoundFile
        title: qsTr("Open a sound from a file")
        nameFilters: [qsTr("S90 ES SysEx and ES Tools sound files (*.syx *.SYX *.voi *.drm *.prf *.mix *.mst)"), qsTr("All files (*)")]
        onAccepted: editor.openFile(selectedFile)
    }
    FileDialog {
        id: saveSoundFile
        title: qsTr("Save the sound to a file")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "syx"
        nameFilters: [qsTr("SysEx files (*.syx)")]
        onAccepted: editor.saveToFile(selectedFile)
    }

    // Nuovo suono (EDC-19): da zero, da un preset, dalla libreria, dal Catalogo; un Undo torna a quello di prima
    Menu {
        id: newMenu
        MenuItem { text: qsTr("From scratch (Init)"); onTriggered: page.guardClose(function() { editor.newVoice() }) }
        MenuItem {
            visible: editor.kind === "voice" || editor.kind === "drum"; height: visible ? implicitHeight : 0
            text: editor.kind === "drum" ? qsTr("From a kit of the instrument…") : qsTr("From a voice of the instrument…")
            enabled: midi.online
            onTriggered: page.guardClose(function() { page.chooseVoiceRequested() })
        }
        MenuItem {
            text: qsTr("From the position chosen in the Librarian")
            enabled: { librarian.bank; return librarian.current >= 0 && editor.libraryHasMine(librarian.current) }
            onTriggered: page.guardClose(function() { editor.editLibrarySlot(librarian.current) })
        }
        MenuItem { text: qsTr("From the Sound catalogue…"); onTriggered: page.catalogRequested() }
        MenuItem { text: qsTr("From a file (SysEx)…"); onTriggered: page.guardClose(function() { openSoundFile.open() }) }
        MenuSeparator {}
        MenuItem { text: qsTr("Undo goes back to the previous one"); enabled: false }
    }

    // Nome della parte o zona in modifica, per la barra di ritorno
    function instanceLabelText() { var l = editor.instanceLabels; return l && page.element < l.length ? page.tInstance + " " + l[page.element] : "" }

    // ---- Chiudere e salvare (bug 14) ----
    property var afterClose: null
    function guardClose(action) {
        if (!editor.unsaved) { action(); return }
        afterClose = action
        closeConfirm.open()
    }
    function saveToLibrary(then) {
        afterSave = then
        slotPicker.openFor(qsTr("Save “%1” in the library").arg(editor.name), editor.kind)
    }
    property var afterSave: null
    SlotPicker {
        id: slotPicker
        onAccepted: function(code, index) {
            editor.saveToLibrary(code, index)
            // PRF-11: le voci utente vanno con la performance nella stessa libreria
            userVoicesBar.refresh()
            if (userVoicesBar.copyable > 0) userVoicesAsk.open()
            if (page.afterSave) { var f = page.afterSave; page.afterSave = null; f() }
        }
        onClosed: page.afterSave = null
    }
    Dialog {
        id: userVoicesAsk
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(page.width - 40, 520)
        modal: true
        title: qsTr("Keep the user voices with it?")
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        header: Item {
            implicitWidth: 200; implicitHeight: uvTitle.implicitHeight
            Text { id: uvTitle; width: userVoicesAsk.width; text: userVoicesAsk.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4; wrapMode: Text.WordWrap }
        }
        contentItem: Item {
            implicitWidth: 200; implicitHeight: uvAskText.implicitHeight
            Text {
                id: uvAskText
                width: Math.max(100, userVoicesAsk.width - userVoicesAsk.leftPadding - userVoicesAsk.rightPadding)
                wrapMode: Text.WordWrap; color: Theme.textSoft
                text: qsTr("“%1” uses user voices that are missing in this library or differ from the instrument (%2). The saved file does not contain them: copy them too, from the instrument's copy, into the same positions?").arg(editor.name).arg(userVoicesBar.list.filter(function(v) { return v.status === "missing" || v.status === "different" }).map(function(v) { return v.label }).join(", "))
            }
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: editor.kind === "multi" ? qsTr("Only the multi") : qsTr("Only the performance"); onClicked: userVoicesAsk.close() }
            Btn { text: qsTr("Copy the voices too"); primary: true; onClicked: { editor.copyUserVoicesToLibrary(); userVoicesBar.refresh(); userVoicesAsk.close() } }
            Item { implicitWidth: 8 }
        }
    }
    Dialog {
        id: closeConfirm
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true; width: 500
        Overlay.modal: Rectangle { color: Theme.scrim }
        title: qsTr("Changes not saved")
        background: DialogFrame {}
        header: Text { text: closeConfirm.title; color: Theme.text; font.pixelSize: 16; font.bold: true; padding: 16; bottomPadding: 4 }
        contentItem: Text {
            wrapMode: Text.WordWrap; color: Theme.textSoft
            text: qsTr("“%1” has not been stored in the instrument nor saved in the library. Save it before going on?").arg(editor.name)
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            Btn { text: qsTr("Cancel"); onClicked: { page.afterClose = null; closeConfirm.close() } }
            Btn { text: qsTr("Don't save"); onClicked: { closeConfirm.close(); var f = page.afterClose; page.afterClose = null; if (f) f() } }
            Btn { text: qsTr("Store…"); enabled: midi.online; onClicked: { closeConfirm.close(); page.afterClose = null; storeVoice.open() } }
            Btn { text: qsTr("Save in the library…"); primary: true; onClicked: { closeConfirm.close(); var f = page.afterClose; page.afterClose = null; page.saveToLibrary(f) } }
            Item { implicitWidth: 6; implicitHeight: 50 }
        }
    }

    // Scrittura in una posizione USER, con conferma
    Popup {
        id: storeVoice
        modal: true
        Overlay.modal: Rectangle { color: Theme.scrim }
        anchors.centerIn: Overlay.overlay
        width: 480; padding: 18
        property int bank: 0
        property int number: 0
        property bool force: false
        property bool home: false   // la posizione proposta è quella da cui viene la patch
        // Propone la posizione da cui la patch è stata letta (strumento, libreria) o l'ultimo Store
        onAboutToShow: {
            var h = editor.storeHome()
            home = h.length === 2
            if (home) { bank = h[0]; number = h[1] }
            number = Math.min(number, (editor.storeSizes[bank] || 1) - 1)
        }
        background: DialogFrame {}
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: qsTr("Store “%1”").arg(editor.name); color: Theme.text; font.pixelSize: 17; font.bold: true }
            RowLayout {
                ComboBox { model: editor.storeBanks; currentIndex: storeVoice.bank; onActivated: function(i) { storeVoice.home = false; storeVoice.bank = i; storeVoice.number = Math.min(storeVoice.number, editor.storeSizes[i] - 1) } }
                NumSpin { from: 1; to: editor.storeSizes[storeVoice.bank] || 1; value: storeVoice.number + 1; editable: true; onValueModified: { storeVoice.home = false; storeVoice.number = value - 1 } }
                Text { visible: storeVoice.home; text: qsTr("where it comes from"); color: Theme.textDim; font.pixelSize: 12 }
            }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.text
                readonly property string where: editor.storeBanks[storeVoice.bank] + ":" + String(storeVoice.number + 1).padStart(3, "0")
                text: page.texts.replaced.arg(where)
            }
            Check { visible: midi.state === "unstable"; text: qsTr("The communication is unstable: write anyway, only this time"); checked: storeVoice.force; onToggled: storeVoice.force = checked }
            RowLayout {
                Item { Layout.fillWidth: true }
                Btn { text: qsTr("Cancel"); onClicked: storeVoice.close() }
                Btn { text: qsTr("Store"); primary: true; enabled: midi.canWriteMemory || storeVoice.force; onClicked: { var b = storeVoice.bank, n = storeVoice.number, f = storeVoice.force; storeVoice.close(); backupGate.guard(function() { editor.store(b, n, f) }) } }
            }
        }
    }

    // Lo strumento è in un altro modo: cambiarlo e leggere, o lasciar stare
    Popup {
        id: modeAsk
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(520, parent ? parent.width - 40 : 520)
        modal: true; padding: 18
        Overlay.modal: Rectangle { color: Theme.scrim }
        background: DialogFrame {}
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: qsTr("The instrument is in %1 mode").arg(midi.instrumentMode); color: Theme.text; font.pixelSize: 17; font.bold: true }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.textSoft; font.pixelSize: 13
                text: editor.kind === "drum"
                      ? qsTr("The instrument sends the drum kit only in VOICE mode, with a drum kit chosen. Choose the kit: the instrument goes to VOICE mode on it and the editor reads it.")
                      : qsTr("The instrument sends the %1 only in %2 mode. Switch it to %2 and read what it plays there? Changing mode recalls the %1 from its memory.").arg(page.kindWord).arg(editor.mode)
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: 8
                Btn { text: qsTr("Cancel"); onClicked: modeAsk.close() }
                Btn {
                    visible: editor.kind === "drum"
                    primary: true; text: qsTr("Choose a kit…")
                    onClicked: { modeAsk.close(); page.guardClose(function() { page.chooseVoiceRequested() }) }
                }
                Btn {
                    visible: editor.kind !== "drum"
                    primary: true; text: qsTr("Switch to %1 and read").arg(editor.mode)
                    onClicked: {
                        modeAsk.close()
                        page.guardClose(function() { page.readAfterMode = true; modeGiveUp.restart(); midi.modeChange(editor.mode) })
                    }
                }
            }
        }
    }
}
