#include "probe_controller.hpp"

#include "app_log.hpp"
#include "app_settings.hpp"
#include "midi_controller.hpp"
#include "presets.hpp"

#include "s90es/midi.hpp"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QCoreApplication>
#include <QJsonObject>
#include <QJsonValue>
#include <QTextStream>
#include <QUrl>

#include <algorithm>

using s90es::PatchKind;

namespace {
const PatchKind kAllKinds[] = {PatchKind::Master, PatchKind::Multi, PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::Performance};

QString modeOf(PatchKind k) {
    switch (k) {
        case PatchKind::Performance: return QStringLiteral("PERFORM");
        case PatchKind::Multi: return QStringLiteral("MULTI/SEQPLAY");
        case PatchKind::Master: return QStringLiteral("MASTER");
        default: return QStringLiteral("VOICE");
    }
}
}  // namespace

ProbeController::ProbeController(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        if (!pending_) return;
        auto m = *pending_;
        pending_.reset();
        if (auto done = std::move(pendingDone_)) done(m);
    });
    // Strumento scollegato durante le prove: si fermano (lo stato si rimette al prossimo collegamento
    // con la rilettura normale; le prove cambiano solo la selezione)
    connect(midi_, &MidiController::stateChanged, this, [this] {
        if (running_ && !midi_->online()) finish(true, tr("The instrument was disconnected."));
    });
}

QString ProbeController::kindName(PatchKind k) {
    switch (k) {
        case PatchKind::NormalVoice: return QStringLiteral("Voice");
        case PatchKind::DrumKit: return QStringLiteral("Drum kit");
        case PatchKind::Performance: return QStringLiteral("Performance");
        case PatchKind::Multi: return QStringLiteral("Multi");
        case PatchKind::Master: return QStringLiteral("Master");
        default: return QStringLiteral("PLG");
    }
}

