#include <optional>
#include <functional>
#include <memory>
#include <QClipboard>
#include <QGuiApplication>
#include "patch_editor_controller.hpp"

#include "category_names.hpp"
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include "s90es/sysex_file.hpp"

#include "catalog_controller.hpp"
#include "core_text.hpp"
#include "librarian_controller.hpp"
#include "midi_controller.hpp"
#include "presets.hpp"

#include <QDateTime>
#include <QRegularExpression>
#include <algorithm>
#include <map>
#include <array>
#include <QSettings>
#include <set>

namespace pr = s90es::params;
namespace lb = s90es::library;
using Kind = PatchEditorController::Kind;

namespace {

QString q(const std::string& s) { return QString::fromUtf8(s.data(), qsizetype(s.size())); }

struct PageDef {
    const char* key;
    const char* title;
    bool instance;                      // pagina di Element o Key
    std::vector<const char*> prefixes;  // sezioni di ES Tools; "" = parametri senza sezione (Data List)
};

struct EditorDef {
    s90es::PatchKind patch;
    pr::Area common, instance;
    std::vector<PageDef> pages;
    const char* instanceSwitch;  // parametro che accende l'istanza, nullptr se non c'è
    const char* mode;            // modo dello strumento in cui si sente la modifica
};

// Pagine come sullo strumento. Voice (VCE-20): Common GENERAL, ARP, CTL SET, LFO, EFFECT; Element OSC,
// PITCH, FILTER, AMP, LFO, EQ. Drum Kit (DRM): Common GENERAL, ARP, CTL SET, EFFECT; Key OSC, PITCH,
// FILTER, AMP, EQ, EFFECT. I parametri descritti solo dalla Data List vanno in "OTHER".
const EditorDef& def(Kind k) {
    static const EditorDef voice = {
        s90es::PatchKind::NormalVoice, pr::Area::VoiceCommon, pr::Area::VoiceElement,
        {
            {"general", "GENERAL", false, {"Voice:Selection", "Voice:General"}},
            {"arp", "ARP", false, {"Voice:Arpeggiator"}},
            {"ctlset", "CTL SET", false, {"Voice:Controllers"}},
            {"lfo", "LFO", false, {"Voice:LFO"}},
            {"effect", "EFFECT", false, {"Voice:Effects"}},
            {"other", "OTHER", false, {""}},
            {"osc", "OSC", true, {"Voice:Elem:Ranges", "Voice:Elem:Output", "Voice:Elem"}},
            {"pitch", "PITCH", true, {"Voice:Elem:Pitch", "Voice:Elem:PEG"}},
            {"filter", "FILTER", true, {"Voice:Elem:Filter", "Voice:Elem:FEG"}},
            {"amp", "AMP", true, {"Voice:Elem:Amp", "Voice:Elem:AEG"}},
            {"elfo", "LFO", true, {"Voice:Elem:LFO", "Voice:LFO", "Voice:Controllers"}},
            {"eq", "EQ", true, {"Voice:Elem:Equalizer"}},
            {"eother", "OTHER", true, {""}},
        },
        "41xx00", "VOICE"};
    static const EditorDef drum = {
        s90es::PatchKind::DrumKit, pr::Area::DrumCommon, pr::Area::DrumKey,
        {
            {"general", "GENERAL", false, {"Drum:Selection", "Drum:General"}},
            {"arp", "ARP", false, {"Drum:Arpeggiator"}},
            {"ctlset", "CTL SET", false, {"Drum:Controllers"}},
            {"effect", "EFFECT", false, {"Drum:Effects"}},
            {"other", "OTHER", false, {""}},
            {"osc", "OSC", true, {"Drum:Key", "Drum:Key2:Main"}},
            {"pitch", "PITCH", true, {"Drum:Key2:Pitch"}},
            {"filter", "FILTER", true, {"Drum:Key2:Filter"}},
            {"amp", "AMP", true, {"Drum:Key2:Amp", "Drum:Key2:Pan", "Drum:Key:AEG"}},
            {"eq", "EQ", true, {"Drum:Key2:Equalizer"}},
            {"keffect", "EFFECT", true, {"Drum:Key2:Effects"}},
            {"kother", "OTHER", true, {""}},
        },
        "47xx00", "VOICE"};
    // Performance (PRF): Common GENERAL, ARP, CTL SET, EFFECT, MEQ, A/D IN; Part VOICE, OUTPUT,
    // TONE, EQ, RCV SW. ES Tools usa sezioni "Perf:Part" e "Perf:PLGPart" per gli stessi indirizzi.
    static const EditorDef performance = {
        s90es::PatchKind::Performance, pr::Area::PerformanceCommon, pr::Area::PerformancePart,
        {
            {"general", "GENERAL", false, {"Perf:Selection", "Perf:General"}},
            {"arp", "ARP", false, {"Perf:Arpeggiator"}},
            {"ctlset", "CTL SET", false, {"Perf:Controllers"}},
            {"effect", "EFFECT", false, {"Perf:Effects"}},
            {"meq", "MASTER EQ", false, {"Perf:MEQ"}},
            {"adin", "A/D IN", false, {"Perf:AD"}},
            {"other", "OTHER", false, {""}},
            {"voice", "VOICE", true, {"Perf:Part", "Perf:PLGPart", "Perf:Part:Modes", "Perf:PLGPart:Modes", "Perf:Part:Ranges", "Perf:PLGPart:Ranges"}},
            {"output", "OUTPUT", true, {"Perf:Part:General", "Perf:PLGPart:General", "Perf:Part:Amp", "Perf:PLGPart:Amp"}},
            {"tone", "TONE", true, {"Perf:Part:Pitch", "Perf:PLGPart:Pitch", "Perf:Part:Filter", "Perf:PLGPart:Filter"}},
            {"peq", "EQ", true, {"Perf:Part:Equalizer", "Perf:PLGPart:Equalizer"}},
            {"rcvsw", "RCV SW", true, {"Perf:Part:Controllers", "Perf:PLGPart:Controllers"}},
            {"pother", "OTHER", true, {""}},
        },
        nullptr, "PERFORM"};
    // Master (MST): Common GENERAL; Zone ZONE (tone generator, tasti, voce) e TRANSMIT
    static const EditorDef master = {
        s90es::PatchKind::Master, pr::Area::MasterCommon, pr::Area::MasterZone,
        {
            {"general", "GENERAL", false, {"Master:Selection", "Master:Common"}},
            {"other", "OTHER", false, {""}},
            {"zone", "ZONE", true, {"Master:Zone", "Master:Zone:General", "Master:Zone:Tone Generator", "Master:Zone:MIDI"}},
            {"transmit", "TRANSMIT", true, {"Master:Zone:Transmit", "Master:Zone:Controllers"}},
            {"zother", "OTHER", true, {""}},
        },
        nullptr, "MASTER"};
    // Multi (MLT): come la Performance, con 16 parti (e le parti PLG)
    static const EditorDef multi = {
        s90es::PatchKind::Multi, pr::Area::MultiCommon, pr::Area::MultiPart,
        {
            {"general", "GENERAL", false, {"Mix:Selection", "Mix:General"}},
            {"arp", "ARP", false, {"Mix:Arpeggiator"}},
            {"ctlset", "CTL SET", false, {"Mix:Controllers"}},
            {"effect", "EFFECT", false, {"Mix:Effects"}},
            {"meq", "MASTER EQ", false, {"Mix:MEQ"}},
            {"adin", "A/D IN", false, {"Mix:AD"}},
            {"other", "OTHER", false, {""}},
            {"voice", "VOICE", true, {"Mix:Part", "Mix:PLGPart", "Mix:Part:Modes", "Mix:PLGPart:Modes", "Mix:Part:Ranges", "Mix:PLGPart:Ranges"}},
            {"output", "OUTPUT", true, {"Mix:Part:General", "Mix:PLGPart:General", "Mix:Part:Amp", "Mix:PLGPart:Amp"}},
            {"tone", "TONE", true, {"Mix:Part:Pitch", "Mix:PLGPart:Pitch", "Mix:Part:Filter", "Mix:PLGPart:Filter"}},
            {"peq", "EQ", true, {"Mix:Part:Equalizer", "Mix:PLGPart:Equalizer"}},
            {"rcvsw", "RCV SW", true, {"Mix:Part:Controllers", "Mix:PLGPart:Controllers"}},
            {"pother", "OTHER", true, {""}},
        },
        nullptr, "MULTI/SEQPLAY"};
    switch (k) {
        case Kind::Drum: return drum;
        case Kind::Performance: return performance;
        case Kind::Master: return master;
        case Kind::Multi: return multi;
        default: return voice;
    }
}

// Categoria principale che precede la sottocategoria (40 70 0C → 40 70 0D), nullptr se p non è una sottocategoria
const pr::Param* categoryOf(const pr::Param& p) {
    if (p.section[0] != '\0' || std::string_view(p.datalist).find("Category (Sub)") == std::string_view::npos) return nullptr;
    for (const auto* q2 : pr::by_area(p.area))
        if (q2->hi == p.hi && q2->mid == p.mid && q2->lo + 1 == p.lo && std::string_view(q2->table) == "CATEGORIES") return q2;
    return nullptr;
}

// Pagina e gruppo di un parametro: vince il prefisso più lungo.
std::pair<const PageDef*, QString> placeOf(const EditorDef& ed, const pr::Param& p) {
    const bool inst = p.area == ed.instance;
    if (p.area != ed.common && !inst) return {nullptr, {}};
    if (p.control == pr::Control::Text || p.control == pr::Control::Reserved) return {nullptr, {}};  // il nome si modifica in alto
    // Insertion Part Sw (30 00 60, 36 00 60): quattro byte di bit, uno per parte; nel catalogo era un
    // «Enable» che leggeva il byte riservato. Si modifica con le pastiglie del Routing (26/12/2026)
    if (std::string_view(p.id) == "300060" || std::string_view(p.id) == "360060") return {nullptr, {}};
    // Parametri nativi delle schede PLG: blocchi di byte propri della scheda, non si modificano qui
    if (std::string_view(p.datalist).find("Native") != std::string_view::npos) return {nullptr, {}};
    // I caratteri del nome, quando la Data List li elenca uno per uno (Performance)
    if (p.area == ed.common && !p.per_instance) {
        auto o = pr::offset(p, 0);
        if (o && *o < 10) return {nullptr, {}};
    }
    // Bank LSB e Program che seguono un Bank MSB (parti, Zone, programma del Master): si scelgono
    // tutti e tre con il controllo della voce
    for (const auto* q2 : pr::by_area(p.area))
        if (q2->control == pr::Control::Patch && q2->hi == p.hi && (p.lo == q2->lo + 1 || p.lo == q2->lo + 2)) return {nullptr, {}};
    // I «Parameter N» degli effetti non hanno sezione: vanno nel gruppo del loro Type (Reverb, Chorus...)
    const auto fxSlot = pr::effect_slot(p);
    QString section = QString::fromLatin1(fxSlot ? fxSlot->type->section : p.section);
    // La sottocategoria (solo nella Data List) va accanto alla categoria principale
    if (const auto* main = categoryOf(p)) section = QString::fromLatin1(main->section);
    const PageDef* best = nullptr;
    QString bestPrefix;
    for (const auto& d : ed.pages) {
        if (d.instance != inst) continue;
        for (const char* pre : d.prefixes) {
            const QString prefix = QString::fromLatin1(pre);
            const bool match = prefix.isEmpty() ? section.isEmpty()
                                                : (section == prefix || section.startsWith(prefix + QLatin1Char(':')));
            if (match && (!best || prefix.size() > bestPrefix.size())) {
                best = &d;
                bestPrefix = prefix;
            }
        }
    }
    if (!best) return {nullptr, {}};
    QString rest = bestPrefix.isEmpty() ? QStringLiteral("Data List") : section.mid(bestPrefix.size());
    if (rest.startsWith(QLatin1Char(':'))) rest = rest.mid(1);
    if (rest.isEmpty()) rest = bestPrefix.section(QLatin1Char(':'), -1);
    if (rest == QLatin1String("PLGPart")) rest = QStringLiteral("Part");
    rest.replace(QLatin1Char(':'), QStringLiteral(" · "));
    return {best, rest};
}

// Pagina e gruppo di ogni parametro, calcolati una volta per tipo di editor: placeOf scorre l'area per
// ogni parametro, e groups() lo chiedeva per tutto il catalogo a ogni pagina (22/12/2026)
struct Placed { const pr::Param* p; const PageDef* page; QString group; };
const std::vector<Placed>& placedOn(const EditorDef& ed, const QString& page) {
    static std::map<const EditorDef*, std::map<QString, std::vector<Placed>>> cache;
    auto it = cache.find(&ed);
    if (it == cache.end()) {
        std::map<QString, std::vector<Placed>> byPage;
        for (const auto& p : pr::all()) {
            auto [pd, group] = placeOf(ed, p);
            if (pd) byPage[QString::fromLatin1(pd->key)].push_back({&p, pd, group});
        }
        it = cache.emplace(&ed, std::move(byPage)).first;
    }
    static const std::vector<Placed> none;
    auto pit = it->second.find(page);
    return pit == it->second.end() ? none : pit->second;
}

const pr::Param* nameParam(const EditorDef& ed) {
    for (const auto& p : pr::all())
        if (p.area == ed.common && p.control == pr::Control::Text) return &p;
    return nullptr;
}

}  // namespace

// ---- Viste per obiettivo ----
// Solo raggruppamenti dei parametri che ci sono già, nessun controllo nuovo: chi apre il manuale ritrova
// gli stessi parametri. "*" prende tutti i gruppi della pagina.
namespace {
struct GoalDef {
    const char* key;
    std::vector<std::pair<const char*, const char*>> groups;  // pagina, gruppo
};
const std::vector<GoalDef>& goalDefs(Kind k) {
    static const std::vector<GoalDef> none;
    static const std::vector<GoalDef> voice = {
        {"goal:quick", {{"general", "Filter"}, {"general", "Amp"}, {"general", "Main"}, {"general", "Equalizer"}, {"general", "Selection"}}},
        {"goal:source", {{"osc", "*"}, {"pitch", "Pitch"}, {"amp", "Amp"}, {"eother", "*"}}},
        {"goal:tone", {{"filter", "Filter"}, {"filter", "FEG"}, {"eq", "*"}}},
        {"goal:time", {{"amp", "AEG"}, {"filter", "FEG"}, {"pitch", "PEG"}}},
        {"goal:dynamics", {{"amp", "Sens · Velocity"}, {"filter", "Sens · Velocity"}, {"pitch", "Sens · Velocity"}, {"osc", "Ranges"}}},
        {"goal:keyboard", {{"filter", "Sens · Key Follow"}, {"amp", "Sens · Key Follow"}, {"pitch", "Sens · Key Follow"},
                           {"filter", "Scaling · Point 1"}, {"filter", "Scaling · Point 2"}, {"filter", "Scaling · Point 3"}, {"filter", "Scaling · Point 4"},
                           {"amp", "Scaling · Point 1"}, {"amp", "Scaling · Point 2"}, {"amp", "Scaling · Point 3"}, {"amp", "Scaling · Point 4"}}},
        {"goal:movement", {{"elfo", "*"}, {"lfo", "*"}}},
        {"goal:play", {{"ctlset", "*"}, {"general", "Controls"}, {"general", "Pitch"}, {"general", "Portamento"}, {"general", "Modes"}}},
        // Effetti: gli effetti, più un riquadro «Mandate e pan» per Element (24/12/2026); il resto del gruppo
        // Data List e del gruppo Output (gruppo, note off, ritardo…) sta con gli oscillatori
        // Effetti: solo gli effetti; le mandate di tutti gli Element stanno nel riquadro Routing sotto lo schema
        // (25/12/2026), il pan dell'Element con gli oscillatori
        {"goal:space", {{"effect", "*"}}},
        {"goal:arp", {{"arp", "*"}}},
    };
    // Performance e Multi: le parti al posto degli Element (23/12/2026)
    static const std::vector<GoalDef> performance = {
        {"goal:quick", {{"general", "General"}, {"general", "Amp Offsets"}, {"general", "Filter Offsets"}, {"general", "EQ Offsets"}, {"general", "Selection"}}},
        // «Gruppo|nome,nome»: solo quei parametri del gruppo, perché «Una parte» mostri quelli della tabella
        // e non un riquadro intero dello strumento (23/12/2026: negli Inviluppi c'erano Volume, Cutoff…)
        {"goal:parts", {{"voice", "Part"}, {"output", "General"}, {"output", "Amp|Volume,Dry Level"}}},
        {"goal:source", {{"voice", "Ranges"}, {"voice", "Modes"}, {"tone", "Pitch"}}},
        {"goal:tone", {{"tone", "Filter|Cutoff,Reso,FEG Depth"}, {"peq", "*"}}},
        {"goal:time", {{"output", "Amp|VeloDepth,VeloOffset,Attack,Decay,Sustain,Release"}, {"tone", "Filter|FEG Depth,Attack,Decay,Sustain,Release"}}},
        {"goal:play", {{"ctlset", "*"}, {"general", "Controls"}, {"general", "Portamento"}, {"rcvsw", "*"}}},
        {"goal:space", {{"output", "General"}, {"effect", "*"}, {"adin", "*"}, {"meq", "*"}, {"other", "*"}}},
        {"goal:arp", {{"arp", "*"}}},
    };
    static const std::vector<GoalDef> multi = {
        {"goal:quick", {{"general", "*"}}},
        {"goal:parts", {{"voice", "Part"}, {"output", "General"}, {"output", "Amp|Volume,Dry Level"}}},
        {"goal:source", {{"voice", "Ranges"}, {"voice", "Modes"}, {"tone", "Pitch"}}},
        {"goal:tone", {{"tone", "Filter|Cutoff,Reso,FEG Depth"}, {"peq", "*"}}},
        {"goal:time", {{"output", "Amp|VeloDepth,VeloOffset,Attack,Decay,Sustain,Release"}, {"tone", "Filter|FEG Depth,Attack,Decay,Sustain,Release"}}},
        {"goal:play", {{"ctlset", "*"}, {"rcvsw", "*"}}},
        {"goal:space", {{"output", "General"}, {"effect", "*"}, {"adin", "*"}, {"meq", "*"}, {"other", "*"}}},
        {"goal:arp", {{"arp", "*"}}},
    };
    static const std::vector<GoalDef> master = {
        {"goal:program", {{"general", "*"}}},
        {"goal:zones", {{"zone", "*"}}},
        {"goal:zonectl", {{"transmit", "*"}}},
    };
    static const std::vector<GoalDef> drum = {
        {"goal:quick", {{"general", "*"}}},
        {"goal:key", {{"osc", "*"}, {"pitch", "*"}, {"filter", "*"}, {"amp", "*"}, {"eq", "*"}, {"keffect", "*"}, {"kother", "*"}}},
        {"goal:play", {{"ctlset", "*"}}},
        {"goal:space", {{"effect", "*"}}},
        {"goal:arp", {{"arp", "*"}}},
    };
    switch (k) {
    case Kind::Voice: return voice;
    case Kind::Performance: return performance;
    case Kind::Multi: return multi;
    case Kind::Master: return master;
    case Kind::Drum: return drum;
    }
    return none;
}
const GoalDef* goalDef(Kind k, const QString& key) {
    for (const auto& g : goalDefs(k))
        if (key == QLatin1String(g.key)) return &g;
    return nullptr;
}
// Senza «Per pagina» (23/12/2026) una pagina dello strumento si apre nell'area che la contiene:
// prima quella che la prende tutta, poi la prima che ne prende un gruppo
const GoalDef* goalWithPage(Kind k, const QString& page) {
    for (const auto& g : goalDefs(k))
        for (const auto& [pg, grp] : g.groups)
            if (page == QLatin1String(pg) && std::string_view(grp) == "*") return &g;
    for (const auto& g : goalDefs(k))
        for (const auto& [pg, grp] : g.groups)
            if (page == QLatin1String(pg)) return &g;
    return nullptr;
}
}  // namespace

