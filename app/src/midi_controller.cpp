#include "midi_controller.hpp"

#include <QElapsedTimer>
#include <QGuiApplication>

#include "s90es/simulator.hpp"

#include "app_log.hpp"

#include "core_text.hpp"
#include "presets.hpp"
#include "s90es/library.hpp"
#include "s90es/params.hpp"

#include <QSettings>

#include <algorithm>

using s90es::midi::State;

MidiController::MidiController(Presets* presets, QObject* parent) : QObject(parent), presets_(presets) {
    // Il canale della tastiera dipende anche dal modo dello strumento (TRACK SELECT vale in MULTI)
    connect(this, &MidiController::settingsChanged, this, &MidiController::keyboardChannelChanged);
    connect(this, &MidiController::currentPatchRead, this, &MidiController::keyboardChannelChanged);
    QSettings s;
    s.beginGroup(QStringLiteral("midi"));
    in_ = s.value(QStringLiteral("in")).toString();
    out_ = s.value(QStringLiteral("out")).toString();
    device_ = s.value(QStringLiteral("device"), 1).toInt();
    channel_ = s.value(QStringLiteral("channel"), 1).toInt();
    gap_ = s.value(QStringLiteral("sysexGap"), 20).toInt();
    autoReconnect_ = s.value(QStringLiteral("autoReconnect"), true).toBool();
    follow_ = s.value(QStringLiteral("follow"), true).toBool();
    const QString auxIn = s.value(QStringLiteral("auxIn")).toString(), auxOut = s.value(QStringLiteral("auxOut")).toString();
    const bool auxThru = s.value(QStringLiteral("auxThru"), true).toBool(), auxTo = s.value(QStringLiteral("auxToInstrument"), true).toBool();
    auxControlsEditor_ = s.value(QStringLiteral("auxControlsEditor"), false).toBool();
    s.endGroup();
    transport_.tap = [this](bool out, s90es::ByteView m) {
        monitor_.add(out ? QStringLiteral("out") : QStringLiteral("in"), m);
        if (m.size() >= 24 && m[0] == 0xF0) noteBulk(out, m.size());   // blocchi di Bulk Dump, non i Parameter Change
        if (probeTap_) probeTap_(out, m, clock_.elapsed());
    };
    // Note della tastiera esterna allo strumento subito, dal thread di libremidi (vedi LibremidiAux::direct)
    aux_.direct = [this](s90es::ByteView v) {
        const int ch = directChannel_.load(std::memory_order_relaxed);
        if (!ch || v[0] < 0x80 || v[0] >= 0xF0) return;   // allo strumento mai SysEx né messaggi di sistema
        // EDC-32: i controller che l'editor in vista prende diventano Parameter Change, non CC
        if ((v[0] & 0xF0) == 0xB0 && v.size() >= 3 && editorControls_.load(std::memory_order_relaxed) && isEditorControl(v[1])) return;
        s90es::Bytes b(v.begin(), v.end());
        b[0] = std::uint8_t((b[0] & 0xF0) | (ch - 1));
        transport_.sendDirect(b);
    };
    if (!auxIn.isEmpty() || !auxOut.isEmpty()) setAux(auxIn, auxOut, auxThru, auxTo);
    else { auxThru_ = auxThru; auxToInstrument_ = auxTo; }

    clock_.start();
    timer_.setInterval(5);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &MidiController::tick);
    timer_.start();
    refreshPorts();
    if (autoReconnect_ && !in_.isEmpty() && !out_.isEmpty()) configure(in_, out_, device_);
}

MidiController::~MidiController() {
    aux_.close();
    allNotesOff();
    service_.disconnect();
}

QString MidiController::state() const {
    if (service_.working_offline()) return QStringLiteral("workingOffline");
    switch (service_.state()) {
        case State::Offline: return QStringLiteral("offline");
        case State::Checking: return QStringLiteral("checking");
        case State::Online: return QStringLiteral("online");
        case State::Unstable: return QStringLiteral("unstable");
    }
    return {};
}

bool MidiController::simulated() const {
    const auto cur = service_.settings();
    return cur.in == s90es::midi::Simulator::kPortName || cur.out == s90es::midi::Simulator::kPortName;
}

QString MidiController::stateText() const {
    if (service_.state() == State::Online && simulated())
        return tr("Connected to the built-in simulator, not to the instrument: what you read and send stays in the application. Choose the instrument's ports to work with the S90 ES.");
    if (service_.working_offline()) return tr("You chose to work offline: nothing is sent to the instrument.");
    if (!service_.note().empty()) return coreText(service_.note());
    switch (service_.state()) {
        case State::Offline: return tr("Not connected. Choose the instrument's ports or use “Find the S90 ES”.");
        case State::Checking: return tr("Asking the instrument who it is…");
        case State::Online: return tr("Connected: an S90 ES replies.");
        case State::Unstable: return coreText(s90es::msg("midi.unstable_no_write"));
    }
    return {};
}

QString MidiController::offlineReason() const { return coreText(service_.unavailable_reason()); }

void MidiController::setWorkingOffline(bool on) {
    if (on) allNotesOff();
    service_.set_working_offline(on);
    emit stateChanged();
}

void MidiController::setChannel(int ch) {
    ch = std::clamp(ch, 1, 16);
    if (ch == channel_) return;
    allNotesOff();
    channel_ = ch;
    keyboardChannel_ = 0;  // la tastiera torna a seguire il canale di base
    QSettings().setValue(QStringLiteral("midi/channel"), channel_);
    emit settingsChanged();
}

void MidiController::simulateUnplug(bool on) { transport_.simulator().unplugged = on; }

void MidiController::refreshPorts() {
    inputs_.clear();
    outputs_.clear();
    for (const auto& p : transport_.input_ports()) inputs_ << QString::fromStdString(p);
    for (const auto& p : transport_.output_ports()) outputs_ << QString::fromStdString(p);
    emit portsChanged();
}

void MidiController::configure(const QString& in, const QString& out, int device) {
    if (!connectionTrace_.id.isEmpty())
        AppLog::end(connectionTrace_, QStringLiteral("midi"), QStringLiteral("connect"), false, QStringLiteral("superseded"));
    connectionTrace_ = AppLog::begin(QStringLiteral("midi"), QStringLiteral("connect"),
                                     {{QStringLiteral("device_number"), std::clamp(device, 1, 16)}});
    s90es::midi::Settings s;
    s.in = in.toStdString();
    s.out = out.toStdString();
    s.device = std::uint8_t(std::clamp(device, 1, 16) - 1);
    s.sysex_gap_ms = gap_;
    configuring_ = true;   // la chiusura della connessione di prima non è l'esito di questa
    service_.configure(s, clock_.elapsed());
    configuring_ = false;
    emit stateChanged();
}

void MidiController::tryPorts(const QString& in, const QString& out, int device) {
    findIndex_ = -1;
    emit searchingChanged();
    configure(in, out, device);
}

void MidiController::findInstrument(int device) {
    refreshPorts();
    // Prima le coppie con lo stesso nome o con «S90» nel nome, poi tutte le altre:
    // con un'interfaccia MIDI il nome è quello dell'interfaccia (MIDI-15).
    candidates_.clear();
    auto add = [&](const QString& i, const QString& o) {
        if (!candidates_.contains({i, o})) candidates_ << qMakePair(i, o);
    };
    // Il simulatore interno non si cerca: si sceglie a mano. Altrimenti, se lo strumento non risponde,
    // la ricerca si fermerebbe lì e l'app sembrerebbe collegata all'S90 ES.
    const QString sim = QString::fromLatin1(s90es::midi::Simulator::kPortName);
    for (const auto& i : inputs_)
        for (const auto& o : outputs_)
            if (i != sim && o != sim && (i == o || (i.contains(QStringLiteral("S90")) && o.contains(QStringLiteral("S90"))))) add(i, o);
    for (const auto& i : inputs_)
        for (const auto& o : outputs_)
            if (i != sim && o != sim) add(i, o);
    findDevice_ = device;
    findIndex_ = -1;
    stepSearch();
}

void MidiController::stepSearch() {
    ++findIndex_;
    if (findIndex_ >= candidates_.size()) {
        findIndex_ = -1;
        service_.disconnect();
        emit searchingChanged();
        emit stateChanged();
        setLast(coreText(s90es::msg("midi.not_found")));
        return;
    }
    emit searchingChanged();
    configure(candidates_[findIndex_].first, candidates_[findIndex_].second, findDevice_);
    findDeadline_ = clock_.elapsed() + 1200;
}

