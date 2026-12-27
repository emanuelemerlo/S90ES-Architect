#include "instrument_settings.hpp"
#include "patch_editor_controller.hpp"

#include "midi_controller.hpp"
#include "s90es/params.hpp"

#include <functional>
#include <memory>
#include <QLocale>

#include <cstdio>
#include <optional>

namespace pr = s90es::params;

namespace {

// Blocchi letti e il loro contenuto (Data List, MIDI Data Table): PLG Native System e destinazioni
// degli slider del Master Effect esclusi (regola PLG del progetto; gli slider in un secondo tempo)
constexpr int kBlocks[] = {0x00, 0x20, 0x21};

struct Row { const char* id; bool risky; };
struct Page { const char* key; const char* title; std::vector<Row> rows; };

// Ordine e gruppi come in [UTILITY] sullo strumento (GENERAL, MIDI, CONTROLLER), più Master EQ ed effetto
const std::vector<Page>& layout() {
    static const std::vector<Page> p = {
        {"general", QT_TRANSLATE_NOOP("InstrumentSettings", "General"),
         {{"000000", false}, {"000002", false}, {"000001", false}, {"000007", false}, {"000008", false},
          {"000012", false}, {"000013", false}, {"000009", true}, {"000025", false}, {"00000E", false},
          {"00000F", false}, {"000010", false}, {"00001F", false}, {"00001E", false}, {"000029", false}}},
        {"midi", QT_TRANSLATE_NOOP("InstrumentSettings", "MIDI"),
         {{"00000A", true}, {"00000B", true}, {"000019", true}, {"000018", false}, {"000017", true},
          {"000015", true}, {"000016", true}, {"000014", false}, {"00001A", false}, {"00001B", false}, {"00001C", false}}},
        {"controllers", QT_TRANSLATE_NOOP("InstrumentSettings", "Controllers"),
         {{"00002D", false}, {"00002A", false}, {"00002E", false}, {"00002B", false}, {"000036", false},
          {"000037", false}, {"000038", false}, {"000011", false}, {"00003A", false}, {"000039", false},
          {"000030", false}, {"000031", false}, {"00003B", false}, {"000032", false}, {"000033", false},
          {"000034", false}, {"000035", false}}},
        {"eq", QT_TRANSLATE_NOOP("InstrumentSettings", "Master EQ and effect"),
         {{"002000", false}, {"002001", false}, {"002002", false}, {"002003", false},
          {"002004", false}, {"002005", false}, {"002006", false},
          {"002008", false}, {"002009", false}, {"00200A", false},
          {"00200C", false}, {"00200D", false}, {"00200E", false},
          {"002010", false}, {"002011", false}, {"002012", false}, {"002013", false},
          {"002122", false}, {"002100", false}}},
    };
    return p;
}

int valueIn(const std::vector<unsigned char>& b, const pr::Param& p) {
    int v = 0;
    for (int i = 0; i < p.size; ++i) {
        const std::size_t at = std::size_t(p.lo) + std::size_t(i);
        if (at >= b.size()) return -1;
        v = p.size == 4 ? (v << 4) | (b[at] & 0x0F) : (v << 7) | (b[at] & 0x7F);
    }
    return v;
}

std::vector<unsigned char> encodeValue(const pr::Param& p, int v) {
    std::vector<unsigned char> d(std::size_t(p.size), 0);
    for (int i = p.size - 1; i >= 0; --i) {
        d[std::size_t(i)] = static_cast<unsigned char>(p.size == 4 ? (v & 0x0F) : (v & 0x7F));
        v >>= p.size == 4 ? 4 : 7;
    }
    return d;
}

QString q(const std::string& s) { return QString::fromStdString(s); }

QString signedText(int v, const QString& unit = {}) { return (v > 0 ? QStringLiteral("+") : QString()) + QString::number(v) + unit; }

// Come si mostrano i valori dove il catalogo ha solo il numero grezzo (Data List, area System).
// Master EQ: stessi valori del Master EQ della performance (30 10 xx), di cui si usa la tabella.
struct View { int min, max; QString kind; QList<int> values; QStringList options; };

QString textOf(const pr::Param& p, int v);

std::optional<View> special(const pr::Param& p) {
    const QString id = QString::fromLatin1(p.id);
    auto channels = [](bool omni) {
        View v{0, 127, QStringLiteral("list"), {}, {}};
        for (int c = 0; c < 16; ++c) { v.values << c; v.options << QString::number(c + 1); }
        if (omni) { v.values << 16; v.options << QStringLiteral("omni"); }
        v.values << 127; v.options << QStringLiteral("off");
        return v;
    };
    if (id == QLatin1String("00000A")) return channels(true);
    if (id == QLatin1String("00000B")) return channels(false);
    if (id == QLatin1String("000035")) {
        View v{0, 15, QStringLiteral("list"), {}, {}};
        for (int c = 0; c < 16; ++c) { v.values << c; v.options << QString::number(c + 1); }
        return v;
    }
    // Master Tune: quattro byte da 4 bit, 0–2047 con il centro a 1024 (−102,4…+102,3 centesimi, da verificare con H1)
    if (id == QLatin1String("000002")) return View{0, 2047, QStringLiteral("range"), {}, {}};
    if (id == QLatin1String("002100")) return View{p.min, p.max, QStringLiteral("readonly"), {}, {}};
    // Byte di bit (Data List, verifica del 27/12/2026): prima si vedevano come numeri grezzi 0–3 e 0–127
    if (id == QLatin1String("00001A") || id == QLatin1String("00001C")) {
        View v{0, 3, QStringLiteral("choice"), {0, 1, 2, 3}, {}};
        for (int i = 0; i < 4; ++i) v.options << textOf(p, i);
        return v;
    }
    if (id == QLatin1String("000010")) {  // un bit per coppia di uscite individuali (scheda mLAN16E)
        View v{0, 127, QStringLiteral("list"), {}, {}};
        for (int i = 0; i < 128; ++i) { v.values << i; v.options << textOf(p, i); }
        return v;
    }
    // MIDI IN/OUT: prese MIDI, USB o mLAN (manuale dello strumento, Utility › MIDI › OTHER)
    if (id == QLatin1String("000019")) return View{0, 2, QStringLiteral("choice"), {0, 1, 2}, {QStringLiteral("MIDI"), QStringLiteral("USB"), QStringLiteral("mLAN")}};
    return std::nullopt;
}

QString textOf(const pr::Param& p, int v) {
    const QString id = QString::fromLatin1(p.id);
    if (id == QLatin1String("000001") || id == QLatin1String("000007") || id == QLatin1String("000008")) return signedText(v - 64);
    if (id == QLatin1String("000002")) return (v > 1024 ? QStringLiteral("+") : QString()) + QString::number((v - 1024) / 10.0, 'f', 1) + QStringLiteral(" cent");
    if (id == QLatin1String("00000A")) return v < 16 ? QString::number(v + 1) : v == 16 ? QStringLiteral("omni") : QStringLiteral("off");
    if (id == QLatin1String("00000B")) return v < 16 ? QString::number(v + 1) : QStringLiteral("off");
    if (id == QLatin1String("000035")) return QString::number(v + 1);
    if (id == QLatin1String("000019")) return v == 0 ? QStringLiteral("MIDI") : v == 1 ? QStringLiteral("USB") : QStringLiteral("mLAN");
    // Effect Bypass: bit0/bit1 = effetti esclusi (Reverb e Chorus; Insertion interne e della scheda Plug-in)
    if (id == QLatin1String("00001A") || id == QLatin1String("00001C")) {
        const bool sys = id == QLatin1String("00001A");
        const QString a = sys ? QStringLiteral("Reverb") : InstrumentSettings::tr("internal");
        const QString b = sys ? QStringLiteral("Chorus") : InstrumentSettings::tr("Plug-in board");
        switch (v & 3) {
            case 0: return InstrumentSettings::tr("none");
            case 1: return a;
            case 2: return b;
            default: return a + QStringLiteral(" + ") + b;
        }
    }
    if (id == QLatin1String("000010")) {  // bit n: +6 dB sulle uscite 2n+1 e 2n+2
        QStringList on;
        for (int b = 0; b < 7; ++b) if (v >> b & 1) on << QStringLiteral("%1&%2").arg(2 * b + 1).arg(2 * b + 2);
        return on.isEmpty() ? QStringLiteral("0 dB") : QStringLiteral("+6 dB: ") + on.join(QStringLiteral(", "));
    }
    if (p.hi == 0x00 && (p.mid == 0x20 || p.mid == 0x21)) {
        char twin[8];
        std::snprintf(twin, sizeof twin, "30%02X%02X", p.mid == 0x20 ? 0x10 : 0x11, p.lo);
        const auto* t = pr::find(twin);
        if (p.mid == 0x20 && t && QString::fromLatin1(t->name) == QLatin1String("Gain")) return signedText(v - 64, QStringLiteral(" dB"));
        if (p.mid == 0x20 && t && QString::fromLatin1(t->name) == QLatin1String("Q")) return QString::number(v / 10.0, 'f', 1);
        if (t) return q(pr::display(*t, v));
    }
    return q(pr::display(p, v));
}

}  // namespace

