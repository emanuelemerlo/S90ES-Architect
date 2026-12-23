#include "probe_controller.hpp"

#include "app_log.hpp"
#include "librarian_controller.hpp"
#include "midi_controller.hpp"
#include "patch_editor_controller.hpp"
#include "presets.hpp"

#include "s90es/midi.hpp"
#include "s90es/params.hpp"
#include "s90es/sysex.hpp"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
#include <QUrl>

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>

using s90es::Bytes;
using s90es::ByteView;
using s90es::PatchKind;
namespace pr = s90es::params;
namespace sm = s90es::midi;

namespace {

const PatchKind kAllKinds[] = {PatchKind::Master, PatchKind::Multi, PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::Performance};

QString kindName(PatchKind k) {
    switch (k) {
        case PatchKind::NormalVoice: return QStringLiteral("Voice");
        case PatchKind::DrumKit: return QStringLiteral("Drum kit");
        case PatchKind::PlgVoice: return QStringLiteral("Voice PLG");
        case PatchKind::Performance: return QStringLiteral("Performance");
        case PatchKind::Multi: return QStringLiteral("Multi");
        case PatchKind::Master: return QStringLiteral("Master");
    }
    return QStringLiteral("?");
}

QString modeOf(PatchKind k) {
    switch (k) {
        case PatchKind::Performance: return QStringLiteral("PERFORM");
        case PatchKind::Multi: return QStringLiteral("MULTI/SEQPLAY");
        case PatchKind::Master: return QStringLiteral("MASTER");
        default: return QStringLiteral("VOICE");
    }
}

QString q(const std::string& s) { return QString::fromStdString(s); }
QString q(const char* s) { return QString::fromUtf8(s); }

// Plausibilità: parametri del catalogo con valori fuori dal loro intervallo (un edit buffer vero ne ha
// zero o pochissimi; molti indicano dati non inizializzati o letti male)
struct Plausibility { int checked = 0, outside = 0; QStringList examples; };
Plausibility plausibility(const s90es::Patch& p) {
    Plausibility r;
    for (const auto& prm : pr::all()) {
        if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != p.kind() || pr::effect_slot(prm)) continue;
        auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!pr::offset(prm, i) || !pr::relevant(p, prm, i)) continue;
            ++r.checked;
            const int v = pr::get(p, prm, i);
            if (v < pr::minimum(prm) || v > pr::maximum(prm)) {
                ++r.outside;
                if (r.examples.size() < 6)
                    r.examples << QStringLiteral("%1 %2[%3] = %4 (%5…%6)").arg(q(prm.id), q(prm.name)).arg(i).arg(v).arg(pr::minimum(prm)).arg(pr::maximum(prm));
            }
        }
    }
    return r;
}
QString plausText(const Plausibility& p) {
    return QStringLiteral("%1/%2 out of range%3").arg(p.outside).arg(p.checked)
        .arg(p.examples.isEmpty() ? QString() : QStringLiteral(" (") + p.examples.join(QStringLiteral("; ")) + QLatin1Char(')'));
}

// Stesse impostazioni: i parametri che contano (lo strumento azzera i byte che EQ ed effetti non usano)
bool sameSettings(const s90es::Patch& a, const s90es::Patch& b, QString* firstDiff) {
    if (a.kind() != b.kind()) return false;
    for (const auto& prm : pr::all()) {
        if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != a.kind()) continue;
        if (const auto slot = pr::effect_slot(prm))
            if (!pr::effect_param(pr::get(a, *slot->type, 0), slot->index, slot->insertion)) continue;
        auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!pr::offset(prm, i) || !pr::relevant(a, prm, i) || !pr::relevant(b, prm, i)) continue;
            if (pr::get(a, prm, i) != pr::get(b, prm, i)) {
                if (firstDiff) *firstDiff = QStringLiteral("%1 %2[%3] %4 → %5").arg(q(prm.id), q(prm.name)).arg(i).arg(pr::get(b, prm, i)).arg(pr::get(a, prm, i));
                return false;
            }
        }
    }
    return true;
}

bool sameName(const QString& shown, const QString& read) {
    const auto a = shown.trimmed().toLower(), b = read.trimmed().toLower();
    return !a.isEmpty() && !b.isEmpty() && (a == b || a.contains(b) || b.contains(a));
}

bool isIdentityReply(ByteView m) { return m.size() > 4 && m[0] == 0xF0 && m[1] == 0x7E && m[3] == 0x06 && m[4] == 0x02; }
bool isDumpRequest(ByteView m) { return m.size() == 9 && m[0] == 0xF0 && m[1] == 0x43 && (m[2] & 0xF0) == 0x20; }

// ---- Zip senza compressione, per mandare la cartella in un file solo ----
std::uint32_t crc32(const std::string& data) {
    static const std::array<std::uint32_t, 256> t = [] {
        std::array<std::uint32_t, 256> a{};
        for (std::uint32_t i = 0; i < 256; ++i) {
            std::uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            a[i] = c;
        }
        return a;
    }();
    std::uint32_t c = 0xFFFFFFFFu;
    for (unsigned char b : data) c = t[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

bool writeZip(const std::filesystem::path& dir, const std::filesystem::path& zip) {
    namespace fs = std::filesystem;
    std::ofstream z(zip, std::ios::binary);
    if (!z) return false;
    auto u16 = [](std::string& s, std::uint16_t v) { s += char(v & 0xFF); s += char(v >> 8); };
    auto u32 = [](std::string& s, std::uint32_t v) { for (int i = 0; i < 4; ++i) s += char((v >> (8 * i)) & 0xFF); };
    std::string central;
    std::uint32_t offset = 0;
    std::uint16_t count = 0;
    const std::string root = dir.filename().string();
    for (const auto& e : fs::recursive_directory_iterator(dir)) {
        if (!e.is_regular_file()) continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        const std::string name = root + "/" + fs::relative(e.path(), dir).generic_string();
        const std::uint32_t crc = crc32(data);
        std::string h;
        u32(h, 0x04034b50); u16(h, 20); u16(h, 0x0800); u16(h, 0); u16(h, 0); u16(h, 0x21);
        u32(h, crc); u32(h, std::uint32_t(data.size())); u32(h, std::uint32_t(data.size()));
        u16(h, std::uint16_t(name.size())); u16(h, 0);
        h += name;
        z.write(h.data(), std::streamsize(h.size()));
        z.write(data.data(), std::streamsize(data.size()));
        std::string c;
        u32(c, 0x02014b50); u16(c, 20); u16(c, 20); u16(c, 0x0800); u16(c, 0); u16(c, 0); u16(c, 0x21);
        u32(c, crc); u32(c, std::uint32_t(data.size())); u32(c, std::uint32_t(data.size()));
        u16(c, std::uint16_t(name.size())); u16(c, 0); u16(c, 0); u16(c, 0); u16(c, 0); u32(c, 0); u32(c, offset);
        c += name;
        central += c;
        offset += std::uint32_t(h.size() + data.size());
        ++count;
    }
    std::string end;
    u32(end, 0x06054b50); u16(end, 0); u16(end, 0); u16(end, count); u16(end, count);
    u32(end, std::uint32_t(central.size())); u32(end, offset); u16(end, 0);
    z.write(central.data(), std::streamsize(central.size()));
    z.write(end.data(), std::streamsize(end.size()));
    return bool(z);
}

}  // namespace

// =====================================================================================================

ProbeController::ProbeController(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    clock_.start();
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (!pending_) return;
        auto p = std::move(*pending_);
        pending_.reset();
        if (p.kind) {
            p.d.error = p.d.answered() ? QStringLiteral("incomplete Bulk (%1 bytes)").arg(p.d.bytes) : QStringLiteral("no answer");
            if (p.dumpDone) p.dumpDone(p.d);
        } else if (p.exDone) {
            p.exDone(std::nullopt, -1);
        }
    });
    connect(midi_, &MidiController::stateChanged, this, [this] {
        // Durante lo spegnimento chiesto da F5 la disconnessione è attesa (con l'USB la porta sparisce):
        // si aspetta che torni (23/12/2026: il test si fermava appena lo strumento si spegneva)
        if (running_ && !midi_->online() && powerOff_) {
            mark(QStringLiteral("instrument disconnected (expected: power cycle)"));
            return;
        }
        if (running_ && !midi_->online()) {
            out(QStringLiteral("\n**The instrument was disconnected.**"));
            finish(true, tr("The instrument was disconnected."));
        }
    });
    buildPlan();
}

std::uint8_t ProbeController::device() const { return std::uint8_t(midi_->service().settings().device & 0x0F); }

QString ProbeController::hex(ByteView b, std::size_t max) {
    QString s;
    for (std::size_t i = 0; i < b.size() && i < max; ++i) s += QStringLiteral("%1%2").arg(i ? QStringLiteral(" ") : QString()).arg(b[i], 2, 16, QLatin1Char('0'));
    if (b.size() > max) s += QStringLiteral(" … (%1 bytes)").arg(b.size());
    return s.toUpper();
}

QString ProbeController::describe(ByteView m) const {
    if (m.empty()) return {};
    const int st = m[0] & 0xF0, ch = (m[0] & 0x0F) + 1;
    if (st == 0x90 && m.size() >= 3) return QStringLiteral("%1 %2 vel %3 ch %4").arg(m[2] ? QStringLiteral("Note On") : QStringLiteral("Note Off")).arg(m[1]).arg(m[2]).arg(ch);
    if (st == 0x80 && m.size() >= 3) return QStringLiteral("Note Off %1 ch %2").arg(m[1]).arg(ch);
    if (st == 0xB0 && m.size() >= 3) return QStringLiteral("Control Change %1 = %2 ch %3").arg(m[1]).arg(m[2]).arg(ch);
    if (st == 0xC0 && m.size() >= 2) return QStringLiteral("Program Change %1 ch %2").arg(m[1]).arg(ch);
    if (st == 0xE0 && m.size() >= 3) return QStringLiteral("Pitch Bend %1 ch %2").arg(((m[2] << 7) | m[1]) - 8192).arg(ch);
    if (st == 0xD0 && m.size() >= 2) return QStringLiteral("Aftertouch %1 ch %2").arg(m[1]).arg(ch);
    if (m[0] == 0xF0 && m.size() > 8 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10)
        return QStringLiteral("Parameter Change %1 = %2").arg(hex(m.subspan(5, 3)), hex(m.subspan(8, m.size() - 9)));
    if (m[0] == 0xF0 && m.size() > 9 && m[1] == 0x43 && (m[2] & 0xF0) == 0x00)
        return QStringLiteral("Bulk Dump %1 (%2 bytes)").arg(hex(m.subspan(7, 3))).arg(m.size());
    return hex(m);
}

// ---- Piano delle prove ----

void ProbeController::buildPlan() {
    auto add = [this](const char* id, char ph, QString title, QString why, int min, bool writes, bool guided, void (ProbeController::*f)(Next)) {
        all_.push_back({QString::fromLatin1(id), QChar::fromLatin1(ph), title, why, min, writes, guided, [this, f](Next n) { (this->*f)(n); }});
    };
    add("A1", 'A', tr("Preparation"), tr("connection, Device Number and channel on the instrument, system"), 1, false, true, &ProbeController::a1);
    add("A2", 'A', tr("MIDI ports"), tr("ports in use and available"), 1, false, false, &ProbeController::a2);
    add("A3", 'A', tr("Identity and times"), tr("model, version, latency of the Identity Request"), 1, false, false, &ProbeController::a3);
    add("A4", 'A', tr("Device Number"), tr("which Device Numbers answer"), 1, false, false, &ProbeController::a4);
    add("B1", 'B', tr("Edit buffer of each type"), tr("which edit buffers answer in the current mode, plausibility"), 1, false, false, &ProbeController::b1);
    add("B2", 'B', tr("Model ID 7F 00"), tr("does the instrument accept Motif ES data?"), 1, false, false, &ProbeController::b2);
    add("B3", 'B', tr("One position per bank"), tr("bank addresses in the memory"), 1, false, false, &ProbeController::b3);
    add("B4", 'B', tr("Safety copy of the user memory"), tr("backup before the writes; reading speed"), 5, false, false, &ProbeController::b4);
    add("B5", 'B', tr("Parameter Request (ARPEGGIO)"), tr("how the app reads the ARPEGGIO switch"), 1, false, true, &ProbeController::b5);
    all_.push_back({QStringLiteral("C1"), QLatin1Char('C'), tr("Voice chosen on the instrument"), tr("the edit buffer and the app follow the voice chosen in VOICE"), 2, false, true,
                    [this](Next n) { cFollow(QStringLiteral("C1"), tr("Voice chosen on the instrument"), PatchKind::NormalVoice, tr("In VOICE mode choose a normal voice (not a drum kit) on the instrument."), n); }});
    all_.push_back({QStringLiteral("C2"), QLatin1Char('C'), tr("Drum kit chosen on the instrument"), tr("the same for the drum kit"), 2, false, true,
                    [this](Next n) { cFollow(QStringLiteral("C2"), tr("Drum kit chosen on the instrument"), PatchKind::DrumKit, tr("In VOICE mode choose a drum kit (bank DR PRE or DR USER) on the instrument."), n); }});
    add("C3", 'C', tr("Edit buffers in PERFORM"), tr("what the voice edit buffer holds in the other modes"), 2, false, true, &ProbeController::c3);
    add("C4", 'C', tr("Program Change in VOICE"), tr("Bank Select and Program Change from the computer load the memory"), 1, false, false, &ProbeController::c4);
    add("C5", 'C', tr("Program choice in PERFORM, MULTI, MASTER"), tr("63/64, 63/65 and Master Number Select"), 2, false, true, &ProbeController::c5);
    add("D1", 'D', tr("Factory values"), tr("catalogue ranges on 176 preset programs, AEG Sustain Time"), 3, false, false, &ProbeController::d1);
    add("E1", 'E', tr("Messages from the panel"), tr("what the instrument transmits from its keys, sliders and modes"), 8, false, true, &ProbeController::e1);
    add("E2", 'E', tr("Bulk Dump started on the instrument"), tr("[JOB] → BULK"), 2, false, true, &ProbeController::e2);
    add("F1", 'F', tr("Parameter Change on the edit buffer"), tr("parameters written, read back, edit buffer put back"), 3, true, false, &ProbeController::f1);
    add("F2", 'F', tr("Store on a test position"), tr("write, verification and restore of one USER2 position"), 2, true, true, &ProbeController::f2);
    add("F3", 'F', tr("Send to the edit buffer"), tr("the edit buffer sent by the app is read back the same (Send, audition, A/B)"), 1, true, false, &ProbeController::f3);
    add("F4", 'F', tr("Sound into a Multi part"), tr("EDIT PART SELECT and the voice edit buffer: a catalogue sound tried on a part while a song plays, without storing"), 2, true, true, &ProbeController::f4);
    add("F5", 'F', tr("Store kept after power off"), tr("a voice stored by the app survives switching the instrument off; then the same between the 10 00 00 and 11 00 00 messages"), 6, true, true, &ProbeController::f5);
    add("H1", 'H', tr("Instrument settings (System)"), tr("reading the UTILITY settings"), 1, false, true, &ProbeController::h1);
    add("H2", 'H', tr("Change of a setting"), tr("System Parameter Change, read back and put back"), 1, true, true, &ProbeController::h2);
    add("N1", 'N', tr("Program chosen in the app"), tr("the app aligns with one reading, in the expected time"), 1, false, false, &ProbeController::n1);
    add("N2", 'N', tr("User voice chosen in the app"), tr("one reading also updates the copy of the instrument"), 1, false, false, &ProbeController::n2);
    add("N3", 'N', tr("Drum kit chosen in the app"), tr("the drum kit is asked first"), 1, false, false, &ProbeController::n3);
    add("N4", 'N', tr("Modes chosen in the app"), tr("PERFORM, MULTI and MASTER: one reading each"), 1, false, false, &ProbeController::n4);
    add("N5", 'N', tr("Choose a voice in the editor"), tr("the editor uses the app's reading, no second one"), 1, false, false, &ProbeController::n5);
    add("P1", 'P', tr("Answers in each mode"), tr("which edit buffers answer: order of the requests"), 1, false, false, &ProbeController::p1);
    add("P2", 'P', tr("Response times"), tr("idle and right after a program change: wait for unanswered requests"), 2, false, false, &ProbeController::p2);
    add("P3", 'P', tr("Reading speed and responsiveness"), tr("16 voices in a row: bytes per second, app responsiveness meanwhile"), 1, false, false, &ProbeController::p3);
    struct GCheck { const char* id; QString title, todo; };
    const std::vector<GCheck> gs = {
        {"G1", tr("Voice editor: Read from the instrument"), tr("In VOICE mode choose a voice on the instrument. In the app: Editor › Voice › Read from the instrument. Are the name and the values those of the chosen voice?")},
        {"G2", tr("Voice editor: Choose a voice"), tr("In the Voice editor press Choose a voice… and take PRE1 005. Does the instrument move to that voice and the editor show its values, within about a second?")},
        {"G3", tr("Key range"), tr("Voice editor, key range keyboard: drag the left and right end of an Element. Playing, does the Element sound only in the range?")},
        {"G4", tr("Performance mixer: ON/OFF, Mute, Solo"), tr("Performance editor › MIXER: turn a part off, then try M and S, also S on two parts. Does the instrument follow, without the mixer changing layout?")},
        {"G5", tr("Voice Copier"), tr("Performance editor › MIXER › Voice Copier…: put a user voice into a part with all options. Does the part sound like the voice in VOICE mode (effects, arpeggio)?")},
        {"G6", tr("Multi: GM Reset"), tr("Multi editor › MIXER › GM Reset, then Send. With a GM file in the MIDI Player, do the parts play the right instruments?")},
        {"G7", tr("Multi: copy a performance"), tr("Multi editor › MIXER › Copy a performance…: do parts 1–4 sound like the performance?")},
        {"G8", tr("Master in PERFORM mode"), tr("Master editor: Mode = Performance and a performance number, Store on a test position. Recalling the Master, does the instrument go to that performance?")},
        {"G9", tr("USER names after a reading"), tr("Librarian: read USER1 from the instrument. Do the user voice names appear on the panel and in Category Search?")},
        {"G10", tr("Librarian: Select on the instrument"), tr("Librarian: choose a USER1 position and press Select on the instrument. Does the instrument go to that voice?")},
        {"G11", tr("Choose a performance, multi or master"), tr("Performance, Multi and Master editors: Choose a performance… / multi… / master…: does the instrument go to that position and the editor show it?")},
        {"G12", tr("Transfer indicator"), tr("Librarian: read a bank from the instrument. Does the small keyboard appear at the top during the transfer, without moving the controls next to it?")},
        {"G13", tr("Notes from the keyboard"), tr("Voice editor: press the keyboard button next to a note parameter and play a key on the instrument. Does the parameter take that note?")},
        {"G14", tr("Safety copy before writing"), tr("First Store or transmission: does the safety copy window appear, and does the saved file open in the Librarian?")},
        {"G15", tr("Delays on the instrument"), tr("With the app connected, change sounds quickly on the instrument for a minute. Does the instrument stay responsive (no delays of tens of seconds)?")},
    };
    for (const auto& c : gs) {
        const QString id = QString::fromLatin1(c.id), title = c.title, todo = c.todo;
        all_.push_back({id, QLatin1Char('G'), title, todo, 1, false, true, [this, id, title, todo](Next n) { g(id, title, todo, n); }});
    }
}