void MidiController::apply(const QString& in, const QString& out, int device, int channel, int gap,
                           bool autoReconnect, bool follow) {
    findIndex_ = -1;
    emit searchingChanged();
    in_ = in;
    out_ = out;
    device_ = device;
    channel_ = channel;
    gap_ = gap;
    autoReconnect_ = autoReconnect;
    follow_ = follow;
    QSettings s;
    s.beginGroup(QStringLiteral("midi"));
    s.setValue(QStringLiteral("in"), in_);
    s.setValue(QStringLiteral("out"), out_);
    s.setValue(QStringLiteral("device"), device_);
    s.setValue(QStringLiteral("channel"), channel_);
    s.setValue(QStringLiteral("sysexGap"), gap_);
    s.setValue(QStringLiteral("autoReconnect"), autoReconnect_);
    s.setValue(QStringLiteral("follow"), follow_);
    s.endGroup();
    emit settingsChanged();
    auto cur = service_.settings();
    if (QString::fromStdString(cur.in) != in_ || QString::fromStdString(cur.out) != out_ ||
        cur.device != device_ - 1 || service_.state() == State::Offline)
        configure(in_, out_, device_);
}

void MidiController::restore() {
    findIndex_ = -1;
    emit searchingChanged();
    auto cur = service_.settings();
    if (QString::fromStdString(cur.in) != in_ || QString::fromStdString(cur.out) != out_ || cur.device != device_ - 1) {
        if (in_.isEmpty() || out_.isEmpty())
            service_.disconnect();
        else
            configure(in_, out_, device_);
    }
    emit stateChanged();
}

namespace {
// Banco della memoria dello strumento (Bulk Header) dai valori di Bank Select di un banco del pannello
int memoryFor(int msb, int lsb) {
    if (msb == 63 && lsb >= 0 && lsb <= 3) return lsb;  // PRE1-4
    if (msb == 0 && lsb == 0) return 0x06;              // GM
    if (msb == 63 && (lsb == 8 || lsb == 9)) return lsb; // USER1-2
    if (msb == 63 && lsb == 32) return 0x20;            // DR PRE
    if (msb == 127 && lsb == 0) return 0x21;            // DR GM
    if (msb == 63 && lsb == 40) return 0x28;            // DR USER
    return -1;
}
}  // namespace

namespace {
// Gestori dell'interfaccia lenti (log 4/12/2026: cicli MIDI fermi fino a 2,4 s dopo l'allineamento):
// i segnali che ridisegnano pannello ed editor girano dentro il ciclo MIDI, quindi si misurano e
// quelli oltre 150 ms finiscono nel log con il loro nome.
template <class F>
void timed(const char* what, F&& f) {
    QElapsedTimer t;
    t.start();
    f();
    if (const qint64 ms = t.elapsed(); ms > 150)
        AppLog::event(AppLog::Level::Warning, QStringLiteral("ui"), QStringLiteral("ui.slow_handler"),
                      {{QStringLiteral("signal"), QString::fromLatin1(what)}, {QStringLiteral("duration_ms"), ms}});
}
}  // namespace

void MidiController::tick() {
    // Latenza del ciclo MIDI (revisione architetturale, criticità 5): il ciclo gira sul thread
    // dell'interfaccia ogni 5 ms. Si misurano l'intervallo tra due cicli e la durata di poll();
    // il peggiore dei valori finisce nel log al massimo una volta ogni 10 s, solo se supera le soglie.
    const qint64 start = clock_.elapsed();
    if (lastTick_ > 0) worstGap_ = std::max(worstGap_, start - lastTick_);
    lastTick_ = start;
    service_.poll(start);
    updateTransfer(start);
    // Invio all'edit buffer in attesa: parte appena il trasferimento in corso finisce
    if (pendingSend_ && !service_.busy() && !liveHeld_) {
        auto ps = std::move(*pendingSend_);
        pendingSend_.reset();
        if (const auto err = sendEditBuffer(ps.patch, ps.what, std::move(ps.then)); !err.isEmpty())
            emit transferFinished(ps.what, err);
    }
    // Fine del trasferimento del Librarian: prima l'edit buffer in attesa (sopra), poi i Parameter Change
    // trattenuti, che vanno sopra il suono appena mandato
    if (!liveHeld_ && !pendingSend_ && !service_.busy() && service_.holding_parameter_changes()) {
        const auto n = service_.held_parameter_changes();
        const auto lost = service_.hold_parameter_changes(false);
        if (n) AppLog::event(lost ? AppLog::Level::Warning : AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("live_changes.released"),
                             {{QStringLiteral("count"), qint64(n)}, {QStringLiteral("lost"), qint64(lost)}});
        if (lost) setLast(tr("%n change(s) made during the transfer did not reach the instrument: read the sound again before going on", "", int(lost)));
    }
    // Ricollegamento automatico (23/12/2026): con l'USB, spegnendo lo strumento la porta sparisce e la
    // connessione passa a Offline; riaccendendolo la porta torna ma nessuno la riapriva. Ogni 2 s, se le
    // porte scelte ci sono di nuovo, si riaprono.
    if (autoReconnect_ && everOnline_ && service_.state() == State::Offline && !service_.working_offline()
        && findIndex_ < 0 && !in_.isEmpty() && !out_.isEmpty() && start >= nextReconnect_) {
        nextReconnect_ = start + 2000;
        QStringList ins, outs;
        for (const auto& p : transport_.input_ports()) ins << QString::fromStdString(p);
        for (const auto& p : transport_.output_ports()) outs << QString::fromStdString(p);
        if (ins != inputs_ || outs != outputs_) { inputs_ = ins; outputs_ = outs; emit portsChanged(); }
        if (ins.contains(in_) && outs.contains(out_)) {
            AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("connection.retry"), {});
            configure(in_, out_, device_);
        }
    }
    if (const auto dropped = transport_.takeInputDrops(); dropped)
        AppLog::event(AppLog::Level::Warning, QStringLiteral("midi"), QStringLiteral("input_queue_overflow"),
                      {{QStringLiteral("dropped_messages"), qint64(dropped)}});
    // poll() può emettere segnali che bloccano l'interfaccia a lungo: le richieste seguenti usano l'ora
    // aggiornata, altrimenti partono con una scadenza già passata
    const qint64 now = clock_.elapsed();
    if (syncDue_ && now >= syncDue_ && service_.online() && !probing_) {
        syncDue_ = 0;
        syncPending_ = true;
    }
    if (syncPending_ && !playback_ && !probing_ && service_.online() && !service_.busy()) syncWithInstrument();
    if (!playback_ && !probing_) {
        confirmMaster();
        pollMaster(now);
    }
    // Interruttore ARPEGGIO (il tasto dello strumento non trasmette): non durante un cambio di programma,
    // perché la rilettura che segue porta già il suo stato
    if (const auto a = arpAddress(); a && follow_ && !playback_ && !probing_ && !syncDue_ && !syncPending_ && service_.online() && !service_.busy() && now >= nextArpPoll_) {
        nextArpPoll_ = now + 2000;
        service_.parameter_request(*a);
    }
    pollAux();
    // Messaggi del MIDI Player: nel log e nel monitor dal thread dell'interfaccia
    for (const auto& m : transport_.takePlayed()) {
        const s90es::ByteView v(m.data(), m.size());
        AppLog::midi("OUT", v);
        if (transport_.tap) transport_.tap(true, v);
        trackActivity(m.data(), m.size());
        if (playerKeyboard_ >= 0 && m.size() >= 3 && (m[0] & 0x0F) == playerKeyboard_) {
            if ((m[0] & 0xF0) == 0x90) emit noteEvent(m[1], m[2] > 0, QStringLiteral("player"));
            else if ((m[0] & 0xF0) == 0x80) emit noteEvent(m[1], false, QStringLiteral("player"));
        }
    }
    updateActivity(clock_.elapsed());
    worstPoll_ = std::max(worstPoll_, clock_.elapsed() - start);
    if (start - latencyReported_ >= 10000) {
        // Avviso solo per un blocco vero (mezzo secondo fermi, o un giro che da solo dura 200 ms): ritardi di
        // qualche decina di ms (ridisegni, finestre che si aprono, il timer di Windows da 15,6 ms) non toccano
        // né i trasferimenti (attese di 400 ms) né il player (che ha il suo thread), e vanno solo nel log
        // dettagliato. Prima ogni 10 s c'era un avviso, che riempiva l'elenco dei problemi (17/12/2026).
        const bool stall = worstGap_ > 500 || worstPoll_ > 200;
        if (stall || worstGap_ > 50 || worstPoll_ > 10)
            AppLog::event(stall ? AppLog::Level::Warning : AppLog::Level::Debug, QStringLiteral("midi"), QStringLiteral("loop.latency"),
                          {{QStringLiteral("worst_gap_ms"), worstGap_}, {QStringLiteral("worst_poll_ms"), worstPoll_}});
        worstGap_ = worstPoll_ = 0;
        latencyReported_ = start;
    }
    if (findIndex_ >= 0) {
        if (service_.state() == State::Online) {
            const auto [i, o] = candidates_[findIndex_];
            findIndex_ = -1;
            emit searchingChanged();
            in_ = i;
            out_ = o;
            device_ = findDevice_;
            emit settingsChanged();
        } else if (clock_.elapsed() >= findDeadline_) {
            stepSearch();
        }
    }
}