PatchEditorController::PatchEditorController(Kind kind, MidiController* midi, LibrarianController* lib,
                                             CatalogController* cat, QObject* parent)
    : QObject(parent), kind_(kind), midi_(midi), lib_(lib), cat_(cat) {
    // Si riparte dalla pagina o dall'area in cui si lavorava l'ultima volta (22/12/2026), se esiste ancora
    {
        const QString last = QSettings().value(QStringLiteral("editor/page/") + kindKey()).toString();
        bool ok = goalDef(kind_, last) != nullptr || (last == QLatin1String("goal:custom") && !customIds().isEmpty());
        if (ok) page_ = last;
        else if (const auto* g = goalWithPage(kind_, last)) page_ = QLatin1String(g->key);  // pagina salvata prima
        // Prima volta: dove ci sono le aree si parte da lì (23/12/2026, vista principale per le voci)
        else if (!goalDefs(kind_).empty()) page_ = QLatin1String(goalDefs(kind_).front().key);
    }
    // Immagine reale (MIDI-16): se lo strumento cambia programma e la voce non è modificata, si rilegge.
    // Ogni editor segue solo i programmi del suo tipo: il Drum Kit Editor i banchi di batteria.
    connect(midi_, &MidiController::programEvent, this, [this](int bank, int, const QString& src) {
        if (kind_ != Kind::Voice && kind_ != Kind::Drum) return;  // i programmi seguiti sono voci e kit
        const bool drum = midi_->presets()->isDrum(bank);
        if (drum != (kind_ == Kind::Drum)) return;
        // I cambi di programma fatti sullo strumento e sul pannello dell'app (MIDI-16) entrano dalla
        // rilettura dell'edit buffer che il controller MIDI fa subito dopo (currentPatchRead, sotto):
        // una seconda lettura qui era solo traffico in più (prove del 13/12/2026).
        // Voce modificata o presa dalla libreria: l'editor la tiene, ma lo strumento ora suona un'altra
        // voce. L'intestazione torna a «valori dell'applicazione, non ancora sullo strumento»: Invia la
        // rimette nell'edit buffer (prove dell'8/12/2026, G1).
        if (src == QStringLiteral("instrument") && patch_ && confirmed_ && (libSlot_ >= 0 || modified())) {
            confirmed_ = false;
            emit voiceChanged();
        }
    });
    // Allineamento all'avvio: la patch scelta sullo strumento entra nell'editor del suo tipo, se
    // l'editor è vuoto o mostra l'edit buffer senza modifiche
    connect(midi_, &MidiController::currentPatchRead, this, [this] {
        const auto& p = midi_->currentPatch();
        if (!p || p->kind() != def(kind_).patch) return;
        // Posizione scelta dall'editor (Scegli una voce…, una performance…): la rilettura del controller
        // MIDI è anche quella dell'editor, senza una seconda lettura dello stesso edit buffer
        if (awaitInstrument_) {
            awaitInstrument_ = false;
            takeFromInstrument(*p);
            return;
        }
        if (patch_ && (modified() || libSlot_ >= 0)) return;
        load(*p, midi_->simulated() ? tr("Simulator edit buffer") : tr("Instrument edit buffer"), true);
    // Dove l'ha richiamata lo strumento, se nota: lo Store la propone (segnalazione di un utente)
    if (midi_->currentNumber() >= 0 && midi_->currentMemory() >= 0) { homeMemory_ = midi_->currentMemory(); homeNumber_ = midi_->currentNumber(); }
    });
    connect(midi_, &MidiController::stateChanged, this, [this] {
        if (!midi_->online() && confirmed_) {
            confirmed_ = false;
            emit voiceChanged();
        }
    });
    connect(midi_, &MidiController::transferFinished, this, [this](const QString& what, const QString& err) {
        if (err.isEmpty() && patch_ && what == name() && !modified() && !comparing_) {  // voce intera nell'edit buffer
            confirmed_ = true;
            emit voiceChanged();
        }
        if (err.isEmpty() && what.startsWith(QStringLiteral("STORE ")) && patch_) {
            isNew_ = false;
            original_ = patch_;
            reference_ = patch_;
            confirmed_ = true;
            ++revision_;
            emit voiceChanged();
        }
    });
}

QString PatchEditorController::name() const {
    if (!patch_) return {};
    auto n = q(patch_->name());
    return n.trimmed();
}

void PatchEditorController::setLive(bool on) {
    if (on == live_) return;
    live_ = on;
    emit liveChanged();
}

QString PatchEditorController::kindKey() const {
    switch (kind_) {
        case Kind::Drum: return QStringLiteral("drum");
        case Kind::Performance: return QStringLiteral("performance");
        case Kind::Master: return QStringLiteral("master");
        case Kind::Multi: return QStringLiteral("multi");
        default: return QStringLiteral("voice");
    }
}

QString PatchEditorController::mode() const { return QString::fromLatin1(def(kind_).mode); }

int PatchEditorController::instanceAt(int index) const {
    const auto inst = pr::instances(def(kind_).instance);
    return index >= 0 && std::size_t(index) < inst.size() ? inst[std::size_t(index)] : 0;
}

bool PatchEditorController::instanceVerifiable(int index) const { return instanceAt(index) < 0x60; }

s90es::PatchKind PatchEditorController::patchKind() const { return def(kind_).patch; }

QVariantList PatchEditorController::pages() const {
    // Costante: si calcola una volta. QML rilegge l'intera proprietà a ogni pages[i], e ricalcolarla
    // scorrendo tutto il catalogo dei parametri teneva ferma l'interfaccia fino a 3 s a ogni cambio di
    // suono (prove del 15/12/2026, ui.slow_handler su currentPatchRead)
    if (!pagesCache_.isEmpty()) return pagesCache_;
    QVariantList& l = pagesCache_;
    // Solo le pagine che hanno parametri (OTHER resta vuota quando la Data List non aggiunge niente)
    const auto& ed = def(kind_);
    std::set<const PageDef*> used;
    for (const auto& p : pr::all())
        if (const auto* pd = placeOf(ed, p).first) used.insert(pd);
    for (const auto& d : ed.pages)
        if (used.count(&d)) l << QVariantMap{{"key", d.key}, {"title", d.title}, {"element", d.instance}};
    return l;
}

QStringList PatchEditorController::instanceLabels() const {
    QStringList l;
    const auto inst = pr::instances(def(kind_).instance);
    if (kind_ == Kind::Drum) {
        pr::Param fake{};
        fake.table = "NOTENAME";
        for (int i : inst) l << q(pr::display(fake, firstNote() + i));
    } else {
        for (int i : inst) l << (i >= 0x60 ? QStringLiteral("PLG%1").arg(i - 0x5F) : QString::number(i + 1));
    }
    return l;
}

QVariantList PatchEditorController::instanceSwitches() const {
    QVariantList l;
    const auto& ed = def(kind_);
    if (kind_ == Kind::Performance) {
        const auto* ls = pr::find("31xx1F");
        if (!ls) return l;
        for (int e : pr::instances(ed.instance)) l << (patch_ && pr::offset(*ls, e) ? (pr::get(comparing_ ? *reference_ : *patch_, *ls, e) & 1) != 0 : false);
        return l;
    }
    const auto* sw = ed.instanceSwitch ? pr::find(ed.instanceSwitch) : nullptr;
    if (!sw) return l;
    for (int e : pr::instances(ed.instance)) l << (patch_ ? pr::get(comparing_ ? *reference_ : *patch_, *sw, e) != 0 : false);
    return l;
}

std::vector<const lb::BankInfo*> PatchEditorController::banks() const {
    std::vector<const lb::BankInfo*> v;
    for (const auto& b : lb::banks())
        if (b.kind == def(kind_).patch) v.push_back(&b);
    return v;
}

QStringList PatchEditorController::storeBanks() const {
    QStringList l;
    for (const auto* b : banks()) l << QString::fromLatin1(b->name);
    return l;
}

QVariantList PatchEditorController::storeSizes() const {
    QVariantList l;
    for (const auto* b : banks()) l << b->size;
    return l;
}

// Controllo visuale per un parametro (UX-30): decide la forma in base a tipo, tabella e valori.
static QString widgetFor(const QString& control, const QString& table, int min, int max, int offset) {
    if (control == QLatin1String("switch") || control == QLatin1String("patch")) return control;
    if (table == QLatin1String("PAN")) return QStringLiteral("bipolar");
    if (table == QLatin1String("NOTENAME")) return QStringLiteral("slider");
    if (control == QLatin1String("list")) {
        const auto t = pr::table(table.toStdString());
        if (t.empty()) return QStringLiteral("combo");
        static const QRegularExpression number(QStringLiteral(R"(^[-+]?\d+([.,]\d+)?\s*(k|K|ms|s|Hz|%|dB|cent|ct)?$)"));
        int numeric = 0, longest = 0;
        for (const auto& v : t) {
            const QString l = QString::fromUtf8(v.label).trimmed();
            numeric += number.match(l).hasMatch();
            longest = std::max(longest, int(l.size()));
        }
        const int n = int(t.size());
        if (n > 4 && numeric * 10 >= n * 8) return QStringLiteral("steps");   // tempi, frequenze, percentuali
        if (n <= 4 && longest <= 12) return QStringLiteral("segments");
        if (n > 12) return QStringLiteral("picker");
        return QStringLiteral("combo");
    }
    if (offset < 0 && min + offset < 0 && max + offset > 0) return QStringLiteral("bipolar");
    return QStringLiteral("slider");
}

// LFO: riquadri per funzione e non per indirizzo (le sezioni di ES Tools erano «Phases», «Box 1»…):
// forma e velocità, inviluppo dell'LFO, destinazioni, onda utente; nella pagina dell'Element, l'LFO
// dell'Element e, a parte, come l'Element risponde all'LFO comune. rank: ordine nel riquadro.
// graph: il disegno che va in testa al riquadro.
struct LfoPlace { QString group; int rank = 0; QString graph; };
static std::optional<LfoPlace> lfoPlace(const QString& page, const pr::Param& p) {
    const QString id = QString::fromLatin1(p.id), sec = QString::fromLatin1(p.section);
    auto rankOf = [&](std::initializer_list<const char*> ids) {
        int r = 1;
        for (const char* x : ids) { if (id == QLatin1String(x)) return r; ++r; }
        return 50;
    };
    if (page == QLatin1String("lfo")) {
        if (sec.startsWith(QLatin1String("Voice:LFO:User")))
            return LfoPlace{PatchEditorController::tr("User wave"), 0, QStringLiteral("lfo-user")};
        if (sec.startsWith(QLatin1String("Voice:LFO:Box")))
            return LfoPlace{PatchEditorController::tr("Destinations"), 0, {}};
        if (id == QLatin1String("400605") || id == QLatin1String("400606") || id == QLatin1String("400607") || id == QLatin1String("400608"))
            return LfoPlace{PatchEditorController::tr("LFO envelope"), rankOf({"400605", "400606", "400607", "400608"}), QStringLiteral("lfo-env")};
        if (sec.startsWith(QLatin1String("Voice:LFO")))
            return LfoPlace{PatchEditorController::tr("Wave and speed"),
                            rankOf({"400601", "400604", "400602", "400603", "400625", "400609", "400600"}), QStringLiteral("lfo-common")};
    }
    if (page == QLatin1String("elfo")) {
        if (sec == QLatin1String("Voice:Elem:LFO"))
            return LfoPlace{PatchEditorController::tr("Element LFO"),
                            rankOf({"44xx40", "44xx43", "44xx41", "44xx42", "44xx47", "44xx45", "44xx46", "44xx44"}), QStringLiteral("lfo-element")};
        if (sec.startsWith(QLatin1String("Voice:LFO"))) {
            int r = 100;
            if (id.startsWith(QLatin1String("41xx1A."))) r = 10 * (id.mid(7).toInt() + 1);
            else if (id == QLatin1String("44xx51") || id == QLatin1String("44xx52") || id == QLatin1String("44xx53")) r = 10 * (id.right(1).toInt()) + 1;
            return LfoPlace{PatchEditorController::tr("Common LFO on this element"), r, {}};
        }
        if (sec == QLatin1String("Voice:Controllers"))
            return LfoPlace{PatchEditorController::tr("Controller sets on this element"), 0, {}};
    }
    return std::nullopt;
}