QVariantList ProbeController::plan() const {
    const std::map<QChar, QString> names = {
        {QLatin1Char('A'), tr("Connection")}, {QLatin1Char('B'), tr("Reading")}, {QLatin1Char('C'), tr("Current program and selection")},
        {QLatin1Char('D'), tr("Factory data")}, {QLatin1Char('E'), tr("Panel")}, {QLatin1Char('F'), tr("Writes (with restore)")},
        {QLatin1Char('H'), tr("Instrument settings")}, {QLatin1Char('N'), tr("Non-regression of the app")},
        {QLatin1Char('P'), tr("Performance")}, {QLatin1Char('G'), tr("Checks in the app")}};
    QVariantList out;
    QChar last;
    QVariantList tests;
    auto flush = [&] {
        if (!last.isNull()) out << QVariantMap{{QStringLiteral("phase"), QString(last)}, {QStringLiteral("name"), names.at(last)}, {QStringLiteral("tests"), tests}};
        tests.clear();
    };
    for (const auto& t : all_) {
        if (t.phase != last) { flush(); last = t.phase; }
        tests << QVariantMap{{QStringLiteral("id"), t.id}, {QStringLiteral("title"), t.title}, {QStringLiteral("why"), t.why},
                             {QStringLiteral("minutes"), t.minutes}, {QStringLiteral("writes"), t.writes}, {QStringLiteral("guided"), t.guided}};
    }
    flush();
    return out;
}

// ---- Sessione ----

QString ProbeController::start(const QStringList& ids, bool writes) {
    if (running_) return {};
    if (!midi_->online()) return tr("Connect the instrument (or the simulator) first.");
    if (midi_->transferBusy()) return tr("A transfer with the instrument is in progress: try again when it ends.");
    queue_.clear();
    for (const auto& t : all_)
        if ((ids.isEmpty() ? !t.writes : ids.contains(t.id)) && (!t.writes || writes)) queue_.push_back(&t);
    if (queue_.empty()) return tr("Choose at least one test.");
    writes_ = writes;
    results_.clear();
    conclusions_.clear();
    answers_.clear();
    timings_.clear();
    original_.reset();
    voiceEdit_.reset();
    originalMode_.clear();
    cancelled_ = false;
    running_ = true;
    midi_->setTestsRunning(true);
    total_ = int(queue_.size()) + 2;
    done_ = 0;
    started_ = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    folder_ = AppLog::folder() + QStringLiteral("/tests-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    zip_.clear();
    QDir().mkpath(folder_ + QStringLiteral("/data"));
    traffic_ = std::make_unique<QFile>(folder_ + QStringLiteral("/traffic.log"));
    traffic_->open(QIODevice::WriteOnly | QIODevice::Text);
    report_ = std::make_unique<QFile>(folder_ + QStringLiteral("/report.md"));
    report_->open(QIODevice::WriteOnly | QIODevice::Text);
    clock_.restart();
    QStringList ids2;
    for (auto* t : queue_) ids2 << t->id;
    out(QStringLiteral("# S90ES Architect: instrument tests\n"));
    out(QStringLiteral("- Started: %1\n- App: %2 (Qt %3)\n- System: %4 (%5)\n- Instrument: %6\n- Ports: IN «%7», OUT «%8»")
            .arg(started_, QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()), QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(),
                 midi_->simulated() ? QStringLiteral("simulator") : QStringLiteral("S90 ES"), midi_->inPort(), midi_->outPort()));
    out(QStringLiteral("- Device Number %1; channel %2; SysEx gap %3 ms\n- Writes allowed: %4\n- Tests: %5\n")
            .arg(int(device()) + 1).arg(midi_->channel()).arg(midi_->sysexGap()).arg(writes ? QStringLiteral("yes") : QStringLiteral("no"), ids2.join(QLatin1Char(' '))));
    midi_->setProbeTap([this](bool o, ByteView m, qint64) { onTap(o, m, clock_.elapsed()); });
    midi_->setProbing(true, false);
    AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.started"),
                  {{QStringLiteral("folder"), folder_}, {QStringLiteral("tests"), ids2.join(QLatin1Char(' '))}, {QStringLiteral("writes"), writes},
                   {QStringLiteral("simulated"), midi_->simulated()}});
    writeResults();
    // Stato iniziale: che cosa è scelto e l'edit buffer, per rimetterli alla fine
    status_ = tr("Reading what is chosen on the instrument…");
    emit changed();
    originalBank_ = midi_->currentBank();
    originalNumber_ = midi_->currentNumber();
    const auto& cur = midi_->currentPatch();
    const PatchKind k = cur ? cur->kind() : PatchKind::NormalVoice;
    dump(k, sm::edit_buffer_bank(k), 0, 3000, [this, k](const Dump& d) {
        if (d.patch) {
            original_ = d.patch;
            originalMode_ = modeOf(k);
            saveSyx(QStringLiteral("initial_edit_buffer"), d.patch->to_messages(device()));
        }
        out(QStringLiteral("- Initial state: %1 %2, edit buffer «%3»\n").arg(originalMode_.isEmpty() ? QStringLiteral("not read") : originalMode_,
                originalNumber_ >= 0 ? QString::number(originalNumber_ + 1) : QStringLiteral("(position unknown)"), d.patch ? q(d.patch->name()) : d.error));
        ++done_;
        runNext();
    });
    return {};
}

void ProbeController::runNext() {
    if (!running_) return;
    if (queue_.empty() || cancelled_) {
        // Stato iniziale rimesso: modo, programma e l'edit buffer letto all'inizio
        status_ = tr("Putting back what was chosen…");
        current_.clear();
        emit changed();
        mark(QStringLiteral("Restore of the initial state"));
        seq({
            [this](Next n) {
                if (originalMode_.isEmpty()) { n(); return; }
                const int code = originalMode_ == QStringLiteral("PERFORM") ? 1 : originalMode_ == QStringLiteral("MULTI/SEQPLAY") ? 3 : originalMode_ == QStringLiteral("MASTER") ? 4 : 0;
                modeChange(code);
                wait(300, n);
            },
            [this](Next n) {
                if (originalNumber_ < 0 || originalMode_.isEmpty()) { n(); return; }
                if (originalMode_ == QStringLiteral("VOICE") && originalBank_ >= 0) {
                    auto* pre = midi_->presets();
                    programChange(pre->msb(originalBank_), pre->lsb(originalBank_), originalNumber_);
                } else if (originalMode_ == QStringLiteral("MASTER")) {
                    send(sm::make_parameter_change(device(), {0x0A, 0x00, 0x00}, Bytes{std::uint8_t(originalNumber_)}));
                } else if (originalMode_ != QStringLiteral("VOICE")) {
                    programChange(63, originalMode_ == QStringLiteral("PERFORM") ? 64 : 65, originalNumber_);
                }
                wait(1000, n);
            },
            [this](Next n) {
                if (!original_) { n(); return; }
                auto e = midi_->service().send_edit_buffer(*original_, [n](const s90es::Message&) { n(); }, midi_->now());
                if (!e.empty()) n();
            },
            [this](Next n) {
                if (!original_) { n(); return; }
                const auto k = original_->kind();
                dump(k, sm::edit_buffer_bank(k), 0, 4000, [this, n](const Dump& d) {
                    QString diff;
                    const bool back = d.patch && sameSettings(*d.patch, *original_, &diff);
                    out(QStringLiteral("\n## Restore\n\nEdit buffer put back: %1\n").arg(back ? QStringLiteral("same as at the start") : QStringLiteral("**different** (%1)").arg(d.patch ? diff : d.error)));
                    n();
                });
            },
        }, [this] { finish(cancelled_); });
        return;
    }
    const Test* t = queue_.front();
    queue_.pop_front();
    current_ = t->id + QStringLiteral(" ") + t->title;
    status_ = current_;
    emit changed();
    out(QStringLiteral("\n## %1 %2\n\n_%3_\n").arg(t->id, t->title, t->why));
    mark(QStringLiteral("Test ") + t->id + QStringLiteral(" ") + t->title);
    const qint64 began = clock_.elapsed();
    const QString id = t->id;
    t->run([this, began, id] {
        AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.test_time"), {{QStringLiteral("test"), id}, {QStringLiteral("ms"), clock_.elapsed() - began}});
        ++done_;
        prompt_.clear();
        emit promptChanged();
        // La linea dev'essere libera prima della prova seguente
        auto go = std::make_shared<std::function<void()>>();
        *go = [this, go] {
            if (midi_->transferBusy()) { QTimer::singleShot(50, this, [go] { (*go)(); }); return; }
            runNext();
        };
        QTimer::singleShot(0, this, [go] { (*go)(); });
    });
}

void ProbeController::seq(std::vector<Step> steps, Next done) {
    auto v = std::make_shared<std::vector<Step>>(std::move(steps));
    auto i = std::make_shared<std::size_t>(0);
    auto go = std::make_shared<std::function<void()>>();
    *go = [this, v, i, go, done] {
        if (!running_) return;
        if (*i >= v->size()) { done(); return; }
        auto& s = (*v)[(*i)++];
        s([this, go] { QTimer::singleShot(0, this, [go] { (*go)(); }); });
    };
    (*go)();
}

void ProbeController::cancel() {
    if (!running_) return;
    cancelled_ = true;
    queue_.clear();
    status_ = tr("Stopping after this test, then putting back what was chosen…");
    // Una domanda o un ascolto in corso si chiudono come «salta»
    if (askDone_) answer(-1);
    if (listening_) listenDone();
    emit changed();
}

void ProbeController::finish(bool cancelled, const QString& why) {
    if (!running_) return;
    timeout_.stop();
    pending_.reset();
    running_ = false;
    powerOff_ = false;
    midi_->setTestsRunning(false);
    prompt_.clear();
    askDone_ = nullptr;
    listenDone_ = nullptr;
    listening_ = false;
    emit promptChanged();
    midi_->setProbing(false);
    midi_->setProbeTap(nullptr);
    // Conclusioni dalle misure (P1, P2)
    if (!answers_.empty()) {
        QStringList unexpected;
        for (const auto& a : answers_) {
            if (!a.answered) continue;
            const bool ok = (a.mode == QStringLiteral("VOICE (voice)") && a.kind == kindName(PatchKind::NormalVoice))
                         || (a.mode == QStringLiteral("VOICE (drum kit)") && a.kind == kindName(PatchKind::DrumKit))
                         || (a.mode == QStringLiteral("PERFORM") && a.kind == kindName(PatchKind::Performance))
                         || (a.mode == QStringLiteral("MASTER") && a.kind == kindName(PatchKind::Master))
                         || (a.mode == QStringLiteral("MULTI") && (a.kind == kindName(PatchKind::Multi) || a.kind == kindName(PatchKind::NormalVoice) || a.kind == kindName(PatchKind::DrumKit)));
            if (!ok) unexpected << QStringLiteral("%1: %2").arg(a.mode, a.kind);
        }
        conclusions_ << (unexpected.isEmpty()
            ? tr("Each mode answers only with its own edit buffer (in MULTI also the voice or kit of a part): the reading can ask first for the expected type.")
            : tr("Unexpected answers (%1): the order of the requests must be reviewed.").arg(unexpected.join(QStringLiteral("; "))));
    }
    qint64 worst = -1;
    for (const auto& t : timings_) worst = std::max(worst, t.header);
    if (worst >= 0) {
        // L'app aspetta 400 ms una risposta che può non arrivare (midi.cpp, read_current): basta se la
        // più lenta arriva entro la metà
        conclusions_ << (worst * 2 <= 400 ? tr("The slowest header arrived after %1 ms: the 400 ms wait for an unanswered request is enough.").arg(worst)
                                          : tr("The slowest header arrived after %1 ms: the 400 ms wait for an unanswered request is too short, it should be %2 ms.")
                                                .arg(worst).arg((worst * 2 + 49) / 50 * 50));
    }
    int ko = 0, partial = 0;
    for (const auto& r : results_) {
        const auto o = r.toMap().value(QStringLiteral("outcome")).toString();
        ko += o == QStringLiteral("ko");
        partial += o == QStringLiteral("partial");
    }
    if (ko || partial) conclusions_ << tr("%1 test(s) failed and %2 partly: see the report.").arg(ko).arg(partial);
    out(QStringLiteral("\n## Conclusions\n"));
    for (const auto& c : conclusions_) out(QStringLiteral("- ") + c.toString());
    out(QStringLiteral("\nEnded: %1%2\n").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")),
                                              cancelled ? QStringLiteral(" (stopped%1)").arg(why.isEmpty() ? QString() : QStringLiteral(": ") + why) : QString()));
    writeResults();
    traffic_.reset();
    report_.reset();
    // Log dell'app degli ultimi 3 giorni, poi lo zip della cartella
    QDir().mkpath(folder_ + QStringLiteral("/log_app"));
    const auto limit = QDateTime::currentDateTime().addDays(-3);
    for (const auto& fi : QDir(AppLog::folder()).entryInfoList({QStringLiteral("*.log")}, QDir::Files))
        if (fi.lastModified() >= limit) {
            // Letto con un QFile (lettura condivisa): il log della sessione è ancora aperto, e su Windows
            // la copia di sistema (QFile::copy) può rifiutarlo
            QFile in(fi.absoluteFilePath()), out(folder_ + QStringLiteral("/log_app/") + fi.fileName());
            if (in.open(QIODevice::ReadOnly) && out.open(QIODevice::WriteOnly))
                while (!in.atEnd()) out.write(in.read(1 << 20));
        }
    const QString zip = folder_ + QStringLiteral(".zip");
    if (writeZip(std::filesystem::path(folder_.toStdWString()), std::filesystem::path(zip.toStdWString()))) zip_ = zip;
    status_ = cancelled ? (why.isEmpty() ? tr("Stopped.") : why) : tr("Done.");
    current_.clear();
    AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.finished"),
                  {{QStringLiteral("cancelled"), cancelled}, {QStringLiteral("folder"), folder_}, {QStringLiteral("zip"), zip_},
                   {QStringLiteral("failed"), ko}, {QStringLiteral("partial"), partial},
                   {QStringLiteral("conclusions"), QJsonValue::fromVariant(conclusions_)}});
    emit changed();
}

