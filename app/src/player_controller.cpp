#include "player_controller.hpp"
#include "presets.hpp"

#include "app_log.hpp"
#include "core_text.hpp"
#include "midi_controller.hpp"
#include "s90es/message.hpp"

#include <QCryptographicHash>
#include <QDir>
#include <QSet>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QMetaObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>

#ifdef _WIN32
#include <windows.h>
#include <timeapi.h>
#endif

using s90es::ByteView;
using s90es::SysexClass;
using s90es::smf::Player;
using s90es::smf::Song;

namespace {
QString hms(double ms) {
    const int s = int(std::max(0.0, ms) / 1000);
    return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}
}  // namespace

PlayerController::PlayerController(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    QSettings st;
    tempo_ = 100;
    setupOnOpen_ = st.value(QStringLiteral("player/setupOnOpen"), true).toBool();
    autoNext_ = st.value(QStringLiteral("player/autoNext"), true).toBool();
    playOnOpen_ = st.value(QStringLiteral("player/playOnOpen"), true).toBool();
    clockOut_ = st.value(QStringLiteral("player/clock"), false).toBool();
    outputAux_ = st.value(QStringLiteral("player/outputAux"), false).toBool();
    restoreOnStop_ = st.value(QStringLiteral("player/restoreOnStop"), true).toBool();
    chainPath_ = st.value(QStringLiteral("player/chainPath")).toString();
    loadChainAuto();
    thread_ = std::thread([this] { run(); });
    timer_.setInterval(33);
    connect(&timer_, &QTimer::timeout, this, &PlayerController::onTimer);
    timer_.start();
}

PlayerController::~PlayerController() {
    {
        std::lock_guard l(m_);
        if (player_ && run_ == Run::Playing) send(player_->silence());
        quit_ = true;
    }
    cv_.notify_all();
    if (thread_.joinable()) thread_.join();
    midi_->setPlayback(false);
}

// ---- Thread di riproduzione (MPL-10): dorme fino al prossimo evento, non controlla a intervalli ----

void PlayerController::run() {
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    bool fineTimer = false;
#endif
    std::unique_lock l(m_);
    while (!quit_) {
        if (run_ != Run::Playing || !player_) {
#ifdef _WIN32
            if (fineTimer) {
                timeEndPeriod(1);
                fineTimer = false;
            }
#endif
            cv_.wait(l);
            continue;
        }
#ifdef _WIN32
        if (!fineTimer) {  // risveglio al millisecondo invece dei 15,6 ms predefiniti di Windows
            timeBeginPeriod(1);
            fineTimer = true;
        }
#endif
        const auto now = Clock::now();
        const double ms = songMsNow();
        const auto events = player_->advance(ms);
        const auto jump = player_->take_jump();
        if (jump) {  // loop: si riparte da A all'istante in cui si è arrivati a B
            const double b = song_->tick_to_ms(player_->loop()->second);
            baseWall_ += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double, std::milli>((b - baseSong_) / rate_));
            baseSong_ = *jump;
        }
        bool sent = sendSong(events);
        // Il sequencer collegato al clock salta anch'esso ad A, come con uno spostamento a mano (review del 30/12/2026)
        if (sent && jump && clockOut_) {
            sendClock(0xFC, 0);
            sendClock(0xFB, player_->loop()->first);
        }
        if (!sent) {
            parked_ = tickNow();
            run_ = Run::Stopped;
            player_->forget();
            continue;
        }
        const double next = player_->next_ms();
        // Fine del brano: anche se resta un evento oltre la lunghezza (o alla lunghezza per un arrotondamento),
        // che advance() non prende più. Prima il ciclo girava a vuoto tenendo il mutex: interfaccia ferma e
        // note rimaste accese a fine brano ("Cleansing", 23/12/2026).
        const bool looping = player_->loop() && player_->loop()->second > player_->loop()->first;
        if (!looping && ms >= song_->length_ms() && (next < 0 || next >= song_->length_ms())) {
            const bool silenced = send(player_->silence());
            run_ = Run::Stopped;
            parked_ = 0;
            ended_ = silenced;
            continue;
        }
        // Col loop si va fino a B anche se cade dopo la fine (B alla battuta dopo l'ultima)
        const double target = next < 0 ? song_->length_ms() : looping ? next : std::min(next, song_->length_ms() + 1);
        const auto wake = baseWall_ + std::chrono::duration_cast<Clock::duration>(
                                          std::chrono::duration<double, std::milli>((target - baseSong_) / rate_));
        if (wake > now) cv_.wait_until(l, wake);
        // Nessun passo avanti (un evento che advance() non prende ancora): non girare a vuoto col mutex
        else if (events.empty()) cv_.wait_for(l, std::chrono::milliseconds(1));
    }
#ifdef _WIN32
    if (fineTimer) timeEndPeriod(1);
#endif
}

bool PlayerController::send(const std::vector<Player::Out>& out) {
    for (const auto& o : out)
        if (!sendMessage(ByteView(o.data.data(), o.data.size()))) return false;
    return true;
}

bool PlayerController::sendSong(const std::vector<Player::Out>& out) {
    // Solo verso lo strumento: l'uscita ausiliaria non tocca l'S90 ES
    if (!outputAux_)
        for (const auto& o : out) footprint_.note(ByteView(o.data.data(), o.data.size()));
    return send(out);
}

bool PlayerController::sendMessage(ByteView message) {
    // Altra porta (OFF-09): semplice player, niente SysEx (dati dell'S90 ES o del file); clock e
    // messaggi di canale passano. Porta non scelta o chiusa: si va avanti senza suono.
    if (outputAux_) {
        if (message.empty() || (message[0] >= 0xF0 && message[0] < 0xF8 && message[0] != 0xF2)) return true;
        midi_->sendAuxFromPlayer(message);
        return true;
    }
    if (midi_->sendFromPlayer(message)) return true;
    // Strumento non collegato: la riproduzione va avanti senza suono, come annunciato da play()
    // (tastiere, testi e posizione restano utili); si ferma solo se l'uscita cade mentre è in linea
    if (!midi_->online()) return true;
    reportSendFailure();
    return false;
}

void PlayerController::reportSendFailure() {
    bool expected = false;
    if (!sendFailureQueued_.compare_exchange_strong(expected, true)) return;
    if (!QMetaObject::invokeMethod(this, [this] {
            {
                std::lock_guard l(m_);
                if (run_ == Run::Playing) parked_ = tickNow();
                run_ = Run::Stopped;
                if (player_) player_->forget();
                ended_ = false;
            }
            cv_.notify_all();
            midi_->setPlayback(false);
            setRun(Run::Stopped);
            emit positionChanged();
            say(tr("MIDI output failed; playback stopped."));
            sendFailureQueued_ = false;
        }, Qt::QueuedConnection))
        sendFailureQueued_ = false;
}

double PlayerController::songMsNow() const {
    if (!song_) return 0;
    if (run_ != Run::Playing) return song_->tick_to_ms(parked_);
    const std::chrono::duration<double, std::milli> d = Clock::now() - baseWall_;
    return baseSong_ + d.count() * rate_;
}

std::uint32_t PlayerController::tickNow() const {
    if (!song_) return 0;
    if (run_ != Run::Playing) return parked_;
    return song_->ms_to_tick(std::min(songMsNow(), song_->length_ms()));
}

// ---- File ----