QVariantList PatchEditorController::groups(const QString& page, int index) const {
    if (page == QLatin1String("goal:custom")) {
        // La mia scheda: i parametri scelti, nei loro gruppi, nell'ordine delle pagine dello strumento
        const auto ids = customIds();
        QVariantList l;
        if (ids.isEmpty()) return l;
        for (const auto& d : def(kind_).pages) {
            for (const auto& v : groups(QString::fromLatin1(d.key), index)) {
                auto m = v.toMap();
                QVariantList keep;
                for (const auto& pv : m.value("params").toList()) {
                    const auto pm = pv.toMap();
                    if (ids.contains(pm.value("id").toString()) || ids.contains(pm.value("low").toMap().value("id").toString())) keep << pv;
                }
                if (keep.isEmpty()) continue;
                m["params"] = keep;
                m["page"] = QString::fromLatin1(d.key);
                l << m;
            }
        }
        return l;
    }
    if (const auto* g = goalDef(kind_, page)) {
        // Vista per obiettivo: i gruppi delle pagine, nell'ordine scelto, con la pagina d'origine
        QVariantList l;
        std::map<std::string, QVariantList> cache;
        for (const auto& [pg, grp] : g->groups) {
            auto it = cache.find(pg);
            if (it == cache.end()) it = cache.emplace(pg, groups(QString::fromLatin1(pg), index)).first;
            // «Gruppo|nome,nome>Nuovo titolo»: alcuni parametri, riuniti con quelli di altre pagine in un riquadro
            QString spec = QString::fromUtf8(grp);
            QString rename;
            if (spec.contains(QLatin1Char('>'))) { rename = spec.section(QLatin1Char('>'), 1); spec = spec.section(QLatin1Char('>'), 0, 0); }
            const QString title = spec.section(QLatin1Char('|'), 0, 0);
            const QStringList only = spec.contains(QLatin1Char('|')) ? spec.section(QLatin1Char('|'), 1).split(QLatin1Char(',')) : QStringList();
            for (const auto& v : it->second) {
                auto m = v.toMap();
                if (title != QLatin1String("*") && m.value("title").toString() != title) continue;
                if (!only.isEmpty()) {
                    QVariantList keep;
                    for (const auto& name : only)  // nell'ordine della definizione
                        for (const auto& pv : m.value("params").toList())
                            if (pv.toMap().value("name").toString() == name) keep << pv;
                    if (keep.isEmpty()) continue;
                    m["params"] = keep;
                    // senza fasi rimaste il grafico dell'inviluppo sarebbe un riquadro vuoto
                    bool stages = false;
                    for (const auto& pv : keep) stages = stages || !pv.toMap().value("stage").toString().isEmpty();
                    if (!stages) m["envelope"] = false;
                }
                m["page"] = QString::fromLatin1(pg);
                if (!rename.isEmpty()) {
                    m["title"] = rename;
                    m["page"] = QString();  // da più pagine: niente riferimento a una sola
                    bool merged = false;
                    for (auto& e : l) {
                        auto em = e.toMap();
                        if (em.value("title").toString() != rename) continue;
                        auto ps = em.value("params").toList();
                        ps << m.value("params").toList();
                        em["params"] = ps;
                        e = em;
                        merged = true;
                        break;
                    }
                    if (merged) continue;
                }
                l << m;
            }
        }
        return l;
    }
    const int instance = instanceAt(index);
    if (!patch_) return {};
    const auto& v = comparing_ ? *reference_ : *patch_;
    // Stessi byte, stesso confronto, stessi nomi dei preset e stessa lingua: gruppi già pronti
    const QString cacheKey = QStringLiteral("%1|%2|%3").arg(comparing_).arg(midi_->presets()->revision()).arg(tr("Wave and speed"));
    if (kind_ == Kind::Master || cacheKey != groupsCacheKey_ || v.data() != groupsCacheData_) {
        groupsCache_.clear();
        groupsCacheKey_ = cacheKey;
        groupsCacheData_ = v.data();
    }
    const QString memo = page + QLatin1Char('#') + QString::number(index);
    if (auto hit = groupsCache_.find(memo); hit != groupsCache_.end()) return hit->second;
    std::vector<QString> order;
    std::map<QString, QVariantList> byGroup;
    std::map<QString, QString> graphs;
    for (const auto& pl : placedOn(def(kind_), page)) {
        const auto& p = *pl.p;
        const PageDef* pd = pl.page;
        QString group = pl.group;
        const int inst = pd->instance ? instance : 0;
        if (!pr::offset(p, inst) || !pr::relevant(v, p, inst)) continue;
        const int value = pr::get(v, p, inst);
        // Effetti: nome, intervallo, valori e unità dal tipo scelto nel blocco; nascosti se il tipo non li usa
        int vmin = pr::minimum(p), vmax = pr::maximum(p), voffset = p.display_offset;
        QString vtable = QString::fromLatin1(p.table), fxTitle;
        QString fxText;
        if (const auto slot = pr::effect_slot(p)) {
            const int typeCode = pr::get(v, *slot->type, inst);
            const auto* ep = pr::effect_param(typeCode, slot->index, slot->insertion);
            if (!ep) continue;
            pr::Param fx = p;
            fx.table = ep->table;
            fx.min = ep->min;
            fx.max = ep->max;
            fx.display_offset = 0;
            vmin = pr::minimum(fx);
            vmax = pr::maximum(fx);
            voffset = 0;
            vtable = QString::fromLatin1(ep->table);
            fxTitle = QString::fromUtf8(ep->title);
            fxText = QString::fromStdString(pr::effect_display(*ep, value));
        }
        QString control = !fxTitle.isEmpty() ? (vtable.isEmpty() ? QStringLiteral("value") : QStringLiteral("list"))
                        : p.control == pr::Control::List ? QStringLiteral("list")
                        : p.control == pr::Control::Switch ? QStringLiteral("switch")
                        : p.control == pr::Control::Patch ? QStringLiteral("patch") : QStringLiteral("value");
        QString text = fxTitle.isEmpty() ? q(pr::display(p, value)) : fxText;
        int bank = -1, number = 0;
        if (control == QLatin1String("patch")) {
            // Voce della parte: Bank Select MSB e LSB e Program nei byte 00-02
            auto o = pr::offset(p, inst);
            const auto& d = v.data();
            bank = midi_->presets()->bankFor(d[*o], d[*o + 1]);
            number = d[*o + 2];
            const auto banks = midi_->presets()->banks();
            text = bank >= 0 ? QStringLiteral("%1 %2  %3").arg(banks.value(bank)).arg(number + 1, 3, 10, QLatin1Char('0')).arg(midi_->presets()->name(bank, number))
                             : QStringLiteral("%1/%2 · %3").arg(d[*o]).arg(d[*o + 1]).arg(number + 1);
        }
        // Programma richiamato dal Master: in modo PERFORM o MULTI è una memoria utente, non un preset (MST)
        QString memory, programId;
        int memSize = 0;
        if (kind_ == Kind::Master && std::string_view(p.id) == "33000E") {
            const auto* modeP = pr::find("33000D");
            const auto* progP = pr::find("330010");
            const int mode = modeP ? pr::get(v, *modeP, 0) : 0;
            if (progP && (mode == 1 || mode == 3)) {
                const int code = mode == 1 ? 0x40 : 0x41;
                memory = mode == 1 ? QStringLiteral("PERFORMANCE") : QStringLiteral("MULTI");
                memSize = mode == 1 ? 128 : 64;
                number = std::min(pr::get(v, *progP, 0), memSize - 1);
                programId = QString::fromLatin1(progP->id);
                bank = -1;
                const QString n = lib_ ? lib_->slotName(code, number) : QString();
                text = QStringLiteral("%1 %2  %3").arg(memory).arg(number + 1, 3, 10, QLatin1Char('0'))
                           .arg(n.isEmpty() ? tr("(not in the open library)") : n);
            }
        }
        if (control == QLatin1String("list") && pr::table(vtable.toStdString()).empty() && vtable != QLatin1String("NOTENAME") &&
            vtable != QLatin1String("PAN"))
            control = QStringLiteral("value");
        // Inviluppi: tutte le fasi (sezioni "...EG:Attack", "...EG:Decay 1"...) in un solo gruppo con il
        // nome dell'inviluppo; ogni parametro porta fase e ruolo (Time o Level) per il grafico.
        QString name = fxTitle.isEmpty() ? QString::fromLatin1(p.name) : fxTitle, stage, role;
        if (kind_ == Kind::Master && std::string_view(p.id) == "33000E") name = tr("Program");  // ES Tools: «Multi»
        {
            const auto tokens = QString::fromLatin1(p.section).split(QLatin1Char(':'));
            for (int t = 0; t < tokens.size(); ++t)
                if (tokens[t].endsWith(QLatin1String("EG")) && tokens[t].size() <= 4) {
                    group = tokens[t];
                    if (t + 1 < tokens.size()) {
                        stage = tokens[t + 1];
                        role = name;
                        name = stage + QLatin1Char(' ') + name;
                    }
                    break;
                }
        }
        // Parti di Performance e Multi: Attack, Decay, Sustain e Release sono scostamenti dall'inviluppo della
        // voce (ADSR). Con fase e ruolo il riquadro ha il grafico come gli inviluppi delle voci; a 0 la forma
        // è quella di riferimento, a metà scala.
        bool relative = false;  // scostamento da un inviluppo della voce: il grafico mostra anche il riferimento
        bool adsr = false;  // livello con segno che però va dal basso (Sustain), non sopra e sotto lo zero
        if (stage.isEmpty() && (kind_ == Kind::Performance || kind_ == Kind::Multi) &&
            (group == QLatin1String("Amp") || group == QLatin1String("Filter"))) {
            if (name == QLatin1String("Attack") || name == QLatin1String("Decay") || name == QLatin1String("Release")) {
                stage = name;
                role = QStringLiteral("Time");
                relative = true;
            } else if (name == QLatin1String("Sustain")) {
                stage = QStringLiteral("Decay");
                role = QStringLiteral("Level");
                adsr = true;
                relative = true;
            }
        }
        // Insertion A e B nello stesso blocco di ES Tools («Insert FX»): due riquadri distinti
        {
            const auto slot2 = pr::effect_slot(p);
            const pr::Param* typeP = slot2 ? slot2->type : (std::string_view(p.table) == "INSFX_TYPES" ? &p : nullptr);
            if (typeP && std::string_view(typeP->table) == "INSFX_TYPES")
                group = typeP->mid == 0x04 ? QStringLiteral("Insertion B") : QStringLiteral("Insertion A");
        }
        int rank = 0;
        if (const auto lp = lfoPlace(page, p)) {
            group = lp->group;
            rank = lp->rank;
            if (!lp->graph.isEmpty()) graphs[group] = lp->graph;
        }
        if (!byGroup.count(group)) order.push_back(group);
        // Sottocategoria: pulsanti con i nomi della categoria scelta (A.PIANO, E.GRAND, OTHER)
        QStringList labels;
        QString widget = widgetFor(control, vtable, vmin, vmax, voffset);
        if (const auto* main = categoryOf(p)) {
            const int m = pr::get(v, *main, inst);
            labels << QStringLiteral("--");
            for (std::uint8_t sb = 1; sb <= 3 && m > 0; ++sb)
                labels << q(s90es::catalog::category_name(std::uint8_t(m), sb)).section(QLatin1Char(':'), 1);
            name = tr("Sub category");
            widget = QStringLiteral("segments");
            text = labels.value(value);
        }
        byGroup[group] << QVariantMap{{"id", QString::fromLatin1(p.id)}, {"name", name}, {"stage", stage}, {"role", role}, {"unipolar", adsr}, {"relative", relative}, {"labels", labels},
                                      {"datalist", QString::fromLatin1(p.datalist)}, {"control", control},
                                      {"table", vtable}, {"min", vmin}, {"max", vmax}, {"offset", voffset},
                                      {"value", value}, {"text", text}, {"bank", bank}, {"number", number},
                                      {"memory", memory}, {"memSize", memSize}, {"programId", programId},
                                      {"widget", widget}, {"rank", rank},
                                      {"status", p.status == pr::Status::Agreed ? QString() : p.status == pr::Status::ToVerify ? QStringLiteral("verify") : QStringLiteral("single")},
                                      {"address", q([&] { auto a = pr::address(p, inst); char b[12]; std::snprintf(b, sizeof b, "%02X %02X %02X", a.hi, a.mid, a.lo); return std::string(b); }())}};
    }
    // Fasi in ordine di tempo, prima i tempi e poi i livelli; i parametri senza fase restano in testa
    static const QStringList stages = {QStringLiteral("Init"), QStringLiteral("Hold"), QStringLiteral("Attack"),
                                       QStringLiteral("Decay 1"), QStringLiteral("Decay 2"), QStringLiteral("Decay"),
                                       QStringLiteral("Sustain"), QStringLiteral("Release")};
    QVariantList l;
    for (const auto& g : order) {
        auto params = byGroup[g];
        std::stable_sort(params.begin(), params.end(), [](const QVariant& a, const QVariant& b) {
            return a.toMap().value("rank").toInt() < b.toMap().value("rank").toInt();
        });
        bool envelope = false;
        for (const auto& v2 : params) envelope = envelope || !v2.toMap().value("stage").toString().isEmpty();
        if (envelope)
            std::stable_sort(params.begin(), params.end(), [](const QVariant& a, const QVariant& b) {
                const auto ma = a.toMap(), mb = b.toMap();
                auto rank = [](const QVariantMap& m) {
                    const QString st = m.value("stage").toString();
                    if (st.isEmpty()) return -1;
                    return int(stages.indexOf(st)) * 2 + (m.value("role").toString() == QLatin1String("Level") ? 1 : 0) + 100;
                };
                return rank(ma) < rank(mb);
            });
        // Coppie «X (low)» e «X (high)»: un solo controllo a due maniglie (tasti, velocity)
        QVariantList merged;
        for (int i = 0; i < params.size(); ++i) {
            const auto a = params[i].toMap();
            const QString an = a.value("name").toString();
            if (an.endsWith(QLatin1String(" (low)")) && i + 1 < params.size()) {
                const auto b = params[i + 1].toMap();
                const QString base = an.left(an.size() - 6);
                if (b.value("name").toString() == base + QLatin1String(" (high)")) {
                    QVariantMap r = a;
                    r["name"] = base;
                    r["widget"] = QStringLiteral("range");
                    r["low"] = a;
                    r["high"] = b;
                    r["text"] = a.value("text").toString() + QStringLiteral(" – ") + b.value("text").toString();
                    merged << r;
                    ++i;
                    continue;
                }
            }
            merged << a;
        }
        l << QVariantMap{{"title", g}, {"params", merged}, {"envelope", envelope}, {"graph", graphs.count(g) ? graphs[g] : QString()}};
    }
    if (kind_ != Kind::Master) groupsCache_[memo] = l;
    return l;
}

// Testi che cambiano con il tipo di patch: frasi intere, perché si traducono meglio
QString PatchEditorController::text(Text t) const {
    switch (t) {
        case Text::Read:
            switch (kind_) {
                case Kind::Drum: return tr("Drum kit read from the instrument: %1");
                case Kind::Performance: return tr("Performance read from the instrument: %1");
                case Kind::Master: return tr("Master read from the instrument: %1");
                case Kind::Multi: return tr("Multi read from the instrument: %1");
                default: return tr("Voice read from the instrument: %1");
            }
        case Text::Choose:
            switch (kind_) {
                case Kind::Drum: return tr("Choose a drum kit in DR USER of the library.");
                case Kind::Performance: return tr("Choose a performance in the PERFORMANCE bank of the library.");
                case Kind::Master: return tr("Choose a master in the MASTER bank of the library.");
                case Kind::Multi: return tr("Choose a multi in the MULTI bank of the library.");
                default: return tr("Choose a voice in USER1 or USER2 of the library.");
            }
        case Text::PutBack:
            switch (kind_) {
                case Kind::Drum: return tr("Drum kit put back into the library");
                case Kind::Performance: return tr("Performance put back into the library");
                case Kind::Master: return tr("Master put back into the library");
                case Kind::Multi: return tr("Multi put back into the library");
                default: return tr("Voice put back into the library");
            }
        case Text::Created:
            switch (kind_) {
                case Kind::Drum: return tr("New drum kit (starting values, to be checked)");
                case Kind::Performance: return tr("New performance (starting values, to be checked)");
                case Kind::Master: return tr("New master (starting values, to be checked)");
                case Kind::Multi: return tr("New multi (starting values, to be checked)");
                default: return tr("New voice (starting values, to be checked)");
            }
    }
    return {};
}

// ---- Punto di modifica condiviso (editor e pannello) ----


QStringList PatchEditorController::customIds() const {
    return QSettings().value(QStringLiteral("editor/custom/") + kindKey()).toStringList();
}

void PatchEditorController::setCustomIds(const QStringList& ids) {
    QSettings().setValue(QStringLiteral("editor/custom/") + kindKey(), ids);
    touched();
}

void PatchEditorController::addCustom(const QStringList& ids) {
    auto l = customIds();
    for (const auto& id : ids) if (!l.contains(id)) l << id;
    setCustomIds(l);
}

void PatchEditorController::removeCustom(const QStringList& ids) {
    auto l = customIds();
    for (const auto& id : ids) l.removeAll(id);
    setCustomIds(l);
}

QVariantList PatchEditorController::goals() const {
    QVariantList l;
    // «La mia scheda» solo quando contiene qualcosa (E. Merlo, 22/12/2026): vuota portava a una pagina
    // senza contenuti, anche negli editor che non hanno viste per obiettivo
    const auto ids = customIds();
    if (!ids.isEmpty()) {
        bool inst = false;
        for (const auto& id : ids) if (const auto* p = pr::find(id.toStdString())) inst = inst || p->per_instance;
        l << QVariantMap{{"key", QStringLiteral("goal:custom")}, {"element", inst}, {"count", ids.size()}};
    }
    for (const auto& g : goalDefs(kind_)) {
        bool inst = false;
        for (const auto& [pg, grp] : g.groups)
            for (const auto& d : def(kind_).pages)
                if (std::string_view(d.key) == pg) inst = inst || d.instance;
        l << QVariantMap{{"key", QString::fromLatin1(g.key)}, {"element", inst}};
    }
    return l;
}

bool PatchEditorController::instancePage() const {
    if (page_ == QLatin1String("goal:custom")) {
        for (const auto& id : customIds()) if (const auto* p = pr::find(id.toStdString()); p && p->per_instance) return true;
        return false;
    }
    if (const auto* g = goalDef(kind_, page_)) {
        for (const auto& [pg, grp] : g->groups)
            for (const auto& d : def(kind_).pages)
                if (std::string_view(d.key) == pg && d.instance) return true;
        return false;
    }
    for (const auto& d : def(kind_).pages)
        if (page_ == QLatin1String(d.key)) return d.instance;
    return false;
}

bool PatchEditorController::tableView() const
{
    return QSettings().value(QStringLiteral("editor/table/") + kindKey(), false).toBool();
}

void PatchEditorController::setTableView(bool on)
{
    if (on == tableView()) return;
    QSettings().setValue(QStringLiteral("editor/table/") + kindKey(), on);
    emit tableViewChanged();
}

void PatchEditorController::setPage(const QString& requested) {
    QString key = requested;
    if (!key.startsWith(QLatin1String("goal:")))
        if (const auto* g = goalWithPage(kind_, key)) key = QLatin1String(g->key);
    if (key == page_) return;
    page_ = key;
    QSettings().setValue(QStringLiteral("editor/page/") + kindKey(), key);
    selected_.clear();
    emit focusChanged();
}

void PatchEditorController::setInstanceIndex(int index) {
    index = std::clamp(index, 0, int(instanceLabels().size()) - 1);
    if (index == instance_) return;
    instance_ = index;
    emit focusChanged();
}

void PatchEditorController::setSelected(const QString& id) {
    if (id == selected_) return;
    selected_ = id;
    emit focusChanged();
}

std::vector<QVariantMap> PatchEditorController::pageParams(const QString& page) const {
    std::vector<QVariantMap> v;
    for (const auto& g : groups(page, instance_)) {
        const auto gm = g.toMap();
        for (const auto& p : gm.value("params").toList()) {
            auto m = p.toMap();
            m["group"] = gm.value("title");
            v.push_back(m);
        }
    }
    return v;
}

void PatchEditorController::selectPageAt(int index) {
    const bool inst = instancePage();
    int n = 0;
    for (const auto& d : def(kind_).pages) {
        if (d.instance != inst) continue;
        if (n++ == index) {
            setPage(QString::fromLatin1(d.key));
            return;
        }
    }
}

void PatchEditorController::selectLevel(int index) {
    const bool wantInst = index >= 0;
    if (wantInst) setInstanceIndex(index);
    if (wantInst == instancePage()) return;
    for (const auto& d : def(kind_).pages)
        if (d.instance == wantInst) {
            setPage(QString::fromLatin1(d.key));
            return;
        }
}

void PatchEditorController::selectGroupAt(int index) {
    const auto gs = groups(page_, instance_);
    if (index < 0 || index >= gs.size()) return;
    const auto params = gs[index].toMap().value("params").toList();
    if (!params.isEmpty()) setSelected(params.first().toMap().value("id").toString());
}

void PatchEditorController::moveSelection(int delta) {
    const auto ps = pageParams(page_);
    if (ps.empty()) return;
    int at = -1;
    for (std::size_t i = 0; i < ps.size(); ++i)
        if (ps[i].value("id").toString() == selected_) at = int(i);
    const int next = at < 0 ? 0 : std::clamp(at + delta, 0, int(ps.size()) - 1);
    setSelected(ps[std::size_t(next)].value("id").toString());
}