void MidiController::state_changed(State state, const s90es::Message& error) {
    // «midi.connected» accompagna il collegamento riuscito: non è un avviso (si vedeva tra gli errori, EDC-59)
    const bool problem = !error.empty() && error.key != "midi.connected";
    AppLog::event(problem ? AppLog::Level::Warning : AppLog::Level::Info, QStringLiteral("midi"),
                  QStringLiteral("connection.state_changed"),
                  {{QStringLiteral("state_code"), int(state)},
                   {QStringLiteral("has_error"), problem},
                   {QStringLiteral("error_code"), QString::fromStdString(error.key)}});
    if (!connectionTrace_.id.isEmpty() && state != State::Checking && !(configuring_ && state == State::Offline && error.empty())) {
        AppLog::end(connectionTrace_, QStringLiteral("midi"), QStringLiteral("connect"), state == State::Online,
                    error.empty() ? (state == State::Online ? QString() : QStringLiteral("not_connected"))
                                  : QString::fromStdString(error.key),
                    {{QStringLiteral("state_code"), int(state)}});
        connectionTrace_ = {};
    }
    // Rete di sicurezza (MIDI-13): tornati in linea dopo essere stati collegati
    const bool on = state == State::Online;
    if (on && !wasOnline_ && everOnline_) {
        AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("connection.reconnected"), {});
        emit reconnected();
    }
    // Primo collegamento: l'app si allinea a ciò che è scelto sullo strumento (modo, programma, editor)
    if (on && !everOnline_) syncPending_ = true;
    if (on) everOnline_ = true;
    // Instabile non è una disconnessione: tornando in linea da lì non si rilegge (MIDI-13 è per cavo e
    // alimentazione); da Checking (risposte perse) e da Offline sì
    if (state != State::Unstable) wasOnline_ = on;
    emit stateChanged();
}

void MidiController::short_message(s90es::ByteView m) {
    if (m.empty()) return;
    const int status = m[0] & 0xF0;
    const auto src = QStringLiteral("instrument");
    trackActivity(m.data(), m.size());
    // Si suona: la lettura periodica del master aspetta (non deve rallentare lo strumento)
    if (status >= 0x80 && status <= 0xE0 && status != 0xC0) lastPlayed_ = clock_.elapsed();
    if (status == 0x90 && m.size() >= 3) {
        emit noteEvent(m[1], m[2] > 0, src);
        if (m[2] > 0) emit noteIn(m[1], m[2], src);
    } else if (status == 0x80 && m.size() >= 3) {
        emit noteEvent(m[1], false, src);
    } else if (status == 0xE0 && m.size() >= 3) {
        emit pitchBendEvent(((m[2] << 7) | m[1]) - 8192, src);
    } else if (status == 0xB0 && m.size() >= 3) {
        if (m[1] == 1) emit modulationEvent(m[2], src);
        incomingSlider(m[1], nullptr, m[2]);
        if (m[1] == 0) bankMsb_ = m[2];
        if (m[1] == 32) bankLsb_ = m[2];
    } else if (status == 0xC0 && m.size() >= 2 && follow_) {
        // Lo strumento non dice il modo: scegliendo un master trasmette il programma che il master richiama,
        // uguale a una scelta in VOICE o PERFORM. Poco dopo l'ultimo cambio si rilegge che cosa è scelto
        // (l'edit buffer risponde solo per il modo corrente) e il pannello si allinea.
        if (!probing_) syncDue_ = clock_.elapsed() + 700;
        expectFromApp_ = false;  // cambio fatto sullo strumento: il modo va confermato (vedi syncWithInstrument)
        // Prove del 4/12/2026: i tasti dei modi non trasmettono il Mode Change; in PERFORM lo strumento
        // manda Bank Select 63/64 e il Program Change della performance. Così il pannello segue il modo.
        if (bankMsb_ == 63 && (bankLsb_ == 64 || bankLsb_ == 65)) {
            emit modeProgramEvent(bankLsb_ == 64 ? QStringLiteral("PERFORM") : QStringLiteral("MULTI/SEQPLAY"), m[1]);
            if (bankLsb_ == 64) noteProgram(s90es::PatchKind::Performance, 0x40, m[1], -1, false);
            else if (m[1] < 64) noteProgram(s90es::PatchKind::Multi, 0x41, m[1], -1, false);
            return;
        }
        int bank = presets_->bankFor(bankMsb_, bankLsb_);
        if (bank >= 0) {
            noteProgram(presets_->isDrum(bank) ? s90es::PatchKind::DrumKit : s90es::PatchKind::NormalVoice,
                        memoryFor(bankMsb_, bankLsb_), m[1], bank, false);
            timed("programEvent", [&] { emit programEvent(bank, m[1], src); });
        }
    }
    if (status != 0xF0)
        setLast(tr("In: %1").arg(QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(m.data()),
                                                                  qsizetype(m.size())).toHex(' ').toUpper())));
}

// SysEx che il servizio non gestisce: si annotano tutti nel log (servono a capire che cosa trasmette
// lo strumento premendo i suoi tasti) e si riconosce il cambio di modo
void MidiController::other_sysex(s90es::ByteView m) {
    if (probing_) return;  // le risposte alle prove le legge ProbeController dal suo aggancio
    // Impostazioni dello strumento (area System): Bulk Dump 00 mid 00, chiesto da InstrumentSettings
    if (auto d = s90es::parse_bulk_dump(m); d && d->addr.hi == 0x00 && d->addr.lo == 0x00) {
        // Numeri di controller degli slider ASSIGN (System Common)
        if (d->addr.mid == 0x00 && d->data.size() > 0x37) {
            const std::array<int, 4> a{d->data[0x2D], d->data[0x2E], d->data[0x36], d->data[0x37]};
            if (a != assignCc_) {
                assignCc_ = a;
                emit settingsChanged();  // il pannello rilegge sliderMap
            }
        }
        emit systemBlock(d->addr.mid, QByteArray(reinterpret_cast<const char*>(d->data.data()), qsizetype(d->data.size())));
        return;
    }
    // Risposta al Parameter Request dell'Arp Switch (arriva ogni 1,5 s: non va nel log)
    if (const auto a = arpAddress(); a && m.size() == 10 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[3] == 0x7F && m[4] == 0x01 &&
        m[5] == a->hi && m[6] == a->mid && m[7] == a->lo) {
        setArpState(m[8] != 0);
        return;
    }
    const QString hex = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(m.data()), qsizetype(std::min<std::size_t>(m.size(), 64))).toHex(' ').toUpper());
    AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("sysex.unsolicited"),
                  {{QStringLiteral("bytes"), hex}, {QStringLiteral("size"), qint64(m.size())}});
    // Control slider mossi sullo strumento (ARP FX, EQ, VOLUME, Tempo): Parameter Change di uno o due byte
    if (m.size() >= 10 && m.size() <= 11 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[3] == 0x7F && m[4] == 0x01) {
        const s90es::Address a{m[5], m[6], m[7]};
        incomingSlider(-1, &a, m.size() == 11 ? (m[8] << 7) | m[9] : m[8]);
    }
    // F0 43 1n 7F 01 0A 00 01 vv F7: Mode Change (Data List, System)
    if (m.size() >= 10 && m[1] == 0x43 && (m[2] & 0xF0) == 0x10 && m[3] == 0x7F && m[4] == 0x01 && m[5] == 0x0A && m[6] == 0x00 && m[7] == 0x01) {
        const int v = m[8];
        const QString mode = v == 0 ? QStringLiteral("VOICE") : v == 1 ? QStringLiteral("PERFORM") : v == 3 ? QStringLiteral("MULTI/SEQPLAY") : v == 4 ? QStringLiteral("MASTER") : QString();
        if (!mode.isEmpty()) {
            setLast(tr("In: Mode Change %1").arg(mode));
            timed("modeEvent", [&] { emit modeEvent(mode); });
        }
    }
}

void MidiController::sendShort(std::initializer_list<int> bytes, const QString& text) {
    s90es::Bytes b;
    for (int x : bytes) b.push_back(std::uint8_t(x));
    if (service_.send_short(b).empty()) { setLast(text); trackActivity(b.data(), b.size()); }
}

void MidiController::setProbing(bool on, bool resync) {
    if (on == probing_) return;
    probing_ = on;
    syncDue_ = 0;
    syncPending_ = !on && resync;  // finite le prove: ci si riallinea con lo strumento
}

void MidiController::setProbeTap(std::function<void(bool, s90es::ByteView, qint64)> tap) { probeTap_ = std::move(tap); }

void MidiController::noteBulk(bool out, std::size_t n) {
    (out ? lastBulkOut_ : lastBulkIn_) = clock_.elapsed();
    transferBytes_ += qint64(n);
}