bool PlayerController::open(const QUrl& file) {
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        say(tr("Cannot open %1.").arg(QFileInfo(path).fileName()));
        return false;
    }
    const QByteArray bytes = f.readAll();
    std::unique_ptr<Song> song;
    try {
        song = std::make_unique<Song>(Song::parse(ByteView(reinterpret_cast<const std::uint8_t*>(bytes.constData()), std::size_t(bytes.size()))));
        songKey_ = QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha1).toHex());
    } catch (const s90es::FormatError& e) {
        say(tr("%1 is not a MIDI file that can be played: %2").arg(QFileInfo(path).fileName(), coreText(e.message())));
        AppLog::event(AppLog::Level::Warning, QStringLiteral("player"), QStringLiteral("player.open_failed"), {{QStringLiteral("file_path"), path}});
        return false;
    }
    {
        std::lock_guard l(m_);
        if (player_ && run_ == Run::Playing) send(player_->silence());
        run_ = Run::Stopped;
        player_.reset();
        // L'intervallo A-B resta legato al brano per la sessione: tornando a un brano si ritrova il suo
        if (song_ && !path_.isEmpty()) loops_[path_] = {loopA_, loopB_};
        song_ = std::move(song);
        player_ = std::make_unique<Player>(*song_);
        parked_ = 0;
        player_->set_transpose(transpose_);
        player_->set_clock(clockOut_);
        applyFilter();
        // Di partenza l'intervallo è tutto il brano: A all'inizio, B alla fine (prima erano le misure 1-4,
        // e le maniglie sembravano un intervallo già scelto)
        loopA_ = 1;
        loopB_ = bars() + 1;
        if (auto it = loops_.find(path); it != loops_.end()) {
            loopA_ = std::clamp(it->second.first, 1, bars());
            loopB_ = std::clamp(it->second.second, loopA_ + 1, bars() + 1);
        }
        loopOn_ = false;
        applyLoop();
        const auto& s = *song_;
        const int writes = s.count(SysexClass::S90Memory) + s.count(SysexClass::S90System) + s.count(SysexClass::S90EditBuffer) +
                           s.count(SysexClass::S90Parameter);
        (void)writes;
        sysexAsk_ = false;  // la domanda sul SysEx è dentro la scelta dei Suoni del brano (MPL-22)
        sysexSend_ = false;
        applySysexPolicy();
    }
    ended_ = false;
    path_ = path;
    chainIndex_ = -1;  // openChainEntry() lo rimette se il brano viene dalla scaletta
    // Suoni del brano (MPL-22): quelli ricordati per questo file, altrimenti la scelta consigliata, da
    // confermare nella finestra che si apre alla prima apertura
    analyzeSong();
    setupApplied_ = false;
    if (!recallSong()) {
        setSetup(suggestion_.value(QStringLiteral("kind")).toString(), setupMulti_);
        setupPending_ = true;
        emit setupChanged();
    }
    midi_->setPlayback(false);
    restoreInstrument(QStringLiteral("open"));
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("player.opened"),
                  {{QStringLiteral("file_path"), path}, {QStringLiteral("events"), qint64(song_->events.size())}});
    emit songChanged();
    emit channelsChanged();
    emit sysexChanged();
    emit settingsChanged();
    setRun(Run::Stopped);
    emit positionChanged();
    say(QString());
    return true;
}

QString PlayerController::fileName() const { return path_.isEmpty() ? QString() : QFileInfo(path_).fileName(); }

QString PlayerController::songInfo() const {
    if (!song_) return {};
    const auto& s = *song_;
    return tr("Format %1 · %2 · %3 · %4 BPM")
        .arg(s.format)
        .arg(tr("%n track(s)", "", int(s.tracks.size())))
        .arg(hms(s.length_ms()))
        .arg(s.bpm_at(0), 0, 'f', 0) + QStringLiteral(" · ") + tr("%n note(s)", "", s.notes);
}

int PlayerController::bars() const {
    if (!song_) return 0;
    const auto p = song_->position(song_->length_ticks);
    return p.beat == 1 && p.tick == 0 ? std::max(1, p.bar - 1) : p.bar;
}

QVariantList PlayerController::channels() const {
    QVariantList out;
    if (!song_) return out;
    std::lock_guard l(m_);
    std::array<int, 16> notes{}, program{}, msb{}, lsb{};
    program.fill(-1);
    msb.fill(-1);
    lsb.fill(-1);
    std::array<bool, 16> used{};
    for (const auto& e : song_->events) {
        const int ch = e.channel();
        if (ch < 0) continue;
        used[std::size_t(ch)] = true;
        if (e.is_note_on()) ++notes[std::size_t(ch)];
        const int st = e.data[0] & 0xF0;
        if (st == 0xC0 && program[std::size_t(ch)] < 0 && e.data.size() >= 2) program[std::size_t(ch)] = e.data[1];
        if (st == 0xB0 && e.data.size() >= 3 && program[std::size_t(ch)] < 0) {
            if (e.data[1] == 0) msb[std::size_t(ch)] = e.data[2];
            if (e.data[1] == 32) lsb[std::size_t(ch)] = e.data[2];
        }
    }
    // Voce di ogni canale dal multi del brano (Bulk 37 pp 00: banco, programma, canale di ricezione),
    // la prima parte che riceve su quel canale (17/12/2026)
    std::array<QString, 16> partVoice;
    auto voiceName = [this](int m, int l, int pc) -> QString {
        if (!presets_) return {};
        const int b = presets_->bankFor(m, l);
        if (b < 0) return {};
        const QString n = presets_->name(b, pc);
        return presets_->banks().value(b) + QStringLiteral(" %1").arg(pc + 1, 3, 10, QLatin1Char('0')) + (n.isEmpty() ? QString() : QStringLiteral(" ") + n);
    };
    for (const auto& e : song_->events) {
        const auto& d = e.data;
        if (d.size() > 14 && d[0] == 0xF0 && d[1] == 0x43 && (d[2] >> 4) == 0 && d[3] == 0x7F && d[4] == 0x01 && d[7] == 0x37 &&
            d[8] < 16 && d[9] == 0 && d[13] < 16 && partVoice[d[13]].isEmpty())
            partVoice[d[13]] = voiceName(d[10], d[11], d[12]);
    }
    // Un solo nome per tutti i canali (il nome del file in un brano a una traccia) non dice niente
    QSet<QString> names;
    int named = 0;
    for (int ch = 0; ch < 16; ++ch) {
        if (!used[std::size_t(ch)]) continue;
        for (const auto& t : song_->tracks)
            if (!t.name.empty() && std::find(t.channels.begin(), t.channels.end(), ch) != t.channels.end()) {
                names.insert(QString::fromStdString(t.name).trimmed());
                ++named;
                break;
            }
    }
    const bool sameName = named > 1 && names.size() == 1;
    for (int ch = 0; ch < 16; ++ch) {
        if (!used[std::size_t(ch)]) continue;
        QString name;
        for (const auto& t : song_->tracks)
            if (!t.name.empty() && std::find(t.channels.begin(), t.channels.end(), ch) != t.channels.end()) {
                name = QString::fromStdString(t.name).trimmed();
                break;
            }
        if (sameName) name.clear();
        const int p = program[std::size_t(ch)];
        QString sound = ch == 9 ? tr("Drums (GM convention)") : p >= 0 ? QString::fromLatin1(s90es::smf::gm_name(p)) : QString();
        if (p >= 0 && msb[std::size_t(ch)] >= 0 && msb[std::size_t(ch)] != 0 && ch != 9) {
            const QString v = voiceName(msb[std::size_t(ch)], std::max(0, lsb[std::size_t(ch)]), p);
            sound = !v.isEmpty() ? v : tr("Bank %1/%2 · Program %3").arg(msb[std::size_t(ch)]).arg(std::max(0, lsb[std::size_t(ch)])).arg(p + 1);
        }
        // Il multi del file suona solo con i Suoni del brano (con GM o un tuo Multi le voci sono altre)
        if (setupKind_ == QStringLiteral("song") && !partVoice[std::size_t(ch)].isEmpty()) sound = partVoice[std::size_t(ch)];
        out.append(QVariantMap{{QStringLiteral("channel"), ch},
                               {QStringLiteral("name"), name},
                               {QStringLiteral("sound"), sound},
                               {QStringLiteral("notes"), notes[std::size_t(ch)]},
                               {QStringLiteral("mute"), player_->muted(ch)},
                               {QStringLiteral("solo"), player_->soloed(ch)},
                               {QStringLiteral("audible"), player_->audible(ch)}});
    }
    return out;
}