InstrumentSettings::InstrumentSettings(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    timeout_.setSingleShot(true);
    timeout_.setInterval(2500);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (!reading_) return;
        reading_ = false;
        receivedBlocks_.clear();
        error_ = tr("the instrument did not answer");
        emit changed();
    });
    // Ricollegato o scollegato: i valori letti prima possono non valere più
    connect(midi_, &MidiController::stateChanged, this, [this] {
        // Appena collegato: il blocco generale del sistema (piccolo), per i canali MIDI dello strumento
        if (midi_->online() && !wasOnline_) {
            const std::uint8_t dev = std::uint8_t(midi_->service().settings().device & 0x0F);
            const s90es::Bytes req{0xF0, 0x43, std::uint8_t(0x20 | dev), 0x7F, 0x01, 0x00, 0x00, 0x00, 0xF7};
            // Quando il servizio è libero (dopo la prima lettura di ciò che è scelto), fino a 20 s
            auto tries = std::make_shared<int>(0);
            auto ask = std::make_shared<std::function<void()>>();
            *ask = [this, req, tries, w = std::weak_ptr<std::function<void()>>(ask)] {
                if (!midi_->online() || ++*tries > 20) return;
                if (midi_->service().busy()) {
                    if (auto a = w.lock()) QTimer::singleShot(1000, this, [a] { (*a)(); });
                    return;
                }
                midi_->service().send_short(s90es::ByteView(req.data(), req.size()));
            };
            QTimer::singleShot(2000, this, [ask] { (*ask)(); });
        }
        wasOnline_ = midi_->online();
        if (!midi_->online() && (reading_ || loaded())) {
            reading_ = false;
            receivedBlocks_.clear();
            timeout_.stop();
            emit changed();
        }
    });
}