void MidiController::updateTransfer(qint64 now) {
    // L'indicatore compare quando i Bulk Dump scorrono da più di 1 s (la lettura di una sola voce
    // dopo un cambio di programma non lo accende) e resta un attimo dopo la fine, così una serie di
    // letture non lo fa lampeggiare; mentre è acceso, anche l'attesa di una risposta lo tiene acceso
    const qint64 last = std::max(lastBulkIn_, lastBulkOut_);
    const bool flowing = now - last < 300;
    const QString kind = lastBulkOut_ >= lastBulkIn_ ? QStringLiteral("write") : QStringLiteral("read");
    if (!transferring_) {
        if (!flowing) {
            transferSince_ = -1;
            transferBytes_ = 0;
            return;
        }
        if (transferSince_ < 0) transferSince_ = now;
        if (now - transferSince_ < 1000) return;
        transferring_ = true;
    } else if (now - last > 900 && !service_.busy()) {
        transferring_ = false;
        transferSince_ = -1;
        transferBytes_ = shownBytes_ = 0;
        emit transferChanged();
        return;
    } else if (kind == transferKind_ && (transferBytes_ == shownBytes_ || now - lastTransferEmit_ < 250)) {
        return;
    }
    transferKind_ = kind;
    shownBytes_ = transferBytes_;
    lastTransferEmit_ = now;
    emit transferChanged();
}

void MidiController::trackActivity(const std::uint8_t* m, std::size_t n) {
    if (n < 3) return;
    const int st = m[0] & 0xF0, ch = m[0] & 0x0F;
    if (m[0] >= 0xF0) return;
    if (st == 0x90 && m[2] > 0) { ++held_[ch]; lastOn_[ch] = clock_.elapsed(); }
    else if (st == 0x80 || (st == 0x90 && m[2] == 0)) held_[ch] = std::max(0, held_[ch] - 1);
    else if (st == 0xB0 && (m[1] == 120 || m[1] == 123)) held_[ch] = 0;   // All Sound Off, All Notes Off
    else return;
    updateActivity(clock_.elapsed());
}

void MidiController::updateActivity(qint64 now) {
    int mask = 0;
    for (int c = 0; c < 16; ++c) {
        // Note tenute da più di un minuto senza altre note: un Note Off perso, il LED non resta acceso
        if (held_[c] > 0 && now - lastOn_[c] > 60000) held_[c] = 0;
        if (held_[c] > 0 || (lastOn_[c] && now - lastOn_[c] < 150)) mask |= 1 << c;
    }
    if (mask != activeMask_) { activeMask_ = mask; emit activityChanged(); }
}

void MidiController::setLast(const QString& t) {
    lastMidi_ = t;
    emit lastMidiChanged();
}

void MidiController::noteOn(int note, int velocity) {
    emit noteEvent(note, true, QStringLiteral("mouse"));
    sendShort({0x90 | (kbd() - 1), note & 0x7F, std::clamp(velocity, 1, 127)},
              tr("Note On %1 · velocity %2 · Ch %3").arg(note).arg(velocity).arg(kbd()));
}

void MidiController::noteOff(int note) {
    emit noteEvent(note, false, QStringLiteral("mouse"));
    sendShort({0x80 | (kbd() - 1), note & 0x7F, 64}, tr("Note Off %1 · Ch %2").arg(note).arg(kbd()));
}

void MidiController::pitchBend(int value) {
    int v = std::clamp(value, -8192, 8191) + 8192;
    sendShort({0xE0 | (kbd() - 1), v & 0x7F, v >> 7}, tr("Pitch Bend %1").arg(value));
}

void MidiController::modulation(int value) {
    sendShort({0xB0 | (kbd() - 1), 1, std::clamp(value, 0, 127)}, tr("Modulation %1").arg(value));
}

void MidiController::selectProgram(int bank, int number, const QString& source) {
    int ch = 0xB0 | (channel_ - 1);
    sendShort({ch, 0, presets_->msb(bank)}, {});
    sendShort({ch, 32, presets_->lsb(bank)}, {});
    sendShort({0xC0 | (channel_ - 1), number & 0x7F},
              tr("Bank Select %1/%2 · Program Change %3 (%4)")
                  .arg(presets_->msb(bank))
                  .arg(presets_->lsb(bank))
                  .arg(number)
                  .arg(presets_->name(bank, number)));
    noteProgram(presets_->isDrum(bank) ? s90es::PatchKind::DrumKit : s90es::PatchKind::NormalVoice,
                memoryFor(presets_->msb(bank), presets_->lsb(bank)), number, bank, true);
    emit programEvent(bank, number, source);
    syncDue_ = clock_.elapsed() + 700;  // la nuova patch: slider, ARPEGGIO e copia dello strumento
}

// Programma di PERFORM, MULTI o MASTER (lo strumento deve già essere nel modo).
// PERFORM: Bank Select 63/64 + Program Change (verificato il 4/12/2026). MULTI: 63/65 + Program Change
// sul canale di ricezione di base (Owner's Manual, «Selecting Multis from a computer»): un Program Change
// senza banco cambia solo la voce della parte 1. MASTER: Parameter Change 0A 00 00 = Master Number
// Select (Data List); il Program Change non lo cambia (prove del 4/12/2026).
void MidiController::selectModeProgram(const QString& mode, int number, const QString& label) {
    const int ch = 0xB0 | (channel_ - 1);
    if (mode == QStringLiteral("MASTER")) {
        s90es::Bytes d{std::uint8_t(number & 0x7F)};
        if (service_.parameter_change({0x0A, 0x00, 0x00}, d).empty())
            setLast(tr("Master Number Select %1 (%2)").arg(number).arg(label));
        noteProgram(s90es::PatchKind::Master, 0x7F, number, -1, true);
        syncDue_ = clock_.elapsed() + 700;
        return;
    }
    const int lsb = mode == QStringLiteral("MULTI/SEQPLAY") ? 65 : 64;
    noteProgram(lsb == 65 ? s90es::PatchKind::Multi : s90es::PatchKind::Performance, lsb == 65 ? 0x41 : 0x40, number, -1, true);
    sendShort({ch, 0, 63}, {});
    sendShort({ch, 32, lsb}, {});
    sendShort({0xC0 | (channel_ - 1), number & 0x7F}, tr("Bank Select 63/%1 · Program Change %2 (%3)").arg(lsb).arg(number).arg(label));
    syncDue_ = clock_.elapsed() + 700;
}

void MidiController::programChange(int number, const QString& label) {
    sendShort({0xC0 | (channel_ - 1), number & 0x7F}, tr("Program Change %1 (%2)").arg(number).arg(label));
}

void MidiController::allNotesOff() {
    if (service_.online()) {
        s90es::Bytes b{std::uint8_t(0xB0 | (channel_ - 1)), 123, 0};
        service_.send_short(b);
        if (kbd() != channel_) {
            b[0] = std::uint8_t(0xB0 | (kbd() - 1));
            service_.send_short(b);
        }
    }
}

void MidiController::controlChange(int cc, int value) {
    sendShort({0xB0 | (kbd() - 1), cc & 0x7F, std::clamp(value, 0, 127)}, tr("Control Change %1 = %2").arg(cc).arg(value));
}

void MidiController::requestSync(int ms) {
    if (!service_.online() || probing_) return;
    syncDue_ = clock_.elapsed() + std::max(1, ms);
}

void MidiController::modeChange(const QString& mode) {
    int v = mode == QStringLiteral("VOICE") ? 0 : mode == QStringLiteral("PERFORM") ? 1
          : mode == QStringLiteral("MULTI/SEQPLAY") ? 3 : mode == QStringLiteral("MASTER") ? 4 : -1;
    if (v < 0) return;
    s90es::Bytes d{std::uint8_t(v)};
    if (service_.parameter_change({0x0A, 0x00, 0x01}, d).empty()) setLast(tr("Mode Change %1 (0A 00 01 = %2)").arg(mode).arg(v));
    syncDue_ = clock_.elapsed() + 500;  // si rilegge che cosa è scelto: slider, ARPEGGIO e nomi seguono il nuovo modo
    // La rilettura prova per primo l'edit buffer di questo modo (vedi Service::read_current)
    syncExpect_ = v == 1 ? s90es::PatchKind::Performance : v == 3 ? s90es::PatchKind::Multi
                : v == 4 ? s90es::PatchKind::Master : s90es::PatchKind::NormalVoice;
    voiceModeSure_ = v == 0;
    expectFromApp_ = true;
    emit modeRequested(mode);
}

void MidiController::holdLive(bool on) {
    if (on == liveHeld_) return;
    liveHeld_ = on;
    if (on) service_.hold_parameter_changes(true);  // il rilascio lo fa tick(), dopo l'eventuale edit buffer
    emit transferChanged();
}