QString PlayerController::sysexSummary() const {
    if (!song_ || !song_->sysex) return {};
    const auto& s = *song_;
    QStringList parts;
    const int s90 = s.count(SysexClass::S90Memory) + s.count(SysexClass::S90System) + s.count(SysexClass::S90EditBuffer) +
                    s.count(SysexClass::S90Parameter);
    if (s90) {
        QString t = tr("%n message(s) for the S90 ES", "", s90);
        if (s.count(SysexClass::S90Memory)) t += tr(" (%n write(s) to user memory)", "", s.count(SysexClass::S90Memory));
        parts << t;
    }
    if (s.count(SysexClass::Universal)) parts << tr("%n universal (GM On, Master Volume), sent", "", s.count(SysexClass::Universal));
    const int other = s.count(SysexClass::MotifEs) + s.count(SysexClass::OtherYamaha) + s.count(SysexClass::OtherMaker) +
                      s.count(SysexClass::Invalid) + s.count(SysexClass::S90Request);
    if (other) {
        QStringList who;
        for (const auto& t : s.sysex_targets) who << QString::fromStdString(t);
        parts << (who.isEmpty() ? tr("%n for other instruments, not sent", "", other)
                                : tr("%n for other instruments (%1), not sent", "", other).arg(who.join(QStringLiteral(", "))));
    }
    return tr("SysEx in the file: %1.").arg(parts.join(QStringLiteral("; ")));
}

void PlayerController::answerSysex(bool sendIt) {
    {
        std::lock_guard l(m_);
        sysexSend_ = sendIt;
        sysexAsk_ = false;
        applySysexPolicy();
    }
    emit sysexChanged();
}

void PlayerController::applySysexPolicy() {
    if (!player_) return;
    Player::SysexPolicy p;
    p.universal = true;
    p.s90 = sysexSend_;
    p.motif_es = false;  // da verificare sullo strumento (spec 10, punto aperto 4)
    p.device = sysexSend_ ? midi_->deviceNumber() - 1 : -1;
    player_->set_sysex_policy(p);
}

QString PlayerController::saveFormat0(const QUrl& file) {
    if (!song_) return tr("No song is open.");
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    s90es::Bytes data;
    {
        std::lock_guard l(m_);
        data = s90es::smf::write_format0(*song_);
    }
    // QSaveFile: il file che c'era resta intatto se la scrittura non va a buon fine (disco pieno)
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(reinterpret_cast<const char*>(data.data()), qint64(data.size())) != qint64(data.size()) ||
        !f.commit()) {
        const QString m = tr("Cannot write %1.").arg(QFileInfo(path).fileName());
        say(m);
        return m;
    }
    say(tr("Saved %1 in Format 0: copy it to a USB stick and play it in the instrument's Sequence Play mode.").arg(QFileInfo(path).fileName()));
    return {};
}

// ---- Trasporto ----

void PlayerController::play() {
    if (!song_) return;
    if (setupPending_) return;  // la finestra dei Suoni del brano è aperta: prima la scelta
    // Trasferimento del Librarian in corso: le note si mescolerebbero e il trasferimento si fermerebbe
    if (midi_->liveHeld() && !outputAux_) {
        say(tr("A transfer with the instrument is running: the song can play when it ends."));
        return;
    }
    // Al primo Play lo strumento si imposta (modo Multi, GM o i suoni del brano), poi il brano parte
    if (!setupApplied_ && setupKind_ != QStringLiteral("none") && !outputAux_ && midi_->online() && run_ != Run::Playing) {
        if (applySetup().isEmpty()) {
            startAfterSetup_ = 36 + songSetupCount_;
            return;
        }
    }
    // Un'operazione MIDI in corso (per esempio la lettura che segue un cambio di modo, o l'impostazione
    // del brano prima del Play automatico) non si mescola con le note: si aspetta fino a 3 secondi che
    // finisca, poi si rinuncia con un avviso (onTimer). Dopo l'impostazione si aspetta anche la rilettura
    // dello strumento, così pannello ed editor sono allineati al Multi prima che il brano parta (17/12/2026)
    if (midi_->transferBusy() || (waitSync_ && midi_->syncOutstanding())) {
        if (playWait_ == 0) playWait_ = 90;
        return;
    }
    playWait_ = 0;
    waitSync_ = false;
    if (outputAux_) {
        if (!midi_->auxOutOpen()) say(tr("No other output is chosen (MIDI connection › auxiliary output): playback runs, but nothing is heard."));
    } else if (!midi_->online()) say(tr("The instrument is not connected: playback runs, but nothing is heard."));
    {
        std::lock_guard l(m_);
        if (run_ == Run::Playing) return;
        if (parked_ >= song_->length_ticks) parked_ = 0;
        applySysexPolicy();
        sendSong(player_->seek(parked_));  // stato dei canali in quel punto (MPL-09)
        if (clockOut_) sendClock(parked_ == 0 ? 0xFA : 0xFB, parked_);
        baseSong_ = song_->tick_to_ms(parked_);
        baseWall_ = Clock::now();
        run_ = Run::Playing;
    }
    ended_ = false;
    midi_->setPlayback(true);
    cv_.notify_all();
    setRun(Run::Playing);
}

void PlayerController::pause() {
    playWait_ = 0;
    {
        std::lock_guard l(m_);
        if (run_ != Run::Playing) return;
        parked_ = tickNow();
        run_ = Run::Paused;
        send(player_->silence());
        if (clockOut_) sendClock(0xFC, 0);
    }
    cv_.notify_all();
    midi_->setPlayback(false);
    setRun(Run::Paused);
}

void PlayerController::stop() {
    playWait_ = 0;
    {
        std::lock_guard l(m_);
        if (player_) {
            send(player_->silence());
            player_->forget();  // il Play successivo rimanda tutto lo stato dei canali
            if (clockOut_ && run_ != Run::Stopped) sendClock(0xFC, 0);
        }
        run_ = Run::Stopped;
        parked_ = loopOn_ && song_ ? song_->tick_of_bar(loopA_) : 0;
    }
    cv_.notify_all();
    midi_->setPlayback(false);
    setRun(Run::Stopped);
    emit positionChanged();
    restoreInstrument(QStringLiteral("stop"));
}

void PlayerController::toStart() { seekTick(loopOn_ && song_ ? song_->tick_of_bar(loopA_) : 0); }

void PlayerController::stepBar(int delta) {
    if (!song_) return;
    int b;
    {
        std::lock_guard l(m_);
        b = song_->position(tickNow()).bar;
    }
    seekTick(song_->tick_of_bar(std::clamp(b + delta, 1, bars())));
}

void PlayerController::seekProgress(double f) {
    if (!song_) return;
    seekTick(std::uint32_t(std::clamp(f, 0.0, 1.0) * song_->length_ticks));
}

void PlayerController::seekTick(std::uint32_t tick) {
    if (!song_) return;
    {
        std::lock_guard l(m_);
        tick = std::min(tick, song_->length_ticks);
        if (run_ == Run::Playing) {
            if (clockOut_) sendClock(0xFC, 0);
            sendSong(player_->seek(tick));
            if (clockOut_) sendClock(0xFB, tick);
            baseSong_ = song_->tick_to_ms(tick);
            baseWall_ = Clock::now();
        } else {
            parked_ = tick;
        }
    }
    cv_.notify_all();
    emit positionChanged();
}

void PlayerController::panic() {
    {
        std::lock_guard l(m_);
        if (player_) send(player_->silence());
        send(Player::panic());
    }
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("panic"), {{QStringLiteral("aux"), bool(outputAux_)}});
    say(tr("Panic: All Sound Off, All Notes Off and Reset All Controllers sent on the 16 channels."));
    // Fermo: rimette anche ciò che il brano ha cambiato. In riproduzione il brano continua e lo
    // rifarebbe subito: il ripristino avviene allo Stop.
    bool playing;
    {
        std::lock_guard l(m_);
        playing = run_ == Run::Playing;
    }
    if (!playing) restoreInstrument(QStringLiteral("panic"));
}