QString InstrumentSettings::status() const {
    if (reading_) return tr("Reading from the instrument…");
    if (!midi_->online()) return loaded() ? tr("Offline: values read at %1, changes are not sent").arg(QLocale().toString(readAt_.time(), QLocale::ShortFormat))
                                          : tr("Offline: connect the instrument to read and change its settings");
    if (!error_.isEmpty()) return tr("Could not read the settings: %1").arg(error_);
    if (!loaded()) return tr("Not read yet");
    return tr("Read from the instrument at %1. Changes are sent at once.").arg(QLocale().toString(readAt_.time(), QLocale::ShortFormat));
}

void InstrumentSettings::read() {
    if (!midi_->online()) { emit changed(); return; }
    reading_ = true;
    error_.clear();
    receivedBlocks_.clear();
    const std::uint8_t dev = std::uint8_t(midi_->service().settings().device & 0x0F);  // 16 = «all»: si chiede con 0
    for (int mid : kBlocks) {
        const s90es::Bytes req{0xF0, 0x43, std::uint8_t(0x20 | dev), 0x7F, 0x01, 0x00, std::uint8_t(mid), 0x00, 0xF7};
        if (auto e = midi_->service().send_short(s90es::ByteView(req.data(), req.size())); !e.empty()) {
            reading_ = false;
            receivedBlocks_.clear();
            timeout_.stop();
            error_ = QString::fromStdString(e.key);
            break;
        }
    }
    if (reading_) timeout_.start();
    emit changed();
}