QString MidiController::sendEditBuffer(const s90es::Patch& p, const QString& what, std::function<void()> then) {
    // Con un altro trasferimento in corso l'invio aspetta il suo turno invece di fallire (23/12/2026: nel
    // log tanti «invio all'edit buffer non riuscito, altro trasferimento in corso», per esempio scorrendo
    // i suoni del catalogo o tornando al multi dopo un brano). Ne aspetta uno solo, l'ultimo: quello che
    // conta è ciò che l'utente ha chiesto per ultimo; quello sostituito non si manda più.
    if (service_.busy() || liveHeld_) {
        if (pendingSend_)
            AppLog::event(AppLog::Level::Debug, QStringLiteral("midi"), QStringLiteral("send_edit_buffer.superseded"),
                          {{QStringLiteral("what"), pendingSend_->what}});
        pendingSend_ = PendingSend{p, what, std::move(then)};
        return {};
    }
    const auto trace = AppLog::begin(QStringLiteral("midi"), QStringLiteral("send_edit_buffer"),
                                     {{QStringLiteral("patch_kind"), int(p.kind())}});
    auto e = service_.send_edit_buffer(p, [this, what, trace, then](const s90es::Message& err) {
        AppLog::end(trace, QStringLiteral("midi"), QStringLiteral("send_edit_buffer"), err.empty(),
                    QString::fromStdString(err.key));
        if (err.empty()) setLast(tr("Sent to the edit buffer: %1").arg(what));
        emit transferFinished(what, coreText(err));
        if (err.empty() && then) then();
    }, clock_.elapsed());
    if (!e.empty()) AppLog::end(trace, QStringLiteral("midi"), QStringLiteral("send_edit_buffer"), false,
                                QString::fromStdString(e.key));
    return coreText(e);
}

QString MidiController::storePatch(const s90es::Patch& original, std::uint8_t bank, std::uint8_t number, bool force,
                                   const QString& what) {
    // Si scrive la patch com'è; nella copia della memoria va com'è stata riletta (review del 27/12/2026)
    const s90es::Patch& p = original;
    const auto trace = AppLog::begin(QStringLiteral("midi"), QStringLiteral("store_patch"),
                                     {{QStringLiteral("patch_kind"), int(p.kind())},
                                      {QStringLiteral("bank_code"), int(bank)},
                                      {QStringLiteral("position"), int(number)},
                                      {QStringLiteral("forced"), force}});
    // Tra Bulk 10 00 00 e 11 00 00, poi l'attesa: così la voce resta anche spegnendo lo strumento
    // (prova F5 del 23/12/2026; senza, restava solo nella RAM)
    service_.begin_write();
    auto e = service_.store(p, bank, number, force, [this, what, trace, p, bank, number](const s90es::Message& err) {
        const s90es::Patch stored = service_.last_readback().value_or(p);
        service_.end_write([this, what, trace, p, stored, bank, number, err](const s90es::Message& closeErr) {
            const auto& fail = err.empty() ? closeErr : err;
            AppLog::end(trace, QStringLiteral("midi"), QStringLiteral("store_patch"), fail.empty(),
                        QString::fromStdString(fail.key));
            if (fail.empty()) setLast(tr("Written and verified: %1").arg(what));
            // Con la cornice non chiusa la scrittura non è certa: niente copia della memoria né riselezione
            if (fail.empty()) reselectAfterStore(p.kind(), bank, number);
            if (fail.empty()) timed("memoryKnown", [&] { emit memoryKnown(bank, number, stored); });
            emit transferFinished(what, coreText(fail));
        }, clock_.elapsed());
    }, clock_.elapsed());
    if (!e.empty()) {
        service_.end_write(nullptr, clock_.elapsed());
        AppLog::end(trace, QStringLiteral("midi"), QStringLiteral("store_patch"), false, QString::fromStdString(e.key));
    }
    return coreText(e);
}

// ---- Porte ausiliarie (MIDI-10) ----

bool MidiController::isEditorControl(int cc) {
    return cc == 7 || cc == 10 || cc == 71 || cc == 72 || cc == 73 || cc == 74 || cc == 91 || cc == 93;
}

void MidiController::setAuxControlsEditor(bool on) {
    if (on == auxControlsEditor_) return;
    auxControlsEditor_ = on;
    if (!on) editorControls_.store(false, std::memory_order_relaxed);
    QSettings().setValue(QStringLiteral("midi/auxControlsEditor"), on);
    AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("aux.controls_editor"), {{QStringLiteral("enabled"), on}});
    emit auxChanged();
}

void MidiController::setEditorControls(bool on) {
    on = on && auxControlsEditor_;
    if (on == editorControls_.load(std::memory_order_relaxed)) return;
    editorControls_.store(on, std::memory_order_relaxed);
    emit auxChanged();
}

void MidiController::setAux(const QString& in, const QString& out, bool thru, bool toInstrument) {
    QStringList errs;
    if (in != auxIn_ || !aux_.inOpen() != in.isEmpty())
        if (auto e = aux_.openIn(in.toStdString()); !e.empty()) errs << coreText(e);
    if (out != auxOut_ || !aux_.outOpen() != out.isEmpty()) {
        std::lock_guard l(auxOutMutex_);  // il MIDI Player può scriverci dal suo thread (OFF-09)
        if (auto e = aux_.openOut(out.toStdString()); !e.empty()) errs << coreText(e);
    }
    auxIn_ = in;
    auxOut_ = out;
    auxThru_ = thru;
    auxToInstrument_ = toInstrument;
    auxError_ = errs.join(QStringLiteral(" · "));
    QSettings st;
    st.beginGroup(QStringLiteral("midi"));
    st.setValue(QStringLiteral("auxIn"), in);
    st.setValue(QStringLiteral("auxOut"), out);
    st.setValue(QStringLiteral("auxThru"), thru);
    st.setValue(QStringLiteral("auxToInstrument"), toInstrument);
    st.endGroup();
    AppLog::event(errs.isEmpty() ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("midi"), QStringLiteral("aux.configured"),
                  {{QStringLiteral("aux_in"), in}, {QStringLiteral("aux_out"), out}, {QStringLiteral("thru"), thru},
                   {QStringLiteral("to_instrument"), toInstrument}, {QStringLiteral("error"), auxError_}});
    emit auxChanged();
}

void MidiController::pollAux() {
    // Gli inoltri sono già partiti dal thread di libremidi; qui restano monitor, log e tastiera a video
    directChannel_.store(auxToInstrument_ && service_.online() ? kbd() : 0, std::memory_order_relaxed);
    aux_.directThru = auxThru_;
    for (const auto& m : transport_.takeDirect()) {
        const s90es::ByteView v(m.data(), m.size());
        AppLog::midi("OUT", v);
        if (transport_.tap) transport_.tap(true, v);
        trackActivity(m.data(), m.size());
    }
    if (!aux_.inOpen()) return;
    for (auto& m : aux_.receive()) {
        if (m.empty()) continue;
        const s90es::ByteView v(m.data(), m.size());
        monitor_.add(QStringLiteral("aux-in"), v);
        if (auxThru_ && aux_.outOpen()) monitor_.add(QStringLiteral("aux-out"), v);
        const int status = m[0] & 0xF0;
        if (m[0] >= 0xF0) continue;
        if (status == 0x90 && m.size() >= 3) {
            emit noteEvent(m[1], m[2] > 0, QStringLiteral("aux"));
            if (m[2] > 0) emit noteIn(m[1], m[2], QStringLiteral("aux"));
        }
        if (status == 0x80 && m.size() >= 3) emit noteEvent(m[1], false, QStringLiteral("aux"));
        if (status == 0xB0 && m.size() >= 3 && editorControls_.load(std::memory_order_relaxed) && isEditorControl(m[1]))
            emit controlIn((m[0] & 0x0F) + 1, m[1], m[2]);
    }
}

// ---- Allineamento allo strumento ----

namespace {
QString modeOf(s90es::PatchKind k) {
    switch (k) {
        case s90es::PatchKind::Performance: return QStringLiteral("PERFORM");
        case s90es::PatchKind::Multi: return QStringLiteral("MULTI/SEQPLAY");
        case s90es::PatchKind::Master: return QStringLiteral("MASTER");
        default: return QStringLiteral("VOICE");
    }
}
}  // namespace

QString MidiController::instrumentMode() const { return current_ ? modeOf(current_->kind()) : QString(); }

// Dopo la chiusura della scrittura (Bulk 11 00 00) il display dello strumento è andato su PRE1 001
// (prova del 23/12/2026, Store di una voce in VOICE): si sceglie la posizione appena scritta, come dopo
// uno Store fatto sul pannello. Solo se lo strumento è nel modo di quella patch.
void MidiController::reselectAfterStore(s90es::PatchKind kind, std::uint8_t bank, std::uint8_t number) {
    if (!current_ || !service_.online() || playback_ || probing_) return;
    const bool voiceLike = kind == s90es::PatchKind::NormalVoice || kind == s90es::PatchKind::DrumKit;
    if (modeOf(current_->kind()) != modeOf(kind)) return;
    if (voiceLike) {
        const int b = presets_->bankFor(63, bank == 0x28 ? 40 : bank);
        if (b >= 0) selectProgram(b, number, QStringLiteral("store"));
        return;
    }
    const QString name = QString::fromStdString(current_->name()).trimmed();
    selectModeProgram(modeOf(kind), number, name);
}