// ---- Registro ----

void ProbeController::out(const QString& line) {
    if (!report_) return;
    report_->write((line + QLatin1Char('\n')).toUtf8());
    report_->flush();
}

void ProbeController::mark(const QString& what) {
    if (!traffic_) return;
    traffic_->write(QStringLiteral("%1 ms  ----  %2\n").arg(double(clock_.elapsed()), 10, 'f', 1).arg(what).toUtf8());
    traffic_->flush();
}

void ProbeController::record(const QString& id, const QString& title, const QString& outcome, const QString& summary) {
    for (int i = 0; i < results_.size(); ++i)
        if (results_[i].toMap().value(QStringLiteral("id")).toString() == id) { results_.removeAt(i); break; }
    results_ << QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("title"), title}, {QStringLiteral("outcome"), outcome}, {QStringLiteral("summary"), summary}};
    out(QStringLiteral("\n**Result %1: %2** — %3").arg(id, outcome, summary));
    AppLog::event(outcome == QStringLiteral("ko") ? AppLog::Level::Warning : AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.result"),
                  {{QStringLiteral("test"), id}, {QStringLiteral("title"), title}, {QStringLiteral("outcome"), outcome}, {QStringLiteral("summary"), summary}});
    writeResults();
    emit changed();
}

void ProbeController::writeResults() {
    QJsonArray arr;
    QString md = QStringLiteral("# Summary of the tests\n\n%1\n\n| Test | Result | Summary |\n| --- | --- | --- |\n").arg(started_);
    for (const auto& v : results_) {
        const auto r = v.toMap();
        arr.append(QJsonObject{{QStringLiteral("id"), r.value(QStringLiteral("id")).toString()}, {QStringLiteral("title"), r.value(QStringLiteral("title")).toString()},
                               {QStringLiteral("outcome"), r.value(QStringLiteral("outcome")).toString()}, {QStringLiteral("summary"), r.value(QStringLiteral("summary")).toString()}});
        QString s = r.value(QStringLiteral("summary")).toString();
        s.replace(QLatin1Char('\n'), QLatin1Char(' ')).replace(QLatin1Char('|'), QLatin1Char('/'));
        md += QStringLiteral("| %1 %2 | %3 | %4 |\n").arg(r.value(QStringLiteral("id")).toString(), r.value(QStringLiteral("title")).toString(),
                                                         r.value(QStringLiteral("outcome")).toString(), s);
    }
    QJsonObject root{{QStringLiteral("app"), QCoreApplication::applicationVersion()}, {QStringLiteral("started"), started_},
                     {QStringLiteral("simulated"), midi_->simulated()}, {QStringLiteral("tests"), arr},
                     {QStringLiteral("conclusions"), QJsonArray::fromVariantList(conclusions_)}};
    QFile j(folder_ + QStringLiteral("/results.json"));
    if (j.open(QIODevice::WriteOnly)) j.write(QJsonDocument(root).toJson());
    QFile m(folder_ + QStringLiteral("/summary.md"));
    if (m.open(QIODevice::WriteOnly | QIODevice::Text)) m.write(md.toUtf8());
}

void ProbeController::saveSyx(const QString& name, const Bytes& data) {
    QFile f(folder_ + QStringLiteral("/data/") + name + QStringLiteral(".syx"));
    if (f.open(QIODevice::WriteOnly)) f.write(reinterpret_cast<const char*>(data.data()), qint64(data.size()));
}

void ProbeController::openFolder() const {
    if (!folder_.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(folder_));
}