// L'app usa i canali dello strumento (17/12/2026): prima si impostavano a mano nella connessione, e
// cambiati sullo strumento l'app restava sul canale vecchio (TCH=5 con lo strumento su 1)
void InstrumentSettings::followChannels() {
    const auto it = blocks_.find(0x00);
    if (it == blocks_.end()) return;
    const auto* a = pr::find("00000A");
    const auto* k = pr::find("00000B");
    const int basic = a && it->second.size() > a->lo ? valueIn(it->second, *a) : -1;
    const int kb = k && it->second.size() > k->lo ? valueIn(it->second, *k) : -1;
    midi_->followInstrumentChannels(basic >= 0 && basic < 16 ? basic + 1 : -1, kb >= 0 && kb < 16 ? kb + 1 : -1);
}

void InstrumentSettings::systemBlock(int mid, const QByteArray& data) {
    blocks_[mid] = std::vector<unsigned char>(data.begin(), data.end());
    if (mid == 0x00) followChannels();
    if (mid == 0x00) readAt_ = QDateTime::currentDateTime();
    if (reading_) {
        for (int b : kBlocks)
            if (mid == b) receivedBlocks_.insert(mid);
        bool all = true;
        for (int b : kBlocks) all = all && receivedBlocks_.count(b);
        if (all) {
            reading_ = false;
            receivedBlocks_.clear();
            timeout_.stop();
            error_.clear();
        }
    }
    ++revision_;
    emit changed();
}

QString InstrumentSettings::riskOf(const QString& id) const {
    if (id == QLatin1String("000009")) return tr("With Local Control off the instrument's keyboard no longer plays its own sounds: only what arrives through MIDI does.");
    if (id == QLatin1String("00000A") || id == QLatin1String("00000B")) return tr("The application follows these channels: it selects programs on the receive channel and plays the keyboard on the transmit channel.");
    if (id == QLatin1String("000019")) return tr("This chooses the instrument's MIDI connection (MIDI sockets or USB): choosing the one the application does not use cuts the connection, and you have to change it back on the instrument.");
    if (id == QLatin1String("000017")) return tr("The MIDI Control Mode changes how the instrument answers program changes and controllers from outside.");
    if (id == QLatin1String("000015") || id == QLatin1String("000016")) return tr("If the instrument stops receiving Bank Select or Program Change, the application and the MIDI Player can no longer choose its sounds.");
    return {};
}

QVariantList InstrumentSettings::pages() const {
    QVariantList out;
    for (const auto& pg : layout()) {
        QVariantList rows;
        for (const auto& r : pg.rows) {
            const auto* p = pr::find(r.id);
            if (!p) continue;
            const auto it = blocks_.find(p->mid);
            const int v = it == blocks_.end() ? -1 : valueIn(it->second, *p);
            // Testi dei valori: pochi valori → pulsanti; tabelle di nomi → tendina; numeri → cursore
            View view{p->min, p->max, {}, {}, {}};
            if (auto sp = special(*p)) view = *sp;
            else {
                const int n = p->max - p->min + 1;
                bool named = false;
                if (n <= 128)
                    for (int x = p->min; x <= p->max; ++x) {
                        const QString t = textOf(*p, x);
                        view.values << x;
                        view.options << t;
                        bool num = false;
                        t.toDouble(&num);   // 6.4 (Q) è un numero: cursore, non tendina
                        named = named || !num;
                    }
                view.kind = n <= 5 ? QStringLiteral("choice") : (named && n <= 128 ? QStringLiteral("list") : QStringLiteral("range"));
                // I numeri con segno o unità (dB, ottave) restano un cursore
                if (view.kind == QLatin1String("list") && (textOf(*p, p->min).startsWith(QLatin1Char('-')) || textOf(*p, p->min).endsWith(QLatin1String("dB")))) view.kind = QStringLiteral("range");
            }
            QVariantList values;
            for (int x : view.values) values << x;
            const bool showsList = view.kind == QLatin1String("choice") || view.kind == QLatin1String("list");
            static const std::map<QString, QString> names = {
                {QStringLiteral("000015"), QStringLiteral("Bank Select (receive/transmit)")},
                {QStringLiteral("000016"), QStringLiteral("Program Change (receive/transmit)")},
                {QStringLiteral("000014"), QStringLiteral("Receive GM/XG On (Multi)")},
                {QStringLiteral("00002D"), QStringLiteral("Assign A Control Number")},
                {QStringLiteral("00002E"), QStringLiteral("Assign B Control Number")},
                {QStringLiteral("00002A"), QStringLiteral("Assign A Destination")},
                {QStringLiteral("00002B"), QStringLiteral("Assign B Destination")}};
            const auto nm = names.find(QString::fromLatin1(p->id));
            rows << QVariantMap{{"id", QString::fromLatin1(p->id)}, {"name", nm != names.end() ? nm->second : QString::fromLatin1(p->name)},
                                {"value", v}, {"text", v < 0 ? QStringLiteral("—") : textOf(*p, v)},
                                {"min", view.min}, {"max", view.max}, {"kind", view.kind},
                                {"options", showsList ? view.options : QStringList()},
                                {"values", showsList ? values : QVariantList()},
                                {"risky", r.risky}};
        }
        out << QVariantMap{{"key", QString::fromLatin1(pg.key)}, {"title", tr(pg.title)}, {"rows", rows}};
    }
    return out;
}