void PatchEditorController::applyControl(int channel, int cc, int value) {
    if (!patch_) return;
    // Parametri come sullo strumento: nella voce e nel drum kit quelli comuni (Quick Edit), in performance e multi
    // quelli della parte
    static const std::map<int, std::array<const char*, 4>> ids = {
        // cc: voce, drum kit, parte della performance, parte del multi
        {7, {"400001", "460000", "31xx0D", "37xx0D"}},  {10, {"407035", "467035", "31xx0E", "37xx0E"}},
        {91, {"40000B", "460004", "31xx12", "37xx12"}}, {93, {"40000C", "460005", "31xx13", "37xx13"}},
        {74, {"407047", "467047", "31xx17", "37xx17"}}, {71, {"407048", "467048", "31xx18", "37xx18"}},
        {73, {"407049", "467049", "31xx23", "37xx23"}}, {72, {"40704A", "", "31xx26", "37xx26"}}};  // il drum kit non ha il Release comune
    auto it = ids.find(cc);
    if (it == ids.end()) return;
    const int col = kind_ == Kind::Drum ? 1 : kind_ == Kind::Performance ? 2 : kind_ == Kind::Multi ? 3 : kind_ == Kind::Voice ? 0 : -1;
    if (col < 0) return;
    const auto* p = pr::find(it->second[std::size_t(col)]);
    if (!p) return;
    int index = 0;
    if (kind_ == Kind::Performance) index = instance_;
    if (kind_ == Kind::Multi) {
        index = instance_;
        if (const auto* ch = pr::find("37xx03"))
            for (int k = 0; k < 16; ++k)
                if (pr::get(*patch_, *ch, instanceAt(k)) == channel - 1) {
                    index = k;
                    break;
                }
    }
    setValue(QString::fromLatin1(p->id), index, std::clamp(value, int(p->min), int(p->max)));
}

void PatchEditorController::nudgeRange(int mode) {
    if (!patch_ || selected_.isEmpty()) return;
    for (const auto& m : pageParams(page_)) {
        if (m.value("id").toString() != selected_) continue;
        const QString control = m.value("control").toString();
        if (control == QLatin1String("patch")) return;
        const QString t = m.value("table").toString();
        const bool byItem = control == QLatin1String("list") && !t.isEmpty() && t != QLatin1String("NOTENAME") && t != QLatin1String("PAN");
        // Passi dell'intera escursione: voci della tabella o valori
        const int lo = 0, hi = byItem ? int(tableLabels(t).size()) - 1 : m.value("max").toInt() - m.value("min").toInt();
        int pos = byItem ? tableIndex(t, m.value("value").toInt()) : m.value("value").toInt() - m.value("min").toInt();
        const int quarter = std::max(1, (hi - lo + 1) / 4);
        if (mode == 1) pos += quarter;
        else if (mode == -1) pos -= quarter;
        else if (mode == 2) pos = hi;
        else if (mode == -2) pos = lo;
        pos = std::clamp(pos, lo, hi);
        setValue(selected_, instance_, byItem ? tableValue(t, pos) : m.value("min").toInt() + pos);
        return;
    }
}

void PatchEditorController::nudge(int delta) {
    if (!patch_ || selected_.isEmpty()) return;
    for (const auto& m : pageParams(page_)) {
        if (m.value("id").toString() != selected_) continue;
        const QString control = m.value("control").toString();
        if (control == QLatin1String("patch")) return;  // la voce della parte si sceglie nell'editor
        int value = m.value("value").toInt();
        if (control == QLatin1String("list") && !m.value("table").toString().isEmpty() &&
            m.value("table").toString() != QLatin1String("NOTENAME") && m.value("table").toString() != QLatin1String("PAN")) {
            // Le liste avanzano per voce della tabella, non per valore
            const QString t = m.value("table").toString();
            const int idx = tableIndex(t, value);
            const int count = int(tableLabels(t).size());
            const int ni = std::clamp(idx + delta, 0, count - 1);
            value = tableValue(t, ni);
        } else {
            value = std::clamp(value + delta, m.value("min").toInt(), m.value("max").toInt());
        }
        setValue(selected_, instance_, value);
        return;
    }
}

QVariantMap PatchEditorController::editFocus() const {
    QVariantMap f;
    const bool inst = instancePage();
    QStringList titles;
    QString title;
    for (const auto& d : def(kind_).pages) {
        if (d.instance != inst) continue;
        titles << QString::fromLatin1(d.title);
        if (page_ == QLatin1String(d.key)) title = QString::fromLatin1(d.title);
    }
    f["pages"] = titles;
    f["pageTitle"] = title;
    f["instance"] = inst ? instanceLabels().value(instance_) : QString();
    f["level"] = inst ? (kind_ == Kind::Drum ? QStringLiteral("Key") : kind_ == Kind::Master ? QStringLiteral("Zone")
                         : kind_ == Kind::Voice ? QStringLiteral("Elm") : QStringLiteral("Part"))
                      : QStringLiteral("Common");
    static const char* const tags[] = {"VCE EDIT", "DRUM EDIT", "PFM EDIT", "MST EDIT", "MLT EDIT"};
    f["tag"] = QString::fromLatin1(tags[int(kind_)]);
    QStringList groupTitles;
    for (const auto& g : groups(page_, instance_)) groupTitles << g.toMap().value("title").toString();
    f["groups"] = groupTitles;
    if (patch_ && !selected_.isEmpty())
        for (const auto& m : pageParams(page_))
            if (m.value("id").toString() == selected_) {
                f["param"] = m.value("name");
                f["value"] = m.value("text");
                f["group"] = m.value("group");
            }
    return f;
}

QStringList PatchEditorController::tableLabels(const QString& t) const {
    QStringList l;
    const auto name = t.toStdString();
    if (name == "NOTENAME" || name == "PAN") {
        pr::Param fake{};
        fake.table = name == "PAN" ? "PAN" : "NOTENAME";
        for (int i = 0; i < 128; ++i) l << q(pr::display(fake, i));
        return l;
    }
    // Categorie: sigla dello strumento e nome esteso (bug 16), «Ap — Acoustic piano»
    if (name == "CATEGORIES") {
        for (const auto& v : pr::table(name))
            l << (v.code == 0 ? CategoryNames::longName(0) : QStringLiteral("%1 — %2").arg(QString::fromLatin1(v.label), CategoryNames::longName(v.code)));
        return l;
    }
    for (const auto& v : pr::table(name)) l << QString::fromLatin1(v.label);
    return l;
}

int PatchEditorController::tableIndex(const QString& t, int value) const {
    const auto name = t.toStdString();
    if (name == "NOTENAME" || name == "PAN") return value;
    auto tab = pr::table(name);
    for (std::size_t i = 0; i < tab.size(); ++i)
        if (tab[i].code == value) return int(i);
    return -1;
}

int PatchEditorController::tableValue(const QString& t, int index) const {
    const auto name = t.toStdString();
    if (name == "NOTENAME" || name == "PAN") return index;
    auto tab = pr::table(name);
    return index >= 0 && std::size_t(index) < tab.size() ? tab[std::size_t(index)].code : 0;
}

QString PatchEditorController::display(const QString& id, int value) const {
    const auto* p = pr::find(id.toStdString());
    return p ? q(pr::display(*p, value)) : QString::number(value);
}

void PatchEditorController::touched() {
    emit focusChanged();
    ++revision_;
    emit voiceChanged();
}

void PatchEditorController::sendParam(const pr::Param& p, int instance, int value) {
    if (!live_ || !midi_->online() || comparing_) return;
    (void)value;  // si inviano i byte della patch: per i parametri a bit anche gli altri bit del byte
    midi_->service().parameter_change(pr::address(p, instance), pr::stored(*patch_, p, instance));
    const std::string_view tab(p.table);
    if (p.lo == 0x00 && tab.size() >= 6 && tab.substr(tab.size() - 6) == "_TYPES") refreshEffect(&p, instance);
}

// Cambiato il tipo di un effetto, lo strumento carica i valori predefiniti del nuovo tipo (prova del
// 28/12/2026: Multi Band Comp → Lo-Fi): si rilegge l'edit buffer e si prendono i parametri di quel
// blocco, così l'editor mostra quello che lo strumento usa. Niente voce nell'annulla: annullando il
// cambio di tipo tornano tipo e valori di prima.
void PatchEditorController::refreshEffect(const pr::Param* type, int instance) {
    QTimer::singleShot(600, this, [this, type, instance] {
        if (!patch_ || !midi_->online() || !live_ || comparing_) return;
        const int want = pr::get(*patch_, *type, instance);
        midi_->service().request_edit_buffer(def(kind_).patch, [this, type, instance, want](std::optional<s90es::Patch> p, const s90es::Message&) {
            if (!p || !patch_ || p->kind() != patch_->kind() || pr::get(*patch_, *type, instance) != want ||
                pr::get(*p, *type, instance) != want)
                return;  // nel frattempo è cambiato qualcosa, oppure lo strumento non ha ancora quel tipo
            int changed = 0;
            for (const auto& t : pr::all()) {
                if (t.area != type->area || t.hi != type->hi || t.mid != type->mid || t.per_instance != type->per_instance) continue;
                const auto o = pr::offset(t, instance);
                if (!o || *o + t.size > patch_->data().size() || *o + t.size > p->data().size()) continue;
                const int v = pr::get(*p, t, instance);
                if (v != pr::get(*patch_, t, instance)) {
                    pr::set(*patch_, t, instance, v);
                    ++changed;
                }
            }
            AppLog::event(AppLog::Level::Info, QStringLiteral("editor"), QStringLiteral("effect.refreshed"),
                          {{QStringLiteral("changed"), changed}});
            if (changed) touched();
        }, midi_->now());
    });
}

void PatchEditorController::setPlayValue(const QString& id, int value) {
    if (!patch_) return;
    const auto* p = pr::find(id.toStdString());
    if (!p || p->per_instance) return;
    if (comparing_) compare(false);
    pr::set(*patch_, *p, 0, value);
    if (original_) pr::set(*original_, *p, 0, value);
    if (midi_->online()) midi_->service().parameter_change(pr::address(*p, 0), pr::stored(*patch_, *p, 0));
    ++revision_;
    emit voiceChanged();
}

void PatchEditorController::toggleInstanceSwitch(int index) {
    const auto sw = instanceSwitches();
    if (!patch_ || index < 0 || index >= sw.size()) return;
    const bool on = sw.value(index).toBool();
    if (kind_ == Kind::Performance) {
        const auto* ls = pr::find("31xx1F");
        if (!ls) return;
        const int cur = pr::get(*patch_, *ls, instanceAt(index));
        setValue(QStringLiteral("31xx1F"), index, on ? (cur & ~1) : (cur | 1));
        return;
    }
    if (const char* id = def(kind_).instanceSwitch) setValue(QString::fromLatin1(id), index, on ? 0 : 1);
}

void PatchEditorController::setValue(const QString& id, int index, int value) {
    setSelected(id);  // l'ultimo parametro toccato è quello che segue il pannello
    const int instance = instanceAt(index);
    if (!patch_) return;
    if (comparing_) compare(false);
    const auto* p = pr::find(id.toStdString());
    if (!p) return;
    const int inst = p->per_instance ? instance : 0;
    if (pr::get(*patch_, *p, inst) == value) return;
    // Un trascinamento continuo è un solo passo di annulla.
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (lastId_ != id + QString::number(inst) || now - lastTime_ > 700) {
        undo_.push_back(patch_->data());
        redo_.clear();
    }
    lastId_ = id + QString::number(inst);
    lastTime_ = now;
    const int before = pr::get(*patch_, *p, inst);
    pr::set(*patch_, *p, inst, value);
    sendParam(*p, inst, value);
    if (isSilent(index)) applyMute(index);  // la parte zittita resta muta sullo strumento
    // Istanze modificate insieme (DRM-10): stessa variazione per i numeri, stesso valore per liste e interruttori
    if (p->per_instance && linked_.size() > 1 && linked_.count(index)) {
        const bool numeric = p->control == pr::Control::Value && std::string_view(p->table).empty() && !pr::effect_slot(*p);
        for (int other : linked_) {
            if (other == index) continue;
            const int oi = instanceAt(other);
            if (!pr::offset(*p, oi)) continue;
            const int cur = pr::get(*patch_, *p, oi);
            const int nv = numeric ? std::clamp(cur + (value - before), pr::minimum(*p), pr::maximum(*p)) : value;
            if (nv == cur) continue;
            pr::set(*patch_, *p, oi, nv);
            sendParam(*p, oi, nv);
        }
    }
    if (!live_ || !midi_->online()) confirmed_ = false;
    touched();
}


// ---- Informazioni sul parametro e inserimento numerico (linee guida UI §3, bug 17) ----

namespace {

// Vista di un parametro come la mostra l'editor: per gli effetti nome, intervallo e unità del tipo scelto
struct ParamView {
    const pr::Param* p = nullptr;
    const pr::EffectParam* fx = nullptr;
    int min = 0, max = 0, offset = 0;
    QString name, table;
    QString text(int v) const {
        return fx ? QString::fromStdString(pr::effect_display(*fx, v)) : QString::fromStdString(pr::display(*p, v));
    }
};

ParamView viewOf(const pr::Param& p, const s90es::Patch& v, int inst) {
    ParamView r;
    r.p = &p;
    r.min = pr::minimum(p);
    r.max = pr::maximum(p);
    r.offset = p.display_offset;
    r.name = QString::fromLatin1(p.name);
    r.table = QString::fromLatin1(p.table);
    if (const auto slot = pr::effect_slot(p)) {
        if (const auto* ep = pr::effect_param(pr::get(v, *slot->type, inst), slot->index, slot->insertion)) {
            pr::Param fx = p;
            fx.min = ep->min;
            fx.max = ep->max;
            r.fx = ep;
            r.min = pr::minimum(fx);
            r.max = pr::maximum(fx);
            r.offset = 0;
            r.name = QString::fromUtf8(ep->title);
            r.table = QString::fromLatin1(ep->table);
        }
    }
    return r;
}

// Valore predefinito: quello di ES Tools o, senza, quello neutro usato per i patch nuovi
std::optional<int> neutralDefault(const pr::Param& p) {
    if (p.def != pr::kNoDefault) return p.def;
    const std::string_view n(p.name);
    if (p.display_offset != 0) return -p.display_offset;
    if (std::string_view(p.table) == "PAN") return 64;
    if (n == "Volume") return 100;
    if (n.find("(high)") != std::string_view::npos || n.ends_with("High")) return pr::maximum(p);
    return std::nullopt;
}

struct HelpEntry {
    QStringList ids;  // indirizzi esatti ("41xx03"): hanno la precedenza sulle voci per nome (bug 17)
    QRegularExpression name, section;
    QString en, it;
};

const std::vector<HelpEntry>& helpEntries() {
    static const std::vector<HelpEntry> entries = [] {
        std::vector<HelpEntry> l;
        QFile f(QStringLiteral(":/qt/qml/S90ES/resources/param_help.json"));
        if (!f.open(QIODevice::ReadOnly)) return l;
        for (const auto& v : QJsonDocument::fromJson(f.readAll()).array()) {
            const auto o = v.toObject();
            HelpEntry e;
            for (const auto& i : o.value(QStringLiteral("ids")).toArray()) e.ids << i.toString();
            if (!e.ids.isEmpty()) {
                e.en = o.value(QStringLiteral("en")).toString();
                e.it = o.value(QStringLiteral("it")).toString();
                l.push_back(std::move(e));
                continue;
            }
            e.name = QRegularExpression(o.value(QStringLiteral("name")).toString(), QRegularExpression::CaseInsensitiveOption);
            const auto sec = o.value(QStringLiteral("section")).toString();
            if (!sec.isEmpty()) e.section = QRegularExpression(sec, QRegularExpression::CaseInsensitiveOption);
            e.en = o.value(QStringLiteral("en")).toString();
            e.it = o.value(QStringLiteral("it")).toString();
            l.push_back(std::move(e));
        }
        return l;
    }();
    return entries;
}

QString helpFor(const QString& id, const QString& name, const QString& section, const QString& lang) {
    if (!id.isEmpty())
        for (const auto& e : helpEntries())
            if (e.ids.contains(id)) return lang == QLatin1String("it") ? e.it : e.en;
    for (const auto& e : helpEntries()) {
        if (!e.ids.isEmpty() || !e.name.match(name).hasMatch()) continue;
        if (!e.section.pattern().isEmpty() && !e.section.match(section).hasMatch()) continue;
        return lang == QLatin1String("it") ? e.it : e.en;
    }
    return {};
}

}  // namespace