void PlayerController::setMute(int ch, bool on) {
    if (!player_ || ch < 0 || ch > 15) return;
    {
        std::lock_guard l(m_);
        send(player_->set_mute(ch, on));
    }
    emit channelsChanged();
}

void PlayerController::setSolo(int ch, bool on) {
    if (!player_ || ch < 0 || ch > 15) return;
    {
        std::lock_guard l(m_);
        send(player_->set_solo(ch, on));
    }
    emit channelsChanged();
}

void PlayerController::clearSolo() {
    if (!player_) return;
    {
        std::lock_guard l(m_);
        for (int ch = 0; ch < 16; ++ch)
            if (player_->soloed(ch)) send(player_->set_solo(ch, false));
    }
    emit channelsChanged();
}

void PlayerController::setTempoPercent(int p) {
    p = std::clamp(p, 25, 200);
    if (p == tempo_) return;
    {
        std::lock_guard l(m_);
        if (run_ == Run::Playing) {  // stessa posizione musicale, nuovo passo
            baseSong_ = songMsNow();
            baseWall_ = Clock::now();
        }
        tempo_ = p;
        rate_ = p / 100.0;
    }
    cv_.notify_all();
    emit settingsChanged();
    emit chainChanged();  // durate della scaletta al nuovo tempo
    emit positionChanged();
}

void PlayerController::setTranspose(int t) {
    t = std::clamp(t, -24, 24);
    if (t == transpose_) return;
    {
        std::lock_guard l(m_);
        transpose_ = t;
        if (player_) player_->set_transpose(t);
    }
    emit settingsChanged();
}

void PlayerController::setLoopOn(bool on) {
    if (on == loopOn_) return;
    {
        std::lock_guard l(m_);
        loopOn_ = on;
        applyLoop();
    }
    cv_.notify_all();
    emit settingsChanged();
}

void PlayerController::setLoop(int a, int b) {
    if (!song_) return;
    a = std::clamp(a, 1, bars());
    b = std::clamp(b, a + 1, bars() + 1);
    {
        std::lock_guard l(m_);
        loopA_ = a;
        loopB_ = b;
        applyLoop();
    }
    cv_.notify_all();
    emit settingsChanged();
}

void PlayerController::loopHere() {
    setLoop(bar(), bar() + 4);
    setLoopOn(true);
}

void PlayerController::applyLoop() {
    if (!player_) return;
    if (loopOn_) player_->set_loop(std::make_pair(song_->tick_of_bar(loopA_), song_->tick_of_bar(loopB_)));
    else player_->set_loop(std::nullopt);
}

QString PlayerController::state() const {
    switch (shownRun_) {
    case Run::Playing: return QStringLiteral("playing");
    case Run::Paused: return QStringLiteral("paused");
    default: return QStringLiteral("stopped");
    }
}

void PlayerController::setRun(Run r) {
    if (r == shownRun_) return;
    shownRun_ = r;
    emit stateChanged();
}

double PlayerController::progress() const {
    if (!song_ || !song_->length_ticks) return 0;
    std::lock_guard l(m_);
    return double(tickNow()) / song_->length_ticks;
}

int PlayerController::bar() const {
    if (!song_) return 1;
    std::lock_guard l(m_);
    return song_->position(tickNow()).bar;
}

QString PlayerController::positionText() const {
    if (!song_) return QStringLiteral("—");
    std::lock_guard l(m_);
    const auto p = song_->position(tickNow());
    return QStringLiteral("%1 . %2").arg(p.bar, 3, 10, QLatin1Char(' ')).arg(p.beat);
}

QString PlayerController::timeText() const {
    if (!song_) return {};
    std::lock_guard l(m_);
    // Tempo reale con il tempo impostato
    return QStringLiteral("%1 / %2").arg(hms(songMsNow() / rate_), hms(song_->length_ms() / rate_));
}

double PlayerController::bpm() const {
    if (!song_) return 0;
    std::lock_guard l(m_);
    return song_->bpm_at(tickNow()) * rate_;
}

void PlayerController::onTimer() {
    if (shownRun_ == Run::Playing) emit positionChanged();
    if (ended_.exchange(false)) {
        midi_->setPlayback(false);
        setRun(Run::Stopped);
        emit positionChanged();
        const int n = autoNext_ && chainIndex_ >= 0 ? nextEntry() : -1;
        // Il brano successivo che imposta lo strumento da sé (GM, Multi USER) rimette tutto: il
        // ripristino sarebbe inutile e si sovrapporrebbe al cambio di modo
        if (n >= 0 && setupOnOpen_ && chain_[std::size_t(n)].setup != QStringLiteral("none")) dropFootprint(QStringLiteral("next_setup"));
        else restoreInstrument(QStringLiteral("end"));
        if (n >= 0 && openChainEntry(n, true)) startAfterSetup_ = 36;  // circa 1,2 s: l'impostazione arriva prima delle note
    }
    if (startAfterSetup_ > 0 && --startAfterSetup_ == 0) play();
    if (playWait_ > 0) {
        if (!midi_->transferBusy() && !(waitSync_ && midi_->syncOutstanding())) {
            playWait_ = 0;
            play();
        } else if (--playWait_ == 0) {
            // Solo la rilettura in ritardo: il brano parte lo stesso (il pannello si allinea allo Stop)
            if (!midi_->transferBusy()) {
                waitSync_ = false;
                play();
            } else {
                say(tr("A MIDI operation is in progress. Wait until it finishes."));
            }
        }
    }
}

// ---- Filtro e MIDI Clock ----

void PlayerController::applyFilter() {
    if (player_) player_->set_filter({filterPrograms_, filterMixer_});
}

void PlayerController::setFilterPrograms(bool on) {
    {
        std::lock_guard l(m_);
        filterPrograms_ = on;
        applyFilter();
    }
    storeEntry();
    emit setupChanged();
}

void PlayerController::setFilterMixer(bool on) {
    {
        std::lock_guard l(m_);
        filterMixer_ = on;
        applyFilter();
    }
    storeEntry();
    emit setupChanged();
}

void PlayerController::setClockOut(bool on) {
    {
        std::lock_guard l(m_);
        if (clockOut_ && !on && run_ == Run::Playing) sendClock(0xFC, 0);
        clockOut_ = on;
        if (player_) player_->set_clock(on, tickNow());
        if (on && run_ == Run::Playing) sendClock(0xFB, tickNow());
    }
    QSettings().setValue(QStringLiteral("player/clock"), on);
    emit settingsChanged();
}

// Song Position Pointer in sedicesimi (6 impulsi di clock), poi Start, Continue o Stop
void PlayerController::setOutputAux(bool on) {
    if (on == outputAux_) return;
    // Cambiando uscita, le note in corso si spengono dove stavano suonando
    {
        std::lock_guard l(m_);
        if (player_ && run_ == Run::Playing) send(player_->silence());
        outputAux_ = on;
        if (player_) player_->forget();
        if (player_ && run_ == Run::Playing) sendSong(player_->seek(tickNow()));
    }
    QSettings().setValue(QStringLiteral("player/outputAux"), on);
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("output"), {{QStringLiteral("aux"), on}});
    emit settingsChanged();
}

void PlayerController::sendClock(std::uint8_t status, std::uint32_t tick) {
    if (status != 0xFC && song_) {
        // Song Position Pointer: unità di 6 impulsi, 4 per semiminima; si divide alla fine per non arrotondare
        // la divisione (review del 29/12/2026: con 101 tick per semiminima era sbagliato)
        const std::uint64_t div = std::uint64_t(std::max(1, int(song_->division)));
        const std::uint32_t pos = std::uint32_t(std::min<std::uint64_t>(std::uint64_t(tick) * 4 / div, 0x3FFF));
        const s90es::Bytes spp{0xF2, std::uint8_t(pos & 0x7F), std::uint8_t(pos >> 7)};
        if (!sendMessage(ByteView(spp.data(), spp.size()))) return;
    }
    const s90es::Bytes m{status};
    sendMessage(ByteView(m.data(), m.size()));
}

// ---- Suoni del brano (MPL-18) ----

