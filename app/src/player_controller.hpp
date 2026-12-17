// MIDI Player, fase 1 (specifica 10): riproduzione di file MIDI sull'S90 ES, Suoni del brano
// (MPL-18), scaletta (MPL-13) e salvataggio in Format 0 per il Sequence Play (MPL-19).
//
// Il nucleo (s90es::smf::Player) decide quali messaggi inviare; qui c'è il thread che dorme fino al
// prossimo evento e li invia (MPL-10). Tutto ciò che tocca il Player passa dal lucchetto m_.
#pragma once

#include "s90es/restore.hpp"
#include "s90es/smf.hpp"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>

class MidiController;

class PlayerController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY songChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY songChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY songChanged)
    Q_PROPERTY(QString songInfo READ songInfo NOTIFY songChanged)
    Q_PROPERTY(int bars READ bars NOTIFY songChanged)
    Q_PROPERTY(QVariantList channels READ channels NOTIFY channelsChanged)
    Q_PROPERTY(QString sysexSummary READ sysexSummary NOTIFY songChanged)
    Q_PROPERTY(bool sysexQuestion READ sysexQuestion NOTIFY sysexChanged)  // c'è da chiedere (MPL-17)
    Q_PROPERTY(bool sysexSend READ sysexSend NOTIFY sysexChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)  // "stopped", "playing", "paused"
    Q_PROPERTY(double progress READ progress NOTIFY positionChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionChanged)
    Q_PROPERTY(QString timeText READ timeText NOTIFY positionChanged)
    Q_PROPERTY(int bar READ bar NOTIFY positionChanged)
    Q_PROPERTY(double bpm READ bpm NOTIFY positionChanged)
    Q_PROPERTY(int tempoPercent READ tempoPercent WRITE setTempoPercent NOTIFY settingsChanged)
    Q_PROPERTY(int transpose READ transpose WRITE setTranspose NOTIFY settingsChanged)
    Q_PROPERTY(bool loopOn READ loopOn WRITE setLoopOn NOTIFY settingsChanged)
    Q_PROPERTY(int loopA READ loopA NOTIFY settingsChanged)  // misure, da 1
    Q_PROPERTY(int loopB READ loopB NOTIFY settingsChanged)  // misura dopo l'ultima del loop
    Q_PROPERTY(QString setupKind READ setupKind NOTIFY setupChanged)  // "none", "gm", "multi", "song"
    // MPL-22: alla prima apertura di un brano si sceglie come impostare lo strumento (finestra)
    Q_PROPERTY(bool setupPending READ setupPending NOTIFY setupChanged)
    // {kind, why, userVoices (QStringList), memoryWrites (int), multiSysex (bool)}
    Q_PROPERTY(QVariantMap setupSuggestion READ setupSuggestion NOTIFY songChanged)
    Q_PROPERTY(int setupMulti READ setupMulti NOTIFY setupChanged)    // 0-127
    Q_PROPERTY(QString setupText READ setupText NOTIFY setupChanged)
    Q_PROPERTY(bool setupOnOpen READ setupOnOpen WRITE setSetupOnOpen NOTIFY settingsChanged)
    Q_PROPERTY(bool filterPrograms READ filterPrograms WRITE setFilterPrograms NOTIFY setupChanged)
    Q_PROPERTY(bool filterMixer READ filterMixer WRITE setFilterMixer NOTIFY setupChanged)
    Q_PROPERTY(bool clockOut READ clockOut WRITE setClockOut NOTIFY settingsChanged)
    Q_PROPERTY(int keyboardChannel READ keyboardChannel WRITE setKeyboardChannel NOTIFY settingsChanged)  // -1 nessuno
    Q_PROPERTY(QVariantList ruler READ ruler NOTIFY songChanged)  // misure: {bar, at (0..1), meter}
    Q_PROPERTY(double loopAAt READ loopAAt NOTIFY settingsChanged)
    Q_PROPERTY(double loopBAt READ loopBAt NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList chain READ chain NOTIFY chainChanged)
    Q_PROPERTY(QString chainTotal READ chainTotal NOTIFY chainChanged)
    Q_PROPERTY(QString chainProgress READ chainProgress NOTIFY positionChanged)
    Q_PROPERTY(double chainFraction READ chainFraction NOTIFY positionChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY settingsChanged)
    Q_PROPERTY(int chainIndex READ chainIndex NOTIFY chainChanged)
    Q_PROPERTY(QString chainPath READ chainPath NOTIFY chainChanged)
    Q_PROPERTY(bool autoNext READ autoNext WRITE setAutoNext NOTIFY settingsChanged)
    // Doppio clic (o doppio tocco) su un brano della scaletta: lo apre e lo fa partire (17/12/2026)
    Q_PROPERTY(bool playOnOpen READ playOnOpen WRITE setPlayOnOpen NOTIFY settingsChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    // Uscita su un'altra porta (OFF-09): l'uscita ausiliaria del Collegamento MIDI; semplice player
    Q_PROPERTY(bool outputAux READ outputAux WRITE setOutputAux NOTIFY settingsChanged)
    // MPL-21: allo Stop e a fine brano lo strumento torna com'era prima del brano (volume, pan,
    // mandate agli effetti, filtro, voci delle parti; il multi intero se il brano ha mandato SysEx)
    Q_PROPERTY(bool restoreOnStop READ restoreOnStop WRITE setRestoreOnStop NOTIFY settingsChanged)

public:
    bool outputAux() const { return outputAux_; }
    void setOutputAux(bool on);
    bool restoreOnStop() const { return restoreOnStop_; }
    void setRestoreOnStop(bool on);
    // Il multi com'era prima del brano (MPL-21): l'editor Multi se lavora sull'edit buffer dello
    // strumento (con le parti zittite in silent), altrimenti l'ultimo letto dallo strumento.
    // source: da dove viene, per il log ("editor", "instrument")
    using Reference = std::function<std::optional<s90es::Patch>(std::set<int>& silent, QString& source)>;
    void setRestoreReference(Reference r) { reference_ = std::move(r); }
    explicit PlayerController(MidiController* midi, QObject* parent = nullptr);
    void setPresets(class Presets* p) { presets_ = p; }  // nomi delle voci nei canali
    ~PlayerController() override;

    Q_INVOKABLE bool open(const QUrl& file);
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toStart();
    Q_INVOKABLE void stepBar(int delta);
    Q_INVOKABLE void seekProgress(double f);  // 0..1
    Q_INVOKABLE void panic();
    Q_INVOKABLE void setMute(int ch, bool on);  // canale 0-15
    Q_INVOKABLE void setSolo(int ch, bool on);
    Q_INVOKABLE void clearSolo();
    Q_INVOKABLE void setLoop(int barA, int barB);  // B esclusa
    Q_INVOKABLE void loopHere();                   // A = misura corrente, B = A + 4
    Q_INVOKABLE void answerSysex(bool send);
    Q_INVOKABLE void setSetup(const QString& kind, int multi);
    // Risposta alla finestra: imposta, ricorda (per il file, anche spostato) e, se previsto, applica
    Q_INVOKABLE void decideSetup(const QString& kind, int multi, bool remember);
    Q_INVOKABLE QString applySetup();  // vuoto se inviato, altrimenti il motivo
    Q_INVOKABLE QString saveFormat0(const QUrl& file);

    Q_INVOKABLE void setLoopAt(bool a, double at);  // maniglia del righello: misura più vicina
    Q_INVOKABLE void loopEdgeHere(bool a);           // A o B alla misura corrente
    Q_INVOKABLE int barAt(double at) const;
    Q_INVOKABLE void dropFiles(const QVariantList& urls, bool toChain);
    Q_INVOKABLE void addToChain(const QVariantList& urls);
    Q_INVOKABLE void removeFromChain(int i);
    Q_INVOKABLE void moveInChain(int i, int delta);
    Q_INVOKABLE bool openChainEntry(int i);
    Q_INVOKABLE bool playChainEntry(int i);  // doppio clic: apre e, con playOnOpen, fa partire
    Q_INVOKABLE void closeSong();
    // Brani dimostrativi (JayB, adattati alle voci di fabbrica): copiati nei dati dell'app e aggiunti alla scaletta
    Q_INVOKABLE int addDemoSongs();             // ferma e chiude il brano aperto
    Q_INVOKABLE void cancelSetup();           // finestra dei Suoni del brano chiusa senza scegliere
    Q_INVOKABLE bool saveChain(const QUrl& file);
    Q_INVOKABLE bool openChain(const QUrl& file);
    Q_INVOKABLE void newChain();

    bool loaded() const { return bool(song_); }
    QString fileName() const;
    QString filePath() const { return path_; }
    QString songInfo() const;
    int bars() const;
    QVariantList channels() const;
    QString sysexSummary() const;
    bool sysexQuestion() const { return sysexAsk_; }
    bool setupPending() const { return setupPending_; }
    QVariantMap setupSuggestion() const { return suggestion_; }
    bool sysexSend() const { return sysexSend_; }
    QString state() const;
    double progress() const;
    QString positionText() const;
    QString timeText() const;
    int bar() const;
    double bpm() const;
    int tempoPercent() const { return tempo_; }
    void setTempoPercent(int p);
    int transpose() const { return transpose_; }
    void setTranspose(int t);
    bool loopOn() const { return loopOn_; }
    void setLoopOn(bool on);
    int loopA() const { return loopA_; }
    int loopB() const { return loopB_; }
    QString setupKind() const { return setupKind_; }
    int setupMulti() const { return setupMulti_; }
    QString setupText() const;
    bool setupOnOpen() const { return setupOnOpen_; }
    void setSetupOnOpen(bool on);
    bool filterPrograms() const { return filterPrograms_; }
    void setFilterPrograms(bool on);
    bool filterMixer() const { return filterMixer_; }
    void setFilterMixer(bool on);
    bool clockOut() const { return clockOut_; }
    void setClockOut(bool on);
    int keyboardChannel() const { return keyboardChannel_; }
    void setKeyboardChannel(int ch);
    QVariantList ruler() const;
    double loopAAt() const;
    double loopBAt() const;
    QString chainTotal() const;
    QString chainProgress() const;
    double chainFraction() const;
    bool shuffle() const { return shuffle_; }
    void setShuffle(bool on);
    QVariantList chain() const;
    int chainIndex() const { return chainIndex_; }
    QString chainPath() const { return chainPath_; }
    bool autoNext() const { return autoNext_; }
    bool playOnOpen() const { return playOnOpen_; }
    void setPlayOnOpen(bool on);
    void setAutoNext(bool on);
    QString message() const { return message_; }

signals:
    void songChanged();
    void channelsChanged();
    void sysexChanged();
    void stateChanged();
    void positionChanged();
    void settingsChanged();
    void setupChanged();
    void chainChanged();
    void messageChanged();

private:
    using Clock = std::chrono::steady_clock;
    enum class Run { Stopped, Playing, Paused };
    struct Entry {
        QString path;
        QString setup = QStringLiteral("none");
        int multi = 0;
        bool filterPrograms = false, filterMixer = false;
        double ms = -1;  // durata, letta dal file (-1: illeggibile)
        bool played = false;
        bool decided = false;  // Suoni del brano scelti (MPL-22); prima: setup diverso da "none"
    };
    bool openChainEntry(int i, bool automatic);
    void analyzeSong();                 // suggestion_
    void rememberSong() const;          // QSettings player/songs/<impronta>
    bool recallSong();                  // impostazione ricordata per questo file
    void sendSongSetup();               // "song": il SysEx S90 ES (non di memoria) prima della prima nota
    static double songLength(const QString& path);
    int nextEntry() const;  // brano successivo (in ordine o a caso tra quelli non ancora suonati)

    void run();                                                    // thread di riproduzione
    bool send(const std::vector<s90es::smf::Player::Out>& out);    // con m_ preso
    bool sendSong(const std::vector<s90es::smf::Player::Out>& out); // con m_ preso: annota (MPL-21)
    void restoreInstrument(const QString& why);                     // senza m_
    void dropFootprint(const QString& why);                         // senza m_: lo strumento si reimposta da sé
    bool sendMessage(s90es::ByteView message);
    void reportSendFailure();
    double songMsNow() const;                                      // con m_ preso
    std::uint32_t tickNow() const;                                 // con m_ preso
    void seekTick(std::uint32_t tick);
    void applyLoop();                                              // con m_ preso
    void applySysexPolicy();                                       // con m_ preso
    void applyFilter();                                            // con m_ preso
    void sendClock(std::uint8_t status, std::uint32_t tick);       // con m_ preso: SPP e Start/Continue/Stop
    void storeEntry();
    void setRun(Run r);
    void say(const QString& m);
    void onTimer();
    void saveChainAuto();
    void loadChainAuto();
    QString chainFile() const;

    MidiController* midi_;
    std::unique_ptr<s90es::smf::Song> song_;
    std::unique_ptr<s90es::smf::Player> player_;
    QString path_;

    mutable std::mutex m_;
    std::condition_variable cv_;
    std::thread thread_;
    std::atomic<bool> sendFailureQueued_{false};
    bool quit_ = false;
    Run run_ = Run::Stopped;
    Clock::time_point baseWall_{};
    double baseSong_ = 0;      // ms del brano all'istante baseWall_
    double rate_ = 1.0;        // tempo impostato / tempo del file
    std::uint32_t parked_ = 0; // posizione da fermo o in pausa
    std::atomic<bool> ended_{false};
    Run shownRun_ = Run::Stopped;

    int tempo_ = 100, transpose_ = 0;
    bool loopOn_ = false;
    int loopA_ = 1, loopB_ = 5;
    QString songKey_;                   // impronta SHA-1 del file
    bool setupPending_ = false, songRemembered_ = false, setupApplied_ = false;
    QVariantMap suggestion_;
    class Presets* presets_ = nullptr;
    int songSetupCount_ = 0;  // messaggi di sendSongSetup(), per l'attesa prima del Play
    std::map<QString, std::pair<int, int>> loops_;  // intervallo A-B di ogni brano aperto, per la sessione
    bool sysexAsk_ = false, sysexSend_ = false;
    QString setupKind_ = QStringLiteral("none");
    int setupMulti_ = 0;
    bool setupOnOpen_ = true, autoNext_ = true, playOnOpen_ = true;
    bool playAfterSetup_ = false;
    bool waitSync_ = false;  // dopo l'impostazione il Play aspetta la rilettura dello strumento (pannello allineato)  // Play chiesto mentre la finestra dei Suoni del brano è aperta
    bool filterPrograms_ = false, filterMixer_ = false, clockOut_ = false, shuffle_ = false;
    std::atomic<bool> outputAux_{false};
    bool restoreOnStop_ = true;
    s90es::smf::Footprint footprint_;  // con m_: che cosa il brano ha cambiato sullo strumento
    Reference reference_;
    int keyboardChannel_ = -1;
    std::vector<Entry> chain_;
    int chainIndex_ = -1;
    QString chainPath_;
    QString message_;
    QTimer timer_;
    int startAfterSetup_ = 0;  // cicli del timer prima del Play automatico del brano successivo
    int playWait_ = 0;         // Play chiesto durante un'operazione MIDI: cicli del timer in cui si aspetta che finisca
};