namespace {
bool isUserMemory(int mem) { return mem == 8 || mem == 9 || mem == 0x28; }  // USER1-2, DR USER: si possono cambiare
QString bare(const QString& n) {  // "Ap:Natural S" -> "Natural S"
    const int c = n.indexOf(QLatin1Char(':'));
    return (c >= 0 && c <= 3 ? n.mid(c + 1) : n).trimmed();
}
}  // namespace

void MidiController::syncWithInstrument() {
    syncPending_ = false;
    const auto trace = AppLog::begin(QStringLiteral("midi"), QStringLiteral("sync_with_instrument"), {});
    std::optional<s90es::PatchKind> prefer;
    prefer = syncExpect_;
    const qint64 readAt = clock_.elapsed();
    // Con un tipo atteso diverso dal master, il master si chiede solo dopo: ma in MASTER risponde anche
    // l'edit buffer di ciò che il master richiama (un multi, prove del 16/12/2026), e l'app credeva di
    // essere in MULTI. Dopo una lettura così si conferma il modo chiedendo il master (confirmMaster_).
    // Solo dopo un cambio fatto sullo strumento: se il modo l'ha scelto l'app è certo (e N4 resta a una lettura).
    const bool confirm = prefer && *prefer != s90es::PatchKind::Master && !expectFromApp_;
    auto e = service_.read_current([this, trace, readAt, confirm](std::optional<s90es::Patch> p, const s90es::Message& err) {
        AppLog::end(trace, QStringLiteral("midi"), QStringLiteral("sync_with_instrument"), bool(p), QString::fromStdString(err.key));
        if (!p) {
            setLast(tr("Could not tell what is chosen on the instrument: %1").arg(coreText(err)));
            // Solo se non c'è già un'altra rilettura in arrivo (per esempio dopo un cambio di modo fatto
            // mentre questa era in corso): l'errore di una lettura vecchia non deve coprire quella nuova
            if (!syncPending_ && syncDue_ == 0) emit syncFailed(coreText(err));
            return;
        }
        // Uguale a prima (tipo e dati): lo strumento probabilmente non ha preso il cambio di programma
        unchanged_ = current_ && current_->kind() == p->kind() && current_->data() == p->data();
        current_ = std::move(p);
        nextArpPoll_ = clock_.elapsed() + 2000;  // lo stato dell'arpeggio è appena arrivato con la patch
        if (const auto a = arpAddress())
            if (const auto* sw = s90es::params::find(current_->kind() == s90es::PatchKind::NormalVoice ? "407016" : current_->kind() == s90es::PatchKind::DrumKit ? "467016"
                                                     : current_->kind() == s90es::PatchKind::Performance ? "300016" : "360016"))
                setArpState(s90es::params::get(*current_, *sw, 0) != 0);
        arpFromMaster();
        timed("currentPatchRead", [&] { emit currentPatchRead(); });
        confirmMaster_ = confirm && current_->kind() != s90es::PatchKind::Master;
        locateCurrent(readAt);
    }, clock_.elapsed(), prefer);
    if (e.empty()) {  // vale per una lettura: poi il modo può cambiare dallo strumento
        syncExpect_.reset();
        voiceModeSure_ = false;
    }
    if (!e.empty()) syncPending_ = e.key == "midi.busy";  // riprova appena il servizio è libero
}

void MidiController::locateCurrent(qint64 readAt) {
    const auto& p = *current_;
    const QString name = QString::fromStdString(p.name()).trimmed();
    // Patch appena scelta (dallo strumento o dall'app): la posizione è nota. Un preset non cambia mai,
    // quindi con il nome uguale non serve rileggerlo; una memoria utente si rilegge una volta sola, per
    // aggiornare la copia dello strumento. Prima si cercavano fino a 6 memorie con lo stesso nome a ogni
    // cambio di suono: decine di Bulk Dump che rallentavano lo strumento (prove del 13/12/2026).
    // Un programma scelto mentre la lettura era già partita vale per la lettura seguente, non per questa
    std::optional<Candidate> exact;
    const bool fresh = lastProgram_ && lastProgram_->at <= readAt;
    if (fresh && lastProgram_->kind == p.kind() && lastProgram_->memory >= 0 && readAt - lastProgram_->at < 10000) {
        if (lastProgram_->kind == s90es::PatchKind::NormalVoice || lastProgram_->kind == s90es::PatchKind::DrumKit) {
            exact = Candidate{std::uint8_t(lastProgram_->memory), lastProgram_->number, lastProgram_->panelBank};
        } else if (const auto* info = s90es::library::bank_info(std::uint8_t(lastProgram_->memory))) {
            exact = Candidate{info->memory, lastProgram_->number, -1};
        }
    }
    if (fresh) lastProgram_.reset();
    if (exact && exact->panelBank >= 0 && !isUserMemory(exact->memory)
        && bare(presets_->name(exact->panelBank, exact->number)).compare(name, Qt::CaseInsensitive) == 0) {
        announceCurrent(exact->panelBank, exact->number, exact->memory);
        return;
    }
    // Memoria utente appena richiamata: l'edit buffer appena letto è il contenuto della memoria, quindi
    // aggiorna anche la copia dello strumento, senza una seconda lettura (prima: un Bulk in più a ogni
    // suono utente, 8 KB per un drum kit; analisi del 15/12/2026)
    // Ma se l'edit buffer è identico a quello di prima, lo strumento non ha preso il cambio (canale
    // sbagliato, Program Change ignorato): scriverlo in quella posizione copiava il nome del suono
    // precedente su altre memorie (bug del 17/12/2026). Allora la posizione si verifica leggendola.
    if (exact && (exact->panelBank < 0 || isUserMemory(exact->memory)) && unchanged_) {
        AppLog::event(AppLog::Level::Warning, QStringLiteral("midi"), QStringLiteral("program.not_taken"),
                      {{QStringLiteral("memory"), int(exact->memory)}, {QStringLiteral("number"), exact->number}, {QStringLiteral("name"), name}});
    } else if (exact && (exact->panelBank < 0 || isUserMemory(exact->memory))) {
        const s90es::Patch mem = p;
        timed("memoryKnown", [&] { emit memoryKnown(exact->memory, exact->number, mem); });
        announceCurrent(exact->panelBank, exact->number, exact->memory);
        return;
    }
    QList<Candidate> cands;
    if (exact) cands << *exact;
    const auto add = [&](const Candidate& c) {
        if (!exact || c.memory != exact->memory || c.number != exact->number) cands << c;
    };
    if (p.kind() == s90es::PatchKind::NormalVoice || p.kind() == s90es::PatchKind::DrumKit) {
        const bool drum = p.kind() == s90es::PatchKind::DrumKit;
        for (int b = 0; b < presets_->banks().size(); ++b) {
            if (presets_->isDrum(b) != drum) continue;
            const int mem = memoryFor(presets_->msb(b), presets_->lsb(b));
            if (mem < 0) continue;
            for (int n = 0; n < presets_->size(b); ++n)
                if (bare(presets_->name(b, n)).compare(name, Qt::CaseInsensitive) == 0) add(Candidate{std::uint8_t(mem), n, b});
        }
    } else if (slotFinder_) {
        const int code = p.kind() == s90es::PatchKind::Performance ? 0x40 : p.kind() == s90es::PatchKind::Multi ? 0x41 : 0x7F;
        const auto* info = s90es::library::bank_info(std::uint8_t(code));
        for (int n : slotFinder_(code, name))
            if (info) add(Candidate{info->memory, n, -1});
    }
    // I candidati si rileggono dalla memoria: si conferma la posizione (con più candidati, per esempio
    // una copia in USER, si sceglie quella uguale) e la copia dello strumento si aggiorna con ciò che
    // c'è davvero. La rilettura si ferma al primo uguale: con la posizione nota è il primo.
    if (cands.isEmpty()) { announceCurrent(-1, -1); return; }
    while (cands.size() > 6) cands.removeLast();
    verifyNext(cands);
}

void MidiController::verifyNext(QList<Candidate> left) {
    if (left.isEmpty() || !current_) { announceCurrent(-1, -1); return; }
    const Candidate c = left.takeFirst();
    auto e = service_.request_patch(current_->kind(), c.memory, std::uint8_t(c.number), [this, c, left](std::optional<s90es::Patch> m, const s90es::Message&) {
        if (m) timed("memoryKnown", [&] { emit memoryKnown(c.memory, c.number, *m); });
        if (m && current_ && m->data() == current_->data()) announceCurrent(c.panelBank, c.number, c.memory);
        else if (!left.isEmpty()) verifyNext(left);
        // Nessuna memoria uguale: l'edit buffer è modificato (o la copia era vecchia). Con un solo
        // candidato con lo stesso nome si tiene quella posizione, come fa lo strumento dopo un'Edit.
        else if (m && current_ && m->name() == current_->name()) announceCurrent(c.panelBank, c.number, c.memory);
        else announceCurrent(-1, -1);
    }, clock_.elapsed());
    if (!e.empty()) announceCurrent(-1, -1);
}