QString PlayerController::setupText() const {
    if (setupKind_ == QStringLiteral("gm")) return tr("GM: Multi mode and GM System On (parts 1–16 on channels 1–16)");
    if (setupKind_ == QStringLiteral("multi")) return tr("Multi USER %1").arg(setupMulti_ + 1, 3, 10, QLatin1Char('0'));
    if (setupKind_ == QStringLiteral("song")) return tr("The song's own sounds: Multi mode and the song's S90 ES data");
    return tr("Leave the instrument as it is");
}

void PlayerController::setSetup(const QString& kind, int multi) {
    const QString k = kind == QStringLiteral("gm") || kind == QStringLiteral("multi") || kind == QStringLiteral("song") ? kind : QStringLiteral("none");
    if (k != setupKind_) {
        // Con un Multi USER i Program Change del file cambierebbero le voci del Multi: di default
        // non partono. Con GM, con i suoni del brano o lasciando com'è servono.
        // Il SysEx S90 ES del file parte solo con i suoni del brano (MPL-22).
        std::lock_guard l(m_);
        filterPrograms_ = k == QStringLiteral("multi");
        filterMixer_ = false;
        applyFilter();
        sysexSend_ = k == QStringLiteral("song");
        applySysexPolicy();
    }
    if (k != setupKind_ || (k == QStringLiteral("multi") && multi != setupMulti_)) setupApplied_ = false;
    setupKind_ = k;
    setupMulti_ = std::clamp(multi, 0, 127);
    storeEntry();
    emit setupChanged();
    emit sysexChanged();
    emit channelsChanged();  // le voci mostrate nei canali dipendono dalla scelta
}

void PlayerController::storeEntry() {
    if (songRemembered_) rememberSong();
    if (chainIndex_ < 0 || chainIndex_ >= int(chain_.size()) || chain_[std::size_t(chainIndex_)].path != path_) return;
    auto& e = chain_[std::size_t(chainIndex_)];
    e.setup = setupKind_;
    e.multi = setupMulti_;
    e.filterPrograms = filterPrograms_;
    e.filterMixer = filterMixer_;
    if (!setupPending_) e.decided = true;
    saveChainAuto();
    emit chainChanged();
}

QString PlayerController::applySetup() {
    if (setupKind_ == QStringLiteral("none") || outputAux_) return {};
    if (!midi_->online()) {
        const QString m = tr("The instrument is not connected: the song's sounds were not set.");
        say(m);
        return m;
    }
    {
        std::lock_guard l(m_);
        if (player_) player_->forget();  // lo strumento cambia: il chase successivo manda tutto
    }
    dropFootprint(QStringLiteral("setup"));  // multi scelto o GM System On: nulla da rimettere
    midi_->modeChange(QStringLiteral("MULTI/SEQPLAY"));
    // Dopo il cambio di modo lo strumento ha bisogno di un attimo prima della scelta del multi
    if (setupKind_ == QStringLiteral("gm")) {
        QTimer::singleShot(200, this, [this] {
            static const s90es::Bytes gmOn{0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
            sendMessage(ByteView(gmOn.data(), gmOn.size()));
        });
        say(tr("Instrument set: Multi mode and GM System On."));
    } else if (setupKind_ == QStringLiteral("song")) {
        // Niente rilettura prima del multi del brano: la fissa sendSongSetup dopo l'ultimo messaggio
        midi_->requestSync(songSetupCount_ * 25 + 3000);
        QTimer::singleShot(200, this, [this] { sendSongSetup(); });
        say(tr("Instrument set: Multi mode and the song's own sounds."));
    } else {
        const int n = setupMulti_;
        QTimer::singleShot(200, this, [this, n] {
            midi_->selectModeProgram(QStringLiteral("MULTI/SEQPLAY"), n, tr("Multi USER %1").arg(n + 1, 3, 10, QLatin1Char('0')));
        });
        say(tr("Instrument set: Multi USER %1.").arg(n + 1, 3, 10, QLatin1Char('0')));
    }
    setupApplied_ = true;
    waitSync_ = true;
    return {};
}

// ---- Scelta dei Suoni del brano alla prima apertura (MPL-22) ----

namespace {
QString userVoiceName(int msb, int lsb, int pc) {
    if (msb != 63) return {};
    if (lsb == 8 || lsb == 9) return QStringLiteral("USER%1 %2").arg(lsb - 7).arg(pc + 1, 3, 10, QLatin1Char('0'));
    if (lsb == 40) return QStringLiteral("DR USER %1").arg(pc + 1, 3, 10, QLatin1Char('0'));
    return {};
}
}  // namespace

// Che cosa porta il file e quale scelta consigliare:
// - dati dell'S90 ES (un multi nell'edit buffer, Parameter Change, Program Change sui banchi 63) → i suoni del brano;
// - GM System On, XG, o Program Change senza banchi S90 ES → GM;
// - niente → un multi dell'utente.
// Le voci utente usate dal brano suonano giuste solo se nello strumento ci sono quelle dell'autore.
void PlayerController::analyzeSong() {
    suggestion_.clear();
    songSetupCount_ = 0;
    if (!song_) return;
    const auto& s = *song_;
    std::array<int, 16> notes{}, msb, lsb;
    msb.fill(-1);
    lsb.fill(-1);
    bool gmOn = false, multiBulk = false, s90Programs = false, otherPrograms = false;
    std::uint32_t firstNote = s.length_ticks;
    for (const auto& e : s.events)
        if (e.data.size() == 3 && (e.data[0] & 0xF0) == 0x90 && e.data[2]) {
            ++notes[e.data[0] & 0x0F];
            firstNote = std::min(firstNote, e.tick);
        }
    QStringList users;
    auto addUser = [&users](const QString& n) { if (!n.isEmpty() && !users.contains(n)) users << n; };
    for (const auto& e : s.events) {
        const auto& d = e.data;
        if (d.empty()) continue;
        if (d[0] == 0xF0) {
            if (d.size() >= 6 && d[1] == 0x7E && d[3] == 0x09 && d[4] == 0x01) gmOn = true;
            const auto info = s90es::classify_sysex(ByteView(d.data(), d.size()));
            if (info.cls == SysexClass::OtherYamaha && info.target == "Yamaha XG") gmOn = true;
            if (info.cls == SysexClass::S90EditBuffer || info.cls == SysexClass::S90Parameter) {
                if (e.tick <= firstNote) ++songSetupCount_;
                // Bulk di una parte del multi (37 pp 00): banco e programma della voce
                if ((d[2] >> 4) == 0 && d.size() > 12 && d[7] >= 0x36 && d[7] <= 0x38) multiBulk = true;
                if ((d[2] >> 4) == 0 && d.size() > 12 && d[7] == 0x37 && d[8] < 16 && d[9] == 0) {
                    const int rcv = d.size() > 13 ? d[13] : d[8];
                    if (rcv < 16 && notes[std::size_t(rcv)]) addUser(userVoiceName(d[10], d[11], d[12]));
                }
            }
            continue;
        }
        const int ch = d[0] & 0x0F;
        if ((d[0] & 0xF0) == 0xB0 && d.size() == 3) {
            if (d[1] == 0) msb[std::size_t(ch)] = d[2];
            if (d[1] == 32) lsb[std::size_t(ch)] = d[2];
        } else if ((d[0] & 0xF0) == 0xC0 && d.size() == 2) {
            if (msb[std::size_t(ch)] == 63) {
                s90Programs = true;
                if (notes[std::size_t(ch)]) addUser(userVoiceName(63, lsb[std::size_t(ch)], d[1]));
            } else {
                otherPrograms = true;
            }
        }
    }
    const int memory = s.count(SysexClass::S90Memory);
    const int s90 = s.count(SysexClass::S90EditBuffer) + s.count(SysexClass::S90Parameter);
    QString kind, why;
    if (multiBulk || s90 || s90Programs) {
        kind = QStringLiteral("song");
        why = multiBulk ? tr("The file carries its own Multi for the S90 ES: it plays as its author made it.")
              : s90 ? tr("The file carries settings for the S90 ES.")
                    : tr("The file chooses voices of the S90 ES banks.");
    } else if (gmOn || otherPrograms) {
        kind = QStringLiteral("gm");
        why = gmOn ? tr("The file is a GM (or XG) song: it chooses General MIDI sounds.") : tr("The file chooses its sounds with General MIDI program numbers.");
    } else {
        kind = QStringLiteral("multi");
        why = tr("The file does not choose any sound: it plays on the Multi you choose.");
    }
    suggestion_ = {{QStringLiteral("kind"), kind},
                   {QStringLiteral("why"), why},
                   {QStringLiteral("userVoices"), users},
                   {QStringLiteral("memoryWrites"), memory}};
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("player.setup_suggested"),
                  {{QStringLiteral("kind"), kind}, {QStringLiteral("user_voices"), users.size()}, {QStringLiteral("memory_writes"), memory},
                   {QStringLiteral("setup_messages"), songSetupCount_}});
}

