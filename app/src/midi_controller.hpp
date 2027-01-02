// Collegamento tra il servizio MIDI del nucleo e l'interfaccia QML (specifiche 01, 09 e 11).
#pragma once

#include <mutex>

#include <atomic>

#include <array>
#include <functional>
#include "s90es/params.hpp"
#include <optional>

#include "libremidi_transport.hpp"
#include "midi_monitor.hpp"
#include "s90es/midi.hpp"
#include "switch_transport.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>

class Presets;

class MidiController : public QObject, private s90es::midi::Service::Listener {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY stateChanged)
    Q_PROPERTY(bool online READ online NOTIFY stateChanged)
    // Collegato al simulatore interno (porta «S90 ES Simulator»), non allo strumento
    Q_PROPERTY(bool simulated READ simulated NOTIFY stateChanged)
    Q_PROPERTY(bool canWriteMemory READ canWriteMemory NOTIFY stateChanged)
    Q_PROPERTY(QString offlineReason READ offlineReason NOTIFY stateChanged)
    Q_PROPERTY(bool workingOffline READ workingOffline WRITE setWorkingOffline NOTIFY stateChanged)
    Q_PROPERTY(bool searching READ searching NOTIFY searchingChanged)
    Q_PROPERTY(QStringList inputPorts READ inputPorts NOTIFY portsChanged)
    Q_PROPERTY(QStringList outputPorts READ outputPorts NOTIFY portsChanged)
    Q_PROPERTY(QString inPort READ inPort NOTIFY settingsChanged)
    Q_PROPERTY(QString outPort READ outPort NOTIFY settingsChanged)
    Q_PROPERTY(int deviceNumber READ deviceNumber NOTIFY settingsChanged)
    Q_PROPERTY(int channel READ channel WRITE setChannel NOTIFY settingsChanged)
    // Canale delle note della tastiera dell'app: di solito quello di base, TRACK SELECT lo cambia
    // Canale delle note della tastiera dell'app e delle frasi di prova. Il canale di TRACK SELECT vale
    // solo in MULTI: in VOICE e PERFORM lo strumento ascolta solo il canale di ricezione di base, e una
    // traccia diversa lo lasciava muto (18/12/2026). trackChannel è quello scelto con TRACK SELECT.
    Q_PROPERTY(int keyboardChannel READ kbd NOTIFY keyboardChannelChanged)
    Q_PROPERTY(int trackChannel READ trackChannel NOTIFY keyboardChannelChanged)
    // Canali che stanno suonando (bit 0 = canale 1): note tenute o appena attaccate, in uscita verso lo
    // strumento (player, tastiera dell'app, controller esterno) o in arrivo dallo strumento. Per i LED del mixer.
    Q_PROPERTY(int activeChannels READ activeChannels NOTIFY activityChanged)
    Q_PROPERTY(int sysexGap READ sysexGap NOTIFY settingsChanged)
    Q_PROPERTY(bool autoReconnect READ autoReconnect NOTIFY settingsChanged)
    Q_PROPERTY(bool follow READ follow NOTIFY settingsChanged)
    Q_PROPERTY(QString lastMidi READ lastMidi NOTIFY lastMidiChanged)
    Q_PROPERTY(MidiMonitor* monitor READ monitor CONSTANT)
    // Porte ausiliarie (MIDI-10): tastiera o controller esterno, generatore esterno
    Q_PROPERTY(QString auxIn READ auxIn NOTIFY auxChanged)
    Q_PROPERTY(QString auxOut READ auxOut NOTIFY auxChanged)
    Q_PROPERTY(bool auxThru READ auxThru NOTIFY auxChanged)            // inoltra all'uscita ausiliaria
    Q_PROPERTY(bool auxToInstrument READ auxToInstrument NOTIFY auxChanged)  // suona lo strumento sul suo canale
    // EDC-32: i controller della tastiera esterna muovono i parametri dell'editor (opzione) e, quando un editor
    // con un suono è in vista (editorControls, dalla pagina), non vanno allo strumento come CC
    Q_PROPERTY(bool auxControlsEditor READ auxControlsEditor WRITE setAuxControlsEditor NOTIFY auxChanged)
    Q_PROPERTY(bool editorControls READ editorControls WRITE setEditorControls NOTIFY auxChanged)
    Q_PROPERTY(QString auxError READ auxError NOTIFY auxChanged)