// Mixer delle parti (revisione 3/12, bug 5; linee guida §5.12, §6.3): per ogni parte normale
// voce, volume, pan, mandate e canale, con gli identificativi per modificarli
QVariantList PatchEditorController::partSummary() const {
    QVariantList l;
    if (!patch_ || (kind_ != Kind::Performance && kind_ != Kind::Multi)) return l;
    const QString pre = kind_ == Kind::Multi ? QStringLiteral("37xx") : QStringLiteral("31xx");
    auto P = [&](const char* lo) { return pr::find((pre + QLatin1String(lo)).toStdString()); };
    const auto* bankMsb = P("00");
    const auto* bankLsb = P("01");
    const auto* prog = P("02");
    const auto* chan = kind_ == Kind::Multi ? P("03") : nullptr;
    const auto* vol = P("0D");
    const auto* pan = P("0E");
    const auto* rev = P("12");
    const auto* cho = P("13");
    if (!bankMsb || !bankLsb || !prog || !vol || !pan || !rev || !cho) return l;
    const auto labels = instanceLabels();
    const auto inst = pr::instances(def(kind_).instance);
    for (int k = 0; k < int(inst.size()) && k < labels.size(); ++k) {
        if (inst[std::size_t(k)] >= 0x60) continue;  // parti PLG: banchi delle schede, fuori dal mixer
        const int i = inst[std::size_t(k)];
        const int b = midi_->presets()->bankFor(pr::get(*patch_, *bankMsb, i), pr::get(*patch_, *bankLsb, i));
        const int n = pr::get(*patch_, *prog, i);
        const int v = pr::get(*patch_, *vol, i), pn = pr::get(*patch_, *pan, i);
        QString voiceName = b >= 0 ? midi_->presets()->name(b, n) : QStringLiteral("%1/%2 · %3").arg(pr::get(*patch_, *bankMsb, i)).arg(pr::get(*patch_, *bankLsb, i)).arg(n + 1);
        // Banchi utente senza nome noto dallo strumento: il nome della libreria aperta
        if (b >= 0 && lib_ && voiceName == QStringLiteral("%1 %2").arg(midi_->presets()->banks().value(b)).arg(n + 1, 3, 10, QLatin1Char('0'))) {
            for (const auto& bk : lb::banks())
                if (bk.msb && bk.msb == pr::get(*patch_, *bankMsb, i) && bk.lsb == pr::get(*patch_, *bankLsb, i)) {
                    const QString ln = lib_->slotName(bk.code, n);
                    if (!ln.isEmpty()) voiceName = ln;
                }
        }
        l << QVariantMap{{"index", k}, {"label", labels.value(k)},
                         {"voice", voiceName},
                         {"bank", b >= 0 ? midi_->presets()->banks().value(b) : QString()}, {"number", n},
                         {"bankIndex", b}, {"voiceId", QString::fromLatin1(bankMsb->id)},
                         {"volume", v}, {"pan", pn}, {"panText", q(pr::display(*pan, pn))},
                         {"reverb", pr::get(*patch_, *rev, i)}, {"chorus", pr::get(*patch_, *cho, i)},
                         {"channel", chan ? q(pr::display(*chan, pr::get(*patch_, *chan, i))) : QString()},
                         {"volId", QString::fromLatin1(vol->id)}, {"panId", QString::fromLatin1(pan->id)},
                         {"revId", QString::fromLatin1(rev->id)}, {"choId", QString::fromLatin1(cho->id)},
                         {"panMin", pr::minimum(*pan)}, {"panMax", pr::maximum(*pan)}};
    }
    return l;
}

QString PatchEditorController::parameterHelp(const QString& id, const QString& name, const QString& section, const QString& lang) {
    return helpFor(id, name, section, lang);
}

QString PatchEditorController::effectParamTitle(const QString& block, int n) const {
    if (!patch_) return {};
    const char* table = block == QLatin1String("Reverb") ? "REVERB_TYPES" : block == QLatin1String("Chorus") ? "CHORUS_TYPES"
                      : block == QLatin1String("MEFF") ? "MASTER_FX_TYPES" : "INSFX_TYPES";
    const auto& ed = def(kind_);
    for (const auto& p : pr::all()) {
        if (p.area != ed.common || std::string_view(p.table) != table) continue;
        if (std::string_view(table) == "INSFX_TYPES" && QString::fromLatin1(p.name) != block) continue;
        if (!pr::offset(p, 0)) continue;
        const auto* ep = pr::effect_param(pr::get(*patch_, p, 0), n, std::string_view(table) == "INSFX_TYPES");
        return ep ? QString::fromUtf8(ep->title) : QString();
    }
    return QStringLiteral("-");   // il blocco non è in questo editor (Master Effect in una voce…)
}

QVariantMap PatchEditorController::paramInfo(const QString& id, int index, const QString& lang) const {
    if (!patch_) return {};
    const auto* p = pr::find(id.toStdString());
    if (!p) return {};
    const int inst = p->per_instance ? instanceAt(index) : 0;
    const auto view = viewOf(*p, *patch_, inst);
    const int value = pr::get(*patch_, *p, inst);
    // Parameter Change del valore attuale, come lo invia l'editor (EDC-21): da copiare negli appunti
    QString sysex;
    {
        const auto stored = pr::stored(*patch_, *p, inst);
        const auto msg = s90es::midi::make_parameter_change(std::uint8_t(std::max(0, midi_->deviceNumber() - 1)), pr::address(*p, inst),
                                                              s90es::ByteView(stored.data(), stored.size()));
        for (auto b : msg) sysex += QStringLiteral("%1 ").arg(int(b), 2, 16, QLatin1Char('0')).toUpper();
        sysex = sysex.trimmed();
    }
    QVariantMap m{{"id", id}, {"sysex", sysex}, {"name", view.name}, {"datalist", QString::fromLatin1(p->datalist)},
                  {"section", QString::fromLatin1(p->section).replace(QLatin1Char(':'), QStringLiteral(" › "))},
                  {"address", q([&] { auto a = pr::address(*p, inst); char b[12]; std::snprintf(b, sizeof b, "%02X %02X %02X", a.hi, a.mid, a.lo); return std::string(b); }())},
                  {"value", value}, {"text", view.text(value)}, {"offset", view.offset},
                  {"minText", view.text(view.min)}, {"maxText", view.text(view.max)}, {"min", view.min}, {"max", view.max},
                  {"status", p->status == pr::Status::Agreed ? QString() : p->status == pr::Status::ToVerify ? QStringLiteral("verify") : QStringLiteral("single")},
                  {"table", view.table},
                  {"description", helpFor(view.fx ? QString() : QString::fromLatin1(p->id), view.name, QString::fromLatin1(view.fx ? "Effects" : p->section), lang)}};
    if (!view.fx)
        if (auto d = neutralDefault(*p); d && *d >= view.min && *d <= view.max) {
            m.insert(QStringLiteral("defaultRaw"), *d);
            m.insert(QStringLiteral("defaultText"), view.text(*d));
        }
    if (original_) {
        const int o = pr::get(*original_, *p, inst);
        m.insert(QStringLiteral("originalRaw"), o);
        m.insert(QStringLiteral("originalText"), view.text(o));
    }
    // Centro di un valore con segno o del pan
    const int center = view.table == QLatin1String("PAN") ? 64 : -view.offset;
    if ((view.offset < 0 || view.table == QLatin1String("PAN")) && center >= view.min && center <= view.max && view.min < center && center < view.max)
        m.insert(QStringLiteral("centerRaw"), center);
    return m;
}

void PatchEditorController::copyParamSysex(const QString& id, int index) {
    const QString pid = id.isEmpty() ? selected_ : id;
    const QString sx = paramInfo(pid, index, {}).value(QStringLiteral("sysex")).toString();
    if (sx.isEmpty()) { emit message(tr("Choose a parameter first.")); return; }
    if (auto* c = QGuiApplication::clipboard()) c->setText(sx);
    emit message(tr("SysEx copied: %1").arg(sx));
}

bool PatchEditorController::setFromText(const QString& id, int index, const QString& text) {
    if (!patch_) return false;
    const auto* p = pr::find(id.toStdString());
    if (!p) return false;
    const int inst = p->per_instance ? instanceAt(index) : 0;
    const auto view = viewOf(*p, *patch_, inst);
    auto norm = [](QString t) { return t.simplified().remove(QLatin1Char(' ')).toCaseFolded(); };
    const QString want = norm(text);
    if (want.isEmpty()) return false;
    // 1) Uguale al testo mostrato (note, Hz, ms, etichette delle tabelle)
    for (int v = view.min; v <= view.max; ++v)
        if (norm(view.text(v)) == want) {
            setValue(id, index, v);
            return true;
        }
    // 2) Un numero: è il valore mostrato (con il segno), il valore grezzo è numero - offset
    bool ok = false;
    const int n = QString(text).remove(QLatin1Char('+')).trimmed().toInt(&ok);
    if (ok && view.table.isEmpty()) {
        const int raw = n - view.offset;
        if (raw < view.min || raw > view.max) return false;
        setValue(id, index, raw);
        return true;
    }
    // 3) Il valore mostrato più vicino che comincia come il testo (per esempio «C3» o «1/8»)
    for (int v = view.min; v <= view.max; ++v)
        if (norm(view.text(v)).startsWith(want)) {
            setValue(id, index, v);
            return true;
        }
    return false;
}

void PatchEditorController::setPartVoice(const QString& id, int index, int bank, int number) {
    if (!patch_ || bank < 0) return;
    if (comparing_) compare(false);
    const pr::Param* vp = pr::find(id.toStdString());
    if (!vp || vp->control != pr::Control::Patch) return;
    const int inst = vp->per_instance ? instanceAt(index) : 0;
    auto o = pr::offset(*vp, inst);
    if (!o) return;
    auto* pre = midi_->presets();
    const s90es::Bytes three{std::uint8_t(pre->msb(bank)), std::uint8_t(pre->lsb(bank)),
                             std::uint8_t(std::clamp(number, 0, std::max(0, pre->size(bank) - 1)))};
    auto& d = patch_->data();
    if (std::equal(three.begin(), three.end(), d.begin() + std::ptrdiff_t(*o))) return;
    undo_.push_back(d);
    redo_.clear();
    std::copy(three.begin(), three.end(), d.begin() + std::ptrdiff_t(*o));
    std::vector<int> targets{inst};
    if (vp->per_instance && linked_.size() > 1 && linked_.count(index))
        for (int other : linked_)
            if (other != index) targets.push_back(instanceAt(other));
    for (std::size_t t = 1; t < targets.size(); ++t)
        if (auto oo = pr::offset(*vp, targets[t])) std::copy(three.begin(), three.end(), d.begin() + std::ptrdiff_t(*oo));
    if (live_ && midi_->online()) {
        for (int ti : targets) {
            if (!pr::offset(*vp, ti)) continue;
            // Banco MSB, LSB e numero: tre Parameter Change di un byte, in quest'ordine. Un solo messaggio
            // con tre byte lo strumento lo prende solo per il primo parametro: la parte non cambiava voce
            // (prove dell'8/12/2026, parte 4 di «Samba Man» rimasta Full Grand)
            auto a = pr::address(*vp, ti);
            for (int k = 0; k < 3; ++k)
                midi_->service().parameter_change({a.hi, a.mid, std::uint8_t(a.lo + k)}, s90es::ByteView(&three[std::size_t(k)], 1));
        }
    } else {
        confirmed_ = false;
    }
    touched();
}

void PatchEditorController::setName(const QString& n) {
    if (!patch_ || n == name()) return;
    undo_.push_back(patch_->data());
    redo_.clear();
    patch_->set_name(n.left(10).toStdString());
    // Il nome sta nei primi 10 byte della parte Common: si inviano tutti e 10 i caratteri.
    const auto* np = nameParam(def(kind_));
    if (np && live_ && midi_->online() && !comparing_) {
        s90es::Bytes chars(patch_->data().begin(), patch_->data().begin() + 10);
        midi_->service().parameter_change(pr::address(*np, 0), chars);
    }
    touched();
}

void PatchEditorController::undo() {
    if (undo_.empty() && previous_) {
        // Torna alla patch aperta prima (Nuovo suono, preset, libreria…): con le sue modifiche
        auto pv = std::move(*previous_);
        previous_.reset();
        restoring_ = true;
        load(pv.patch, pv.source, false);
        restoring_ = false;
        original_ = pv.original;
        reference_ = pv.reference;
        libSlot_ = pv.libSlot;
        libBank_ = pv.libBank;
        isNew_ = pv.isNew;
        undo_ = std::move(pv.undo);
        if (live_ && midi_->online()) send();
        emit message(tr("Back to %1.").arg(name()));
        touched();
        return;
    }
    if (undo_.empty() || !patch_) return;
    redo_.push_back(patch_->data());
    patch_->data() = undo_.back();
    undo_.pop_back();
    if (live_ && midi_->online()) send();
    touched();
}

void PatchEditorController::redo() {
    if (redo_.empty() || !patch_) return;
    undo_.push_back(patch_->data());
    patch_->data() = redo_.back();
    redo_.pop_back();
    if (live_ && midi_->online()) send();
    touched();
}

void PatchEditorController::compare(bool on) {
    if (!patch_ || on == comparing_) return;
    comparing_ = on;
    if (midi_->online()) {
        const QString what = on ? tr("original") : tr("edited");
        auto e = midi_->sendEditBuffer(on ? *reference_ : *patch_, QStringLiteral("A/B: ") + what);
        if (!e.isEmpty()) emit message(e);
    }
    touched();
}

QString PatchEditorController::abLoaded() const {
    if (!patch_) return {};
    if (slotA_ && slotA_->data() == patch_->data()) return QStringLiteral("A");
    if (slotB_ && slotB_->data() == patch_->data()) return QStringLiteral("B");
    return {};
}

void PatchEditorController::abSelect(const QString& slot) {
    if (!patch_ || (slot != QLatin1String("A") && slot != QLatin1String("B"))) return;
    if (slot == QLatin1String("B") && !canUseB()) return;
    if (comparing_) compare(false);
    abSlot_ = slot;
    const auto& full = slot == QLatin1String("A") ? slotA_ : slotB_;
    if (full && full->data() != patch_->data()) {
        undo_.push_back(patch_->data());  // tornare a uno slot si può annullare
        redo_.clear();
        patch_ = full;
        if (live_ && midi_->online()) {
            auto e = midi_->sendEditBuffer(*patch_, QStringLiteral("A/B: ") + slot);
            if (!e.isEmpty()) emit message(e);
        } else {
            confirmed_ = false;
        }
        emit message(tr("Values of %1 loaded").arg(slot));
    }
    touched();
}

void PatchEditorController::abSnapshot() {
    if (!patch_) return;
    if (comparing_) compare(false);
    (abSlot_ == QLatin1String("B") ? slotB_ : slotA_) = patch_;
    touched();
    emit message(tr("Snapshot %1 taken").arg(abSlot_));
}

void PatchEditorController::abClear() {
    if (!slotA_ && !slotB_) return;
    slotA_.reset();
    slotB_.reset();
    abSlot_ = QStringLiteral("A");
    touched();
}

void PatchEditorController::reset() {
    if (!patch_ || !original_ || patch_->data() == original_->data()) return;
    if (comparing_) compare(false);
    undo_.push_back(patch_->data());   // si può tornare indietro con Annulla
    redo_.clear();
    patch_ = original_;
    if (live_ && midi_->online()) send();
    else confirmed_ = false;
    touched();
    emit message(tr("Back to the starting values (Undo brings the changes back)"));
}

void PatchEditorController::load(const s90es::Patch& p, const QString& source, bool confirmed) {
    // La patch di prima resta a portata di un Undo (EDC-19), con le sue modifiche
    if (patch_ && !restoring_)
        previous_ = Previous{*patch_, original_ ? *original_ : *patch_, reference_ ? *reference_ : *patch_, source_,
                             libSlot_, libBank_, isNew_, confirmed_, undo_};
    isNew_ = false;
    homeMemory_ = homeNumber_ = -1;
    patch_ = p;
    original_ = p;
    reference_ = p;
    slotA_.reset();
    slotB_.reset();
    abSlot_ = QStringLiteral("A");
    undo_.clear();
    redo_.clear();
    comparing_ = false;
    source_ = source;
    confirmed_ = confirmed;
    linked_.clear();
    muted_.clear();
    soloed_.clear();
    touched();
}

void PatchEditorController::receive() {
    auto e = midi_->service().request_edit_buffer(def(kind_).patch, [this](std::optional<s90es::Patch> p, const s90es::Message& err) {
        if (!p) {
            // L'S90 ES risponde solo per l'edit buffer del modo in cui si trova (prove del 4/12/2026:
            // in MASTER ha risposto solo il master, voce, kit, performance e multi no)
            if (err.key == "midi.timeout" && kind_ == Kind::Drum)
                emit message(tr("%1. The instrument sends the drum kit only while a drum kit is chosen in VOICE mode: choose one and try again.").arg(coreText(err)));
            else if (err.key == "midi.timeout")
                emit message(tr("%1. The instrument sends the edit buffer only of the mode it is in: put it in %2 mode and try again.")
                                 .arg(coreText(err), QString::fromLatin1(def(kind_).mode)));
            else
                emit message(coreText(err));
            return;
        }
        takeFromInstrument(*p);
    }, midi_->now());
    if (!e.empty()) emit message(coreText(e));
}

void PatchEditorController::takeFromInstrument(const s90es::Patch& read) {
    const auto* p = &read;
    libSlot_ = -1;
    // Parti zittite dall'app (Mute e Solo del mixer): sullo strumento hanno il volume a 0, ma è solo
    // un ascolto. Rileggendo la stessa patch quello 0 non diventa il volume vero: si tiene quello di
    // prima e le parti restano mute (prove dell'8/12/2026, «Samba Man»)
    const auto prevMuted = muted_;
    const auto prevSolo = soloed_;
    std::set<int> prevSilent;
    for (int index : partIndexes()) if (isSilent(index)) prevSilent.insert(index);
    const auto prevPatch = patch_;
    load(*p, midi_->simulated() ? tr("Simulator edit buffer") : tr("Instrument edit buffer"), true);
    if (!prevSilent.empty() && prevPatch && prevPatch->kind() == patch_->kind() && prevPatch->name() == patch_->name()) {
        if (const auto* vol = pr::find(kind_ == Kind::Performance ? "31xx0D" : "37xx0D")) {
            for (int index : prevSilent) {
                const int i = instanceAt(index);
                if (!pr::offset(*vol, i) || pr::get(*patch_, *vol, i) != 0) continue;
                const int real = pr::get(*prevPatch, *vol, i);
                for (auto* q : {&*patch_, &*original_, &*reference_}) pr::set(*q, *vol, i, real);
            }
            muted_ = prevMuted;
            soloed_ = prevSolo;
            touched();
        }
    }
    // Dati non plausibili (molti valori fuori intervallo): edit buffer non inizializzato o strumento in un altro modo
    std::vector<std::string> ex;
    const int bad = s90es::params::count_out_of_range(*p, &ex, 3);
    AppLog::event(bad > 3 ? AppLog::Level::Warning : AppLog::Level::Info, QStringLiteral("editor"), QStringLiteral("edit_buffer.read"),
                  {{QStringLiteral("patch_name"), name()}, {QStringLiteral("out_of_range"), bad},
                   {QStringLiteral("simulated"), midi_->simulated()}, {QStringLiteral("examples"), QString::fromStdString(ex.empty() ? std::string() : ex.front())}});
    if (bad > 3)
        emit message(tr("Read “%1”, but %n value(s) are outside their range: the edit buffer does not look like a real voice. Is the instrument in the right mode (VOICE for voices and kits)?", "", bad).arg(name()));
    else
        emit message(text(Text::Read).arg(name()));
}