void PlayerController::rememberSong() const {
    if (songKey_.isEmpty()) return;
    QSettings().setValue(QStringLiteral("player/songs/") + songKey_,
                         QStringLiteral("%1;%2;%3;%4").arg(setupKind_).arg(setupMulti_).arg(int(filterPrograms_)).arg(int(filterMixer_)));
}

bool PlayerController::recallSong() {
    songRemembered_ = false;
    setupPending_ = false;
    const QStringList v = QSettings().value(QStringLiteral("player/songs/") + songKey_).toString().split(QLatin1Char(';'));
    if (songKey_.isEmpty() || v.size() != 4) return false;
    setSetup(v[0], v[1].toInt());
    {
        std::lock_guard l(m_);
        filterPrograms_ = v[2] == QLatin1String("1");
        filterMixer_ = v[3] == QLatin1String("1");
        applyFilter();
    }
    songRemembered_ = true;
    emit setupChanged();
    return true;
}

void PlayerController::decideSetup(const QString& kind, int multi, bool remember) {
    setupPending_ = false;
    setSetup(kind, multi);  // anche la voce della scaletta, se il brano viene da lì
    songRemembered_ = remember;
    if (remember) rememberSong();
    else QSettings().remove(QStringLiteral("player/songs/") + songKey_);
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("player.setup_decided"),
                  {{QStringLiteral("kind"), setupKind_}, {QStringLiteral("suggested"), suggestion_.value(QStringLiteral("kind")).toString()},
                   {QStringLiteral("remember"), remember}});
    emit setupChanged();
    if (playAfterSetup_) {
        playAfterSetup_ = false;
        play();  // imposta lo strumento (primo Play) e parte
        return;
    }
    if (setupOnOpen_ && setupKind_ != QStringLiteral("none") && midi_->online()) applySetup();
}

// Suoni del brano: il SysEx S90 ES (edit buffer e Parameter Change, mai la memoria) che il file manda
// prima della prima nota, subito, così il multi è pronto anche partendo da metà brano
void PlayerController::sendSongSetup() {
    if (!song_) return;
    std::uint32_t firstNote = song_->length_ticks;
    for (const auto& e : song_->events)
        if (e.data.size() == 3 && (e.data[0] & 0xF0) == 0x90 && e.data[2]) {
            firstNote = e.tick;
            break;
        }
    auto list = std::make_shared<std::vector<s90es::Bytes>>();
    const auto dev = std::uint8_t(midi_->deviceNumber() - 1);
    for (const auto& e : song_->events) {
        if (e.tick > firstNote) break;
        if (e.data.empty() || e.data[0] != 0xF0) continue;
        const auto c = s90es::classify_sysex(ByteView(e.data.data(), e.data.size())).cls;
        if (c == SysexClass::S90EditBuffer || c == SysexClass::S90Parameter)
            list->push_back(s90es::with_device(ByteView(e.data.data(), e.data.size()), dev));
    }
    // Un messaggio ogni 25 ms; la catena tiene viva la funzione solo finché ci sono messaggi
    // La rilettura dello strumento dopo il multi del brano, non a metà (nome e parti giusti nel pannello):
    // intanto si sposta in avanti, e si fissa quando parte l'ultimo messaggio. Calcolarla all'inizio non
    // bastava: con l'interfaccia occupata (prima apertura) i messaggi finivano dopo (prove del 17/12/2026)
    midi_->requestSync(int(list->size()) * 25 + 3000);
    auto step = std::make_shared<std::function<void(std::size_t)>>();
    *step = [this, list, w = std::weak_ptr<std::function<void(std::size_t)>>(step)](std::size_t i) {
        if (i >= list->size()) {
            midi_->requestSync(300);
            return;
        }
        sendMessage(ByteView((*list)[i].data(), (*list)[i].size()));
        if (auto s = w.lock()) QTimer::singleShot(25, this, [s, i] { (*s)(i + 1); });
    };
    (*step)(0);
}

void PlayerController::setSetupOnOpen(bool on) {
    setupOnOpen_ = on;
    QSettings().setValue(QStringLiteral("player/setupOnOpen"), on);
    emit settingsChanged();
}

void PlayerController::setAutoNext(bool on) {
    autoNext_ = on;
    QSettings().setValue(QStringLiteral("player/autoNext"), on);
    emit settingsChanged();
}

// ---- Scaletta (MPL-13) ----

QVariantList PlayerController::chain() const {
    QVariantList out;
    for (const auto& e : chain_) {
        QString setup = e.setup == QStringLiteral("gm")      ? QStringLiteral("GM")
                        : e.setup == QStringLiteral("multi") ? tr("Multi USER %1").arg(e.multi + 1, 3, 10, QLatin1Char('0'))
                                                             : QStringLiteral("—");
        out.append(QVariantMap{{QStringLiteral("name"), QFileInfo(e.path).completeBaseName()},
                               {QStringLiteral("path"), e.path},
                               {QStringLiteral("setup"), setup},
                               {QStringLiteral("length"), e.ms >= 0 ? hms(e.ms) : QString()},
                               {QStringLiteral("played"), e.played},
                               {QStringLiteral("exists"), QFileInfo::exists(e.path)}});
    }
    return out;
}

void PlayerController::addToChain(const QVariantList& urls) {
    for (const auto& u : urls) {
        const QUrl url = u.toUrl();
        const QString p = url.isLocalFile() ? url.toLocalFile() : u.toString();
        if (p.isEmpty()) continue;
        Entry e;
        e.path = p;
        e.ms = songLength(p);
        chain_.push_back(e);
    }
    saveChainAuto();
    emit chainChanged();
}

void PlayerController::removeFromChain(int i) {
    if (i < 0 || i >= int(chain_.size())) return;
    // Il brano aperto tolto dalla scaletta si chiude anche nel player (17/12/2026)
    if (chainIndex_ == i) closeSong();
    chain_.erase(chain_.begin() + i);
    if (chainIndex_ == i) chainIndex_ = -1;
    else if (chainIndex_ > i) --chainIndex_;
    saveChainAuto();
    emit chainChanged();
}

void PlayerController::moveInChain(int i, int delta) {
    const int j = i + delta;
    if (i < 0 || j < 0 || i >= int(chain_.size()) || j >= int(chain_.size())) return;
    std::swap(chain_[std::size_t(i)], chain_[std::size_t(j)]);
    if (chainIndex_ == i) chainIndex_ = j;
    else if (chainIndex_ == j) chainIndex_ = i;
    saveChainAuto();
    emit chainChanged();
}

bool PlayerController::openChainEntry(int i) { return openChainEntry(i, false); }

bool PlayerController::playChainEntry(int i) {
    if (!openChainEntry(i, false)) return false;
    if (!playOnOpen_) return true;
    if (setupPending_) playAfterSetup_ = true;  // parte appena si sceglie nella finestra
    else play();
    return true;
}

void PlayerController::setPlayOnOpen(bool on) {
    playOnOpen_ = on;
    QSettings().setValue(QStringLiteral("player/playOnOpen"), on);
    emit settingsChanged();
}