bool ProbeController::copyReport() const {
    QFile f(folder_ + QStringLiteral("/summary.md"));
    if (folder_.isEmpty() || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QString text = QString::fromUtf8(f.readAll());
    if (!conclusions_.isEmpty()) {
        text += QStringLiteral("\n## Conclusions\n\n");
        for (const auto& c : conclusions_) text += QStringLiteral("- ") + c.toString() + QLatin1Char('\n');
    }
    if (!zip_.isEmpty()) text += QStringLiteral("\nFull results: %1\n").arg(zip_);
    QGuiApplication::clipboard()->setText(text);
    return true;
}

// ---- Primitive ----

void ProbeController::onTap(bool outgoing, ByteView m, qint64 t) {
    if (traffic_)
        traffic_->write(QStringLiteral("%1 ms  %2  %3\n").arg(double(t), 10, 'f', 1).arg(outgoing ? QStringLiteral("OUT ") : QStringLiteral("IN  "), hex(m, 100000)).toUtf8());
    if (outgoing) return;
    if (listening_ && !isIdentityReply(m)) {
        heard_.push_back({t, Bytes(m.begin(), m.end())});
        prompt_[QStringLiteral("heard")] = int(heard_.size());
        emit promptChanged();
    }
    if (!pending_) return;
    auto& p = *pending_;
    if (p.kind) {
        // Bulk Dump: F0 43 0n 7F 01 bh bl ah am al dati cs F7
        if (m.size() < 11 || m[0] != 0xF0 || m[1] != 0x43 || (m[2] & 0xF0) != 0x00 || m[3] != 0x7F || m[4] != 0x01) return;
        p.d.bytes += int(m.size());
        const std::uint8_t hi = m[7];
        if (hi == 0x0E) {
            p.d.header = t - p.sent;
            p.blocks.clear();
            timeout_.start(10000);  // il Bulk arriva: il drum kit intero sono 2,6 s
        } else if (hi == 0x0F) {
            p.d.total = t - p.sent;
            timeout_.stop();
            auto done = std::move(p.dumpDone);
            auto d = p.d;
            try {
                d.patch = s90es::Patch::from_messages(*p.kind, ByteView(p.blocks.data(), p.blocks.size()));
            } catch (const std::exception& e) {
                d.error = QString::fromUtf8(e.what());
            }
            pending_.reset();
            QTimer::singleShot(0, this, [done, d] { if (done) done(d); });
        } else {
            p.blocks.insert(p.blocks.end(), m.begin(), m.end());
        }
        return;
    }
    if (p.match && p.match(m)) {
        timeout_.stop();
        auto done = std::move(p.exDone);
        Bytes got(m.begin(), m.end());
        const qint64 ms = t - p.sent;
        pending_.reset();
        QTimer::singleShot(0, this, [done, got, ms] { if (done) done(got, ms); });
    }
}

void ProbeController::dump(PatchKind k, std::uint8_t bank, std::uint8_t number, int timeoutMs, std::function<void(const Dump&)> done) {
    Pending p;
    p.kind = k;
    p.sent = clock_.elapsed();
    p.dumpDone = std::move(done);
    pending_ = std::move(p);
    timeout_.start(timeoutMs);
    const auto req = sm::make_dump_request(device(), {0x0E, bank, number});
    if (auto e = midi_->service().send_short(ByteView(req.data(), req.size())); !e.empty()) {
        timeout_.stop();
        auto pp = std::move(*pending_);
        pending_.reset();
        pp.d.error = QStringLiteral("not sent: ") + q(e.key);
        if (pp.dumpDone) pp.dumpDone(pp.d);
    }
}

void ProbeController::exchange(const Bytes& req, std::function<bool(ByteView)> match, int timeoutMs, std::function<void(std::optional<Bytes>, qint64)> done) {
    Pending p;
    p.match = std::move(match);
    p.exDone = std::move(done);
    p.sent = clock_.elapsed();
    pending_ = std::move(p);
    timeout_.start(timeoutMs);
    if (auto e = midi_->service().send_short(ByteView(req.data(), req.size())); !e.empty()) {
        timeout_.stop();
        auto pp = std::move(*pending_);
        pending_.reset();
        if (pp.exDone) pp.exDone(std::nullopt, -1);
    }
}

void ProbeController::send(const Bytes& m) { midi_->service().send_short(ByteView(m.data(), m.size())); }

void ProbeController::modeChange(int code) {
    mark(QStringLiteral("Mode Change %1").arg(code));
    send(sm::make_parameter_change(device(), {0x0A, 0x00, 0x01}, Bytes{std::uint8_t(code)}));
}

void ProbeController::programChange(int msb, int lsb, int n) {
    const std::uint8_t ch = std::uint8_t((midi_->channel() - 1) & 0x0F);
    mark(QStringLiteral("Bank Select %1/%2, Program Change %3").arg(msb).arg(lsb).arg(n));
    if (msb >= 0) {
        send(Bytes{std::uint8_t(0xB0 | ch), 0x00, std::uint8_t(msb)});
        send(Bytes{std::uint8_t(0xB0 | ch), 0x20, std::uint8_t(lsb)});
    }
    send(Bytes{std::uint8_t(0xC0 | ch), std::uint8_t(n)});
}

void ProbeController::wait(int ms, Next next) { QTimer::singleShot(ms, this, std::move(next)); }

void ProbeController::ask(const QString& text, const QStringList& choices, std::function<void(int, QString)> done, const QString& placeholder, bool input) {
    askDone_ = std::move(done);
    prompt_ = QVariantMap{{QStringLiteral("kind"), QStringLiteral("ask")}, {QStringLiteral("text"), text}, {QStringLiteral("choices"), choices},
                          {QStringLiteral("input"), input}, {QStringLiteral("placeholder"), placeholder},
                          {QStringLiteral("compact"), current_.startsWith(QLatin1Char('G'))}};
    emit promptChanged();
}

void ProbeController::answer(int choice, const QString& text) {
    auto done = std::move(askDone_);
    askDone_ = nullptr;
    if (!done) return;
    const QStringList choices = prompt_.value(QStringLiteral("choices")).toStringList();
    QString question = prompt_.value(QStringLiteral("text")).toString();
    question.replace(QLatin1Char('\n'), QLatin1Char(' '));
    out(QStringLiteral("> %1 **%2**%3").arg(question, choice >= 0 && choice < choices.size() ? choices[choice] : QStringLiteral("(skipped)"),
                                            text.isEmpty() ? QString() : QStringLiteral(" «") + text + QStringLiteral("»")));
    prompt_.clear();
    emit promptChanged();
    done(choice, text.trimmed());
}

void ProbeController::listen(const QString& text, std::function<void(std::vector<Heard>)> done) {
    heard_.clear();
    listening_ = true;
    listenDone_ = std::move(done);
    prompt_ = QVariantMap{{QStringLiteral("kind"), QStringLiteral("listen")}, {QStringLiteral("text"), text}, {QStringLiteral("heard"), 0}};
    mark(QStringLiteral("Listening: ") + text);
    emit promptChanged();
}

void ProbeController::listenRestart() {
    heard_.clear();
    prompt_[QStringLiteral("heard")] = 0;
    mark(QStringLiteral("Listening restarted"));
    emit promptChanged();
}

void ProbeController::listenDone() {
    if (!listening_) return;
    listening_ = false;
    auto done = std::move(listenDone_);
    listenDone_ = nullptr;
    auto got = std::move(heard_);
    heard_.clear();
    prompt_.clear();
    emit promptChanged();
    if (done) done(std::move(got));
}

// =====================================================================================================
// A Collegamento

void ProbeController::a1(Next done) {
    auto conn = std::make_shared<QString>(), dev = std::make_shared<QString>(), ch = std::make_shared<QString>();
    seq({
        [this, conn](Next n) {
            ask(tr("How is the instrument connected?"), {tr("USB (USB TO HOST)"), tr("MIDI interface"), tr("I don't know")}, [conn, n](int c, QString) {
                *conn = c == 0 ? QStringLiteral("USB") : c == 1 ? QStringLiteral("MIDI interface") : QStringLiteral("not given");
                n();
            });
        },
        [this, dev](Next n) {
            ask(tr("On the instrument: [UTILITY] → [F5] MIDI → [SF1] CH. Which DeviceNo does it show (1-16 or all)?"), {tr("Next"), tr("Skip")},
                [dev, n](int c, QString t) { *dev = c == 0 ? t : QString(); n(); }, tr("e.g. 1 or all"), true);
        },
        [this, ch](Next n) {
            ask(tr("And BasicRcvCh, on the same page?"), {tr("Next"), tr("Skip")}, [ch, n](int c, QString t) { *ch = c == 0 ? t : QString(); n(); }, tr("1-16"), true);
        },
    }, [this, conn, dev, ch, done] {
        QStringList notes;
        const int appDev = int(device()) + 1;
        if (!dev->isEmpty() && dev->toLower() != QStringLiteral("all") && dev->toInt() != appDev) notes << QStringLiteral("the app uses Device Number %1").arg(appDev);
        if (!ch->isEmpty() && ch->toInt() != midi_->channel()) notes << QStringLiteral("the app uses channel %1").arg(midi_->channel());
        record(QStringLiteral("A1"), tr("Preparation"), notes.isEmpty() ? QStringLiteral("info") : QStringLiteral("partial"),
               QStringLiteral("connection %1, DeviceNo %2, BasicRcvCh %3, system %4%5").arg(*conn, dev->isEmpty() ? QStringLiteral("?") : *dev,
                   ch->isEmpty() ? QStringLiteral("?") : *ch, QSysInfo::prettyProductName(), notes.isEmpty() ? QString() : QStringLiteral("; ") + notes.join(QStringLiteral(", "))));
        done();
    });
}

void ProbeController::a2(Next done) {
    out(QStringLiteral("Inputs: %1\n\nOutputs: %2\n").arg(midi_->inputPorts().join(QStringLiteral(", ")), midi_->outputPorts().join(QStringLiteral(", "))));
    record(QStringLiteral("A2"), tr("MIDI ports"), midi_->online() ? QStringLiteral("ok") : QStringLiteral("ko"),
           QStringLiteral("IN «%1», OUT «%2»; %3 inputs, %4 outputs").arg(midi_->inPort(), midi_->outPort()).arg(midi_->inputPorts().size()).arg(midi_->outputPorts().size()));
    done();
}

void ProbeController::a3(Next done) {
    auto times = std::make_shared<std::vector<qint64>>();
    auto first = std::make_shared<Bytes>();
    std::vector<Step> steps;
    for (int k = 0; k < 10; ++k)
        steps.push_back([this, times, first](Next n) {
            exchange(sm::make_identity_request(), [](ByteView m) { return isIdentityReply(m); }, 1000, [times, first, n](std::optional<Bytes> r, qint64 ms) {
                if (r) { times->push_back(ms); if (first->empty()) *first = *r; }
                n();
            });
        });
    seq(std::move(steps), [this, times, first, done] {
        if (times->empty()) { record(QStringLiteral("A3"), tr("Identity and times"), QStringLiteral("ko"), QStringLiteral("0/10 answers to the Identity Request")); done(); return; }
        const auto id = sm::parse_identity_reply(ByteView(first->data(), first->size()));
        const auto [mn, mx] = std::minmax_element(times->begin(), times->end());
        qint64 sum = 0;
        for (auto t : *times) sum += t;
        out(QStringLiteral("- Identity Reply: `%1`").arg(hex(ByteView(first->data(), first->size()))));
        record(QStringLiteral("A3"), tr("Identity and times"), times->size() == 10 ? QStringLiteral("ok") : QStringLiteral("partial"),
               QStringLiteral("%1/10 answers; family %2, model %3, version %4; min %5 ms, mean %6 ms, max %7 ms")
                   .arg(times->size()).arg(id ? id->family : 0, 4, 16, QLatin1Char('0')).arg(id ? id->member : 0, 4, 16, QLatin1Char('0'))
                   .arg(id ? hex(ByteView(id->version, 4)) : QStringLiteral("?")).arg(*mn).arg(sum / qint64(times->size())).arg(*mx));
        done();
    });
}

void ProbeController::a4(Next done) {
    auto answering = std::make_shared<QList<int>>();
    std::vector<Step> steps;
    // PRE1 001 (le posizioni di memoria rispondono in ogni modo) con ogni Device Number
    for (int n = 0; n < 16; ++n)
        steps.push_back([this, n, answering](Next next) {
            Pending p;
            p.kind = PatchKind::NormalVoice;
            p.sent = clock_.elapsed();
            p.dumpDone = [answering, n, next](const Dump& d) { if (d.answered()) answering->append(n + 1); next(); };
            pending_ = std::move(p);
            timeout_.start(700);
            send(sm::make_dump_request(std::uint8_t(n), {0x0E, 0x00, 0x00}));
        });
    seq(std::move(steps), [this, answering, done] {
        QStringList l;
        for (int n : *answering) l << QString::number(n);
        record(QStringLiteral("A4"), tr("Device Number"), answering->isEmpty() ? QStringLiteral("ko") : QStringLiteral("ok"),
               answering->isEmpty() ? QStringLiteral("no Device Number answers") : QStringLiteral("answer: %1%2; the app uses %3").arg(l.join(QStringLiteral(", ")),
                   answering->size() == 16 ? QStringLiteral(" (instrument on all)") : QString()).arg(int(device()) + 1));
        done();
    });
}

// =====================================================================================================
// B Lettura

void ProbeController::b1(Next done) {
    const auto& cur = midi_->currentPatch();
    const QString mode = cur ? modeOf(cur->kind()) : QStringLiteral("?");
    out(QStringLiteral("Mode of the instrument (from the app's last reading): %1\n\n| Type | Result | Name | Header / whole (ms) | Plausibility |\n| --- | --- | --- | --- | --- |").arg(mode));
    auto ok = std::make_shared<int>(0), bad = std::make_shared<int>(0);
    std::vector<Step> steps;
    for (auto k : kAllKinds)
        steps.push_back([this, k, ok, bad](Next n) {
            dump(k, sm::edit_buffer_bank(k), 0, 2000, [this, k, ok, bad, n](const Dump& d) {
                QString pl;
                if (d.patch) {
                    const auto p = plausibility(*d.patch);
                    pl = plausText(p);
                    *bad += p.outside > 3;
                    ++*ok;
                    saveSyx(QStringLiteral("edit_") + kindName(k).replace(QLatin1Char(' '), QLatin1Char('_')), d.patch->to_messages(device()));
                    if (k == PatchKind::NormalVoice) voiceEdit_ = d.patch;
                }
                out(QStringLiteral("| %1 | %2 | %3 | %4 / %5 | %6 |").arg(kindName(k), d.patch ? QStringLiteral("ok") : d.error, d.patch ? q(d.patch->name()) : QString())
                        .arg(d.header).arg(d.total).arg(pl));
                n();
            });
        });
    seq(std::move(steps), [this, ok, bad, mode, done] {
        const bool expected = *ok == 1 || (*ok == 2 && mode.startsWith(QStringLiteral("MULTI")));
        record(QStringLiteral("B1"), tr("Edit buffer of each type"), *bad ? QStringLiteral("partial") : expected ? QStringLiteral("ok") : *ok ? QStringLiteral("partial") : QStringLiteral("ko"),
               QStringLiteral("%1 of 5 read in %2 (expected: only the mode's own, in MULTI also the part voice)%3").arg(*ok).arg(mode)
                   .arg(*bad ? QStringLiteral("; %1 with many values out of range").arg(*bad) : QString()));
        done();
    });
}

void ProbeController::b2(Next done) {
    // Una Dump Request di PRE1 001 con Model ID 7F 00 (Motif ES): si contano le risposte
    auto got00 = std::make_shared<int>(0);
    seq({
        [this](Next n) { heard_.clear(); listening_ = true; send(Bytes{0xF0, 0x43, std::uint8_t(0x20 | device()), 0x7F, 0x00, 0x0E, 0x00, 0x00, 0xF7}); wait(2500, n); },
        [this, got00](Next n) {
            for (const auto& h : heard_) *got00 += h.m.size() > 2 && h.m[0] == 0xF0;
            listening_ = false;
            heard_.clear();
            n();
        },
    }, [this, got00, done] {
        record(QStringLiteral("B2"), tr("Model ID 7F 00"), QStringLiteral("info"),
               *got00 ? QStringLiteral("the instrument answers also to 7F 00 (%1 messages)").arg(*got00) : QStringLiteral("no answer to 7F 00"));
        done();
    });
}

void ProbeController::b3(Next done) {
    struct Pos { const char* name; PatchKind k; std::uint8_t bank, number; };
    static const Pos pos[] = {{"PRE1 001", PatchKind::NormalVoice, 0x00, 0}, {"PRE4 128", PatchKind::NormalVoice, 0x03, 127}, {"GM 001", PatchKind::NormalVoice, 0x06, 0},
                              {"USER1 001", PatchKind::NormalVoice, 0x08, 0}, {"USER2 001", PatchKind::NormalVoice, 0x09, 0}, {"DR PRE 01", PatchKind::DrumKit, 0x20, 0},
                              {"DR USER 01", PatchKind::DrumKit, 0x28, 0}, {"Performance 001", PatchKind::Performance, 0x40, 0},
                              {"Multi 01", PatchKind::Multi, 0x41, 0}, {"Master 001", PatchKind::Master, 0x70, 0}};
    out(QStringLiteral("| Position | Result | Name | Whole (ms) | Plausibility |\n| --- | --- | --- | --- | --- |"));
    auto ok = std::make_shared<int>(0);
    std::vector<Step> steps;
    for (const auto& p : pos)
        steps.push_back([this, p, ok](Next n) {
            dump(p.k, p.bank, p.number, 4000, [this, p, ok, n](const Dump& d) {
                if (d.patch) { ++*ok; saveSyx(QStringLiteral("mem_") + q(p.name).replace(QLatin1Char(' '), QLatin1Char('_')), d.patch->to_messages(device())); }
                out(QStringLiteral("| %1 | %2 | %3 | %4 | %5 |").arg(q(p.name), d.patch ? QStringLiteral("ok") : d.error, d.patch ? q(d.patch->name()) : QString())
                        .arg(d.total).arg(d.patch ? plausText(plausibility(*d.patch)) : QString()));
                n();
            });
        });
    seq(std::move(steps), [this, ok, done] {
        record(QStringLiteral("B3"), tr("One position per bank"), *ok == 10 ? QStringLiteral("ok") : *ok ? QStringLiteral("partial") : QStringLiteral("ko"), QStringLiteral("%1/10 readings").arg(*ok));
        done();
    });
}

void ProbeController::b4(Next done) {
    struct Bank { const char* name; PatchKind k; std::uint8_t bank; int count; };
    static const Bank banks[] = {{"USER1", PatchKind::NormalVoice, 0x08, 128}, {"USER2", PatchKind::NormalVoice, 0x09, 128}, {"DR_USER", PatchKind::DrumKit, 0x28, 32},
                                 {"PERFORMANCE", PatchKind::Performance, 0x40, 128}, {"MULTI", PatchKind::Multi, 0x41, 64}, {"MASTER", PatchKind::Master, 0x70, 128}};
    auto summary = std::make_shared<QStringList>();
    auto missing = std::make_shared<int>(0);
    auto bytes = std::make_shared<qint64>(0);
    const qint64 began = clock_.elapsed();
    std::vector<Step> steps;
    for (const auto& b : banks) {
        auto all = std::make_shared<Bytes>();
        auto ok = std::make_shared<int>(0);
        auto t0 = std::make_shared<qint64>(0);
        steps.push_back([this, t0](Next n) { *t0 = clock_.elapsed(); n(); });
        for (int i = 0; i < b.count; ++i)
            steps.push_back([this, b, i, all, ok, bytes](Next n) {
                status_ = QStringLiteral("B4 %1: %2/%3").arg(q(b.name)).arg(i + 1).arg(b.count);
                emit changed();
                dump(b.k, b.bank, std::uint8_t(i), 4000, [this, b, i, all, ok, bytes, n](const Dump& d) {
                    *bytes += d.bytes;
                    if (d.patch) {
                        ++*ok;
                        for (const auto& part : {s90es::make_bulk_header(device(), b.bank, std::uint8_t(i)), d.patch->to_messages(device()), s90es::make_bulk_footer(device(), b.bank, std::uint8_t(i))})
                            all->insert(all->end(), part.begin(), part.end());
                    } else {
                        out(QStringLiteral("- %1 %2: %3").arg(q(b.name)).arg(i + 1).arg(d.error));
                    }
                    n();
                });
            });
        steps.push_back([this, b, all, ok, t0, summary, missing](Next n) {
            saveSyx(QStringLiteral("backup_") + q(b.name), *all);
            *missing += b.count - *ok;
            out(QStringLiteral("- %1: %2/%3 in %4 s").arg(q(b.name)).arg(*ok).arg(b.count).arg((clock_.elapsed() - *t0) / 1000.0, 0, 'f', 1));
            *summary << QStringLiteral("%1 %2/%3").arg(q(b.name)).arg(*ok).arg(b.count);
            n();
        });
    }
    seq(std::move(steps), [this, summary, missing, bytes, began, done] {
        const double s = (clock_.elapsed() - began) / 1000.0;
        record(QStringLiteral("B4"), tr("Safety copy of the user memory"), *missing ? QStringLiteral("partial") : QStringLiteral("ok"),
               QStringLiteral("%1; %2 KB in %3 s (%4 bytes/s); data/backup_*.syx").arg(summary->join(QStringLiteral(", "))).arg(*bytes / 1024)
                   .arg(s, 0, 'f', 0).arg(s > 0 ? qint64(double(*bytes) / s) : 0));
        done();
    });
}

void ProbeController::b5(Next done) {
    auto values = std::make_shared<QList<int>>();
    auto readArp = [this, values](Next n) {
        const Bytes req{0xF0, 0x43, std::uint8_t(0x30 | device()), 0x7F, 0x01, 0x40, 0x70, 0x16, 0xF7};
        exchange(req, [](ByteView m) { return m.size() == 10 && m[0] == 0xF0 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[5] == 0x40 && m[6] == 0x70 && m[7] == 0x16; }, 1500,
                 [values, n](std::optional<Bytes> r, qint64) { values->append(r ? int((*r)[8]) : -1); n(); });
    };
    seq({
        [this](Next n) { modeChange(0); programChange(63, 0, 0); wait(800, n); },
        readArp,
        [this](Next n) { ask(tr("Press ARPEGGIO on the instrument (it changes state), then Next."), {tr("Next"), tr("Skip")}, [n](int, QString) { n(); }); },
        readArp,
    }, [this, values, done] {
        const bool answers = values->size() == 2 && (*values)[0] >= 0 && (*values)[1] >= 0;
        record(QStringLiteral("B5"), tr("Parameter Request (ARPEGGIO)"), answers ? ((*values)[0] != (*values)[1] ? QStringLiteral("ok") : QStringLiteral("partial")) : QStringLiteral("ko"),
               !answers ? QStringLiteral("no answer to the Parameter Request") : (*values)[0] != (*values)[1]
                   ? QStringLiteral("answers and follows ARPEGGIO (%1 → %2)").arg((*values)[0]).arg((*values)[1])
                   : QStringLiteral("answers, but the value did not change pressing ARPEGGIO"));
        done();
    });
}

// =====================================================================================================
// C Voce corrente e selezione

void ProbeController::cFollow(const QString& id, const QString& title, PatchKind k, const QString& where, Next done) {
    // L'app segue lo strumento come di solito (letture automatiche accese): si misura anche quanto ci
    // mette a mostrare la scelta fatta sullo strumento (ultimo Program Change ricevuto → lettura finita)
    out(QStringLiteral("| Round | On the display | Edit buffer | Same | App shows | App time (ms) | Plausibility |\n| --- | --- | --- | --- | --- | --- | --- |"));
    auto match = std::make_shared<int>(0), asked = std::make_shared<int>(0), appOk = std::make_shared<int>(0);
    std::vector<Step> steps;
    for (int round = 1; round <= 2; ++round) {
        auto shown = std::make_shared<QString>();
        auto lastPc = std::make_shared<qint64>(-1);
        auto appRead = std::make_shared<qint64>(-1);
        auto conn = std::make_shared<QMetaObject::Connection>();
        steps.push_back([this, where, round, shown, lastPc, appRead, conn](Next n) {
            midi_->setProbing(false, false);
            *conn = connect(midi_, &MidiController::currentPatchRead, this, [this, appRead] { *appRead = clock_.elapsed(); });
            midi_->setProbeTap([this, lastPc](bool o, ByteView m, qint64) {
                onTap(o, m, clock_.elapsed());
                if (!o && !m.empty() && (m[0] & 0xF0) == 0xC0) *lastPc = clock_.elapsed();
            });
            ask(where + (round > 1 ? tr(" Choose another one, better from another bank.") : QString()) + tr("\nThen write the name shown on the display and press Read."),
                {tr("Read"), tr("Skip")}, [shown, n](int c, QString t) { *shown = c == 0 ? t : QStringLiteral("-"); n(); }, tr("name on the display"), true);
        });
        steps.push_back([this](Next n) { wait(2500, n); });   // il tempo dell'app per allinearsi
        steps.push_back([this, id, k, round, shown, lastPc, appRead, conn, match, asked, appOk](Next n) {
            disconnect(*conn);
            midi_->setProbeTap([this](bool o, ByteView m, qint64) { onTap(o, m, clock_.elapsed()); });
            midi_->setProbing(true, false);
            const auto& cur = midi_->currentPatch();
            const QString appName = cur ? q(cur->name()) : QString();
            const qint64 appMs = *lastPc >= 0 && *appRead >= *lastPc ? *appRead - *lastPc : -1;
            AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.alignment"),
                          {{QStringLiteral("test"), id}, {QStringLiteral("round"), round}, {QStringLiteral("ms"), appMs}, {QStringLiteral("app_name"), appName}});
            dump(k, sm::edit_buffer_bank(k), 0, 4000, [this, id, round, shown, appName, appMs, match, asked, appOk, n](const Dump& d) {
                const QString got = d.patch ? q(d.patch->name()) : d.error;
                const bool same = d.patch && sameName(*shown, got);
                if (*shown != QStringLiteral("-") && !shown->isEmpty()) { ++*asked; *match += same; }
                *appOk += d.patch && appName == got;
                if (d.patch) saveSyx(QStringLiteral("%1_round%2").arg(id).arg(round), d.patch->to_messages(device()));
                out(QStringLiteral("| %1 | %2 | %3 | %4 | %5 | %6 | %7 |").arg(round).arg(*shown, got, *shown == QStringLiteral("-") ? QStringLiteral("—") : same ? QStringLiteral("yes") : QStringLiteral("**no**"),
                        appName, appMs >= 0 ? QString::number(appMs) : QStringLiteral("—"), d.patch ? plausText(plausibility(*d.patch)) : QString()));
                n();
            });
        });
    }
    seq(std::move(steps), [this, id, title, match, asked, appOk, done] {
        record(id, title, !*asked ? QStringLiteral("info") : *match == *asked && *appOk == 2 ? QStringLiteral("ok") : *match ? QStringLiteral("partial") : QStringLiteral("ko"),
               QStringLiteral("%1/%2 names as on the display; the app showed the same patch %3/2 times").arg(*match).arg(*asked).arg(*appOk));
        done();
    });
}