public:
    explicit MidiController(Presets* presets, QObject* parent = nullptr);
    ~MidiController() override;

    QString state() const;
    QString stateText() const;
    bool online() const { return service_.online(); }
    bool canWriteMemory() const { return service_.can_write_memory(); }
    QString offlineReason() const;
    bool workingOffline() const { return service_.working_offline(); }
    void setWorkingOffline(bool on);
    bool searching() const { return findIndex_ >= 0; }
    QStringList inputPorts() const { return inputs_; }
    QStringList outputPorts() const { return outputs_; }
    QString inPort() const { return in_; }
    QString outPort() const { return out_; }
    int deviceNumber() const { return device_; }
    int channel() const { return channel_; }
    int kbd() const { return keyboardChannel_ && multiMode() ? keyboardChannel_ : channel_; }
    int trackChannel() const { return keyboardChannel_ ? keyboardChannel_ : channel_; }
    bool multiMode() const { return current_ && current_->kind() == s90es::PatchKind::Multi; }
    void setChannel(int ch);
    int sysexGap() const { return gap_; }
    bool autoReconnect() const { return autoReconnect_; }
    bool follow() const { return follow_; }
    QString lastMidi() const { return lastMidi_; }
    MidiMonitor* monitor() { return &monitor_; }
    QString auxIn() const { return auxIn_; }
    QString auxOut() const { return auxOut_; }
    bool auxThru() const { return auxThru_; }
    bool auxToInstrument() const { return auxToInstrument_; }
    bool auxControlsEditor() const { return auxControlsEditor_; }
    void setAuxControlsEditor(bool on);
    bool editorControls() const { return editorControls_.load(std::memory_order_relaxed); }
    void setEditorControls(bool on);
    static bool isEditorControl(int cc);  // CC che l'editor prende: 7, 10, 71, 72, 73, 74, 91, 93
    QString auxError() const { return auxError_; }
    Q_INVOKABLE void setAux(const QString& in, const QString& out, bool thru, bool toInstrument);

    // Pannello Collegamento MIDI (MIDI-15)
    bool simulated() const;
    Q_INVOKABLE void refreshPorts();
    Q_INVOKABLE void simulateUnplug(bool on);
    // Prove sullo strumento in corso: gli editor non chiedono niente al ricollegamento (lo strumento viene spento apposta)
    void setTestsRunning(bool on) { testsRunning_ = on; }
    bool testsRunning() const { return testsRunning_; }   // solo prove: il simulatore sparisce e torna (strumento spento e riacceso)
    Q_INVOKABLE void tryPorts(const QString& in, const QString& out, int device);
    Q_INVOKABLE void findInstrument(int device);
    Q_INVOKABLE void apply(const QString& in, const QString& out, int device, int channel, int gap, bool autoReconnect,
                           bool follow);
    Q_INVOKABLE void restore();  // Annulla: torna alle porte salvate

    // Suonare (specifica 09)
    Q_INVOKABLE void noteOn(int note, int velocity);
    Q_INVOKABLE void noteOff(int note);
    Q_INVOKABLE void pitchBend(int value);  // -8192..8191
    Q_INVOKABLE void modulation(int value);  // 0..127
    Q_INVOKABLE void selectProgram(int bank, int number, const QString& source = QStringLiteral("app"));
    Q_INVOKABLE void allNotesOff();
    // Solo Program Change, senza Bank Select: nei modi PERFORM, MASTER e MULTI sceglie la memoria
    // USER del modo (da verificare sullo strumento)
    Q_INVOKABLE void programChange(int number, const QString& label);
    Q_INVOKABLE void controlChange(int cc, int value);
    // Mode Change della Data List (0A 00 01): VOICE, PERFORM, MULTI/SEQPLAY, MASTER. Da verificare sullo strumento.
    Q_INVOKABLE void modeChange(const QString& mode);
    Q_INVOKABLE void selectModeProgram(const QString& mode, int number, const QString& label);

    // Trasferimenti di patch (Catalogo suoni, Librarian, editor). Il risultato arriva con transferFinished.
    // Restituiscono il motivo se non si possono avviare (testo tradotto), vuoto se avviati.
    // then: chiamata quando l'edit buffer è stato inviato senza errori (l'ascolto di prova del Librarian)
    QString sendEditBuffer(const s90es::Patch& p, const QString& what, std::function<void()> then = {});
    QString storePatch(const s90es::Patch& p, std::uint8_t bank, std::uint8_t number, bool force, const QString& what);
    Q_INVOKABLE bool transferBusy() const { return service_.busy(); }
    // Trasferimento lungo del Librarian (27/12/2026): le modifiche dal vivo (Parameter Change, invii
    // all'edit buffer) aspettano la fine e partono allora, nell'ordine
    void holdLive(bool on);
    bool liveHeld() const { return liveHeld_; }
    // MIDI Player (spec 10): invio dal thread di riproduzione; durante il play le letture periodiche
    // dello strumento si sospendono (MPL-15)
    bool sendFromPlayer(s90es::ByteView m) { return transport_.sendFromPlayer(m); }
    // Dal thread del MIDI Player verso l'uscita ausiliaria (OFF-09); false se non è aperta
    bool sendAuxFromPlayer(s90es::ByteView m) {
        std::lock_guard l(auxOutMutex_);
        return aux_.outOpen() && aux_.send(m).empty();
    }
    bool auxOutOpen() const { return aux_.outOpen(); }
    void setPlayback(bool on) {
        playback_ = on;
        service_.set_playback(on);
    }
    // Canale del brano le cui note si vedono sulle tastiere dell'app (MPL-12); -1 nessuno
    void setPlayerKeyboardChannel(int ch) { playerKeyboard_ = ch; }
    bool playback() const { return playback_; }
    s90es::midi::Service& service() { return service_; }
    // Allineamento allo strumento (all'avvio e a richiesta): legge che cosa è scelto (modo, patch) e
    // cerca la posizione in memoria. Il risultato arriva con instrumentCurrent e currentPatchRead.
    Q_INVOKABLE void syncWithInstrument();
    // Una rilettura di ciò che è scelto è in programma o in corso (il player aspetta che finisca)
    bool syncOutstanding() const { return syncDue_ || syncPending_ || service_.busy(); }
    // Tempo dell'arpeggio della patch scelta (1-300) se il suo ARPEGGIO è acceso, altrimenti 0: le frasi di
    // prova vanno a tempo con l'arpeggiatore (20/12/2026). In MASTER 0: l'arpeggio è della patch richiamata.
    int arpTempo() const;
    // Patch della copia della memoria dello strumento (codice di banco .all, posizione): la imposta il
    // Librarian. Serve in MASTER per sapere l'arpeggio del programma che il Master richiama (20/12/2026).
    std::function<std::optional<s90es::Patch>(std::uint8_t, int)> mirrorPatch;
    void requestSync(int ms);  // rilettura fra ms millisecondi (sposta quella già in programma)
    // ARPEGGIO: l'Arp Switch della patch scelta (voce, kit, performance, multi). Il tasto dello
    // strumento non trasmette niente (prove del 4/12/2026): lo stato si legge con la patch e con un
    // Parameter Request ogni 1,5 s quando il servizio è libero.
    Q_PROPERTY(bool arpeggio READ arpeggio NOTIFY arpeggioChanged)
    // Modo dello strumento secondo l'ultima lettura ("VOICE", "PERFORM", "MULTI/SEQPLAY", "MASTER"); vuoto se non si sa
    Q_PROPERTY(QString instrumentMode READ instrumentMode NOTIFY currentPatchRead)
    // Trasferimento lungo in corso (Bulk Dump che entrano o escono, o un'attesa di risposta lunga):
    // l'indicatore in alto avvisa che lo strumento può rispondere in ritardo finché non finisce
    Q_PROPERTY(bool transferring READ transferring NOTIFY transferChanged)
    Q_PROPERTY(bool liveHeld READ liveHeld NOTIFY transferChanged)
    Q_PROPERTY(QString transferKind READ transferKind NOTIFY transferChanged)   // "read" o "write"
    Q_PROPERTY(int transferBytes READ transferBytes NOTIFY transferChanged)
    bool arpeggio() const { return arpeggio_; }
    Q_INVOKABLE QString setArpeggio(bool on);  // vuoto se inviato, altrimenti il motivo
    // TRACK SELECT + 1-16 (PAN-40, 17/12/2026): canale della tastiera dell'app e, allo strumento, il
    // Keyboard Transmit Channel di sistema (00 00 0B, da verificare). Vuoto se inviato, altrimenti il motivo
    Q_INVOKABLE QString setKeyboardChannel(int ch);
    // Canali letti dalle impostazioni dello strumento (Utility › MIDI): ricezione di base → canale dell'app
    // (cambi di programma), trasmissione della tastiera → canale delle note. 1-16, gli altri valori si ignorano
    void followInstrumentChannels(int basic, int keyboard);
    // Control slider 1-4 del gruppo nel modo scelto sullo strumento: Control Change o Parameter Change,
    // come fa lo strumento (prove del 4/12/2026). Elenco di 4 voci {cc} o {id, address, label}; vuote
    // ({}) quando lo slider non ha un messaggio noto in quel modo.
    Q_INVOKABLE QVariantList sliderMap(const QString& group) const;
    Q_INVOKABLE void moveSlider(const QString& group, int index, int value);  // value 0-127
    Q_INVOKABLE int sliderValue(const QString& group, int index) const;      // dalla patch, -1 se non si sa
    const std::optional<s90es::Patch>& currentPatch() const { return current_; }
    QString instrumentMode() const;
    // Posizioni della libreria aperta con un certo nome (performance, multi, master: nomi solo da lì)
    void setSlotFinder(std::function<QList<int>(int bankCode, const QString& name)> f) { slotFinder_ = std::move(f); }
    Presets* presets() const { return presets_; }
    qint64 now() const { return clock_.elapsed(); }