QString ProbeController::start() {
    if (running_) return {};
    if (!midi_->online()) return tr("Connect the instrument first.");
    if (midi_->transferBusy()) return tr("A transfer with the instrument is in progress: try again when it ends.");
    auto* pre = midi_->presets();
    const int voiceBank = pre->bankFor(63, 0);  // PRE1
    int drumBank = pre->bankFor(63, 32);  // DR PRE
    for (int b = 0; b < pre->banks().size() && drumBank < 0; ++b)
        if (pre->isDrum(b) && pre->lsb(b) != 40) drumBank = b;  // il primo banco di kit preset (non DR USER)
    if (voiceBank < 0 || drumBank < 0) return tr("Preset banks not found.");
    modes_ = {
        {QStringLiteral("VOICE"), QStringLiteral("VOICE (voice)"), PatchKind::NormalVoice, voiceBank},
        {QStringLiteral("VOICE"), QStringLiteral("VOICE (drum kit)"), PatchKind::DrumKit, drumBank},
        {QStringLiteral("PERFORM"), QStringLiteral("PERFORM"), PatchKind::Performance, -1},
        {QStringLiteral("MULTI/SEQPLAY"), QStringLiteral("MULTI"), PatchKind::Multi, -1},
        {QStringLiteral("MASTER"), QStringLiteral("MASTER"), PatchKind::Master, -1},
    };
    steps_.clear();
    results_.clear();
    conclusions_.clear();
    answers_.clear();
    timings_.clear();
    original_.reset();
    reportPath_.clear();
    cancelled_ = false;
    running_ = true;
    started_ = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    midi_->setProbing(true, [this](bool out, s90es::ByteView m, qint64 t) { onTap(out, m.data(), m.size(), t); });
    AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.started"),
                  {{QStringLiteral("simulated"), midi_->simulated()}});

    // Stato iniziale: che cosa è scelto e l'edit buffer, per rimetterli alla fine
    add([this](Next next) {
        status_ = tr("Reading what is chosen on the instrument…");
        originalBank_ = midi_->currentBank();
        originalNumber_ = midi_->currentNumber();
        auto e = midi_->service().read_current([this, next](std::optional<s90es::Patch> p, const s90es::Message&) {
            if (p) {
                original_ = *p;
                originalMode_ = modeOf(p->kind());
            }
            next();
        }, midi_->now(), midi_->currentPatch() ? std::optional<PatchKind>(midi_->currentPatch()->kind()) : std::nullopt);
        if (!e.empty()) next();
    });

    for (const auto& m : modes_) {
        // R1: quali edit buffer rispondono in questo modo
        select(m, 0);
        add([](Next next) { QTimer::singleShot(1500, next); });
        for (PatchKind k : kAllKinds) {
            add([this, m, k](Next next) {
                status_ = tr("%1: does the %2 edit buffer answer?").arg(m.label, kindName(k));
                request(k, 2000, [this, m, k, next](const Measure& r) {
                    answers_.push_back({m.label, kindName(k), r.answered(), r.answered() ? r.header - r.sent : -1,
                                        r.footer >= 0 ? r.footer - r.sent : -1, r.bytes});
                    next();
                });
            });
        }
        // R2: tempi a strumento fermo
        for (int i = 0; i < 3; ++i) {
            add([this, m](Next next) {
                status_ = tr("%1: response time with the instrument idle").arg(m.label);
                request(m.own, 6000, [this, m, next](const Measure& r) {
                    timings_.push_back({m.label, QStringLiteral("idle"), r.answered() ? r.header - r.sent : -1, r.footer >= 0 ? r.footer - r.sent : -1});
                    QTimer::singleShot(200, next);
                });
            });
        }
        // R2: subito dopo un cambio di programma (lo strumento sta caricando il programma)
        int rep = 0;
        for (int delay : {50, 300, 700}) {
            for (int i = 0; i < 2; ++i, ++rep) {
                select(m, rep % 2 == 0 ? 1 : 0);
                add([this, m, delay](Next next) {
                    status_ = tr("%1: response time %2 ms after a program change").arg(m.label).arg(delay);
                    QTimer::singleShot(delay, this, [this, m, delay, next] {
                        request(m.own, 6000, [this, m, delay, next](const Measure& r) {
                            timings_.push_back({m.label, QStringLiteral("+%1 ms").arg(delay), r.answered() ? r.header - r.sent : -1,
                                                r.footer >= 0 ? r.footer - r.sent : -1});
                            QTimer::singleShot(200, next);
                        });
                    });
                });
            }
        }
    }

    // Stato iniziale rimesso: modo, programma e l'edit buffer letto all'inizio
    add([this](Next next) {
        status_ = tr("Putting back what was chosen…");
        if (originalMode_.isEmpty()) { next(); return; }
        midi_->modeChange(originalMode_);
        QTimer::singleShot(300, this, [this, next] {
            if (originalNumber_ >= 0) {
                if (originalMode_ == QStringLiteral("VOICE") && originalBank_ >= 0)
                    midi_->selectProgram(originalBank_, originalNumber_, QStringLiteral("probe"));
                else if (originalMode_ != QStringLiteral("VOICE"))
                    midi_->selectModeProgram(originalMode_, originalNumber_, QStringLiteral("USER %1").arg(originalNumber_ + 1, 3, 10, QLatin1Char('0')));
            }
            QTimer::singleShot(1200, this, next);
        });
    });
    add([this](Next next) {
        if (!original_) { next(); return; }
        auto e = midi_->service().send_edit_buffer(*original_, [next](const s90es::Message&) { next(); }, midi_->now());
        if (!e.empty()) next();
    });
    total_ = int(steps_.size());
    done_ = 0;
    emit changed();
    QTimer::singleShot(0, this, [this] { run(); });
    return {};
}

void ProbeController::select(const Mode& m, int number) {
    add([this, m](Next next) {
        midi_->modeChange(m.name);
        QTimer::singleShot(250, this, next);
    });
    add([this, m, number](Next next) {
        if (m.name == QStringLiteral("VOICE")) midi_->selectProgram(m.bank, number, QStringLiteral("probe"));
        else midi_->selectModeProgram(m.name, number, QStringLiteral("USER %1").arg(number + 1, 3, 10, QLatin1Char('0')));
        next();
    });
}

void ProbeController::run() {
    if (!running_) return;
    if (steps_.empty()) { finish(cancelled_); return; }
    // La linea dev'essere libera (controllo del collegamento, invii in corso)
    if (midi_->transferBusy()) { QTimer::singleShot(50, this, [this] { run(); }); return; }
    auto step = std::move(steps_.front());
    steps_.pop_front();
    emit changed();
    step([this] {
        ++done_;
        QTimer::singleShot(0, this, [this] { run(); });
    });
}