void ProbeController::c3(Next done) {
    auto shown = std::make_shared<QString>();
    auto perf = std::make_shared<Dump>(), voice = std::make_shared<Dump>();
    seq({
        [this, shown](Next n) {
            ask(tr("On the instrument switch to PERFORM and choose a performance. Write its name and press Read."), {tr("Read"), tr("Skip")},
                [shown, n](int, QString t) { *shown = t; n(); }, tr("name on the display"), true);
        },
        [this, perf](Next n) { dump(PatchKind::Performance, sm::edit_buffer_bank(PatchKind::Performance), 0, 3000, [perf, n](const Dump& d) { *perf = d; n(); }); },
        [this, voice](Next n) { dump(PatchKind::NormalVoice, sm::edit_buffer_bank(PatchKind::NormalVoice), 0, 2000, [voice, n](const Dump& d) { *voice = d; n(); }); },
    }, [this, shown, perf, voice, done] {
        out(QStringLiteral("- Performance edit buffer: %1").arg(perf->patch ? q(perf->patch->name()) + QStringLiteral(" — ") + plausText(plausibility(*perf->patch)) : perf->error));
        out(QStringLiteral("- Voice edit buffer (in PERFORM): %1").arg(voice->patch ? q(voice->patch->name()) : voice->error));
        if (perf->patch) saveSyx(QStringLiteral("C3_performance"), perf->patch->to_messages(device()));
        const bool m = perf->patch && sameName(*shown, q(perf->patch->name()));
        record(QStringLiteral("C3"), tr("Edit buffers in PERFORM"), shown->isEmpty() ? QStringLiteral("info") : m ? QStringLiteral("ok") : QStringLiteral("ko"),
               QStringLiteral("performance %1%2; voice edit buffer %3").arg(perf->patch ? QStringLiteral("«") + q(perf->patch->name()) + QStringLiteral("»") : QStringLiteral("not read"),
                   shown->isEmpty() ? QString() : m ? QStringLiteral(" as on the display") : QStringLiteral(" different from the display («%1»)").arg(*shown),
                   voice->patch ? QStringLiteral("answers («%1»)").arg(q(voice->patch->name())) : QStringLiteral("does not answer")));
        done();
    });
}

void ProbeController::c4(Next done) {
    struct T { const char* name; int msb, lsb; std::uint8_t bank; int n; PatchKind k; };
    static const T ts[] = {{"PRE1 001", 63, 0, 0x00, 0, PatchKind::NormalVoice}, {"PRE1 006", 63, 0, 0x00, 5, PatchKind::NormalVoice}, {"PRE3 010", 63, 2, 0x02, 9, PatchKind::NormalVoice},
                           {"USER1 001", 63, 8, 0x08, 0, PatchKind::NormalVoice}, {"GM 001", 0, 0, 0x06, 0, PatchKind::NormalVoice}, {"DR PRE 01", 63, 32, 0x20, 0, PatchKind::DrumKit}};
    out(QStringLiteral("| Selection | Memory | Edit buffer after the Program Change | Same |\n| --- | --- | --- | --- |"));
    auto ok = std::make_shared<int>(0);
    std::vector<Step> steps{[this](Next n) { modeChange(0); wait(300, n); }};
    for (const auto& t : ts) {
        auto mem = std::make_shared<Dump>();
        steps.push_back([this, t, mem](Next n) { dump(t.k, t.bank, std::uint8_t(t.n), 4000, [mem, n](const Dump& d) { *mem = d; n(); }); });
        steps.push_back([this, t](Next n) { programChange(t.msb, t.lsb, t.n); wait(400, n); });
        steps.push_back([this, t, mem, ok](Next n) {
            dump(t.k, sm::edit_buffer_bank(t.k), 0, 4000, [this, t, mem, ok, n](const Dump& d) {
                const bool same = mem->patch && d.patch && mem->patch->data() == d.patch->data();
                *ok += same;
                out(QStringLiteral("| %1 | %2 | %3 | %4 |").arg(q(t.name), mem->patch ? q(mem->patch->name()) : mem->error, d.patch ? q(d.patch->name()) : d.error,
                                                               same ? QStringLiteral("yes") : QStringLiteral("**no**")));
                n();
            });
        });
    }
    seq(std::move(steps), [this, ok, done] {
        record(QStringLiteral("C4"), tr("Program Change in VOICE"), *ok == 6 ? QStringLiteral("ok") : *ok ? QStringLiteral("partial") : QStringLiteral("ko"),
               QStringLiteral("%1/6 edit buffers equal to the memory after Bank Select and Program Change").arg(*ok));
        done();
    });
}

void ProbeController::c5(Next done) {
    struct T { const char* mode; int code; PatchKind k; std::uint8_t mem; };
    static const T ts[] = {{"PERFORM", 1, PatchKind::Performance, 0x40}, {"MULTI", 3, PatchKind::Multi, 0x41}, {"MASTER", 4, PatchKind::Master, 0x70}};
    out(QStringLiteral("| Mode | Program 003 | Edit buffer = memory | Display |\n| --- | --- | --- | --- |"));
    auto ok = std::make_shared<int>(0);
    auto details = std::make_shared<QStringList>();
    std::vector<Step> steps;
    for (const auto& t : ts) {
        auto mem = std::make_shared<Dump>();
        auto same = std::make_shared<bool>(false);
        steps.push_back([this, t, mem](Next n) { dump(t.k, t.mem, 2, 4000, [mem, n](const Dump& d) { *mem = d; n(); }); });
        steps.push_back([this, t](Next n) {
            modeChange(t.code);
            wait(300, [this, t, n] {
                if (t.k == PatchKind::Master) send(sm::make_parameter_change(device(), {0x0A, 0x00, 0x00}, Bytes{2}));
                else programChange(63, t.k == PatchKind::Multi ? 65 : 64, 2);
                wait(500, n);
            });
        });
        steps.push_back([this, t, mem, same](Next n) {
            dump(t.k, sm::edit_buffer_bank(t.k), 0, 4000, [mem, same, n](const Dump& d) { *same = mem->patch && d.patch && mem->patch->data() == d.patch->data(); n(); });
        });
        steps.push_back([this, t, mem, same, ok, details](Next n) {
            ask(tr("On the display, in %1: which program is shown (number and name)?").arg(q(t.mode)), {tr("Next"), tr("Skip")},
                [this, t, mem, same, ok, details, n](int, QString shown) {
                    *ok += *same;
                    *details << QStringLiteral("%1 %2").arg(q(t.mode), *same ? QStringLiteral("yes") : QStringLiteral("no"));
                    out(QStringLiteral("| %1 | 003 %2 | %3 | %4 |").arg(q(t.mode), mem->patch ? q(mem->patch->name()) : mem->error,
                                                                           *same ? QStringLiteral("yes") : QStringLiteral("**no**"), shown));
                    n();
                }, tr("e.g. 003 name"), true);
        });
    }
    steps.push_back([this](Next n) { modeChange(0); wait(300, n); });
    seq(std::move(steps), [this, ok, details, done] {
        record(QStringLiteral("C5"), tr("Program choice in PERFORM, MULTI, MASTER"), *ok == 3 ? QStringLiteral("ok") : *ok ? QStringLiteral("partial") : QStringLiteral("ko"), details->join(QStringLiteral("; ")));
        done();
    });
}

// =====================================================================================================
// D Dati di fabbrica

void ProbeController::d1(Next done) {
    struct Bank { const char* name; PatchKind k; std::uint8_t bank; int count; };
    static const Bank banks[] = {{"PRE1", PatchKind::NormalVoice, 0x00, 128}, {"PRE2", PatchKind::NormalVoice, 0x01, 32}, {"DR PRE", PatchKind::DrumKit, 0x20, 16}};
    auto outside = std::make_shared<std::map<QString, std::pair<int, std::set<int>>>>();
    auto sustain = std::make_shared<std::map<int, int>>();
    auto read = std::make_shared<int>(0);
    std::vector<Step> steps;
    for (const auto& b : banks) {
        auto all = std::make_shared<Bytes>();
        for (int n = 0; n < b.count; ++n)
            steps.push_back([this, b, n, all, outside, sustain, read](Next next) {
                status_ = QStringLiteral("D1 %1: %2/%3").arg(q(b.name)).arg(n + 1).arg(b.count);
                emit changed();
                dump(b.k, b.bank, std::uint8_t(n), 4000, [this, b, all, outside, sustain, read, next](const Dump& d) {
                    if (d.patch) {
                        ++*read;
                        auto m = d.patch->to_messages(device());
                        all->insert(all->end(), m.begin(), m.end());
                        for (const auto& prm : pr::all()) {
                            if (prm.control == pr::Control::Reserved || pr::patch_kind(prm.area) != b.k || pr::effect_slot(prm)) continue;
                            auto insts = prm.per_instance ? pr::instances(prm.area) : std::vector<int>{0};
                            for (int i : insts) {
                                if (!pr::offset(prm, i) || !pr::relevant(*d.patch, prm, i)) continue;
                                const int v = pr::get(*d.patch, prm, i);
                                if (v < pr::minimum(prm) || v > pr::maximum(prm)) {
                                    auto& o = (*outside)[q(prm.id) + QLatin1Char(' ') + q(prm.name)];
                                    ++o.first;
                                    o.second.insert(v);
                                }
                            }
                        }
                        const auto* sus = pr::find("41xx3E");
                        const auto* esw = pr::find("41xx00");
                        if (b.k == PatchKind::NormalVoice && sus && esw)
                            for (int e = 0; e < 4; ++e)
                                if (pr::get(*d.patch, *esw, e)) ++(*sustain)[pr::get(*d.patch, *sus, e)];
                    }
                    next();
                });
            });
        steps.push_back([this, b, all](Next n) { saveSyx(QStringLiteral("factory_") + q(b.name).replace(QLatin1Char(' '), QLatin1Char('_')), *all); n(); });
    }
    seq(std::move(steps), [this, outside, sustain, read, done] {
        out(QStringLiteral("- Read %1/176 programs (data/factory_*.syx)\n\n**Parameters with values out of the catalogue range**").arg(*read));
        if (outside->empty()) out(QStringLiteral("    none"));
        for (const auto& [k, v] : *outside) {
            QStringList vals;
            for (int x : v.second) if (vals.size() < 8) vals << QString::number(x);
            out(QStringLiteral("    %1: %2 times, values %3").arg(k).arg(v.first).arg(vals.join(QStringLiteral(", "))));
        }
        QStringList hist;
        for (const auto& [v, c] : *sustain) hist << QStringLiteral("%1×%2").arg(v).arg(c);
        out(QStringLiteral("\n**AEG Sustain Time in the Elements on**: %1").arg(hist.join(QStringLiteral(", "))));
        record(QStringLiteral("D1"), tr("Factory values"), *read ? (outside->empty() ? QStringLiteral("ok") : QStringLiteral("partial")) : QStringLiteral("ko"),
               QStringLiteral("%1 programs read; %2 parameters out of range; AEG Sustain Time: %3").arg(*read).arg(outside->size()).arg(hist.join(QStringLiteral(", "))));
        done();
    });
}

// =====================================================================================================
// E Pannello

void ProbeController::e1(Next done) {
    struct Action { QString title, todo; };
    const std::vector<Action> actions = {
        {tr("Keyboard"), tr("Play a few notes, soft and loud.")},
        {tr("Pitch bend and modulation"), tr("Move the pitch bend wheel, then the modulation wheel.")},
        {tr("Program change"), tr("In VOICE mode change voice with the Bank, Group and Number keys, and with the data dial.")},
        {tr("Mode change"), tr("Go from VOICE to PERFORM, then MULTI, MASTER and back to VOICE.")},
        {tr("Control sliders PAN/SEND"), tr("Turn on the PAN/SEND control function and move the four sliders.")},
        {tr("Control sliders TONE"), tr("Turn on TONE and move the four sliders.")},
        {tr("Control sliders ASSIGN"), tr("Turn on ASSIGN (press PAN/SEND again) and move the four sliders.")},
        {tr("Control sliders ARP FX and MEF"), tr("Turn on ARP FX and move the sliders; then MEF (press ARP FX again) and move the sliders.")},
        {tr("Control sliders EQ and VOLUME"), tr("Turn on EQ and move the sliders; then VOLUME and move the sliders.")},
        {tr("ARPEGGIO"), tr("Press ARPEGGIO to turn it on and play a note; then turn it off.")},
        {tr("EFFECT BYPASS"), tr("Press EFFECT BYPASS twice.")},
        {tr("MUTE and SOLO"), tr("In PERFORM, press MUTE and then a Number key; repeat to remove it.")},
        {tr("Edit of a parameter"), tr("In VOICE mode press EDIT and change any parameter (for example the Cutoff) with the data dial.")},
        {tr("Pedals and other controls"), tr("If there are pedals (sustain, foot controller), use them.")},
    };
    auto sum = std::make_shared<QStringList>();
    std::vector<Step> steps;
    for (const auto& a : actions)
        steps.push_back([this, a, sum](Next n) {
            listen(QStringLiteral("%1 — %2").arg(a.title, a.todo), [this, a, sum, n](std::vector<Heard> got) {
                out(QStringLiteral("**%1**: %2 messages").arg(a.title).arg(got.size()));
                int shown = 0;
                for (const auto& h : got) {
                    if (shown++ >= 40) { out(QStringLiteral("    … %1 more (all in traffic.log)").arg(got.size() - 40)); break; }
                    out(QStringLiteral("    %1 ms  %2    [%3]").arg(h.t).arg(describe(ByteView(h.m.data(), h.m.size())), hex(ByteView(h.m.data(), h.m.size()), 24)));
                }
                *sum << QStringLiteral("%1 %2").arg(a.title).arg(got.size());
                n();
            });
        });
    seq(std::move(steps), [this, sum, done] {
        record(QStringLiteral("E1"), tr("Messages from the panel"), QStringLiteral("info"), sum->join(QStringLiteral("; ")));
        done();
    });
}

void ProbeController::e2(Next done) {
    listen(tr("In VOICE mode, on the same voice: [JOB] → BULK (Bulk Dump) → run it. Wait for the end of the transfer, then press Done."), [this, done](std::vector<Heard> got) {
        Bytes stream, cur, last;
        bool open = false;
        for (const auto& h : got) {
            stream.insert(stream.end(), h.m.begin(), h.m.end());
            auto d = s90es::parse_bulk_dump(ByteView(h.m.data(), h.m.size()));
            if (!d) continue;
            if (d->addr.hi == 0x0E) { cur.clear(); open = true; continue; }
            if (d->addr.hi == 0x0F) { if (open) last = cur; open = false; continue; }
            if (open) cur.insert(cur.end(), h.m.begin(), h.m.end());
        }
        saveSyx(QStringLiteral("bulk_from_instrument"), stream);
        if (got.empty()) { record(QStringLiteral("E2"), tr("Bulk Dump started on the instrument"), QStringLiteral("ko"), QStringLiteral("no message received")); done(); return; }
        std::optional<s90es::Patch> p;
        QString err;
        try { p = s90es::Patch::from_messages(PatchKind::NormalVoice, last.empty() ? ByteView(cur.data(), cur.size()) : ByteView(last.data(), last.size())); }
        catch (const std::exception& e) { err = QString::fromUtf8(e.what()); }
        if (!p) { record(QStringLiteral("E2"), tr("Bulk Dump started on the instrument"), QStringLiteral("partial"), QStringLiteral("%1 messages, not a voice: %2").arg(got.size()).arg(err)); done(); return; }
        const int count = int(got.size());
        dump(PatchKind::NormalVoice, 0x0F, 0, 3000, [this, p, count, done](const Dump& d) {
            record(QStringLiteral("E2"), tr("Bulk Dump started on the instrument"), QStringLiteral("ok"),
                   QStringLiteral("%1 messages; voice «%2»%3").arg(count).arg(q(p->name()),
                       d.patch ? (d.patch->data() == p->data() ? QStringLiteral(", same as the edit buffer") : QStringLiteral(", **different** from the edit buffer")) : QString()));
            done();
        });
    });
}

// =====================================================================================================
// F Scritture (con ripristino)