QString InstrumentSettings::setValue(const QString& id, int value, const QString& history) {
    const auto* p = pr::find(id.toStdString());
    if (!p || p->area != pr::Area::System) return tr("unknown setting");
    if (!midi_->online()) return tr("the instrument is not connected");
    const auto sp = special(*p);
    value = std::clamp(value, sp ? sp->min : p->min, sp ? sp->max : p->max);
    // Master Tune: quattro nibble dei 2048 valori (il catalogo dice 0–15 per byte)
    std::vector<unsigned char> d = encodeValue(*p, value);
    const auto old = blocks_.find(p->mid);
    const int before = old == blocks_.end() ? -1 : valueIn(old->second, *p);
    if (auto e = midi_->service().parameter_change({p->hi, p->mid, p->lo}, s90es::ByteView(d.data(), d.size())); !e.empty())
        return QString::fromStdString(e.key);
    auto& b = blocks_[p->mid];
    if (b.size() < std::size_t(p->lo + p->size)) b.resize(std::size_t(p->lo + p->size), 0);
    std::copy(d.begin(), d.end(), b.begin() + p->lo);
    if (p->mid == 0x00 && (p->lo == 0x0A || p->lo == 0x0B)) followChannels();
    // Annulla e Ripeti: le modifiche fatte in questa finestra; un valore mai letto (-1) non si può riportare
    if (history == QLatin1String("undo")) {
        if (!undo_.empty()) { redo_.push_back(undo_.back()); undo_.pop_back(); }
    } else if (history == QLatin1String("redo")) {
        if (!redo_.empty()) { undo_.push_back(redo_.back()); redo_.pop_back(); }
    } else if (before >= 0 && before != value) {
        undo_.push_back({id, before, value});
        redo_.clear();
    }
    ++revision_;
    emit changed();
    return {};
}

QString InstrumentSettings::help(const QString& id, const QString& lang) const {
    const auto* p = pr::find(id.toStdString());
    if (!p) return {};
    return PatchEditorController::parameterHelp(id, QString::fromLatin1(p->name), QString::fromLatin1(p->section), lang);
}

QString InstrumentSettings::nameOf(const QString& id) const {
    for (const auto& pg : pages())
        for (const auto& r : pg.toMap().value(QStringLiteral("rows")).toList())
            if (r.toMap().value(QStringLiteral("id")).toString() == id) return r.toMap().value(QStringLiteral("name")).toString();
    return id;
}

QVariantMap InstrumentSettings::undoStep() const {
    if (undo_.empty()) return {};
    const auto& s = undo_.back();
    return {{QStringLiteral("id"), s.id}, {QStringLiteral("value"), s.before}, {QStringLiteral("name"), nameOf(s.id)}};
}

QVariantMap InstrumentSettings::redoStep() const {
    if (redo_.empty()) return {};
    const auto& s = redo_.back();
    return {{QStringLiteral("id"), s.id}, {QStringLiteral("value"), s.after}, {QStringLiteral("name"), nameOf(s.id)}};
}

QString InstrumentSettings::undoText() const { return undo_.empty() ? QString() : nameOf(undo_.back().id); }
QString InstrumentSettings::redoText() const { return redo_.empty() ? QString() : nameOf(redo_.back().id); }