void MidiController::announceCurrent(int panelBank, int number, int memory) {
    if (!current_) return;
    currentBank_ = panelBank;
    currentNumber_ = number;
    currentMemory_ = number >= 0 ? memory : -1;
    const QString mode = modeOf(current_->kind());
    const QString name = QString::fromStdString(current_->name()).trimmed();
    AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("instrument.current"),
                  {{QStringLiteral("mode"), mode}, {QStringLiteral("bank"), panelBank}, {QStringLiteral("number"), number}});
    setLast(number >= 0 ? tr("On the instrument: %1, %2 (%3)").arg(mode).arg(number + 1, 3, 10, QLatin1Char('0')).arg(name)
                        : tr("On the instrument: %1, %2").arg(mode, name));
    timed("instrumentCurrent", [&] { emit instrumentCurrent(mode, panelBank, number, name); });
}

void MidiController::noteProgram(s90es::PatchKind k, int memory, int number, int panelBank, bool fromApp) {
    lastProgram_ = LastProgram{k, memory, number, panelBank, clock_.elapsed()};
    expectFromApp_ = fromApp;  // scelta dell'app: il modo è certo, niente conferma del master
    // Che cosa chiedere per primo alla rilettura. Performance, multi e master: il modo è quello.
    // Voce o kit: lo strumento è in VOICE se l'app l'ha appena messo o se l'ultima lettura era una voce
    // o un kit (passare a PERFORM o MULTI dal pannello trasmette 63/64 o 63/65 + Program Change). Da un
    // multi è la voce della parte (il multi risponde); da un master il programma richiamato (risponde
    // il master). Negli altri casi nessuna attesa: l'ordine prudente di read_current.
    using K = s90es::PatchKind;
    if (k != K::NormalVoice && k != K::DrumKit) syncExpect_ = k;
    else if (voiceModeSure_) syncExpect_ = k;
    else if (!current_) syncExpect_.reset();
    else if (current_->kind() == K::NormalVoice || current_->kind() == K::DrumKit) syncExpect_ = k;
    else if (current_->kind() == K::Multi || current_->kind() == K::Master) syncExpect_ = current_->kind();
    else syncExpect_.reset();
}

// Conferma del modo MASTER dopo una lettura con un tipo atteso (vedi syncWithInstrument): l'edit buffer
// del master risponde solo in MASTER. Fuori da MASTER non risponde e non cambia niente.
void MidiController::confirmMaster() {
    if (!confirmMaster_ || probing_ || service_.busy() || syncPending_ || syncDue_ || !service_.online()) return;
    confirmMaster_ = false;
    const qint64 at = clock_.elapsed();
    service_.probe_edit_buffer(s90es::PatchKind::Master, [this, at](std::optional<s90es::Patch> p, const s90es::Message&) {
        if (!p || syncPending_ || syncDue_) return;  // non in MASTER, o c'è già una lettura più nuova
        AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("sync.master_confirmed"),
                      {{QStringLiteral("was"), current_ ? modeOf(current_->kind()) : QString()},
                       {QStringLiteral("name"), QString::fromStdString(p->name()).trimmed()}});
        unchanged_ = false;
        current_ = std::move(p);
        arpFromMaster();
        timed("currentPatchRead", [&] { emit currentPatchRead(); });
        locateCurrent(at);
    }, clock_.elapsed());
}

void MidiController::pollMaster(qint64 now) {
    if (!current_ || !follow_ || !service_.online() || service_.busy()) return;
    if (syncPending_ || syncDue_ || now < nextMasterPoll_) return;
    // In MASTER un cambio di master sullo strumento può non trasmettere niente: si rilegge il master.
    // Ogni lettura è un Bulk che lo strumento deve preparare (LED, piccoli ritardi), quindi solo quando
    // serve (15/12/2026): con l'app in primo piano (tornando in primo piano si rilegge subito), non
    // mentre si suona (note, controller, pitch bend negli ultimi 3 s), ogni 3 s
    if (QGuiApplication::applicationState() != Qt::ApplicationActive) {
        nextMasterPoll_ = 0;
        return;
    }
    if (lastPlayed_ && now - lastPlayed_ < 3000) return;
    nextMasterPoll_ = now + 3000;
    if (current_->kind() != s90es::PatchKind::Master) {
        // Fuori da MASTER: premere MASTER sullo strumento non trasmette niente se il master richiama il
        // programma già scelto (prove del 16/12/2026, confermato: da PERFORM a un master che richiama la
        // stessa performance, nessun messaggio per 93 s). Si chiede solo l'edit buffer del master: fuori da MASTER tace e lo
        // strumento non prepara nessun Bulk, quindi la prova costa solo un'attesa di 400 ms del servizio.
        service_.probe_edit_buffer(s90es::PatchKind::Master, [this, now](std::optional<s90es::Patch> p, const s90es::Message&) {
            if (!p || syncPending_ || syncDue_) return;
            AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("sync.master_found"),
                          {{QStringLiteral("was"), current_ ? modeOf(current_->kind()) : QString()},
                           {QStringLiteral("name"), QString::fromStdString(p->name()).trimmed()}});
            unchanged_ = false;
            current_ = std::move(p);
            arpFromMaster();
        timed("currentPatchRead", [&] { emit currentPatchRead(); });
            locateCurrent(now);
        }, now);
        return;
    }
    service_.read_current([this, now](std::optional<s90es::Patch> p, const s90es::Message&) {
        if (!p || !current_) return;
        if (p->kind() == current_->kind() && p->data() == current_->data()) return;  // niente di nuovo
        // Stesso master con qualche valore diverso: lo si sta modificando (editor o pannello), non è un cambio
        if (p->kind() == current_->kind() && p->name() == current_->name()) { current_ = std::move(p); return; }
        AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("instrument.changed"),
                      {{QStringLiteral("patch_kind"), int(p->kind())}});
        unchanged_ = false;
        current_ = std::move(p);
        arpFromMaster();
        timed("currentPatchRead", [&] { emit currentPatchRead(); });
        locateCurrent(now);
    }, now);
}

std::optional<s90es::Address> MidiController::arpAddress() const {
    if (!current_) return std::nullopt;
    switch (current_->kind()) {
        case s90es::PatchKind::NormalVoice: return s90es::Address{0x40, 0x70, 0x16};
        case s90es::PatchKind::DrumKit: return s90es::Address{0x46, 0x70, 0x16};
        case s90es::PatchKind::Performance: return s90es::Address{0x30, 0x00, 0x16};
        case s90es::PatchKind::Multi: return s90es::Address{0x36, 0x00, 0x16};
        default: return std::nullopt;  // MASTER: l'arpeggio è quello della voce o performance richiamata
    }
}

// Il Master richiama una voce, una performance o un multi (Mode, Bank MSB/LSB, Program): se è una memoria
// USER e la copia della memoria dello strumento la contiene, se ne leggono i dati. I preset non ci sono.
std::optional<s90es::Patch> MidiController::masterRecalled() const {
    if (!current_ || current_->kind() != s90es::PatchKind::Master || !mirrorPatch) return std::nullopt;
    auto val = [&](const char* id) { const auto* p = s90es::params::find(id); return p ? s90es::params::get(*current_, *p, 0) : -1; };
    const int mode = val("33000D"), msb = val("33000E"), lsb = val("33000F"), num = val("330010");
    if (num < 0) return std::nullopt;
    if (mode == 1) return mirrorPatch(0x40, num);
    if (mode == 2) return mirrorPatch(0x41, num);
    if (mode == 0 && msb == 63 && (lsb == 8 || lsb == 9 || lsb == 40)) return mirrorPatch(std::uint8_t(lsb), num);
    return std::nullopt;
}

void MidiController::arpFromMaster() {
    if (!current_ || current_->kind() != s90es::PatchKind::Master) return;
    const auto r = masterRecalled();
    bool on = false;
    if (r) {
        const auto k = r->kind();
        const char* id = k == s90es::PatchKind::NormalVoice ? "407016" : k == s90es::PatchKind::DrumKit ? "467016"
                       : k == s90es::PatchKind::Performance ? "300016" : k == s90es::PatchKind::Multi ? "360016" : nullptr;
        if (const auto* p = id ? s90es::params::find(id) : nullptr) on = s90es::params::get(*r, *p, 0) != 0;
    }
    setArpState(on);
}