void ProbeController::f1(Next done) {
    struct T { const char* id; int mode; };
    static const T ts[] = {{"400001", 0}, {"41xx3E", 0}, {"41xx0C", 0}, {"37xx10", 3}, {"360034", 3}};
    out(QStringLiteral("| Parameter | Before | Written | Read back | Result | Restore |\n| --- | --- | --- | --- | --- | --- |"));
    auto ok = std::make_shared<int>(0), restored = std::make_shared<int>(0), count = std::make_shared<int>(0);
    auto skipped = std::make_shared<bool>(false);
    std::vector<Step> steps{[this, skipped](Next n) {
        ask(tr("F1 writes into the edit buffer (not the memory): it changes a parameter, reads it back and puts the edit buffer back. Turn the volume down. Go on?"),
            {tr("Go on"), tr("Skip")}, [skipped, n](int c, QString) { *skipped = c != 0; n(); });
    }};
    for (const auto& t : ts) {
        auto before = std::make_shared<Dump>();
        auto nv = std::make_shared<int>(0);
        auto got = std::make_shared<int>(-1);
        steps.push_back([this, t, before, skipped](Next n) {
            const auto* p = pr::find(t.id);
            if (*skipped || !p || !pr::patch_kind(p->area)) { n(); return; }
            modeChange(t.mode);
            wait(400, [this, p, before, n] { const auto k = *pr::patch_kind(p->area); dump(k, sm::edit_buffer_bank(k), 0, 4000, [before, n](const Dump& d) { *before = d; n(); }); });
        });
        steps.push_back([this, t, before, nv, got, skipped](Next n) {
            const auto* p = pr::find(t.id);
            if (*skipped || !p || !before->patch) { n(); return; }
            const int old = pr::get(*before->patch, *p, 0);
            *nv = old < pr::maximum(*p) ? old + 1 : old - 1;
            mark(QStringLiteral("Parameter Change ") + q(t.id));
            send(sm::make_parameter_change(device(), pr::address(*p, 0), pr::encode(*p, *nv)));
            wait(300, [this, p, got, n] {
                const auto k = *pr::patch_kind(p->area);
                dump(k, sm::edit_buffer_bank(k), 0, 4000, [p, got, n](const Dump& d) { *got = d.patch ? pr::get(*d.patch, *p, 0) : -1; n(); });
            });
        });
        steps.push_back([this, t, before, nv, got, ok, restored, count, skipped](Next n) {
            const auto* p = pr::find(t.id);
            if (*skipped) { n(); return; }
            if (!p || !before->patch) { out(QStringLiteral("| %1 | %2 | | | | |").arg(q(t.id), before->error)); n(); return; }
            auto e = midi_->service().send_edit_buffer(*before->patch, [this, t, p, before, nv, got, ok, restored, count, n](const s90es::Message&) {
                wait(300, [this, t, p, before, nv, got, ok, restored, count, n] {
                    const auto k = *pr::patch_kind(p->area);
                    dump(k, sm::edit_buffer_bank(k), 0, 4000, [this, t, p, before, nv, got, ok, restored, count, n](const Dump& d) {
                        QString diff;
                        const bool back = d.patch && sameSettings(*d.patch, *before->patch, &diff);
                        ++*count;
                        *ok += *got == *nv;
                        *restored += back;
                        out(QStringLiteral("| %1 %2 | %3 | %4 | %5 | %6 | %7 |").arg(q(t.id), q(p->name)).arg(pr::get(*before->patch, *p, 0)).arg(*nv).arg(*got)
                                .arg(*got == *nv ? QStringLiteral("ok") : QStringLiteral("**different**"), back ? QStringLiteral("ok") : QStringLiteral("**no** ") + diff));
                        n();
                    });
                });
            }, midi_->now());
            if (!e.empty()) n();
        });
    }
    steps.push_back([this](Next n) { modeChange(0); wait(300, n); });
    seq(std::move(steps), [this, ok, restored, count, skipped, done] {
        if (*skipped) record(QStringLiteral("F1"), tr("Parameter Change on the edit buffer"), QStringLiteral("skipped"), QStringLiteral("not allowed"));
        else record(QStringLiteral("F1"), tr("Parameter Change on the edit buffer"), *ok == *count && *restored == *count && *count ? QStringLiteral("ok") : QStringLiteral("partial"),
                    QStringLiteral("%1/%2 read back with the written value; %3/%2 edit buffers put back").arg(*ok).arg(*count).arg(*restored));
        done();
    });
}

void ProbeController::f2(Next done) {
    auto pos = std::make_shared<int>(127);
    auto orig = std::make_shared<Dump>();
    auto err1 = std::make_shared<QString>(), err2 = std::make_shared<QString>();
    auto skipped = std::make_shared<bool>(false);
    auto store = [this](const s90es::Patch& p, int n, std::shared_ptr<QString> err, Next next) {
        auto e = midi_->service().store(p, 0x09, std::uint8_t(n), false, [err, next](const s90es::Message& m) { *err = q(m.key); next(); }, midi_->now());
        if (!e.empty()) { *err = q(e.key); next(); }
    };
    seq({
        [this, pos, skipped](Next n) {
            ask(tr("F2 WRITES into the user memory, on one test position of USER2, then puts it back. Which position (1-128)?"), {tr("Write and restore"), tr("Skip")},
                [pos, skipped, n](int c, QString t) { *skipped = c != 0; if (!t.isEmpty()) *pos = std::clamp(t.toInt(), 1, 128) - 1; n(); }, QStringLiteral("128"), true);
        },
        [this, pos, orig, skipped](Next n) { if (*skipped) { n(); return; } dump(PatchKind::NormalVoice, 0x09, std::uint8_t(*pos), 4000, [orig, n](const Dump& d) { *orig = d; n(); }); },
        [this, pos, orig, err1, skipped, store](Next n) {
            if (*skipped || !orig->patch) { n(); return; }
            saveSyx(QStringLiteral("F2_original_USER2_%1").arg(*pos + 1), orig->patch->to_messages(device()));
            auto test = *orig->patch;
            test.set_name("PROBE TEST");
            mark(QStringLiteral("Test Store"));
            store(test, *pos, err1, n);
        },
        [this, pos, orig, err2, skipped, store](Next n) { if (*skipped || !orig->patch) { n(); return; } mark(QStringLiteral("Restore")); store(*orig->patch, *pos, err2, n); },
    }, [this, pos, orig, err1, err2, skipped, done] {
        if (*skipped) { record(QStringLiteral("F2"), tr("Store on a test position"), QStringLiteral("skipped"), QStringLiteral("not allowed")); done(); return; }
        if (!orig->patch) { record(QStringLiteral("F2"), tr("Store on a test position"), QStringLiteral("ko"), QStringLiteral("reading the position failed: ") + orig->error); done(); return; }
        dump(PatchKind::NormalVoice, 0x09, std::uint8_t(*pos), 4000, [this, pos, orig, err1, err2, done](const Dump& d) {
            const bool back = d.patch && d.patch->data() == orig->patch->data();
            record(QStringLiteral("F2"), tr("Store on a test position"), err1->isEmpty() && back ? QStringLiteral("ok") : QStringLiteral("ko"),
                   QStringLiteral("USER2 %1: write and verification %2; restore %3%4").arg(*pos + 1).arg(err1->isEmpty() ? QStringLiteral("ok") : *err1,
                       err2->isEmpty() ? QStringLiteral("ok") : *err2, back ? QStringLiteral(", position same as the original") : QStringLiteral(", **position different from the original**: see data/")));
            done();
        });
    });
}

// F5 (21/12/2026): una voce memorizzata dall'app resta dopo lo spegnimento? Segnalazione di un utente:
// la voce memorizzata spariva riaccendendo lo strumento, anche trasmettendo il banco intero. Il Data List
// non dice quando lo strumento scrive nella memoria permanente (Flash ROM). Ipotesi da osservare: dopo i
// dati serve un Bulk vuoto all'indirizzo 11 00 00, non documentato, seguito da un'attesa di qualche
// secondo. Prima fase: Store come oggi, spegnere e riaccendere, rileggere. Seconda fase (solo se la voce
// è sparita): Store, poi 11 00 00, spegnere e riaccendere, rileggere. Alla fine la posizione torna com'era.
void ProbeController::f5(Next done) {
    auto pos = std::make_shared<int>(127);
    auto orig = std::make_shared<Dump>(), after1 = std::make_shared<Dump>(), after2 = std::make_shared<Dump>();
    auto err = std::make_shared<QString>();
    auto skipped = std::make_shared<bool>(false);
    auto shown = std::make_shared<QString>();
    auto kept1 = std::make_shared<int>(-1), kept2 = std::make_shared<int>(-1);  // -1 non provato, 0 no, 1 sì
    auto test = std::make_shared<std::optional<s90es::Patch>>();
    auto store = [this, pos, err](const s90es::Patch& p, Next next) {
        // forzato: dopo una riaccensione la connessione può risultare instabile per poco e lo Store veniva
        // rifiutato senza che il test se ne accorgesse (23/12/2026: fase 2 con 10 00 00 e 11 00 00 di fila)
        auto e = midi_->service().store(p, 0x09, std::uint8_t(*pos), true, [err, next](const s90es::Message& m) { if (!m.empty()) *err = q(m.key); next(); }, midi_->now());
        if (!e.empty()) { *err = q(e.key); next(); }
    };
    // Come la «Multiple Bulk Control» dei file di definizione dei Voice/Multi Part Editor Yamaha:
    // 10 00 00 prima dei dati, 11 00 00 dopo, poi WaitTime=2350 ms
    auto open = [this] {
        mark(QStringLiteral("Bulk 10 00 00 (empty)"));
        send(s90es::make_bulk_dump(device(), {0x10, 0x00, 0x00}, {}));
    };
    auto commit = [this](Next n) {
        mark(QStringLiteral("Bulk 11 00 00 (empty)"));
        send(s90es::make_bulk_dump(device(), {0x11, 0x00, 0x00}, {}));
        wait(3000, n);
    };
    auto powerCycle = [this](Next n) {
        powerOff_ = true;
        ask(tr("Switch the instrument OFF, wait 10 seconds, switch it ON again and wait for the usual screen. When the app shows it online again, press Continue."),
            {tr("Continue")}, [this, n](int, QString) {
                // Se non è ancora in linea si aspetta fino a 60 s che la connessione torni da sola
                auto tries = std::make_shared<int>(0);
                auto check = std::make_shared<std::function<void()>>();
                *check = [this, n, tries, check] {
                    if (!running_) return;
                    if (midi_->online() || ++*tries > 120) {
                        powerOff_ = false;
                        if (!midi_->online()) { out(QStringLiteral("\n**The instrument did not come back online.**")); finish(true, tr("The instrument did not come back online.")); return; }
                        mark(QStringLiteral("instrument back online"));
                        wait(1500, n);   // il tempo di finire l'avvio
                        return;
                    }
                    wait(500, *check);
                };
                (*check)();
            });
    };
    auto readBack = [this, pos](std::shared_ptr<Dump> into, Next n) {
        dump(PatchKind::NormalVoice, 0x09, std::uint8_t(*pos), 6000, [into, n](const Dump& d) { *into = d; n(); });
    };
    auto isTest = [](const Dump& d) { return d.patch && QString::fromStdString(d.patch->name()).trimmed() == QStringLiteral("F5 KEPT"); };
    seq({
        [this, pos, skipped](Next n) {
            ask(tr("F5 WRITES into the user memory, on one test position of USER2, and asks you to switch the instrument off and on (once or twice). At the end the position is put back. Which position (1-128)?"),
                {tr("Write and test"), tr("Skip")},
                [pos, skipped, n](int c, QString t) { *skipped = c != 0; if (!t.isEmpty()) *pos = std::clamp(t.toInt(), 1, 128) - 1; n(); }, QStringLiteral("128"), true);
        },
        [this, pos, orig, skipped](Next n) { if (*skipped) { n(); return; } dump(PatchKind::NormalVoice, 0x09, std::uint8_t(*pos), 4000, [orig, n](const Dump& d) { *orig = d; n(); }); },
        [this, pos, orig, test, skipped, store](Next n) {
            if (*skipped || !orig->patch) { n(); return; }
            saveSyx(QStringLiteral("F5_original_USER2_%1").arg(*pos + 1), orig->patch->to_messages(device()));
            *test = *orig->patch;
            (*test)->set_name("F5 KEPT");
            mark(QStringLiteral("Store as today (no 11 00 00)"));
            store(**test, [this, n] { wait(3000, n); });
        },
        [this, orig, skipped, powerCycle](Next n) { if (*skipped || !orig->patch) { n(); return; } powerCycle(n); },
        [this, orig, after1, skipped, readBack](Next n) { if (*skipped || !orig->patch) { n(); return; } readBack(after1, n); },
        [this, orig, after1, kept1, kept2, err, test, skipped, store, open, commit, shown, isTest](Next n) {
            if (*skipped || !orig->patch) { n(); return; }
            *kept1 = isTest(*after1) ? 1 : 0;
            if (*kept1 == 1 || !after1->patch) { n(); return; }   // già conservata, o strumento non raggiungibile
            mark(QStringLiteral("10 00 00, Store again, then 11 00 00"));
            err->clear();
            open();
            store(**test, [this, err, kept2, commit, shown, n] {
                // Store non riuscito: la fase 2 non è stata fatta, niente 11 00 00 e niente secondo spegnimento
                if (!err->isEmpty()) { *kept2 = -2; send(s90es::make_bulk_dump(device(), {0x11, 0x00, 0x00}, {})); n(); return; }
                commit([this, shown, n] {
                    ask(tr("What did the instrument's display show in the last seconds (for example “Please keep power on”, “Executing…”, nothing)?"),
                        {tr("Continue")}, [shown, n](int, QString t) { *shown = t; n(); }, tr("message on the display"), true);
                });
            });
        },
        [this, orig, kept1, kept2, after1, skipped, powerCycle](Next n) { if (*skipped || !orig->patch || *kept1 != 0 || !after1->patch || *kept2 == -2) { n(); return; } powerCycle(n); },
        [this, orig, kept1, kept2, after1, after2, skipped, readBack](Next n) { if (*skipped || !orig->patch || *kept1 != 0 || !after1->patch || *kept2 == -2) { n(); return; } readBack(after2, n); },
        [this, orig, kept2, after2, kept1, skipped, isTest, store, open, commit](Next n) {
            if (*skipped || !orig->patch) { n(); return; }
            if (*kept1 == 0 && after2->patch && *kept2 != -2) *kept2 = isTest(*after2) ? 1 : 0;
            mark(QStringLiteral("Restore"));
            if (*kept2 == 1) open();
            store(*orig->patch, [commit, kept2, n] { if (*kept2 == 1) commit(n); else n(); });
        },
    }, [this, pos, orig, after1, after2, kept1, kept2, err, shown, skipped, done] {
        const QString title = tr("Store kept after power off");
        if (*skipped) { record(QStringLiteral("F5"), title, QStringLiteral("skipped"), QStringLiteral("not allowed")); done(); return; }
        if (!orig->patch) { record(QStringLiteral("F5"), title, QStringLiteral("ko"), QStringLiteral("reading the position failed: ") + orig->error); done(); return; }
        auto said = [](const Dump& d) { return d.patch ? QStringLiteral("«") + q(d.patch->name()) + QStringLiteral("»") : d.error; };
        out(QStringLiteral("- USER2 %1, originally %2").arg(*pos + 1).arg(said(*orig)));
        out(QStringLiteral("- Store as today, after power cycle: %1").arg(said(*after1)));
        if (*kept1 == 0) out(QStringLiteral("- 10 00 00 + Store + 11 00 00, after power cycle: %1; display: %2").arg(said(*after2), shown->isEmpty() ? QStringLiteral("—") : *shown));
        if (!err->isEmpty()) out(QStringLiteral("- Store errors: %1").arg(*err));
        const QString res = *kept1 == 1 ? QStringLiteral("ok") : *kept2 == 1 ? QStringLiteral("info") : QStringLiteral("ko");
        const QString summary = *kept1 == 1 ? QStringLiteral("kept after power off with the Store as today")
                              : *kept1 < 0 || !after1->patch ? QStringLiteral("instrument not readable after the power cycle")
                              : *kept2 == -2 ? QStringLiteral("lost with the Store as today; second phase not done (the Store was refused: %1)").arg(*err)
                              : *kept2 == 1 ? QStringLiteral("lost with the Store as today, **kept with 10 00 00 … 11 00 00**")
                              : *kept2 == 0 ? QStringLiteral("**lost** with the Store as today and with 10 00 00 … 11 00 00")
                              : QStringLiteral("lost with the Store as today; second phase not read");
        record(QStringLiteral("F5"), title, res, summary);
        done();
    });
}