void PlayerController::closeSong() {
    if (!song_) return;
    stop();
    {
        std::lock_guard l(m_);
        player_.reset();
        song_.reset();
        parked_ = 0;
    }
    path_.clear();
    songKey_.clear();
    suggestion_.clear();
    chainIndex_ = -1;
    setupPending_ = playAfterSetup_ = false;
    sysexAsk_ = sysexSend_ = false;
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("player.closed"), {});
    emit songChanged();
    emit channelsChanged();
    emit setupChanged();
    emit sysexChanged();
    emit settingsChanged();
    emit positionChanged();
    emit chainChanged();
}

int PlayerController::addDemoSongs() {
    // Nei dati dell'app, non nelle risorse: la scaletta salva percorsi di file veri
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/Demo");
    QDir().mkpath(dir);
    static const std::pair<const char*, const char*> songs[] = {
        {"jayb_spectrums.mid", "JayB - Spectrums.mid"},
        {"jayb_the_cleansing.mid", "JayB - The Cleansing.mid"},
    };
    QVariantList urls;
    for (const auto& [res, name] : songs) {
        QFile in(QStringLiteral(":/qt/qml/S90ES/resources/demo/") + QLatin1String(res));
        if (!in.open(QIODevice::ReadOnly)) continue;
        const QByteArray data = in.readAll();
        const QString path = dir + QLatin1Char('/') + QLatin1String(name);
        QFile out(path);
        if (!(out.exists() && out.size() == data.size()) && out.open(QIODevice::WriteOnly | QIODevice::Truncate)) out.write(data);
        if (QFileInfo::exists(path)) urls << QUrl::fromLocalFile(path);
    }
    if (!urls.isEmpty()) addToChain(urls);
    say(urls.isEmpty() ? tr("The demo songs could not be copied to %1.").arg(dir)
                       : tr("Demo songs added: music by JayB (www.jaybmusic.net), adapted to the S90 ES factory voices."));
    return int(urls.size());
}

void PlayerController::cancelSetup() {
    playAfterSetup_ = false;
    decideSetup(QStringLiteral("none"), setupMulti_, false);
}

bool PlayerController::openChainEntry(int i, bool automatic) {
    if (i < 0 || i >= int(chain_.size())) return false;
    const Entry e = chain_[std::size_t(i)];
    if (setupOnOpen_ && e.setup != QStringLiteral("none")) dropFootprint(QStringLiteral("next_setup"));
    if (!open(QUrl::fromLocalFile(e.path))) return false;
    chainIndex_ = i;
    chain_[std::size_t(i)].played = true;
    if (song_) chain_[std::size_t(i)].ms = song_->length_ms();
    if (e.decided) {
        // La scelta della scaletta vale per questa voce, anche se il file ne ha una sua
        const bool keep = songRemembered_;
        songRemembered_ = false;  // non riscrivere quella del file
        setSetup(e.setup, e.multi);
        {
            std::lock_guard l(m_);
            filterPrograms_ = e.filterPrograms;
            filterMixer_ = e.filterMixer;
            applyFilter();
        }
        songRemembered_ = keep;
        setupPending_ = false;
    } else if (setupPending_ && automatic) {
        setupPending_ = false;  // durante la serata nessuna finestra: vale la scelta consigliata
    }
    emit setupChanged();
    emit chainChanged();
    if (setupOnOpen_ && !setupPending_) applySetup();
    return true;
}

void PlayerController::newChain() {
    chain_.clear();
    chainIndex_ = -1;
    chainPath_.clear();
    QSettings().remove(QStringLiteral("player/chainPath"));
    saveChainAuto();
    emit chainChanged();
}

QString PlayerController::chainFile() const {
    if (!chainPath_.isEmpty()) return chainPath_;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/scaletta.s90chain");
}

bool PlayerController::saveChain(const QUrl& file) {
    chainPath_ = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (!chainPath_.endsWith(QStringLiteral(".s90chain"), Qt::CaseInsensitive)) chainPath_ += QStringLiteral(".s90chain");
    QSettings().setValue(QStringLiteral("player/chainPath"), chainPath_);
    saveChainAuto();
    emit chainChanged();
    return true;
}

bool PlayerController::openChain(const QUrl& file) {
    const QString p = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (!QFileInfo::exists(p)) return false;
    chainPath_ = p;
    QSettings().setValue(QStringLiteral("player/chainPath"), chainPath_);
    loadChainAuto();
    emit chainChanged();
    return true;
}

// File della scaletta: JSON con versione, percorsi dei brani e Suoni del brano
void PlayerController::saveChainAuto() {
    QJsonArray songs;
    for (const auto& e : chain_)
        songs.append(QJsonObject{{QStringLiteral("file"), e.path},
                                 {QStringLiteral("setup"), e.setup},
                                 {QStringLiteral("multi"), e.multi},
                                 {QStringLiteral("filterPrograms"), e.filterPrograms},
                                 {QStringLiteral("filterMixer"), e.filterMixer},
                                 {QStringLiteral("decided"), e.decided}});
    QFile f(chainFile());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        say(tr("Cannot save the set list to %1.").arg(f.fileName()));
        return;
    }
    f.write(QJsonDocument(QJsonObject{{QStringLiteral("format"), QStringLiteral("S90ES Architect set list")},
                                      {QStringLiteral("version"), 1},
                                      {QStringLiteral("songs"), songs}})
                .toJson());
}

void PlayerController::loadChainAuto() {
    chain_.clear();
    chainIndex_ = -1;
    QFile f(chainFile());
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    for (const auto& v : doc.object().value(QStringLiteral("songs")).toArray()) {
        const auto o = v.toObject();
        Entry e;
        e.path = o.value(QStringLiteral("file")).toString();
        e.setup = o.value(QStringLiteral("setup")).toString(QStringLiteral("none"));
        e.multi = std::clamp(o.value(QStringLiteral("multi")).toInt(), 0, 127);
        e.filterPrograms = o.value(QStringLiteral("filterPrograms")).toBool(e.setup == QStringLiteral("multi"));
        e.filterMixer = o.value(QStringLiteral("filterMixer")).toBool(false);
        e.decided = o.value(QStringLiteral("decided")).toBool(e.setup != QStringLiteral("none"));
        e.ms = songLength(e.path);
        if (!e.path.isEmpty()) chain_.push_back(e);
    }
}

double PlayerController::songLength(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return -1;
    const QByteArray b = f.readAll();
    try {
        return Song::parse(ByteView(reinterpret_cast<const std::uint8_t*>(b.constData()), std::size_t(b.size()))).length_ms();
    } catch (const s90es::FormatError&) {
        return -1;
    }
}

int PlayerController::nextEntry() const {
    const int n = int(chain_.size());
    if (!shuffle_) return chainIndex_ + 1 < n ? chainIndex_ + 1 : -1;
    std::vector<int> left;
    for (int i = 0; i < n; ++i)
        if (!chain_[std::size_t(i)].played && i != chainIndex_ && QFileInfo::exists(chain_[std::size_t(i)].path)) left.push_back(i);
    if (left.empty()) return -1;
    return left[std::size_t(QRandomGenerator::global()->bounded(int(left.size())))];
}

void PlayerController::setShuffle(bool on) {
    shuffle_ = on;
    if (on)  // si ricomincia: tutti i brani da suonare, tranne quello aperto
        for (int i = 0; i < int(chain_.size()); ++i) chain_[std::size_t(i)].played = i == chainIndex_;
    emit settingsChanged();
    emit chainChanged();
}

QString PlayerController::chainTotal() const {
    double total = 0;
    for (const auto& e : chain_)
        if (e.ms > 0) total += e.ms;
    return tr("%n song(s)", "", int(chain_.size())) + QStringLiteral(" · ") + hms(total / (tempo_ / 100.0));
}