public:
    int activeChannels() const { return activeMask_; }
    // Una nota su un canale (status 0x8n/0x9n/0xBn): aggiorna le note tenute; chiamata dal thread dell'interfaccia
    void trackActivity(const std::uint8_t* m, std::size_t n);
public:
    bool transferring() const { return transferring_; }
    // Prove con lo strumento (EDC-58): setProbing sospende le letture automatiche (rilettura, ARPEGGIO,
    // master) e i messaggi SysEx non richiesti; riaccendendo ci si riallinea (resync). L'aggancio riceve
    // ogni messaggio inviato e ricevuto, con il tempo, finché non lo si toglie.
    void setProbing(bool on, bool resync = true);
    void setProbeTap(std::function<void(bool, s90es::ByteView, qint64)> tap);
    bool probing() const { return probing_; }
    int currentBank() const { return currentBank_; }      // posizione di ciò che è scelto (-1 se non nota)
    int currentNumber() const { return currentNumber_; }
    int currentMemory() const { return currentMemory_; }  // banco del Bulk Header (memoria), -1 se non nota
    QString transferKind() const { return transferKind_; }
    int transferBytes() const { return int(shownBytes_); }
private:
    void noteBulk(bool out, std::size_t n);
    void updateTransfer(qint64 now);
    qint64 lastBulkIn_ = -100000, lastBulkOut_ = -100000, transferSince_ = -1, lastTransferEmit_ = 0;
    qint64 transferBytes_ = 0, shownBytes_ = 0;
    bool transferring_ = false;
    bool probing_ = false;
    bool configuring_ = false;
    void reselectAfterStore(s90es::PatchKind kind, std::uint8_t bank, std::uint8_t number);
    std::array<int, 4> assignCc_{18, 19, 16, 17};  // ASSIGN A, B, 1, 2 (System 00 00 2D, 2E, 36, 37)
    std::function<void(bool, s90es::ByteView, qint64)> probeTap_;
    int currentBank_ = -1, currentNumber_ = -1, currentMemory_ = -1;
    QString transferKind_ = QStringLiteral("read");