void ProbeController::request(PatchKind k, int timeoutMs, std::function<void(const Measure&)> done) {
    const auto& svc = midi_->service();
    const auto req = s90es::midi::make_dump_request(std::uint8_t(svc.settings().device & 0x0F), {0x0E, s90es::midi::edit_buffer_bank(k), 0});
    pending_ = Measure{k, midi_->now()};
    pendingDone_ = std::move(done);
    timeout_.start(timeoutMs);
    if (auto e = midi_->service().send_short(s90es::ByteView(req.data(), req.size())); !e.empty()) {
        timeout_.stop();
        auto m = *pending_;
        pending_.reset();
        if (auto d = std::move(pendingDone_)) d(m);
    }
}

void ProbeController::onTap(bool out, const std::uint8_t* m, std::size_t n, qint64 t) {
    if (out || !pending_ || n < 11) return;
    // Bulk Dump: F0 43 0n 7F 01 bh bl ah am al dati cs F7
    if (m[0] != 0xF0 || m[1] != 0x43 || (m[2] & 0xF0) != 0x00 || m[3] != 0x7F || m[4] != 0x01) return;
    const std::uint8_t hi = m[7];
    pending_->bytes += int(n);
    if (hi == 0x0E) {
        pending_->header = t;
        timeout_.start(8000);  // il Bulk arriva: il drum kit intero sono 2,6 s
    } else if (hi == 0x0F) {
        pending_->footer = t;
        timeout_.stop();
        auto r = *pending_;
        pending_.reset();
        auto done = std::move(pendingDone_);
        QTimer::singleShot(0, this, [r, done] { if (done) done(r); });
    } else {
        ++pending_->blocks;
    }
}

void ProbeController::cancel() {
    if (!running_) return;
    cancelled_ = true;
    status_ = tr("Stopping and putting back what was chosen…");
    // Restano solo i due passi finali, che rimettono lo stato iniziale
    while (steps_.size() > 2) steps_.pop_front();
    total_ = done_ + int(steps_.size()) + 1;
    emit changed();
}

void ProbeController::record(const QString& code, const QString& title, const QString& outcome, const QString& summary) {
    results_.append(QVariantMap{{QStringLiteral("code"), code}, {QStringLiteral("title"), title},
                                {QStringLiteral("outcome"), outcome}, {QStringLiteral("summary"), summary}});
}

void ProbeController::conclude() {
    // R1: chi risponde in ogni modo, confrontato con quello che l'app si aspetta (prove del 4/12/2026)
    QStringList unexpected;
    for (const auto& m : modes_) {
        QStringList yes;
        for (const auto& a : answers_)
            if (a.mode == m.label && a.answered) yes << a.kind;
        QStringList expected{kindName(m.own)};
        if (m.own == PatchKind::Multi) expected << kindName(PatchKind::NormalVoice) << kindName(PatchKind::DrumKit);  // in MULTI risponde anche la voce (o il kit) della parte
        for (const auto& y : yes)
            if (!expected.contains(y)) unexpected << QStringLiteral("%1: %2").arg(m.label, y);
        if (!yes.contains(kindName(m.own))) unexpected << tr("%1: its own edit buffer did not answer").arg(m.label);
        record(QStringLiteral("R1"), tr("Answers in %1").arg(m.label), yes.contains(kindName(m.own)) ? QStringLiteral("ok") : QStringLiteral("ko"),
               yes.isEmpty() ? tr("nothing answers") : tr("answer: %1").arg(yes.join(QStringLiteral(", "))));
    }
    if (unexpected.isEmpty())
        conclusions_ << tr("Each mode answers only with its own edit buffer (in MULTI also the voice or kit of a part): the reading can safely ask first for the expected type.");
    else
        conclusions_ << tr("Unexpected answers (%1): the order of the requests must be reviewed (send the report to the developer).").arg(unexpected.join(QStringLiteral("; ")));
    // R2: tempi dell'intestazione
    qint64 worst = -1, worstIdle = -1;
    int missing = 0;
    for (const auto& m : modes_) {
        qint64 idle = -1, after = -1;
        int miss = 0;
        for (const auto& t : timings_) {
            if (t.mode != m.label) continue;
            if (t.header < 0) { ++miss; continue; }
            if (t.when == QStringLiteral("idle")) idle = std::max(idle, t.header);
            else after = std::max(after, t.header);
        }
        missing += miss;
        worst = std::max({worst, idle, after});
        worstIdle = std::max(worstIdle, idle);
        record(QStringLiteral("R2"), tr("Response times in %1").arg(m.label), miss ? QStringLiteral("partial") : QStringLiteral("ok"),
               tr("header within %1 ms idle, %2 ms after a program change%3")
                   .arg(idle >= 0 ? QString::number(idle) : QStringLiteral("—"), after >= 0 ? QString::number(after) : QStringLiteral("—"),
                        miss ? tr("; %n request(s) without answer", "", miss) : QString()));
    }
    if (worst >= 0) {
        // Attesa proposta: il doppio del peggiore, arrotondato a 50 ms, tra 250 e 800 ms
        const qint64 proposal = std::clamp<qint64>((worst * 2 + 49) / 50 * 50, 250, 800);
        conclusions_ << (proposal < 800
            ? tr("The slowest header arrived after %1 ms: the wait for an unanswered request can go from 800 to %2 ms.").arg(worst).arg(proposal)
            : tr("The slowest header arrived after %1 ms: keep the wait at 800 ms.").arg(worst));
    }
    if (missing) conclusions_ << tr("%n own request(s) got no answer: see the report.", "", missing);
}