void ProbeController::f3(Next done) {
    // Invia (edit buffer) come fanno Invia, l'ascolto dal Librarian e dal catalogo, A/B: PRE1 010 letto
    // dalla memoria, mandato all'edit buffer, riletto; poi l'edit buffer di prima torna com'era
    auto before = std::make_shared<Dump>(), voice = std::make_shared<Dump>(), after = std::make_shared<Dump>();
    auto sendMs = std::make_shared<qint64>(-1);
    seq({
        [this](Next n) { modeChange(0); programChange(63, 0, 0); wait(800, n); },
        [this, before](Next n) { dump(PatchKind::NormalVoice, sm::edit_buffer_bank(PatchKind::NormalVoice), 0, 4000, [before, n](const Dump& d) { *before = d; n(); }); },
        [this, voice](Next n) { dump(PatchKind::NormalVoice, 0x00, 9, 4000, [voice, n](const Dump& d) { *voice = d; n(); }); },
        [this, voice, sendMs](Next n) {
            if (!voice->patch) { n(); return; }
            const qint64 t0 = clock_.elapsed();
            auto e = midi_->service().send_edit_buffer(*voice->patch, [this, t0, sendMs, n](const s90es::Message&) { *sendMs = clock_.elapsed() - t0; wait(300, n); }, midi_->now());
            if (!e.empty()) n();
        },
        [this, after](Next n) { dump(PatchKind::NormalVoice, sm::edit_buffer_bank(PatchKind::NormalVoice), 0, 4000, [after, n](const Dump& d) { *after = d; n(); }); },
        [this, before](Next n) {
            if (!before->patch) { n(); return; }
            auto e = midi_->service().send_edit_buffer(*before->patch, [n](const s90es::Message&) { n(); }, midi_->now());
            if (!e.empty()) n();
        },
    }, [this, voice, after, sendMs, done] {
        QString diff;
        const bool same = voice->patch && after->patch && sameSettings(*after->patch, *voice->patch, &diff);
        record(QStringLiteral("F3"), tr("Send to the edit buffer"), same ? QStringLiteral("ok") : QStringLiteral("ko"),
               QStringLiteral("PRE1 010 «%1» sent in %2 ms (gap %3 ms), read back %4").arg(voice->patch ? q(voice->patch->name()) : voice->error).arg(*sendMs).arg(midi_->sysexGap())
                   .arg(same ? QStringLiteral("the same") : QStringLiteral("**different** ") + (after->patch ? diff : after->error)));
        done();
    });
}

// F4 (18/12/2026): provare un suono del catalogo su una parte del Multi mentre suona un brano, senza
// scrivere in memoria. Data List: 0A 01 00 EDIT PART SELECT (Part 1–16, «Mixing Voice Control»); il
// manuale descrive la Multi Voice Edit ([F5] VCE ED). Ipotesi da verificare: dopo EDIT PART SELECT il
// Bulk della voce nell'edit buffer (0F 00) va alla voce della parte scelta. Si prova sulla parte 2
// (canale 2) con PRE3 010; alla fine torna il Multi di prima.
void ProbeController::f4(Next done) {
    auto shown = std::make_shared<QString>();
    auto multi = std::make_shared<Dump>(), voice = std::make_shared<Dump>(), voiceAfter = std::make_shared<Dump>(), multiAfter = std::make_shared<Dump>();
    auto answer = std::make_shared<int>(-1);
    auto note = std::make_shared<QString>();
    auto play = [this](Next n) {  // tre note e un accordo sul canale 2
        struct E { int at, note, vel; };
        static const E es[] = {{0, 60, 100}, {350, 60, 0}, {400, 64, 100}, {750, 64, 0}, {800, 67, 100}, {1150, 67, 0},
                               {1200, 60, 100}, {1200, 64, 100}, {1200, 67, 100}, {2400, 60, 0}, {2400, 64, 0}, {2400, 67, 0}};
        for (const auto& e : es)
            QTimer::singleShot(e.at, this, [this, e] { send(Bytes{0x91, std::uint8_t(e.note), std::uint8_t(e.vel)}); });
        wait(2700, n);
    };
    seq({
        [this, shown](Next n) {
            ask(tr("On the instrument switch to MULTI and choose a Multi whose part 2 (receive channel 2) has a voice you know. Write the name of part 2's voice; the test plays it, then tries another sound on that part."),
                {tr("Continue"), tr("Skip")}, [shown, n](int, QString t) { *shown = t; n(); }, tr("voice of part 2"), true);
        },
        [this, multi](Next n) { dump(PatchKind::Multi, sm::edit_buffer_bank(PatchKind::Multi), 0, 4000, [multi, n](const Dump& d) { *multi = d; n(); }); },
        [this, voice](Next n) { dump(PatchKind::NormalVoice, 0x02, 9, 4000, [voice, n](const Dump& d) { *voice = d; n(); }); },
        [this](Next n) { mark(QStringLiteral("part 2 before")); n(); },
        play,
        [this](Next n) {
            mark(QStringLiteral("EDIT PART SELECT = part 2"));
            send(sm::make_parameter_change(device(), {0x0A, 0x01, 0x00}, Bytes{0x01}));
            wait(200, n);
        },
        [this, voice](Next n) {
            if (!voice->patch) { n(); return; }
            mark(QStringLiteral("voice edit buffer ← PRE3 010"));
            auto e = midi_->service().send_edit_buffer(*voice->patch, [this, n](const s90es::Message&) { wait(400, n); }, midi_->now());
            if (!e.empty()) n();
        },
        [this](Next n) { mark(QStringLiteral("part 2 after")); n(); },
        play,
        [this, voice, answer, note](Next n) {
            ask(tr("Did part 2 change sound (the test sent PRE3 010 “%1”)?").arg(voice->patch ? q(voice->patch->name()) : QStringLiteral("?")),
                {tr("Yes, part 2 changed"), tr("No, same sound as before"), tr("Something else changed"), tr("Play again")},
                [answer, note, n](int c, QString t) { *answer = c; *note = t; n(); }, tr("what you heard (optional)"), true);
        },
        [this, answer, play](Next n) {
            if (*answer != 3) { n(); return; }
            play([this, answer, n] {
                ask(tr("And now?"), {tr("Yes, part 2 changed"), tr("No, same sound as before"), tr("Something else changed")},
                    [answer, n](int c, QString) { *answer = c; n(); });
            });
        },
        [this, voiceAfter](Next n) { dump(PatchKind::NormalVoice, sm::edit_buffer_bank(PatchKind::NormalVoice), 0, 3000, [voiceAfter, n](const Dump& d) { *voiceAfter = d; n(); }); },
        [this, multiAfter](Next n) { dump(PatchKind::Multi, sm::edit_buffer_bank(PatchKind::Multi), 0, 4000, [multiAfter, n](const Dump& d) { *multiAfter = d; n(); }); },
        [this, multi](Next n) {  // il Multi di prima
            if (!multi->patch) { n(); return; }
            mark(QStringLiteral("Multi edit buffer put back"));
            auto e = midi_->service().send_edit_buffer(*multi->patch, [this, n](const s90es::Message&) { wait(300, n); }, midi_->now());
            if (!e.empty()) n();
        },
    }, [this, shown, multi, voice, voiceAfter, multiAfter, answer, note, done] {
        QString diff;
        const bool ebSame = voice->patch && voiceAfter->patch && sameSettings(*voiceAfter->patch, *voice->patch, &diff);
        const bool multiSame = multi->patch && multiAfter->patch && multi->patch->data() == multiAfter->patch->data();
        out(QStringLiteral("- Multi: %1; part 2 according to the user: %2").arg(multi->patch ? q(multi->patch->name()) : multi->error, shown->isEmpty() ? QStringLiteral("—") : *shown));
        out(QStringLiteral("- Sent: PRE3 010 %1").arg(voice->patch ? QStringLiteral("«") + q(voice->patch->name()) + QStringLiteral("»") : voice->error));
        out(QStringLiteral("- Voice edit buffer read back: %1").arg(voiceAfter->patch ? (ebSame ? QStringLiteral("the voice sent") : QStringLiteral("different: ") + diff) : voiceAfter->error));
        out(QStringLiteral("- Multi edit buffer after: %1").arg(multiAfter->patch ? (multiSame ? QStringLiteral("unchanged") : QStringLiteral("**changed**")) : multiAfter->error));
        if (multi->patch) saveSyx(QStringLiteral("F4_multi_before"), multi->patch->to_messages(device()));
        if (multiAfter->patch) saveSyx(QStringLiteral("F4_multi_after"), multiAfter->patch->to_messages(device()));
        if (!note->isEmpty()) out(QStringLiteral("- Note: %1").arg(*note));
        static const char* said[] = {"part 2 changed", "part 2 unchanged", "something else changed", "played again"};
        record(QStringLiteral("F4"), tr("Sound into a Multi part"),
               *answer == 0 ? QStringLiteral("ok") : *answer < 0 ? QStringLiteral("info") : QStringLiteral("ko"),
               QStringLiteral("EDIT PART SELECT 2 + voice edit buffer: %1; edit buffer %2, Multi %3")
                   .arg(*answer >= 0 ? QString::fromLatin1(said[*answer]) : QStringLiteral("no answer"),
                        ebSame ? QStringLiteral("holds the voice") : QStringLiteral("other"),
                        !multiAfter->patch ? QStringLiteral("not read") : multiSame ? QStringLiteral("unchanged") : QStringLiteral("changed")));
        done();
    });
}

// =====================================================================================================
// H Impostazioni dello strumento (System)

void ProbeController::h1(Next done) {
    struct Blk { const char* name; std::uint8_t mid; int size; };
    static const Blk blocks[] = {{"System", 0x00, 60}, {"Master EQ", 0x20, 20}, {"Master Effect", 0x21, 35}, {"Master Effect sliders", 0x22, 32}};
    auto sys = std::make_shared<std::optional<Bytes>>();
    auto all = std::make_shared<Bytes>();
    auto sum = std::make_shared<QStringList>();
    std::vector<Step> steps;
    for (const auto& b : blocks)
        steps.push_back([this, b, sys, all, sum](Next n) {
            const Bytes req{0xF0, 0x43, std::uint8_t(0x20 | device()), 0x7F, 0x01, 0x00, b.mid, 0x00, 0xF7};
            const std::uint8_t mid = b.mid;
            exchange(req, [mid](ByteView m) { auto d = s90es::parse_bulk_dump(m); return d && d->addr.hi == 0x00 && d->addr.mid == mid; }, 1500,
                     [this, b, sys, all, sum, n](std::optional<Bytes> r, qint64 ms) {
                         std::optional<Bytes> data;
                         if (r) { all->insert(all->end(), r->begin(), r->end()); if (auto d = s90es::parse_bulk_dump(ByteView(r->data(), r->size()))) data = d->data; }
                         if (b.mid == 0x00) *sys = data;
                         out(QStringLiteral("- %1 (00 %2 00): %3").arg(q(b.name)).arg(b.mid, 2, 16, QLatin1Char('0'))
                                 .arg(data ? QStringLiteral("%1 bytes in %2 ms%3").arg(data->size()).arg(ms).arg(int(data->size()) == b.size ? QString() : QStringLiteral(" (expected %1)").arg(b.size)) : QStringLiteral("no answer")));
                         *sum << QStringLiteral("%1 %2").arg(q(b.name), data ? QStringLiteral("yes") : QStringLiteral("no"));
                         n();
                     });
        });
    steps.push_back([this, sys](Next n) {
        if (!*sys) { n(); return; }
        out(QStringLiteral("\n| Parameter | Address | Value |\n| --- | --- | --- |"));
        for (const auto& p : pr::all()) {
            if (p.area != pr::Area::System || p.hi != 0 || p.mid != 0) continue;
            int v = 0;
            bool okv = true;
            for (int i = 0; i < p.size; ++i) {
                const std::size_t at = std::size_t(p.lo) + std::size_t(i);
                if (at >= (*sys)->size()) { okv = false; break; }
                v = p.size == 4 ? (v << 4) | ((**sys)[at] & 0x0F) : (v << 7) | (**sys)[at];
            }
            out(QStringLiteral("| %1 | %2 | %3 |").arg(q(p.name), q(p.id), okv ? q(pr::display(p, v)) + QStringLiteral(" (%1)").arg(v) : QStringLiteral("—")));
        }
        ask(tr("On the instrument: [UTILITY] → [F1] GENERAL. Do Master Tune, Note Shift and Velocity Curve match those in the report?"), {tr("Yes"), tr("No"), tr("Not checked")},
            [this, n](int c, QString) { out(QStringLiteral("- Comparison with the display: %1").arg(c == 0 ? QStringLiteral("same") : c == 1 ? QStringLiteral("**different**") : QStringLiteral("not checked"))); n(); });
    });
    seq(std::move(steps), [this, sys, all, sum, done] {
        if (!all->empty()) saveSyx(QStringLiteral("system"), *all);
        record(QStringLiteral("H1"), tr("Instrument settings (System)"), *sys ? QStringLiteral("ok") : QStringLiteral("ko"), sum->join(QStringLiteral("; ")));
        done();
    });
}

void ProbeController::h2(Next done) {
    // Keyboard Fixed Velocity (conta solo con la curva «fixed»): scritta, riletta e rimessa com'era
    const auto* p = pr::find("000013");
    if (!p) { record(QStringLiteral("H2"), tr("Change of a setting"), QStringLiteral("ko"), QStringLiteral("parameter 000013 not in the catalogue")); done(); return; }
    auto readValue = [this](std::function<void(int)> got) {
        const Bytes req{0xF0, 0x43, std::uint8_t(0x20 | device()), 0x7F, 0x01, 0x00, 0x00, 0x00, 0xF7};
        exchange(req, [](ByteView m) { auto d = s90es::parse_bulk_dump(m); return d && d->addr.hi == 0 && d->addr.mid == 0; }, 1500, [got](std::optional<Bytes> r, qint64) {
            if (!r) { got(-1); return; }
            auto d = s90es::parse_bulk_dump(ByteView(r->data(), r->size()));
            got(d && d->data.size() > 0x13 ? int(d->data[0x13]) : -1);
        });
    };
    auto old = std::make_shared<int>(-1), nv = std::make_shared<int>(-1), got = std::make_shared<int>(-1), back = std::make_shared<int>(-1);
    auto skipped = std::make_shared<bool>(false);
    auto write = [this](int v) { send(Bytes{0xF0, 0x43, std::uint8_t(0x10 | device()), 0x7F, 0x01, 0x00, 0x00, 0x13, std::uint8_t(v), 0xF7}); };
    seq({
        [readValue, old](Next n) { readValue([old, n](int v) { *old = v; n(); }); },
        [this, old, nv, skipped](Next n) {
            if (*old < 0) { *skipped = true; n(); return; }
            *nv = *old >= 100 ? *old - 20 : *old + 20;
            ask(tr("H2 changes Keyboard Fixed Velocity from %1 to %2 (it is heard only with Velocity Curve = fixed), reads it back and puts it back. Go on?").arg(*old).arg(*nv),
                {tr("Go on"), tr("Skip")}, [skipped, n](int c, QString) { *skipped = c != 0; n(); });
        },
        [this, nv, got, skipped, write, readValue](Next n) { if (*skipped) { n(); return; } write(*nv); wait(150, [readValue, got, n] { readValue([got, n](int v) { *got = v; n(); }); }); },
        [this, nv, skipped](Next n) {
            if (*skipped) { n(); return; }
            ask(tr("On the instrument: [UTILITY] → [F1] GENERAL → Fixed Velocity: does it show %1?").arg(*nv), {tr("Yes"), tr("No"), tr("Not checked")},
                [this, n](int c, QString) { out(QStringLiteral("- Display: %1").arg(c == 0 ? QStringLiteral("shows the new value") : c == 1 ? QStringLiteral("**does not show it**") : QStringLiteral("not checked"))); n(); });
        },
        [this, old, back, skipped, write, readValue](Next n) { if (*skipped) { n(); return; } write(*old); wait(150, [readValue, back, n] { readValue([back, n](int v) { *back = v; n(); }); }); },
    }, [this, old, nv, got, back, skipped, done] {
        if (*skipped) record(QStringLiteral("H2"), tr("Change of a setting"), QStringLiteral("skipped"), *old < 0 ? QStringLiteral("the System block does not answer (H1)") : QStringLiteral("not allowed"));
        else record(QStringLiteral("H2"), tr("Change of a setting"), *got == *nv && *back == *old ? QStringLiteral("ok") : QStringLiteral("ko"),
                    QStringLiteral("written %1, read back %2; put back %3%4").arg(*nv).arg(*got).arg(*back).arg(*back == *old ? QStringLiteral(" (as before)") : QStringLiteral(" (**different**)")));
        done();
    });
}

// =====================================================================================================
// N Non regressione dell'app: le scelte fatte nell'app, con le letture automatiche accese.
// Si contano le Dump Request che l'app manda e si misura quando la sua lettura è finita; poi si confronta
// quello che l'app mostra con la memoria letta qui.