signals:
    void transferFinished(const QString& what, const QString& error);
    void stateChanged();
    void searchingChanged();
    void portsChanged();
    void settingsChanged();
    void lastMidiChanged();
    void auxChanged();
    // Di nuovo in linea dopo una disconnessione (MIDI-13): gli editor ricontrollano lo strumento
    void reconnected();
    void noteEvent(int note, bool on, const QString& source);
    // Note On suonata sullo strumento o sulla tastiera esterna, con la velocity (EDC-31: valori dalla tastiera)
    void noteIn(int note, int velocity, const QString& source);
    void controlIn(int channel, int cc, int value);   // EDC-32: CC dalla tastiera esterna per l'editor in vista
    void activityChanged();
    void transferChanged();
    // Blocco dell'area System (impostazioni di [UTILITY]) arrivato dallo strumento: 00 mid 00
    void systemBlock(int mid, const QByteArray& data);
    void pitchBendEvent(int value, const QString& source);
    void modulationEvent(int value, const QString& source);
    // Cambio di modo comunicato dallo strumento (Parameter Change 0A 00 01, revisione 3/12 bug 6)
    void modeEvent(const QString& mode);
    void modeProgramEvent(const QString& mode, int number);  // programma di un modo scelto sullo strumento
    void programEvent(int bank, int number, const QString& source);
    // Stato letto dallo strumento: modo, banco del pannello (solo VOICE, altrimenti -1), numero (-1 se
    // non trovato) e nome della patch scelta
    void instrumentCurrent(const QString& mode, int bank, int number, const QString& name);
    // La rilettura di che cosa è scelto sullo strumento non è riuscita (il pannello non resta su un programma vecchio)
    void syncFailed(const QString& reason);
    // Modo cambiato dall'app (pannello, player): il pannello lo segue subito, anche se la rilettura
    // aspetta la fine del brano (17/12/2026)
    void modeRequested(const QString& mode);
    void currentPatchRead();
    void keyboardChannelChanged();
    void arpeggioChanged();
    // Slider mossi sullo strumento: Control Change o Parameter Change in arrivo, già tradotti in 0-127
    void sliderEvent(const QString& group, int index, int value);
    // Contenuto certo di una posizione della memoria dello strumento (letta o scritta e verificata):
    // aggiorna la copia dello strumento nel Librarian. memory = banco del Bulk Header (Master 70).
    void memoryKnown(int memory, int number, const s90es::Patch& patch);