int MidiController::arpTempo() const {
    if (!arpeggio_ || !current_) return 0;
    if (current_->kind() == s90es::PatchKind::Master) {
        const auto r = masterRecalled();
        if (!r) return 0;
        const auto k = r->kind();
        const char* id = k == s90es::PatchKind::NormalVoice ? "407028" : k == s90es::PatchKind::DrumKit ? "467028"
                       : k == s90es::PatchKind::Performance ? "300028" : k == s90es::PatchKind::Multi ? "360028" : nullptr;
        const auto* p = id ? s90es::params::find(id) : nullptr;
        return p ? std::clamp(s90es::params::get(*r, *p, 0), 1, 300) : 0;
    }
    if (!arpAddress()) return 0;
    const auto k = current_->kind();
    const char* id = k == s90es::PatchKind::NormalVoice ? "407028" : k == s90es::PatchKind::DrumKit ? "467028"
                   : k == s90es::PatchKind::Performance ? "300028" : "360028";
    const auto* p = s90es::params::find(id);
    return p ? std::clamp(s90es::params::get(*current_, *p, 0), 1, 300) : 0;
}

void MidiController::setArpState(bool on) {
    if (on == arpeggio_) return;
    arpeggio_ = on;
    emit arpeggioChanged();
}

QString MidiController::setArpeggio(bool on) {
    const auto a = arpAddress();
    if (!a) return current_ ? tr("In MASTER mode the arpeggio belongs to the voice or performance the master recalls") : tr("The instrument has not been read yet");
    const s90es::Bytes d{std::uint8_t(on ? 1 : 0)};
    if (auto e = service_.parameter_change(*a, d); !e.empty()) return coreText(e);
    setArpState(on);
    nextArpPoll_ = clock_.elapsed() + 1500;
    setLast(tr("ARPEGGIO %1").arg(on ? QStringLiteral("on") : QStringLiteral("off")));
    return {};
}

// Solo il canale delle note della tastiera dell'app (e di controller e slider): i cambi di programma
// restano sul canale di ricezione di base, altrimenti lo strumento li ignora (bug del 17/12/2026).
// Dal 18/12/2026 non si manda più nulla allo strumento: prima si cambiava anche il suo canale di
// trasmissione della tastiera (00 00 0B), e TRACK SELECT dell'app e dello strumento si toglievano
// la tastiera a vicenda. Ora ognuno ha il suo.
QString MidiController::setKeyboardChannel(int ch) {
    ch = std::clamp(ch, 1, 16);
    if (ch != trackChannel()) allNotesOff();
    keyboardChannel_ = ch == channel_ ? 0 : ch;
    emit settingsChanged();
    AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("keyboard_channel"), {{QStringLiteral("channel"), ch}});
    setLast(tr("Keyboard channel %1").arg(ch));
    return {};
}

void MidiController::followInstrumentChannels(int basic, int keyboard) {
    const int before = channel_, kbBefore = trackChannel();
    if (basic >= 1 && basic <= 16) setChannel(basic);
    if (keyboard >= 1 && keyboard <= 16 && keyboard != trackChannel()) {
        allNotesOff();
        keyboardChannel_ = keyboard == channel_ ? 0 : keyboard;
        emit settingsChanged();
    }
    if (before != channel_ || kbBefore != trackChannel())
        AppLog::event(AppLog::Level::Info, QStringLiteral("midi"), QStringLiteral("channels_from_instrument"),
                      {{QStringLiteral("basic"), channel_}, {QStringLiteral("keyboard"), kbd()}});
}

// ---- Control slider ----

namespace {
const QStringList kGroups = {QStringLiteral("PAN/SEND"), QStringLiteral("TONE"), QStringLiteral("ASSIGN"), QStringLiteral("ARP FX"),
                             QStringLiteral("MEF"), QStringLiteral("EQ"), QStringLiteral("VOLUME")};
}

MidiController::SliderTarget MidiController::sliderTarget(const QString& g, int i) const {
    SliderTarget t;
    if (i < 0 || i > 3) return t;
    // Control Change: uguali in ogni modo (PAN/SEND 1-3, TONE)
    static const QHash<QString, QList<int>> cc = {{QStringLiteral("PAN/SEND"), {10, 91, 93, -1}}, {QStringLiteral("TONE"), {74, 71, 73, 72}}};
    if (cc.contains(g) && cc[g][i] >= 0) { t.cc = cc[g][i]; return t; }
    // ASSIGN A, B, 1, 2: i numeri scelti in [UTILITY] (System 00 00 2D, 2E, 36, 37); di fabbrica 18, 19,
    // 16, 17 (prove del 15/12/2026: gli slider mossi in ordine hanno mandato CC 18, 19, 16, 17)
    if (g == QLatin1String("ASSIGN")) { t.cc = assignCc_[std::size_t(i)]; return t; }
    if (!current_) return t;
    const auto k = current_->kind();
    // Common dei modi: voce 40 70, kit 46 70, performance 30 00, multi 36 00 (stessi indirizzi bassi)
    const QString base = k == s90es::PatchKind::NormalVoice ? QStringLiteral("4070") : k == s90es::PatchKind::DrumKit ? QStringLiteral("4670")
                       : k == s90es::PatchKind::Performance ? QStringLiteral("3000") : k == s90es::PatchKind::Multi ? QStringLiteral("3600") : QString();
    if (base.isEmpty()) return t;
    QString id;
    if (g == QLatin1String("PAN/SEND") && i == 3) id = base + QStringLiteral("28");  // Tempo
    else if (g == QLatin1String("ARP FX")) id = base + QStringList{QStringLiteral("26"), QStringLiteral("24"), QStringLiteral("22"), QStringLiteral("18")}[i];
    // EQ: guadagni Low, Low Mid, High Mid, High del Common (in VOICE 40 70 41-44, prove del 15/12/2026;
    // il drum kit 46 70 41-44 è da verificare)
    else if (g == QLatin1String("EQ"))
        id = base + QStringList{QStringLiteral("41"), QStringLiteral("42"), QStringLiteral("43"), QStringLiteral("44")}[i];
    else if (g == QLatin1String("VOLUME")) {
        // Volume delle parti 1-4 (performance, multi) o livello degli Element 1-4 (voce)
        id = k == s90es::PatchKind::Performance ? QStringLiteral("31xx0D") : k == s90es::PatchKind::Multi ? QStringLiteral("37xx0D")
           : k == s90es::PatchKind::NormalVoice ? QStringLiteral("41xx20") : QString();
        t.instance = i;
    }
    if (!id.isEmpty()) t.param = s90es::params::find(id.toStdString());
    return t;
}

int MidiController::toSlider(const s90es::params::Param& p, int raw) {
    const int mn = s90es::params::minimum(p), mx = s90es::params::maximum(p);
    if (mn == 0 && mx == 127) return raw;
    return mx > mn ? std::clamp(int(std::lround(double(raw - mn) * 127.0 / (mx - mn))), 0, 127) : 0;
}

int MidiController::fromSlider(const s90es::params::Param& p, int v) {
    const int mn = s90es::params::minimum(p), mx = s90es::params::maximum(p);
    if (mn == 0 && mx == 127) return v;
    return mn + int(std::lround(double(v) * (mx - mn) / 127.0));
}

QVariantList MidiController::sliderMap(const QString& group) const {
    QVariantList l;
    for (int i = 0; i < 4; ++i) {
        const auto t = sliderTarget(group, i);
        if (t.cc >= 0) l << QVariantMap{{QStringLiteral("cc"), t.cc}};
        else if (t.param) l << QVariantMap{{QStringLiteral("id"), QString::fromLatin1(t.param->id)}, {QStringLiteral("label"), QString::fromUtf8(t.param->name)}};
        else l << QVariantMap{};
    }
    return l;
}

int MidiController::sliderValue(const QString& group, int index) const {
    const auto t = sliderTarget(group, index);
    if (!t.param || !current_ || !s90es::params::offset(*t.param, t.instance)) return -1;
    return toSlider(*t.param, s90es::params::get(*current_, *t.param, t.instance));
}

void MidiController::moveSlider(const QString& group, int index, int value) {
    const auto t = sliderTarget(group, index);
    if (t.cc >= 0) { controlChange(t.cc, value); return; }
    if (!t.param || !current_) return;
    const int raw = fromSlider(*t.param, value);
    if (s90es::params::offset(*t.param, t.instance)) s90es::params::set(*current_, *t.param, t.instance, raw);
    if (service_.parameter_change(s90es::params::address(*t.param, t.instance), s90es::params::encode(*t.param, raw)).empty())
        setLast(tr("%1 %2 = %3").arg(group).arg(index + 1).arg(QString::fromStdString(s90es::params::display(*t.param, raw))));
}

void MidiController::incomingSlider(int cc, const s90es::Address* addr, int raw) {
    for (const auto& g : kGroups)
        for (int i = 0; i < 4; ++i) {
            const auto t = sliderTarget(g, i);
            if (cc >= 0 && t.cc == cc) { emit sliderEvent(g, i, raw); continue; }
            if (addr && t.param && s90es::params::address(*t.param, t.instance) == *addr) {
                if (current_ && s90es::params::offset(*t.param, t.instance)) s90es::params::set(*current_, *t.param, t.instance, raw);
                emit sliderEvent(g, i, toSlider(*t.param, raw));
            }
        }
}