double PlayerController::chainFraction() const {
    double total = 0, done = 0;
    for (int i = 0; i < int(chain_.size()); ++i) {
        const auto& e = chain_[std::size_t(i)];
        if (e.ms <= 0) continue;
        total += e.ms;
        if (i == chainIndex_) {
            std::lock_guard l(m_);
            done += song_ && path_ == e.path ? std::min(songMsNow(), song_->length_ms()) : 0;
        } else if (shuffle_ ? e.played : i < chainIndex_) {
            done += e.ms;
        }
    }
    return total > 0 ? done / total : 0;
}

QString PlayerController::chainProgress() const {
    double total = 0;
    for (const auto& e : chain_)
        if (e.ms > 0) total += e.ms;
    if (chainIndex_ < 0 || total <= 0) return {};
    const double rate = tempo_ / 100.0;
    return tr("Song %1 of %2 · %3 / %4").arg(chainIndex_ + 1).arg(chain_.size()).arg(hms(chainFraction() * total / rate), hms(total / rate));
}

void PlayerController::setKeyboardChannel(int ch) {
    keyboardChannel_ = std::clamp(ch, -1, 15);
    midi_->setPlayerKeyboardChannel(keyboardChannel_);
    emit settingsChanged();
}

QVariantList PlayerController::ruler() const {
    QVariantList out;
    if (!song_ || !song_->length_ticks) return out;
    const double len = song_->length_ticks;
    std::size_t sig = 0;
    QString last;
    for (int b = 1; b <= bars() + 1; ++b) {
        const std::uint32_t t = song_->tick_of_bar(b);
        if (t > song_->length_ticks) break;
        while (sig + 1 < song_->signatures.size() && song_->signatures[sig + 1].tick <= t) ++sig;
        QString meter;
        if (!song_->signatures.empty()) {
            const auto& ts = song_->signatures[sig];
            meter = QStringLiteral("%1/%2").arg(ts.numerator).arg(ts.denominator);
        }
        out.append(QVariantMap{{QStringLiteral("bar"), b},
                               {QStringLiteral("at"), t / len},
                               {QStringLiteral("meter"), meter != last ? meter : QString()}});
        last = meter;
    }
    return out;
}

double PlayerController::loopAAt() const { return song_ && song_->length_ticks ? song_->tick_of_bar(loopA_) / double(song_->length_ticks) : 0; }
double PlayerController::loopBAt() const {
    return song_ && song_->length_ticks ? std::min(1.0, song_->tick_of_bar(loopB_) / double(song_->length_ticks)) : 0;
}

int PlayerController::barAt(double at) const {
    if (!song_) return 1;
    const auto tick = std::uint32_t(std::clamp(at, 0.0, 1.0) * song_->length_ticks);
    const int b = song_->position(tick).bar;
    const auto a = song_->tick_of_bar(b), n = song_->tick_of_bar(b + 1);
    return tick - a > n - tick ? b + 1 : b;  // la misura più vicina
}

void PlayerController::setLoopAt(bool a, double at) {
    const int b = std::clamp(barAt(at), 1, bars() + 1);
    if (a) setLoop(std::min(b, bars()), std::max(loopB_, b + 1));
    else setLoop(std::min(loopA_, b - 1), std::max(b, 2));
    setLoopOn(true);
}

void PlayerController::loopEdgeHere(bool a) {
    const int b = bar();
    if (a) setLoop(b, std::max(loopB_, b + 1));
    else setLoop(std::min(loopA_, b), b + 1);
    setLoopOn(true);
}

void PlayerController::dropFiles(const QVariantList& urls, bool toChain) {
    QVariantList songs;
    for (const auto& u : urls) {
        const QUrl url = u.toUrl();
        const QString p = url.isLocalFile() ? url.toLocalFile() : u.toString();
        const QString ext = QFileInfo(p).suffix().toLower();
        if (ext == QStringLiteral("s90chain")) {
            openChain(url);
            return;
        }
        if (ext == QStringLiteral("mid") || ext == QStringLiteral("midi") || ext == QStringLiteral("smf") || ext == QStringLiteral("kar"))
            songs.append(url);
    }
    if (songs.isEmpty()) {
        say(tr("Only MIDI files (.mid) and set lists (.s90chain) can be dropped here."));
        return;
    }
    if (toChain) addToChain(songs);
    else open(songs.first().toUrl());
}

void PlayerController::say(const QString& m) {
    if (m == message_) return;
    message_ = m;
    emit messageChanged();
}

// ---- Ripristino dopo il brano (MPL-21) ----

void PlayerController::setRestoreOnStop(bool on) {
    if (on == restoreOnStop_) return;
    restoreOnStop_ = on;
    QSettings().setValue(QStringLiteral("player/restoreOnStop"), on);
    emit settingsChanged();
}

void PlayerController::dropFootprint(const QString& why) {
    s90es::smf::Footprint f;
    {
        std::lock_guard l(m_);
        f = footprint_;
        footprint_.clear();
    }
    if (f.empty()) return;
    AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("restore"),
                  {{QStringLiteral("reason"), why}, {QStringLiteral("skipped"), QStringLiteral("instrument_set_anew")},
                   {QStringLiteral("channels"), f.channels()}, {QStringLiteral("sysex"), f.sysex()}});
}

void PlayerController::restoreInstrument(const QString& why) {
    s90es::smf::Footprint f;
    {
        std::lock_guard l(m_);
        if (run_ == Run::Playing) return;  // il brano suona ancora: lo rifarebbe
        f = footprint_;
        footprint_.clear();
    }
    if (f.empty()) return;
    QJsonObject fields{{QStringLiteral("reason"), why}, {QStringLiteral("channels"), f.channels()}, {QStringLiteral("sysex"), f.sysex()}};
    QString skipped;
    if (!restoreOnStop_) skipped = QStringLiteral("off");
    else if (outputAux_) skipped = QStringLiteral("aux_output");
    else if (!midi_->online()) skipped = QStringLiteral("offline");
    if (!skipped.isEmpty()) {
        fields.insert(QStringLiteral("skipped"), skipped);
        AppLog::event(AppLog::Level::Info, QStringLiteral("player"), QStringLiteral("restore"), fields);
        return;
    }
    std::set<int> silent;
    QString source = QStringLiteral("none");
    const std::optional<s90es::Patch> ref = reference_ ? reference_(silent, source) : std::nullopt;
    const auto plan = s90es::smf::restore_plan(f, ref ? &*ref : nullptr, silent);
    for (const auto& m : plan.channel) midi_->sendFromPlayer(ByteView(m.data(), m.size()));
    auto params = std::make_shared<std::vector<std::pair<s90es::Address, s90es::Bytes>>>(plan.params);
    auto sendParams = [this, params] {
        int failed = 0;
        for (const auto& [a, d] : *params)
            if (!midi_->service().parameter_change(a, ByteView(d.data(), d.size())).empty()) ++failed;
        if (failed) AppLog::event(AppLog::Level::Warning, QStringLiteral("player"), QStringLiteral("restore.params_failed"), {{QStringLiteral("failed"), failed}});
    };
    QString error;
    if (plan.full) error = midi_->sendEditBuffer(*ref, tr("the multi as it was before the song"), sendParams);
    else sendParams();
    fields.insert(QStringLiteral("source"), source);
    fields.insert(QStringLiteral("reset_channels"), int(plan.channel.size()));
    fields.insert(QStringLiteral("parts"), plan.parts);
    fields.insert(QStringLiteral("params"), int(plan.params.size()));
    fields.insert(QStringLiteral("full"), plan.full);
    fields.insert(QStringLiteral("missing"), plan.missing);
    fields.insert(QStringLiteral("silent"), int(silent.size()));
    if (!error.isEmpty()) fields.insert(QStringLiteral("error"), error);
    AppLog::event(error.isEmpty() && !plan.missing ? AppLog::Level::Info : AppLog::Level::Warning, QStringLiteral("player"), QStringLiteral("restore"), fields);
    if (!error.isEmpty())
        say(tr("The multi as it was before the song could not be sent back: %1").arg(error));
    else if (plan.missing)
        say(tr("Controllers reset. Volume, pan, effect sends and voices of the parts could not be put back: the instrument's multi has not been read yet."));
}