private:
    // Service::Listener
    void state_changed(s90es::midi::State, const s90es::Message&) override;
    void short_message(s90es::ByteView m) override;
    void other_sysex(s90es::ByteView m) override;

    void tick();
    void configure(const QString& in, const QString& out, int device);
    struct PendingSend { s90es::Patch patch; QString what; std::function<void()> then; };
    bool liveHeld_ = false;
    std::optional<PendingSend> pendingSend_;   // invio all'edit buffer che aspetta la fine del trasferimento in corso
    qint64 nextReconnect_ = 0;
    bool testsRunning_ = false;   // prossimo tentativo di riaprire le porte tornate (USB)
    void sendShort(std::initializer_list<int> bytes, const QString& text);
    void setLast(const QString& t);
    void stepSearch();

    Presets* presets_;
    SwitchTransport transport_;
    std::atomic<bool> playback_{false};
    int playerKeyboard_ = -1;
    s90es::midi::Service service_{transport_, this};
    QTimer timer_;
    QElapsedTimer clock_;
    qint64 lastTick_ = 0, worstGap_ = 0, worstPoll_ = 0, latencyReported_ = 0;  // latenza del ciclo MIDI
    QStringList inputs_, outputs_;
    QString in_, out_;
    int device_ = 1, channel_ = 1, gap_ = 20;
    bool autoReconnect_ = true, follow_ = true;
    QString lastMidi_;
    MidiMonitor monitor_;
    LibremidiAux aux_;
    std::mutex auxOutMutex_;
    QString auxIn_, auxOut_, auxError_;
    bool auxThru_ = true, auxToInstrument_ = true, auxControlsEditor_ = false;
    std::atomic<bool> editorControls_{false};   // opzione accesa e un editor con un suono in vista
    std::atomic<int> directChannel_{0};   // canale dello strumento per le note della tastiera esterna, 0 = non inoltrare
    void pollAux();
    bool wasOnline_ = false, everOnline_ = false;
    AppLog::Trace connectionTrace_;
    int bankMsb_ = 63, bankLsb_ = 0;
    // Allineamento
    struct Candidate { std::uint8_t memory; int number; int panelBank; };
    void locateCurrent(qint64 readAt);  // readAt: quando è partita la lettura dell'edit buffer
    void verifyNext(QList<Candidate> left);
    void announceCurrent(int panelBank, int number, int memory = -1);
    std::optional<s90es::Patch> current_;
    std::function<QList<int>(int, const QString&)> slotFinder_;
    bool syncPending_ = false;
    qint64 syncDue_ = 0;
    // In MASTER cambiare master sullo strumento può non trasmettere niente: si ricontrolla l'edit buffer
    // del master a intervalli, solo quando il servizio è libero (pochi byte, circa 150 ms)
    qint64 nextMasterPoll_ = 0;
    qint64 lastPlayed_ = 0;
    bool confirmMaster_ = false;
    bool unchanged_ = false;
    int keyboardChannel_ = 0;  // 0 = come channel_  // l'ultima lettura ha dato lo stesso edit buffer di prima
    bool expectFromApp_ = false;  // il tipo atteso viene da una scelta dell'app  // dopo una lettura con un tipo atteso: chiedere il master (16/12/2026)
    void confirmMaster();  // ultimo messaggio suonato sullo strumento (note, controller, pitch bend)
    bool arpeggio_ = false;
    qint64 nextArpPoll_ = 0;
    std::optional<s90es::Address> arpAddress() const;
    struct SliderTarget { int cc = -1; const s90es::params::Param* param = nullptr; int instance = 0; };
    SliderTarget sliderTarget(const QString& group, int index) const;
    static int toSlider(const s90es::params::Param& p, int raw);
    static int fromSlider(const s90es::params::Param& p, int v);
    void incomingSlider(int cc, const s90es::Address* addr, int raw);
    void setArpState(bool on);
    std::optional<s90es::Patch> masterRecalled() const;  // in MASTER: il programma richiamato, se è nella copia
    void arpFromMaster();  // in MASTER: lampada ARPEGGIO dal programma richiamato
    void pollMaster(qint64 now);  // nuovo allineamento dopo un cambio di programma fatto sullo strumento
    // Posizione di memoria USER scelta sullo strumento: si rilegge appena il servizio è libero, così la
    // copia dello strumento resta aggiornata anche se la memoria è stata cambiata dal pannello
    // Ultimo programma scelto (dallo strumento o dall'app): dice già dove si trova la patch che la
    // rilettura troverà, così non si cercano altre memorie con lo stesso nome
    struct LastProgram { s90es::PatchKind kind; int memory, number, panelBank; qint64 at; };
    std::optional<LastProgram> lastProgram_;
    void noteProgram(s90es::PatchKind k, int memory, int number, int panelBank, bool fromApp);
    // Ricerca dello strumento
    QList<QPair<QString, QString>> candidates_;
    int findIndex_ = -1, findDevice_ = 1;
    qint64 findDeadline_ = 0;
    // Attività per canale (activeChannels)
    int held_[16] = {};
    qint64 lastOn_[16] = {};
    int activeMask_ = 0;
    void updateActivity(qint64 now);
    // Tipo atteso dalla prossima rilettura (read_current lo chiede per primo): dal modo scelto dall'app o
    // dall'evento dello strumento; vale per una lettura. voiceModeSure_: l'app ha appena messo VOICE
    std::optional<s90es::PatchKind> syncExpect_;
    bool voiceModeSure_ = false;
};