QString ProbeController::writeReport() {
    QDir().mkpath(AppLog::folder());
    const QString path = AppLog::folder() + QStringLiteral("/probe-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmm")) + QStringLiteral(".md");
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return {};
    QTextStream o(&f);
    o << "# S90ES Architect: instrument tests\n\n";
    o << "- Date: " << started_ << "\n- App: " << QCoreApplication::applicationVersion() << "\n- Instrument: "
      << (midi_->simulated() ? "simulator" : "S90 ES") << "\n- Initial state: " << (originalMode_.isEmpty() ? QStringLiteral("not read") : originalMode_)
      << (originalNumber_ >= 0 ? QStringLiteral(" %1").arg(originalNumber_ + 1, 3, 10, QLatin1Char('0')) : QString()) << "\n\n";
    o << "## Conclusions\n\n";
    for (const auto& c : conclusions_) o << "- " << c.toString() << "\n";
    o << "\n## R1 Which edit buffer answers in each mode\n\nTime to the Bulk Header (and to the whole Bulk), in ms; — no answer within 2 s.\n\n| Mode |";
    for (PatchKind k : kAllKinds) o << " " << kindName(k) << " |";
    o << "\n|---|---|---|---|---|---|\n";
    for (const auto& m : modes_) {
        o << "| " << m.label << " |";
        for (PatchKind k : kAllKinds)
            for (const auto& a : answers_)
                if (a.mode == m.label && a.kind == kindName(k))
                    o << " " << (a.answered ? QStringLiteral("%1 (%2), %3 B").arg(a.header).arg(a.total).arg(a.bytes) : QStringLiteral("—")) << " |";
        o << "\n";
    }
    o << "\n## R2 Response times of the own edit buffer\n\n| Mode | When | Header (ms) | Whole Bulk (ms) |\n|---|---|---|---|\n";
    for (const auto& t : timings_)
        o << "| " << t.mode << " | " << t.when << " | " << (t.header >= 0 ? QString::number(t.header) : QStringLiteral("—")) << " | "
          << (t.total >= 0 ? QString::number(t.total) : QStringLiteral("—")) << " |\n";
    o << "\nTimes are measured by the application when it processes the messages (every 5 ms).\n";
    return path;
}

void ProbeController::finish(bool cancelled, const QString& why) {
    if (!running_) return;
    timeout_.stop();
    pending_.reset();
    pendingDone_ = nullptr;
    steps_.clear();
    running_ = false;
    if (!cancelled || !answers_.empty()) {
        conclude();
        reportPath_ = writeReport();
    }
    midi_->setProbing(false);
    status_ = cancelled ? (why.isEmpty() ? tr("Stopped.") : why) : tr("Done.");
    AppLog::event(AppLog::Level::Info, QStringLiteral("probe"), QStringLiteral("probe.finished"),
                  {{QStringLiteral("cancelled"), cancelled}, {QStringLiteral("report"), reportPath_},
                   {QStringLiteral("conclusions"), QJsonValue::fromVariant(conclusions_)}});
    emit changed();
}

void ProbeController::openReport() const {
    if (!reportPath_.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(reportPath_));
}

bool ProbeController::copyReport() const {
    QFile f(reportPath_);
    if (reportPath_.isEmpty() || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QGuiApplication::clipboard()->setText(QString::fromUtf8(f.readAll()));
    return true;
}