void PatchEditorController::send() {
    if (!patch_) return;
    auto e = midi_->sendEditBuffer(*patch_, name());
    if (!e.isEmpty()) emit message(e);
    for (int i : partIndexes()) if (isSilent(i)) applyMute(i);
}

void PatchEditorController::store(int bank, int number, bool force) {
    const auto bs = banks();
    if (!patch_ || bank < 0 || std::size_t(bank) >= bs.size() || number < 0 || number >= bs[std::size_t(bank)]->size) return;
    const auto* b = bs[std::size_t(bank)];
    const QString where = QStringLiteral("%1:%2").arg(QString::fromLatin1(b->name)).arg(number + 1, 3, 10, QLatin1Char('0'));
    auto e = midi_->storePatch(*patch_, b->memory, std::uint8_t(number), force,
                               QStringLiteral("STORE ") + name() + QStringLiteral(" → ") + where);
    if (!e.isEmpty()) emit message(e);
    else { homeMemory_ = b->memory; homeNumber_ = number; }
}

QVariantList PatchEditorController::storeHome() const {
    const auto bs = banks();
    const auto at = [&](auto match, int number) -> QVariantList {
        for (int i = 0; i < int(bs.size()); ++i)
            if (match(*bs[std::size_t(i)]) && number >= 0 && number < bs[std::size_t(i)]->size) return {i, number};
        return {};
    };
    if (homeMemory_ >= 0) return at([&](const lb::BankInfo& b) { return b.memory == homeMemory_; }, homeNumber_);
    if (libSlot_ >= 0) return at([&](const lb::BankInfo& b) { return b.code == libBank_; }, libSlot_);
    return {};
}

bool PatchEditorController::libraryHasMine(int index) const {
    auto p = lib_->slotPatch(index);
    return p && p->kind() == def(kind_).patch;
}

bool PatchEditorController::catalogHasMine(int row) const {
    auto p = cat_->patchAt(row);
    return p && p->kind() == def(kind_).patch;
}

void PatchEditorController::editLibrarySlot(int index) {
    auto p = lib_->slotPatch(index);
    if (!p || p->kind() != def(kind_).patch) {
        emit message(text(Text::Choose));
        return;
    }
    libSlot_ = index;
    libBank_ = lib_->bank();
    load(*p, tr("Library %1").arg(lib_->slotLabel(index)), false);
    if (live_ && midi_->online()) send();
    emit opened();
}

void PatchEditorController::editCatalogSound(int row) {
    auto p = cat_->patchAt(row);
    if (!p || p->kind() != def(kind_).patch) return;
    libSlot_ = -1;
    load(*p, tr("Sound catalogue"), false);
    if (live_ && midi_->online()) send();
    emit opened();
}

void PatchEditorController::openFile(const QUrl& file) {
    if (!file.isLocalFile()) return;
    const QString name = QFileInfo(file.toLocalFile()).fileName();
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly)) {
        emit message(tr("Cannot read %1.").arg(name));
        return;
    }
    const QByteArray raw = f.readAll();
    const s90es::ByteView bytes(reinterpret_cast<const std::uint8_t*>(raw.constData()), std::size_t(raw.size()));
    const auto found = s90es::read_sysex_patches(bytes);
    std::vector<const s90es::Patch*> mine;
    for (const auto& sp : found.patches)
        if (sp.patch.kind() == def(kind_).patch) mine.push_back(&sp.patch);
    AppLog::event(AppLog::Level::Info, QStringLiteral("editor"), QStringLiteral("editor.file_opened"),
                  {{QStringLiteral("file_path"), file.toLocalFile()}, {QStringLiteral("patch_count"), qint64(found.patches.size())},
                   {QStringLiteral("matching_count"), qint64(mine.size())}, {QStringLiteral("incomplete_count"), found.incomplete}});
    if (mine.empty()) {
        emit message(found.patches.empty() ? tr("%1 contains no sounds of the S90 ES.").arg(name)
                                           : tr("%1 contains no sound of this type: open it in the Librarian to see what it holds.").arg(name));
        return;
    }
    libSlot_ = -1;
    isNew_ = false;
    load(*mine.front(), tr("File %1").arg(name), false);
    if (live_ && midi_->online()) send();
    emit opened();
    if (mine.size() > 1)
        emit message(tr("%1 holds %2 sounds of this type: this is the first. Open the file in the Librarian to see them all.")
                         .arg(name).arg(mine.size()));
}

QString PatchEditorController::fileBaseName() const {
    if (!patch_) return {};
    QString n = QString::fromStdString(patch_->name()).trimmed();
    n.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    return n.isEmpty() ? QStringLiteral("sound") : n;
}

bool PatchEditorController::saveToFile(const QUrl& file) {
    if (!patch_ || !file.isLocalFile()) return false;
    QString path = file.toLocalFile();
    if (QFileInfo(path).suffix().isEmpty()) path += QStringLiteral(".syx");
    const auto data = s90es::sysex_file_for(*patch_, 0);
    QSaveFile out(path);
    const bool ok = out.open(QIODevice::WriteOnly) &&
                    out.write(reinterpret_cast<const char*>(data.data()), qint64(data.size())) == qint64(data.size()) && out.commit();
    AppLog::event(ok ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("editor"), QStringLiteral("editor.file_saved"),
                  {{QStringLiteral("file_path"), path}, {QStringLiteral("byte_count"), qint64(data.size())}, {QStringLiteral("ok"), ok}});
    emit message(ok ? tr("Saved %1 (SysEx of the edit buffer: it can be sent to the instrument or opened again).").arg(QFileInfo(path).fileName())
                    : tr("Cannot save %1.").arg(QFileInfo(path).fileName()));
    return ok;
}

void PatchEditorController::backToLibrary() {
    if (!patch_ || libSlot_ < 0) return;
    lib_->putPatch(libBank_, libSlot_, *patch_);
    original_ = patch_;
    reference_ = patch_;
    touched();
    emit message(text(Text::PutBack));
}

void PatchEditorController::saveToLibrary(int code, int index) {
    if (!patch_ || !lib_) return;
    lib_->putPatch(code, index, *patch_);
    isNew_ = false;
    libBank_ = code;
    libSlot_ = index;
    original_ = patch_;
    reference_ = patch_;
    source_ = tr("Library · position %1").arg(index + 1);
    touched();
    emit message(text(Text::PutBack));
}

void PatchEditorController::closePatch() {
    if (!patch_) return;
    if (comparing_) compare(false);
    patch_.reset();
    original_.reset();
    reference_.reset();
    slotA_.reset();
    slotB_.reset();
    undo_.clear();
    previous_.reset();
    redo_.clear();
    libSlot_ = -1;
    source_.clear();
    confirmed_ = false;
    isNew_ = false;
    touched();
}

namespace {
const std::set<std::string_view> kControllerBits = {
    "Control Change", "Aftertouch", "Pitch Bend", "Expression", "Sustain", "Modulation Wheel", "Footswitch",
    "Foot Controller 1", "Foot Controller 2", "Breath Controller", "Assign 1", "Assign 2", "Ribbon",
    "Volume/Expression", "Pan", "Control Slider"};
}  // namespace

s90es::Patch PatchEditorController::initialPatch(Kind kind) {
    // Patch iniziale: valori predefiniti di ES Tools; per la voce solo l'Element 1 acceso, per il kit tutti i tasti.
    const auto& ed = def(kind);
    s90es::Patch p(ed.patch, s90es::Bytes(s90es::data_size(ed.patch)));
    for (const auto& prm : pr::all()) {
        if (prm.area != ed.common && prm.area != ed.instance) continue;
        int v = prm.def;
        if (v == pr::kNoDefault) {
            // Senza valore di ES Tools si usa un valore neutro: offset a 0, pan al centro, volume 100,
            // limite alto di un intervallo al massimo (altrimenti la parte non suonerebbe).
            const std::string_view n(prm.name);
            if (prm.display_offset != 0) v = -prm.display_offset;
            else if (std::string_view(prm.table) == "PAN") v = 64;
            else if (n == "Volume") v = 100;   // altrimenti parti e zone nuove sarebbero mute
            else if (n.find("(high)") != std::string_view::npos || n.ends_with("High")) v = pr::maximum(prm);
            // Ricezione e trasmissione dei controller (bit di 31/37 pp 1F-21, 32 nn 0C-0D): accese, come
            // nelle patch lette dallo strumento (prove del 4/12/2026), altrimenti la parte ignora rotelle e pedali
            else if (prm.mask && kControllerBits.count(n) && !(prm.area == pr::Area::MasterZone && prm.lo == 0x05)) v = 1;
            else continue;
        }
        for (int i : pr::instances(prm.area)) pr::set(p, prm, i, v);
    }
    if (ed.instanceSwitch)
        if (const auto* sw = pr::find(ed.instanceSwitch)) {
            for (int i : pr::instances(ed.instance)) pr::set(p, *sw, i, kind == Kind::Drum ? 1 : 0);
            pr::set(p, *sw, 0, 1);
        }
    // Multi nuovo: parte n sul canale n (come lo strumento), altrimenti le 16 parti suonerebbero tutte sul canale 1
    if (kind == Kind::Multi)
        if (const auto* ch = pr::find("37xx03"))
            for (int i : pr::instances(ed.instance))
                if (i < 16) pr::set(p, *ch, i, i);
    static const char* const initNames[] = {"Init Voice", "Init Kit", "Init Perf", "Init Mastr", "Init Multi"};
    p.set_name(initNames[int(kind)]);
    return p;
}

void PatchEditorController::newVoice() {
    auto p = initialPatch(kind_);
    libSlot_ = -1;
    load(p, text(Text::Created), false);
    isNew_ = true;  // finché non si memorizza o si salva nella libreria
    touched();
}

// ---- Appunti degli editor: istanze e gruppi (EDC-20) ----

std::vector<std::pair<std::size_t, std::size_t>> PatchEditorController::instanceRanges(int index) const {
    std::vector<std::pair<std::size_t, std::size_t>> v;
    const auto& ed = def(kind_);
    std::set<std::uint8_t> his;
    for (const auto* p : pr::by_area(ed.instance)) his.insert(p->hi);
    if (his.empty() || index < 0 || index >= instanceLabels().size()) return v;
    const int inst = instanceAt(index);
    std::size_t off = 0;
    for (const auto& b : s90es::layout(ed.patch)) {
        if (his.count(b.addr.hi) && b.addr.mid == inst) v.push_back({off, std::size_t(b.size)});
        off += b.size;
    }
    return v;
}

s90es::Bytes PatchEditorController::instanceBytes(int index) const {
    s90es::Bytes out;
    if (!patch_) return out;
    for (const auto& [o, n] : instanceRanges(index))
        out.insert(out.end(), patch_->data().begin() + std::ptrdiff_t(o), patch_->data().begin() + std::ptrdiff_t(o + n));
    return out;
}

bool PatchEditorController::putInstanceBytes(int index, const s90es::Bytes& b) {
    auto r = instanceRanges(index);
    std::size_t total = 0;
    for (const auto& x : r) total += x.second;
    if (!patch_ || r.empty() || total != b.size()) return false;
    std::size_t k = 0;
    for (const auto& [o, n] : r) {
        std::copy(b.begin() + std::ptrdiff_t(k), b.begin() + std::ptrdiff_t(k + n), patch_->data().begin() + std::ptrdiff_t(o));
        k += n;
    }
    return true;
}

QVariantList PatchEditorController::linked() const {
    QVariantList l;
    for (int i : linked_) l << i;
    return l;
}

void PatchEditorController::toggleLinked(int index) {
    if (index < 0 || index >= instanceLabels().size()) return;
    if (linked_.empty()) linked_.insert(instance_);
    if (linked_.count(index) && index != instance_) linked_.erase(index);
    else linked_.insert(index);
    if (linked_.size() < 2) linked_.clear();
    emit focusChanged();
}

void PatchEditorController::linkRange(int from, int to) {
    linked_.clear();
    for (int i = std::min(from, to); i <= std::max(from, to); ++i)
        if (i >= 0 && i < instanceLabels().size()) linked_.insert(i);
    if (linked_.size() < 2) linked_.clear();
    emit focusChanged();
}

void PatchEditorController::clearLinked() {
    if (linked_.empty()) return;
    linked_.clear();
    emit focusChanged();
}

void PatchEditorController::afterBulkEdit() {
    if (live_ && midi_->online() && !comparing_) send();
    else confirmed_ = false;
    touched();
}

void PatchEditorController::copyInstances(const QVariantList& indices) {
    if (!patch_) return;
    std::vector<int> v;
    for (const auto& x : indices) v.push_back(x.toInt());
    if (v.empty()) v.push_back(instance_);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end()), v.end());
    instClip_.clear();
    const auto labels = instanceLabels();
    for (int i : v) {
        auto bytes = instanceBytes(i);
        if (!bytes.empty()) instClip_.push_back(std::move(bytes));
    }
    const QString what = kind_ == Kind::Drum ? tr("Key") : kind_ == Kind::Voice ? tr("Element") : kind_ == Kind::Master ? tr("Zone") : tr("Part");
    instClipLabel_ = instClip_.empty() ? QString()
                   : v.size() == 1 ? QStringLiteral("%1 %2").arg(what, labels.value(v.front()))
                                   : QStringLiteral("%1 %2–%3").arg(what, labels.value(v.front()), labels.value(v.back()));
    emit clipChanged();
    emit message(tr("Copied: %1").arg(instClipLabel_));
}

bool PatchEditorController::canPasteInstances(int index) const {
    if (!patch_ || instClip_.empty()) return false;
    return instanceBytes(index).size() == instClip_.front().size();
}

int PatchEditorController::pasteInstances(int index) {
    if (!canPasteInstances(index)) return 0;
    if (comparing_) compare(false);
    auto before = patch_->data();
    int done = 0;
    for (std::size_t k = 0; k < instClip_.size(); ++k) {
        if (!putInstanceBytes(index + int(k), instClip_[k])) break;
        ++done;
    }
    if (patch_->data() == before) return done;
    undo_.push_back(std::move(before));
    redo_.clear();
    lastId_.clear();
    afterBulkEdit();
    if (done < int(instClip_.size())) emit message(tr("Pasted %1 of %2: the others would go past the last one.").arg(done).arg(instClip_.size()));
    return done;
}

void PatchEditorController::swapInstances(int a, int b) {
    if (!patch_ || a == b) return;
    auto ba = instanceBytes(a), bb = instanceBytes(b);
    if (ba.empty() || ba.size() != bb.size()) return;
    if (comparing_) compare(false);
    undo_.push_back(patch_->data());
    redo_.clear();
    lastId_.clear();
    putInstanceBytes(a, bb);
    putInstanceBytes(b, ba);
    afterBulkEdit();
    const auto labels = instanceLabels();
    emit message(tr("Swapped %1 and %2").arg(labels.value(a), labels.value(b)));
}

namespace {
// Parametri di un gruppo, con i due estremi dei controlli a intervallo
QVariantList flatParams(const QVariantList& params) {
    QVariantList out;
    for (const auto& x : params) {
        const auto m = x.toMap();
        if (m.value("widget").toString() == QLatin1String("range")) {
            out << m.value("low") << m.value("high");
        } else {
            out << m;
        }
    }
    return out;
}
}  // namespace

void PatchEditorController::copyGroup(const QString& page, int index, const QString& title) {
    if (!patch_) return;
    const int inst = instanceAt(index);
    for (const auto& g : groups(page, index)) {
        const auto gm = g.toMap();
        if (gm.value("title").toString() != title) continue;
        GroupClip c;
        c.page = page;
        c.title = title;
        c.envelope = gm.value("envelope").toBool();
        for (const auto& x : flatParams(gm.value("params").toList())) {
            const auto m = x.toMap();
            const auto* p = pr::find(m.value("id").toString().toStdString());
            if (!p) continue;
            const int pi = p->per_instance ? inst : 0;
            auto o = pr::offset(*p, pi);
            if (!o) continue;
            const std::size_t n = m.value("control").toString() == QLatin1String("patch") ? 3 : p->size;
            GroupEntry e{m.value("id").toString(), m.value("stage").toString(), m.value("role").toString(), {}};
            e.raw.assign(patch_->data().begin() + std::ptrdiff_t(*o), patch_->data().begin() + std::ptrdiff_t(*o + n));
            c.entries.push_back(std::move(e));
        }
        const bool inPage = std::any_of(def(kind_).pages.begin(), def(kind_).pages.end(),
                                        [&](const PageDef& pd) { return page == QLatin1String(pd.key) && pd.instance; });
        c.label = inPage ? QStringLiteral("%1 (%2)").arg(title, instanceLabels().value(index)) : title;
        groupClip_ = std::move(c);
        emit clipChanged();
        emit message(tr("Copied: %1").arg(groupClip_.label));
        return;
    }
}

bool PatchEditorController::canPasteGroup(const QString& page, const QString& title) const {
    if (!patch_ || groupClip_.entries.empty()) return false;
    if (groupClip_.title == title) return true;
    // Inviluppi tra tipi diversi (PEG → FEG, VCE-11): stesse fasi
    if (!groupClip_.envelope) return false;
    for (const auto& g : groups(page, instance_)) {
        const auto gm = g.toMap();
        if (gm.value("title").toString() == title) return gm.value("envelope").toBool();
    }
    return false;
}