void ProbeController::appSelection(const QString& id, std::function<void()> act, std::function<void(Next, const QString&, int)> check, Next done) {
    // Si contano le richieste che l'app manda fino alla fine della sua lettura: edit buffer (banco x F)
    // e memorie (le verifiche); quelle dopo (rilettura periodica del master) non contano
    auto editReq = std::make_shared<int>(0), memReq = std::make_shared<int>(0);
    auto readAt = std::make_shared<qint64>(-1);
    auto conn = std::make_shared<QMetaObject::Connection>();
    auto t0 = std::make_shared<qint64>(0);
    seq({
        [this, editReq, memReq, readAt, conn, t0, act](Next n) {
            midi_->setProbeTap([this, editReq, memReq, readAt](bool o, ByteView m, qint64) {
                onTap(o, m, clock_.elapsed());
                if (o && isDumpRequest(m) && *readAt < 0) ++*((m[6] & 0x0F) == 0x0F ? editReq : memReq);
            });
            *conn = connect(midi_, &MidiController::currentPatchRead, this, [this, readAt] { if (*readAt < 0) *readAt = clock_.elapsed(); });
            midi_->setProbing(false, false);
            *t0 = clock_.elapsed();
            act();
            wait(5000, n);
        },
        [this, conn](Next n) {
            disconnect(*conn);
            midi_->setProbing(true, false);
            midi_->setProbeTap([this](bool o, ByteView m, qint64) { onTap(o, m, clock_.elapsed()); });
            auto go = std::make_shared<std::function<void()>>();
            *go = [this, go, n] { if (midi_->transferBusy()) { QTimer::singleShot(50, this, [go] { (*go)(); }); return; } n(); };
            (*go)();
        },
    }, [this, id, editReq, memReq, readAt, t0, check, done] {
        const auto& cur = midi_->currentPatch();
        const QString kind = cur ? kindName(cur->kind()) : QStringLiteral("none");
        const qint64 ms = *readAt >= 0 ? *readAt - *t0 : -1;
        const QString facts = QStringLiteral("the app read a %1 in %2 ms with %3 edit buffer request(s) and %4 memory reading(s)").arg(kind).arg(ms).arg(*editReq).arg(*memReq);
        AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.alignment"),
                      {{QStringLiteral("test"), id}, {QStringLiteral("ms"), ms}, {QStringLiteral("edit_requests"), *editReq},
                       {QStringLiteral("memory_reads"), *memReq}, {QStringLiteral("kind"), kind}});
        // Esito pieno: una sola richiesta dell'edit buffer (le letture di memoria dipendono dal nome)
        check(done, facts, *editReq);
    });
}

void ProbeController::n1(Next done) {
    const int bank = midi_->presets()->bankFor(63, 0);
    appSelection(QStringLiteral("N1"), [this, bank] { midi_->modeChange(QStringLiteral("VOICE")); midi_->selectProgram(bank, 4, QStringLiteral("probe")); },
                 [this](Next n, const QString& facts, int requests) {
        dump(PatchKind::NormalVoice, 0x00, 4, 4000, [this, n, facts, requests](const Dump& mem) {
            const auto& cur = midi_->currentPatch();
            const bool same = mem.patch && cur && cur->data() == mem.patch->data();
            record(QStringLiteral("N1"), tr("Program chosen in the app"), same && requests == 1 ? QStringLiteral("ok") : same ? QStringLiteral("partial") : QStringLiteral("ko"),
                   QStringLiteral("PRE1 005: %1; it shows %2").arg(facts, same ? QStringLiteral("the memory content") : QStringLiteral("**something else**")));
            n();
        });
    }, done);
}

void ProbeController::n2(Next done) {
    const int bank = midi_->presets()->bankFor(63, 8);
    auto known = std::make_shared<std::optional<s90es::Patch>>();
    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(midi_, &MidiController::memoryKnown, this, [known](int mem, int n, const s90es::Patch& p) { if (mem == 8 && n == 0) *known = p; });
    appSelection(QStringLiteral("N2"), [this, bank] { midi_->modeChange(QStringLiteral("VOICE")); midi_->selectProgram(bank, 0, QStringLiteral("probe")); },
                 [this, known, conn](Next n, const QString& facts, int requests) {
        disconnect(*conn);
        dump(PatchKind::NormalVoice, 0x08, 0, 4000, [this, n, facts, known, requests](const Dump& mem) {
            const bool copy = mem.patch && *known && (*known)->data() == mem.patch->data();
            record(QStringLiteral("N2"), tr("User voice chosen in the app"), copy && requests == 1 ? QStringLiteral("ok") : copy ? QStringLiteral("partial") : QStringLiteral("ko"),
                   QStringLiteral("USER1 001: %1; copy of the instrument %2").arg(facts, copy ? QStringLiteral("updated with the memory content") : *known ? QStringLiteral("**different** from the memory") : QStringLiteral("**not updated**")));
            n();
        });
    }, done);
}

void ProbeController::n3(Next done) {
    const int bank = midi_->presets()->bankFor(63, 32);
    appSelection(QStringLiteral("N3"), [this, bank] { midi_->modeChange(QStringLiteral("VOICE")); midi_->selectProgram(bank, 0, QStringLiteral("probe")); },
                 [this](Next n, const QString& facts, int requests) {
        const auto& cur = midi_->currentPatch();
        const bool drum = cur && cur->kind() == PatchKind::DrumKit;
        record(QStringLiteral("N3"), tr("Drum kit chosen in the app"), drum && requests == 1 ? QStringLiteral("ok") : drum ? QStringLiteral("partial") : QStringLiteral("ko"),
               QStringLiteral("DR PRE 01: %1").arg(facts));
        n();
    }, done);
}

void ProbeController::n4(Next done) {
    struct M { const char* mode; PatchKind k; };
    static const M modes[] = {{"PERFORM", PatchKind::Performance}, {"MULTI/SEQPLAY", PatchKind::Multi}, {"MASTER", PatchKind::Master}};
    auto okAll = std::make_shared<int>(0);
    auto lines = std::make_shared<QStringList>();
    std::vector<Step> steps;
    for (const auto& m : modes)
        steps.push_back([this, m, okAll, lines](Next n) {
            const QString mode = q(m.mode);
            appSelection(QStringLiteral("N4"), [this, mode] {
                midi_->modeChange(mode);
                QTimer::singleShot(250, this, [this, mode] { midi_->selectModeProgram(mode, 0, QStringLiteral("USER 001")); });
            }, [this, m, okAll, lines](Next next, const QString& facts, int requests) {
                const auto& cur = midi_->currentPatch();
                const bool right = cur && cur->kind() == m.k;
                *okAll += right && requests == 1;
                *lines << QStringLiteral("%1: %2%3").arg(q(m.mode), facts, right ? QString() : QStringLiteral(" (**wrong type**)"));
                next();
            }, n);
        });
    steps.push_back([this](Next n) { modeChange(0); wait(300, n); });
    seq(std::move(steps), [this, okAll, lines, done] {
        record(QStringLiteral("N4"), tr("Modes chosen in the app"), *okAll == 3 ? QStringLiteral("ok") : QStringLiteral("partial"), lines->join(QStringLiteral("; ")));
        done();
    });
}

void ProbeController::n5(Next done) {
    if (!voice_) { record(QStringLiteral("N5"), tr("Choose a voice in the editor"), QStringLiteral("skipped"), QStringLiteral("editor not available")); done(); return; }
    const int bank = midi_->presets()->bankFor(63, 0);
    appSelection(QStringLiteral("N5"), [this, bank] { voice_->pickAndRead(bank, 7); }, [this](Next n, const QString& facts, int requests) {
        dump(PatchKind::NormalVoice, 0x00, 7, 4000, [this, n, facts, requests](const Dump& mem) {
            const bool same = mem.patch && voice_->name().trimmed() == q(mem.patch->name()).trimmed();
            record(QStringLiteral("N5"), tr("Choose a voice in the editor"), same && requests == 1 ? QStringLiteral("ok") : same ? QStringLiteral("partial") : QStringLiteral("ko"),
                   QStringLiteral("PRE1 008: %1; the editor shows «%2»%3").arg(facts, voice_->name(), same ? QString() : QStringLiteral(" (**memory: %1**)").arg(mem.patch ? q(mem.patch->name()) : mem.error)));
            n();
        });
    }, done);
}

// =====================================================================================================
// P Prestazioni

void ProbeController::p1(Next done) {
    struct Mode { QString label; int code; int msb, lsb; };
    const std::vector<Mode> modes = {
        {QStringLiteral("VOICE (voice)"), 0, 63, 0}, {QStringLiteral("VOICE (drum kit)"), 0, 63, 32}, {QStringLiteral("PERFORM"), 1, 63, 64},
        {QStringLiteral("MULTI"), 3, 63, 65}, {QStringLiteral("MASTER"), 4, -1, -1},
    };
    out(QStringLiteral("Time to the Bulk Header (and to the whole Bulk), in ms; — no answer within 2 s.\n\n| Mode | Master | Multi | Voice | Drum kit | Performance |\n|---|---|---|---|---|---|"));
    auto row = std::make_shared<QString>();
    std::vector<Step> steps;
    for (const auto& m : modes) {
        steps.push_back([this, m, row](Next n) {
            *row = QStringLiteral("| ") + m.label + QStringLiteral(" |");
            modeChange(m.code);
            wait(300, [this, m, n] {
                if (m.code == 4) send(sm::make_parameter_change(device(), {0x0A, 0x00, 0x00}, Bytes{0}));
                else programChange(m.msb, m.lsb, 0);
                wait(1500, n);
            });
        });
        for (PatchKind k : kAllKinds)
            steps.push_back([this, m, k, row](Next n) {
                dump(k, sm::edit_buffer_bank(k), 0, 2000, [this, m, k, row, n](const Dump& d) {
                    answers_.push_back({m.label, kindName(k), d.answered(), d.header, d.total, d.bytes});
                    *row += d.answered() ? QStringLiteral(" %1 (%2), %3 B |").arg(d.header).arg(d.total).arg(d.bytes) : QStringLiteral(" — |");
                    n();
                });
            });
        steps.push_back([this, row](Next n) { out(*row); n(); });
    }
    steps.push_back([this](Next n) { modeChange(0); wait(300, n); });
    seq(std::move(steps), [this, done] {
        QStringList s;
        for (const auto& a : answers_)
            if (a.answered) s << QStringLiteral("%1: %2").arg(a.mode, a.kind);
        record(QStringLiteral("P1"), tr("Answers in each mode"), QStringLiteral("info"), s.join(QStringLiteral("; ")));
        done();
    });
}

void ProbeController::p2(Next done) {
    struct Mode { QString label; int code; PatchKind own; int msb, lsb; };
    const std::vector<Mode> modes = {
        {QStringLiteral("VOICE (voice)"), 0, PatchKind::NormalVoice, 63, 0}, {QStringLiteral("VOICE (drum kit)"), 0, PatchKind::DrumKit, 63, 32},
        {QStringLiteral("PERFORM"), 1, PatchKind::Performance, 63, 64}, {QStringLiteral("MULTI"), 3, PatchKind::Multi, 63, 65}, {QStringLiteral("MASTER"), 4, PatchKind::Master, -1, -1},
    };
    out(QStringLiteral("| Mode | When | Header (ms) | Whole Bulk (ms) |\n|---|---|---|---|"));
    std::vector<Step> steps;
    auto select = [this](const Mode& m, int n) {
        if (m.code == 4) send(sm::make_parameter_change(device(), {0x0A, 0x00, 0x00}, Bytes{std::uint8_t(n)}));
        else programChange(m.msb, m.lsb, n);
    };
    for (const auto& m : modes) {
        steps.push_back([this, m, select](Next n) { modeChange(m.code); wait(300, [this, select, m, n] { select(m, 0); wait(1500, n); }); });
        for (int i = 0; i < 3; ++i)
            steps.push_back([this, m](Next n) {
                dump(m.own, sm::edit_buffer_bank(m.own), 0, 6000, [this, m, n](const Dump& d) {
                    timings_.push_back({m.label, QStringLiteral("idle"), d.header, d.total});
                    out(QStringLiteral("| %1 | idle | %2 | %3 |").arg(m.label).arg(d.header).arg(d.total));
                    wait(200, n);
                });
            });
        int rep = 0;
        for (int delay : {50, 300, 700})
            for (int i = 0; i < 2; ++i, ++rep)
                steps.push_back([this, m, delay, rep, select](Next n) {
                    select(m, rep % 2 == 0 ? 1 : 0);
                    wait(delay, [this, m, delay, n] {
                        dump(m.own, sm::edit_buffer_bank(m.own), 0, 6000, [this, m, delay, n](const Dump& d) {
                            timings_.push_back({m.label, QStringLiteral("+%1 ms").arg(delay), d.header, d.total});
                            out(QStringLiteral("| %1 | +%2 ms after a program change | %3 | %4 |").arg(m.label).arg(delay).arg(d.header).arg(d.total));
                            wait(200, n);
                        });
                    });
                });
    }
    steps.push_back([this](Next n) { modeChange(0); wait(300, n); });
    seq(std::move(steps), [this, done] {
        qint64 idle = -1, after = -1;
        int miss = 0;
        for (const auto& t : timings_) {
            if (t.header < 0) { ++miss; continue; }
            if (t.when == QStringLiteral("idle")) idle = std::max(idle, t.header);
            else after = std::max(after, t.header);
        }
        record(QStringLiteral("P2"), tr("Response times"), miss ? QStringLiteral("partial") : QStringLiteral("ok"),
               QStringLiteral("slowest header %1 ms idle, %2 ms after a program change; %3 request(s) without answer").arg(idle).arg(after).arg(miss));
        done();
    });
}

void ProbeController::p3(Next done) {
    // 16 voci USER1 di seguito: byte al secondo e reattività dell'app (ritardo massimo di un timer a 10 ms)
    auto lag = std::make_shared<qint64>(0);
    auto last = std::make_shared<qint64>(0);
    auto timer = std::make_shared<QTimer>();
    timer->setInterval(10);
    connect(timer.get(), &QTimer::timeout, this, [this, lag, last] { const qint64 now = clock_.elapsed(); *lag = std::max(*lag, now - *last - 10); *last = now; });
    auto bytes = std::make_shared<qint64>(0);
    auto ok = std::make_shared<int>(0);
    auto t0 = std::make_shared<qint64>(0);
    std::vector<Step> steps{[this, timer, last, t0](Next n) { *last = clock_.elapsed(); *t0 = *last; timer->start(); n(); }};
    for (int i = 0; i < 16; ++i)
        steps.push_back([this, i, bytes, ok](Next n) { dump(PatchKind::NormalVoice, 0x08, std::uint8_t(i), 4000, [bytes, ok, n](const Dump& d) { *bytes += d.bytes; *ok += bool(d.patch); n(); }); });
    seq(std::move(steps), [this, timer, lag, bytes, ok, t0, done] {
        timer->stop();
        const double s = (clock_.elapsed() - *t0) / 1000.0;
        record(QStringLiteral("P3"), tr("Reading speed and responsiveness"), *ok == 16 && *lag < 200 ? QStringLiteral("ok") : QStringLiteral("partial"),
               QStringLiteral("%1/16 voices, %2 bytes in %3 s (%4 bytes/s, %5 ms per voice); app event loop late by at most %6 ms")
                   .arg(*ok).arg(*bytes).arg(s, 0, 'f', 2).arg(s > 0 ? qint64(double(*bytes) / s) : 0).arg(qint64(s * 1000 / 16)).arg(*lag));
        done();
    });
}

// =====================================================================================================
// G Prove nell'applicazione: la finestra si fa piccola, l'app si usa come sempre, l'esito si registra

void ProbeController::g(const QString& id, const QString& title, const QString& todo, Next done) {
    midi_->setProbing(false, true);
    ask(todo, {tr("Works"), tr("Does not work"), tr("Skip")}, [this, id, title, done](int c, QString note) {
        midi_->setProbing(true, false);
        record(id, title, c == 0 ? QStringLiteral("ok") : c == 1 ? QStringLiteral("ko") : QStringLiteral("skipped"), note.isEmpty() ? QStringLiteral("—") : note);
        done();
    }, tr("what you saw (optional)"), true);
}