int PatchEditorController::pasteGroup(const QString& page, const QString& title, const QVariantList& indices) {
    if (!canPasteGroup(page, title)) return 0;
    if (comparing_) compare(false);
    std::vector<int> targets;
    for (const auto& x : indices) targets.push_back(x.toInt());
    if (targets.empty()) targets.push_back(instance_);
    auto before = patch_->data();
    int changed = 0;
    const bool sameGroup = groupClip_.title == title;
    for (int index : targets) {
        const int inst = instanceAt(index);
        auto put = [&](const pr::Param& p, const GroupEntry& src) {
            const int pi = p.per_instance ? inst : 0;
            auto o = pr::offset(p, pi);
            if (!o || *o + src.raw.size() > patch_->data().size()) return;
            std::copy(src.raw.begin(), src.raw.end(), patch_->data().begin() + std::ptrdiff_t(*o));
            ++changed;
        };
        if (sameGroup) {
            // Stesso gruppo: per indirizzo, compresi i parametri che il tipo di effetto di destinazione nasconde
            for (const auto& e : groupClip_.entries)
                if (const auto* p = pr::find(e.id.toStdString())) put(*p, e);
            continue;
        }
        // Inviluppo di un altro tipo: si abbinano fase e ruolo (Attack Time, Decay 1 Level...)
        for (const auto& g : groups(page, index)) {
            const auto gm = g.toMap();
            if (gm.value("title").toString() != title) continue;
            for (const auto& x : flatParams(gm.value("params").toList())) {
                const auto m = x.toMap();
                const auto* p = pr::find(m.value("id").toString().toStdString());
                if (!p) continue;
                for (const auto& e : groupClip_.entries)
                    if (!e.stage.isEmpty() && e.stage == m.value("stage").toString() && e.role == m.value("role").toString()) {
                        // valore dell'altro inviluppo, portato nell'intervallo di questo
                        int v = 0;
                        for (auto b : e.raw) v = (v << 7) | b;
                        const int pi = p->per_instance ? inst : 0;
                        if (pr::offset(*p, pi)) {
                            pr::set(*patch_, *p, pi, std::clamp(v, pr::minimum(*p), pr::maximum(*p)));
                            ++changed;
                        }
                        break;
                    }
            }
        }
    }
    if (patch_->data() == before) return 0;
    undo_.push_back(std::move(before));
    redo_.clear();
    lastId_.clear();
    afterBulkEdit();
    return changed;
}

// ---- Intervalli sulla tastiera (VCE-21, MST-12) ----

QVariantList PatchEditorController::rangeSummary() const {
    QVariantList l;
    if (!patch_ || kind_ == Kind::Drum) return l;
    const auto& v = comparing_ ? *reference_ : *patch_;
    const char *lo = nullptr, *hi = nullptr, *vlo = nullptr, *vhi = nullptr;
    switch (kind_) {
        case Kind::Voice: lo = "41xx0C"; hi = "41xx0D"; vlo = "41xx0E"; vhi = "41xx0F"; break;
        case Kind::Performance: lo = "31xx07"; hi = "31xx08"; vlo = "31xx05"; vhi = "31xx06"; break;
        case Kind::Multi: lo = "37xx07"; hi = "37xx08"; vlo = "37xx05"; vhi = "37xx06"; break;
        case Kind::Master: lo = "32xx03"; hi = "32xx04"; break;
        default: return l;
    }
    const auto *pl = pr::find(lo), *ph = pr::find(hi);
    const auto *pvl = vlo ? pr::find(vlo) : nullptr, *pvh = vhi ? pr::find(vhi) : nullptr;
    if (!pl || !ph) return l;
    const auto labels = instanceLabels();
    const auto sw = instanceSwitches();
    const auto parts = partSummary();
    const auto* wave = kind_ == Kind::Voice ? pr::find("41xx03") : nullptr;
    const auto* chan = kind_ == Kind::Master ? pr::find("32xx00") : kind_ == Kind::Multi ? pr::find("37xx03") : nullptr;
    const auto* oct = kind_ == Kind::Master ? pr::find("32xx01") : nullptr;
    const auto* layer = kind_ == Kind::Performance ? pr::find("31xx1F") : nullptr;
    const auto inst = pr::instances(def(kind_).instance);
    for (int k = 0; k < int(inst.size()) && k < labels.size(); ++k) {
        const int i = inst[std::size_t(k)];
        if (i >= 0x60) continue;  // parti PLG: fuori dalla tastiera
        if (!pr::offset(*pl, i)) continue;
        QString name, info;
        bool on = sw.isEmpty() || sw.value(k).toBool();
        if (wave) name = q(pr::display(*wave, pr::get(v, *wave, i))).section(QLatin1Char('|'), -1);
        for (const auto& x : parts) {
            const auto m = x.toMap();
            if (m.value("index").toInt() == k) {
                name = m.value("voice").toString();
                if (!m.value("channel").toString().isEmpty()) info = tr("ch %1").arg(m.value("channel").toString());
            }
        }
        if (layer && pr::offset(*layer, i)) on = (pr::get(v, *layer, i) & 1) != 0;
        if (kind_ == Kind::Master) {
            if (const auto* b = pr::find("32xx09")) {
                auto o = pr::offset(*b, i);
                if (o) {
                    const auto& d = v.data();
                    const int bank = midi_->presets()->bankFor(d[*o], d[*o + 1]);
                    name = bank >= 0 ? QStringLiteral("%1 %2 %3").arg(midi_->presets()->banks().value(bank)).arg(d[*o + 2] + 1, 3, 10, QLatin1Char('0')).arg(midi_->presets()->name(bank, d[*o + 2]))
                                     : QStringLiteral("%1/%2 · %3").arg(d[*o]).arg(d[*o + 1]).arg(d[*o + 2] + 1);
                }
            }
            QStringList bits;
            if (chan) bits << tr("ch %1").arg(q(pr::display(*chan, pr::get(v, *chan, i))));
            if (oct) {
                const int o = pr::get(v, *oct, i) + oct->display_offset;
                if (o) bits << tr("octave %1").arg(o > 0 ? QStringLiteral("+%1").arg(o) : QString::number(o));
            }
            info = bits.join(QStringLiteral(" · "));
            // «Enable Zones» spento: il Master richiama solo il programma, le zone non suonano
            if (const auto* zsw = pr::find("330011"); zsw && pr::get(v, *zsw, 0) == 0) on = false;
        }
        QVariantMap m{{"index", k}, {"label", labels.value(k)}, {"name", name.trimmed()}, {"on", on}, {"info", info},
                      {"lo", pr::get(v, *pl, i)}, {"hi", pr::get(v, *ph, i)},
                      {"loId", QString::fromLatin1(pl->id)}, {"hiId", QString::fromLatin1(ph->id)},
                      {"vlo", -1}, {"vhi", -1}};
        if (pvl && pvh && pr::offset(*pvl, i)) {
            m["vlo"] = pr::get(v, *pvl, i);
            m["vhi"] = pr::get(v, *pvh, i);
            m["vloId"] = QString::fromLatin1(pvl->id);
            m["vhiId"] = QString::fromLatin1(pvh->id);
        }
        l << m;
    }
    return l;
}

// ---- Lista dei tasti del Drum Kit (DRM) ----

QVariantList PatchEditorController::keySummary() const {
    QVariantList l;
    if (!patch_ || kind_ != Kind::Drum) return l;
    const auto& v = comparing_ ? *reference_ : *patch_;
    const auto *sw = pr::find("47xx00"), *wave = pr::find("47xx06"), *lvl = pr::find("47xx20"), *pan = pr::find("47xx0B"),
               *crs = pr::find("48xx00"), *fine = pr::find("48xx01"), *alt = pr::find("47xx05"), *rev = pr::find("47xx0E"),
               *cho = pr::find("47xx0F"), *out = pr::find("47xx12");
    if (!sw || !wave || !lvl || !pan || !crs || !fine || !alt || !rev || !cho || !out) return l;
    const auto labels = instanceLabels();
    const auto inst = pr::instances(def(kind_).instance);
    auto shown = [](const pr::Param& p, int raw) { return raw + p.display_offset; };
    for (int k = 0; k < int(inst.size()) && k < labels.size(); ++k) {
        const int i = inst[std::size_t(k)];
        const int a = pr::get(v, *alt, i);
        l << QVariantMap{{"index", k}, {"label", labels.value(k)}, {"on", pr::get(v, *sw, i) != 0},
                         {"wave", q(pr::display(*wave, pr::get(v, *wave, i))).section(QLatin1Char('|'), -1)},
                         {"level", pr::get(v, *lvl, i)}, {"pan", pr::get(v, *pan, i)}, {"panText", q(pr::display(*pan, pr::get(v, *pan, i)))},
                         {"coarse", shown(*crs, pr::get(v, *crs, i))}, {"fine", shown(*fine, pr::get(v, *fine, i))},
                         {"alt", q(pr::display(*alt, a))}, {"rev", pr::get(v, *rev, i)}, {"cho", pr::get(v, *cho, i)},
                         {"out", q(pr::display(*out, pr::get(v, *out, i)))},
                         {"levelId", QString::fromLatin1(lvl->id)}, {"panId", QString::fromLatin1(pan->id)},
                         {"panMin", pr::minimum(*pan)}, {"panMax", pr::maximum(*pan)},
                         {"revId", QString::fromLatin1(rev->id)}, {"choId", QString::fromLatin1(cho->id)}};
    }
    return l;
}

// ---- Performance e Multi: Voice Copier, PF Copy, reset, interruttori, Mute/Solo ----

namespace {
const pr::Param* findHex(std::uint8_t hi, std::uint8_t mid, std::uint8_t lo) {
    char b[8];
    std::snprintf(b, sizeof b, "%02X%02X%02X", hi, mid, lo);
    return pr::find(b);
}
}  // namespace

QVariantList PatchEditorController::copierSources() const {
    QVariantList l;
    if (!lib_) return l;
    for (int code : {0x08, 0x09, 0x28}) {
        const auto* b = lb::bank_info(std::uint8_t(code));
        for (int i = 0; b && i < b->size; ++i) {
            auto p = lib_->patchAt(code, i);
            if (!p) continue;
            l << QVariantMap{{"code", code}, {"index", i}, {"label", q(lb::slot_label({std::uint8_t(code), i}))},
                             {"name", q(p->name()).trimmed()}, {"drum", code == 0x28}};
        }
    }
    return l;
}

QString PatchEditorController::copyVoice(int code, int index, int part, bool withName, bool effects, bool arp) {
    if (!patch_ || !lib_ || (kind_ != Kind::Performance && kind_ != Kind::Multi)) return {};
    auto src = lib_->patchAt(code, index);
    const auto* bank = lb::bank_info(std::uint8_t(code));
    const int inst = instanceAt(part);
    if (!src || !bank || !bank->msb || inst >= 0x60) return tr("Choose a user voice or drum kit of the open library.");
    if (comparing_) compare(false);
    auto before = patch_->data();
    const std::uint8_t shi = src->kind() == s90es::PatchKind::DrumKit ? 0x46 : 0x40;
    const std::uint8_t thi = kind_ == Kind::Performance ? 0x30 : 0x36;
    const std::uint8_t phi = kind_ == Kind::Performance ? 0x31 : 0x37;
    int copied = 0;
    auto copy = [&](const pr::Param* from, const pr::Param* to, int ti) {
        if (!from || !to || from->size != to->size || !pr::offset(*from, 0) || !pr::offset(*to, ti)) return;
        pr::set(*patch_, *to, ti, pr::get(*src, *from, 0));
        ++copied;
    };
    // Voce della parte: banco utente della libreria e numero
    if (const auto* msb = pr::find(phi == 0x31 ? "31xx00" : "37xx00"); msb && pr::offset(*msb, inst)) {
        auto o = *pr::offset(*msb, inst);
        auto& d = patch_->data();
        d[o] = bank->msb;
        d[o + 1] = bank->lsb;
        d[o + 2] = std::uint8_t(index);
    }
    // Nome e categoria (solo Performance: il multi non ha categoria; come in ES Tools, l'opzione vale per la performance)
    if (withName && kind_ == Kind::Performance) {
        for (std::uint8_t lo = 0; lo <= 0x09; ++lo) copy(findHex(shi, 0x70, lo), findHex(thi, 0x00, lo), 0);
        copy(findHex(shi, 0x70, 0x0C), findHex(thi, 0x00, 0x0C), 0);
        copy(findHex(shi, 0x70, 0x0D), findHex(thi, 0x00, 0x0D), 0);
    }
    // Effetti di sistema: Reverb e Chorus della voce diventano quelli della performance o del multi;
    // le mandate della voce vanno nelle mandate della parte
    if (effects) {
        for (std::uint8_t lo = 0; lo <= 0x24; ++lo) {
            copy(findHex(shi, 0x01, lo), findHex(thi, 0x01, lo), 0);
            copy(findHex(shi, 0x02, lo), findHex(thi, 0x02, lo), 0);
        }
        const std::uint8_t rs = shi == 0x46 ? 0x04 : 0x0B, cs = shi == 0x46 ? 0x05 : 0x0C;
        copy(findHex(shi, 0x00, rs), pr::find(kind_ == Kind::Performance ? "31xx12" : "37xx12"), inst);
        copy(findHex(shi, 0x00, cs), pr::find(kind_ == Kind::Performance ? "31xx13" : "37xx13"), inst);
    }
    // Arpeggio: 40 70 14…33 → 30 00 14…33 (stessa posizione nel blocco, Data List)
    if (arp)
        for (std::uint8_t lo = 0x14; lo <= 0x33; ++lo) copy(findHex(shi, 0x70, lo), findHex(thi, 0x00, lo), 0);
    if (patch_->data() == before) return {};
    undo_.push_back(std::move(before));
    redo_.clear();
    lastId_.clear();
    afterBulkEdit();
    const QString msg = tr("“%1” is now in part %2 (%n setting(s) copied).", "", copied).arg(q(src->name()).trimmed(), instanceLabels().value(part));
    emit message(msg);
    return msg;
}

QVariantList PatchEditorController::performanceSources() const {
    QVariantList l;
    if (!lib_) return l;
    for (int i = 0; i < 128; ++i) {
        auto p = lib_->patchAt(0x40, i);
        if (p) l << QVariantMap{{"code", 0x40}, {"index", i}, {"label", q(lb::slot_label({0x40, i}))}, {"name", q(p->name()).trimmed()}};
    }
    return l;
}

QString PatchEditorController::copyPerformance(int index, int firstPart) {
    if (!patch_ || !lib_ || kind_ != Kind::Multi) return {};
    auto src = lib_->patchAt(0x40, index);
    if (!src) return {};
    if (comparing_) compare(false);
    auto before = patch_->data();
    int parts = 0;
    for (int k = 0; k < 4; ++k) {
        const int target = firstPart + k;
        if (target >= 16) break;
        const int ti = instanceAt(target);
        // Stesso parametro nella parte della performance (31 pp lo) e del multi (37 pp lo); il canale del multi resta
        for (const auto* mp : pr::by_area(pr::Area::MultiPart)) {
            // i parametri a bit si copiano con il loro byte intero
            if (mp->lo == 0x03 || mp->mask || (mp->control == pr::Control::Reserved && !pr::has_bits(*mp))) continue;
            const auto* pp = findHex(0x31, 0, mp->lo);
            if (!pp) {
                char b[8];
                std::snprintf(b, sizeof b, "31xx%02X", mp->lo);
                pp = pr::find(b);
            }
            if (!pp || pp->size != mp->size || !pr::offset(*pp, k) || !pr::offset(*mp, ti)) continue;
            int v = pr::get(*src, *pp, k);
            pr::set(*patch_, *mp, ti, v);
        }
        // Parte spenta nella performance (Layer Switch): nel multi resta, ma senza volume
        if (const auto* ls = pr::find("31xx1F"); ls && !(pr::get(*src, *ls, k) & 1))
            if (const auto* vol = pr::find("37xx0D")) pr::set(*patch_, *vol, ti, 0);
        ++parts;
    }
    if (patch_->data() == before) return {};
    undo_.push_back(std::move(before));
    redo_.clear();
    lastId_.clear();
    afterBulkEdit();
    const QString msg = tr("Parts 1–4 of “%1” copied into parts %2–%3.").arg(q(src->name()).trimmed()).arg(firstPart + 1).arg(firstPart + parts);
    emit message(msg);
    return msg;
}

QVariantList PatchEditorController::multiSources() const {
    QVariantList l;
    if (!lib_) return l;
    for (int i = 0; i < 64; ++i) {
        auto p = lib_->patchAt(0x41, i);
        if (p) l << QVariantMap{{"code", 0x41}, {"index", i}, {"label", q(lb::slot_label({0x41, i}))}, {"name", q(p->name()).trimmed()}};
    }
    return l;
}

// Il verso multi → performance di PF Copy (MIX-12): quattro parti consecutive del multi nelle parti 1–4
QString PatchEditorController::copyMultiParts(int index, int firstPart) {
    if (!patch_ || !lib_ || kind_ != Kind::Performance) return {};
    auto src = lib_->patchAt(0x41, index);
    if (!src) return {};
    if (comparing_) compare(false);
    firstPart = std::clamp(firstPart, 0, 12);
    auto before = patch_->data();
    const auto* layer = pr::find("31xx1F");
    for (int k = 0; k < 4; ++k) {
        const int from = firstPart + k;
        const int ti = instanceAt(k);
        // Stesso parametro nella parte del multi (37 pp lo) e della performance (31 pp lo); il canale non c'è
        for (const auto* pp : pr::by_area(pr::Area::PerformancePart)) {
            if (pp == layer || pp->lo == 0x03 || pp->mask || (pp->control == pr::Control::Reserved && !pr::has_bits(*pp))) continue;
            const auto* mp = findHex(0x37, 0, pp->lo);
            if (!mp) {
                char b[8];
                std::snprintf(b, sizeof b, "37xx%02X", pp->lo);
                mp = pr::find(b);
            }
            if (!mp || mp->size != pp->size || !pr::offset(*mp, from) || !pr::offset(*pp, ti)) continue;
            pr::set(*patch_, *pp, ti, pr::get(*src, *mp, from));
        }
        // La parte copiata suona: Layer Switch acceso, gli altri bit restano
        if (layer && pr::offset(*layer, ti)) pr::set(*patch_, *layer, ti, pr::get(*patch_, *layer, ti) | 1);
    }
    if (patch_->data() == before) return {};
    undo_.push_back(std::move(before));
    redo_.clear();
    lastId_.clear();
    afterBulkEdit();
    const QString msg = tr("Parts %1–%2 of “%3” copied into parts 1–4.").arg(firstPart + 1).arg(firstPart + 4).arg(q(src->name()).trimmed());
    emit message(msg);
    return msg;
}

void PatchEditorController::resetMulti(bool gm) {
    if (kind_ != Kind::Multi) return;
    const bool hadPatch = patch_.has_value();
    auto before = hadPatch ? patch_->data() : s90es::Bytes{};
    const auto name = hadPatch ? patch_->name() : std::string();
    const auto keepSource = source_;
    const int keepSlot = libSlot_;
    newVoice();  // valori iniziali
    libSlot_ = keepSlot;
    if (gm) {
        // GM: parte n sul canale n, GM 001 (banco 0/0); la parte 10 sul kit GM (127/0); volume 100, pan al centro,
        // Reverb 40, Chorus 0 (valori GM, da verificare sullo strumento)
        const auto *msb = pr::find("37xx00"), *chan = pr::find("37xx03"), *vol = pr::find("37xx0D"), *pan = pr::find("37xx0E"),
                   *rev = pr::find("37xx12"), *cho = pr::find("37xx13");
        for (int k = 0; k < 16 && msb; ++k) {
            const int i = instanceAt(k);
            auto o = pr::offset(*msb, i);
            if (!o) continue;
            auto& d = patch_->data();
            d[*o] = k == 9 ? 127 : 0;
            d[*o + 1] = 0;
            d[*o + 2] = 0;
            if (chan) pr::set(*patch_, *chan, i, k);
            if (vol) pr::set(*patch_, *vol, i, 100);
            if (pan) pr::set(*patch_, *pan, i, 64);
            if (rev) pr::set(*patch_, *rev, i, 40);
            if (cho) pr::set(*patch_, *cho, i, 0);
        }
        patch_->set_name("GM Multi");
    }
    if (hadPatch) {
        // Si annulla come una modifica, e il patch resta legato alla sua posizione
        if (!name.empty() && !gm) patch_->set_name(name);
        isNew_ = keepSlot < 0;
        source_ = keepSource;
        original_ = s90es::Patch(s90es::PatchKind::Multi, before);
        reference_ = original_;
        undo_.push_back(std::move(before));
    }
    afterBulkEdit();
    emit message(gm ? tr("GM Reset: part n on channel n with GM 001, part 10 on the GM kit.") : tr("Multi reset to the starting values."));
}

void PatchEditorController::setPartOn(int index, bool on) {
    if (!patch_ || kind_ != Kind::Performance) return;
    const auto* ls = pr::find("31xx1F");
    const int i = instanceAt(index);
    if (!ls || !pr::offset(*ls, i)) return;
    const int cur = pr::get(*patch_, *ls, i);
    const int nv = on ? (cur | 1) : (cur & ~1);
    if (nv == cur) return;
    if (comparing_) compare(false);
    undo_.push_back(patch_->data());
    redo_.clear();
    lastId_.clear();
    pr::set(*patch_, *ls, i, nv);
    sendParam(*ls, i, nv);
    if (!live_ || !midi_->online()) confirmed_ = false;
    touched();
}

QVariantList PatchEditorController::muted() const {
    QVariantList l;
    for (int i : muted_) l << i;
    return l;
}

void PatchEditorController::applyMute(int index) {
    if (!patch_ || !live_ || !midi_->online()) return;
    const auto* vol = pr::find(kind_ == Kind::Performance ? "31xx0D" : "37xx0D");
    const int i = instanceAt(index);
    if (!vol || !pr::offset(*vol, i)) return;
    midi_->service().parameter_change(pr::address(*vol, i), pr::encode(*vol, isSilent(index) ? 0 : pr::get(*patch_, *vol, i)));
}

QVariantList PatchEditorController::soloed() const {
    QVariantList l;
    for (int i : soloed_) l << i;
    return l;
}

QVariantList PatchEditorController::silenced() const {
    QVariantList l;
    for (int i : partIndexes()) if (isSilent(i)) l << i;
    return l;
}

std::set<int> PatchEditorController::partIndexes() const {
    std::set<int> all;
    for (const auto& x : partSummary()) all.insert(x.toMap().value("index").toInt());
    return all;
}

void PatchEditorController::applySilence(const std::set<int>& before) {
    for (int i : partIndexes())
        if (bool(before.count(i)) != isSilent(i)) applyMute(i);
    if (!live_ || !midi_->online())
        emit message(tr("Muted only in the app: the instrument hears it when it is connected and Live is on."));
    ++revision_;
    emit voiceChanged();
}

void PatchEditorController::setMute(int index, bool on) {
    if (on == bool(muted_.count(index))) return;
    std::set<int> before;
    for (int i : partIndexes()) if (isSilent(i)) before.insert(i);
    if (on) muted_.insert(index);
    else muted_.erase(index);
    applySilence(before);
}

bool PatchEditorController::isSolo(int index) const { return soloed_.count(index) > 0; }

std::optional<s90es::Patch> PatchEditorController::instrumentState(std::set<int>& silent) const {
    // Come per la rete di sicurezza alla riconnessione: l'editor lavora sull'edit buffer dello strumento
    // e i valori sono confermati dallo strumento (letti, o inviati e poi modificati dal vivo)
    if (!patch_ || !live_ || !confirmed_ || !midi_->online() || libSlot_ >= 0 || comparing_) return std::nullopt;
    for (int i : partIndexes())
        if (isSilent(i)) silent.insert(instanceAt(i));
    return patch_;
}

void PatchEditorController::solo(int index) {
    // Come in un mixer: S su più parti le fa ascoltare insieme, togliendo l'ultima S si sentono tutte
    std::set<int> before;
    for (int i : partIndexes()) if (isSilent(i)) before.insert(i);
    if (soloed_.count(index)) soloed_.erase(index);
    else soloed_.insert(index);
    applySilence(before);
}

void PatchEditorController::allAudible() {
    std::set<int> before;
    for (int i : partIndexes()) if (isSilent(i)) before.insert(i);
    muted_.clear();
    soloed_.clear();
    applySilence(before);
}

void PatchEditorController::pickAndRead(int bank, int number) {
    if (!midi_->online()) return;
    midi_->modeChange(QStringLiteral("VOICE"));
    midi_->selectProgram(bank, number, QStringLiteral("editor"));
    libSlot_ = -1;
    awaitFromInstrument();
}

void PatchEditorController::awaitFromInstrument() {
    // La patch arriva con la rilettura che il controller MIDI fa dopo ogni scelta (currentPatchRead).
    // Se dopo 5 s non è arrivata (lettura fallita o strumento in un altro modo) la si chiede qui, che
    // spiega anche che cosa non va.
    awaitInstrument_ = true;
    const int round = ++awaitRound_;
    QTimer::singleShot(5000, this, [this, round] {
        if (!awaitInstrument_ || round != awaitRound_ || !midi_->online()) return;
        if (midi_->transferBusy()) { QTimer::singleShot(1500, this, [this, round] {
            if (awaitInstrument_ && round == awaitRound_ && midi_->online()) { awaitInstrument_ = false; receive(); } });
            return; }
        awaitInstrument_ = false;
        receive();
    });
}

QString PatchEditorController::openPatch(int bank, int number) {
    const bool program = kind_ == Kind::Voice || kind_ == Kind::Drum;
    auto* pre = midi_->presets();
    int code = -1;  // banco della libreria con la stessa posizione utente
    if (program) {
        if (bank >= 0 && pre->msb(bank) == 63 && (pre->lsb(bank) == 8 || pre->lsb(bank) == 9 || pre->lsb(bank) == 40)) code = pre->lsb(bank);
    } else if (kind_ == Kind::Performance) code = 0x40;
    else if (kind_ == Kind::Multi) code = 0x41;
    else if (kind_ == Kind::Master) code = 0x7F;
    if (midi_->online()) {
        const QString mode = QString::fromLatin1(def(kind_).mode);
        midi_->modeChange(mode);
        QTimer::singleShot(250, this, [this, program, bank, number, mode] {
            if (program) midi_->selectProgram(bank, number, QStringLiteral("editor"));
            else midi_->selectModeProgram(mode, number, QStringLiteral("USER %1").arg(number + 1, 3, 10, QLatin1Char('0')));
        });
        libSlot_ = -1;
        awaitFromInstrument();
        return {};
    }
    if (code >= 0 && lib_) {
        lib_->setBank(code);
        if (lib_->slotPatch(number)) { editLibrarySlot(number); return {}; }
    }
    return program && code < 0 ? tr("A preset opens only with the instrument connected: it is read from the instrument.")
                               : tr("Connect the instrument, or open in the Librarian the library with this position.");
}

QStringList PatchEditorController::memoryLabels() const {
    QStringList out;
    const int code = kind_ == Kind::Performance ? 0x40 : kind_ == Kind::Multi ? 0x41 : kind_ == Kind::Master ? 0x7F : -1;
    const auto* b = code >= 0 ? lb::bank_info(std::uint8_t(code)) : nullptr;
    if (!b) return out;
    for (int i = 0; i < b->size; ++i) {
        const QString n = lib_ ? lib_->instrumentLabel(code, i) : QString();
        out << QStringLiteral("%1 %2").arg(i + 1, 3, 10, QLatin1Char('0')).arg(n.isEmpty() ? QStringLiteral("—") : n);
    }
    return out;
}

void PatchEditorController::openMemory(int number) {
    const QString why = openPatch(-1, number);
    if (!why.isEmpty()) emit message(why);
}

QVariantList PatchEditorController::userVoices() const {
    QVariantList out;
    if (!patch_ || !lib_ || (kind_ != Kind::Performance && kind_ != Kind::Multi)) return out;
    std::set<lb::SlotRef> seen;
    for (const auto& r : lb::part_refs(*patch_)) {
        if (!seen.insert(r.target).second) continue;
        const auto inst = lib_->instrumentPatch(r.target), mine = lib_->libraryPatch(r.target);
        const QString status = !mine ? (inst ? QStringLiteral("missing") : QStringLiteral("unknown-missing"))
                             : !inst ? QStringLiteral("unknown")
                             : inst->data() == mine->data() ? QStringLiteral("same") : QStringLiteral("different");
        const auto& named = inst ? inst : mine;
        out << QVariantMap{{QStringLiteral("label"), QString::fromStdString(lb::slot_label(r.target))},
                           {QStringLiteral("name"), named ? QString::fromStdString(named->name()) : QString()},
                           {QStringLiteral("status"), status}};
    }
    return out;
}

int PatchEditorController::copyUserVoicesToLibrary() {
    if (!patch_ || !lib_) return 0;
    std::vector<std::pair<lb::SlotRef, s90es::Patch>> v;
    std::set<lb::SlotRef> seen;
    for (const auto& r : lb::part_refs(*patch_)) {
        if (!seen.insert(r.target).second) continue;
        const auto inst = lib_->instrumentPatch(r.target), mine = lib_->libraryPatch(r.target);
        if (inst && (!mine || mine->data() != inst->data())) v.push_back({r.target, *inst});
    }
    lib_->putVoices(v);
    if (!v.empty()) emit message(tr("%n user voice(s) copied from the instrument into the library.", "", int(v.size())));
    return int(v.size());
}

void PatchEditorController::resumeOnInstrument() {
    if (!patch_ || !midi_->online()) return;
    midi_->modeChange(QString::fromLatin1(def(kind_).mode));
    QTimer::singleShot(400, this, [this] { if (midi_->online()) send(); });
}

// ---- Rete di sicurezza alla riconnessione (MIDI-13) ----

void PatchEditorController::checkAfterReconnect() {
    // Solo se l'editor lavora sull'edit buffer dello strumento (non su un file o sulla libreria)
    if (!patch_ || !midi_->online() || libSlot_ >= 0 || !live_ || midi_->testsRunning()) return;
    const auto mine = *patch_;
    auto e = midi_->service().request_edit_buffer(def(kind_).patch, [this, mine](std::optional<s90es::Patch> p, const s90es::Message& err) {
        if (!p) {
            emit message(coreText(err));
            return;
        }
        const bool same = p->data() == mine.data();
        AppLog::event(same ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("editor"), QStringLiteral("reconnect.checked"),
                      {{QStringLiteral("patch_name"), name()}, {QStringLiteral("same"), same}, {QStringLiteral("unsaved"), modified()}});
        if (same) {
            confirmed_ = true;
            emit voiceChanged();
            emit message(tr("Reconnected: the instrument still has “%1” as in the application.").arg(name()));
            return;
        }
        fromInstrument_ = *p;
        emit reconnectDiffers(modified());
    }, midi_->now());
    if (!e.empty()) emit message(coreText(e));
}

void PatchEditorController::keepInstrument() {
    if (!fromInstrument_) return;
    auto p = *fromInstrument_;
    fromInstrument_.reset();
    load(p, midi_->simulated() ? tr("Simulator edit buffer") : tr("Instrument edit buffer"), true);
    emit message(tr("Kept the instrument's version: “%1”.").arg(name()));
}

void PatchEditorController::restoreToInstrument() {
    fromInstrument_.reset();
    if (!patch_) return;
    send();
    // Rilettura di verifica dopo l'invio
    QTimer::singleShot(1500, this, [this] {
        if (!patch_ || !midi_->online()) return;
        const auto mine = *patch_;
        midi_->service().request_edit_buffer(def(kind_).patch, [this, mine](std::optional<s90es::Patch> p, const s90es::Message&) {
            const bool ok = p && p->data() == mine.data();
            confirmed_ = ok;
            emit voiceChanged();
            emit message(ok ? tr("Restored on the instrument and checked.") : tr("Sent to the instrument, but the check read something different: try Send again."));
        }, midi_->now());
    });
}

// ---- Insertion Part Sw di Performance e Multi (Data List: 30/36 00 60, 4 byte di bit) ----
// Multi: byte 1 = Part15, Part16, PB1-3, A/D (bit 0-5); byte 2 = Part8-14; byte 3 = Part1-7.
// Performance: byte 1 = PB1-3, A/D (bit 2-5); byte 3 = Part1-4. Al massimo otto accesi insieme.
namespace {
struct InsBit { const char* key; int byte; int bit; bool plg; };
const std::vector<InsBit>& insBits(bool multi) {
    static const std::vector<InsBit> m = {
        {"1", 3, 0, false}, {"2", 3, 1, false}, {"3", 3, 2, false}, {"4", 3, 3, false}, {"5", 3, 4, false},
        {"6", 3, 5, false}, {"7", 3, 6, false}, {"8", 2, 0, false}, {"9", 2, 1, false}, {"10", 2, 2, false},
        {"11", 2, 3, false}, {"12", 2, 4, false}, {"13", 2, 5, false}, {"14", 2, 6, false}, {"15", 1, 0, false},
        {"16", 1, 1, false}, {"A/D", 1, 5, false}, {"PLG1", 1, 2, true}, {"PLG2", 1, 3, true}, {"PLG3", 1, 4, true}};
    static const std::vector<InsBit> p = {
        {"1", 3, 0, false}, {"2", 3, 1, false}, {"3", 3, 2, false}, {"4", 3, 3, false},
        {"A/D", 1, 5, false}, {"PLG1", 1, 2, true}, {"PLG2", 1, 3, true}, {"PLG3", 1, 4, true}};
    return multi ? m : p;
}
}  // namespace

QVariantList PatchEditorController::insertionParts() const {
    QVariantList l;
    if (!patch_ || (kind_ != Kind::Performance && kind_ != Kind::Multi)) return l;
    const auto* p = pr::find(kind_ == Kind::Multi ? "360060" : "300060");
    const auto o = p ? pr::offset(*p, 0) : std::nullopt;
    if (!o || *o + 4 > patch_->data().size()) return l;
    const auto& d = patch_->data();
    for (int i = 0; i < int(insBits(kind_ == Kind::Multi).size()); ++i) {
        const auto& b = insBits(kind_ == Kind::Multi)[std::size_t(i)];
        l << QVariantMap{{"index", i}, {"label", QString::fromLatin1(b.key)}, {"plg", b.plg},
                         {"on", (d[*o + std::size_t(b.byte)] >> b.bit & 1) != 0}};
    }
    return l;
}

bool PatchEditorController::setInsertionPart(int index, bool on) {
    if (!patch_ || (kind_ != Kind::Performance && kind_ != Kind::Multi)) return false;
    const auto& bits = insBits(kind_ == Kind::Multi);
    if (index < 0 || index >= int(bits.size())) return false;
    const auto* p = pr::find(kind_ == Kind::Multi ? "360060" : "300060");
    const auto o = p ? pr::offset(*p, 0) : std::nullopt;
    if (!o || *o + 4 > patch_->data().size()) return false;
    auto& d = patch_->data();
    const auto& b = bits[std::size_t(index)];
    const bool now = (d[*o + std::size_t(b.byte)] >> b.bit & 1) != 0;
    if (now == on) return true;
    if (on) {  // lo strumento ne accende al massimo otto
        int count = 0;
        for (const auto& x : bits) count += d[*o + std::size_t(x.byte)] >> x.bit & 1;
        if (count >= 8) return false;
    }
    if (comparing_) compare(false);
    undo_.push_back(d);
    redo_.clear();
    lastId_.clear();
    auto& byte = d[*o + std::size_t(b.byte)];
    byte = std::uint8_t(on ? (byte | (1 << b.bit)) : (byte & ~(1 << b.bit)));
    if (live_ && midi_->online() && !comparing_)
        midi_->service().parameter_change(pr::address(*p, 0), pr::stored(*patch_, *p, 0));
    if (!live_ || !midi_->online()) confirmed_ = false;
    touched();
    return true;
}

