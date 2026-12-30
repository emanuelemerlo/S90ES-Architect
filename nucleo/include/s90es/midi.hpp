// Servizio MIDI condiviso (specifica 01) e modalità online/offline (specifica 11).
//
// Il servizio conosce il protocollo dell'S90 ES ma non il sistema operativo: parla con lo
// strumento attraverso un Transport (libremidi nell'applicazione, il simulatore nei test).
// È a thread singolo e senza orologio proprio: chi lo usa chiama poll(now) a intervalli
// brevi (per esempio ogni 5 ms) passando il tempo in millisecondi. Così i test sono
// deterministici e l'interfaccia non si blocca mai durante i trasferimenti.
#pragma once

#include "s90es/message.hpp"
#include "s90es/patch.hpp"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace s90es::midi {

using Clock = std::int64_t;  // millisecondi

// Trasporto MIDI di un sistema operativo. receive() può essere chiamato solo dal thread del
// servizio; l'implementazione raccoglie i messaggi arrivati da altri thread.
class Transport {
public:
    virtual ~Transport() = default;
    virtual std::vector<std::string> input_ports() = 0;
    virtual std::vector<std::string> output_ports() = 0;
    // Apre le porte indicate per nome (vuoto = nessuna). Message vuoto se è andato bene.
    virtual Message open(const std::string& in, const std::string& out) = 0;
    virtual void close() = 0;
    virtual bool is_open() const = 0;
    virtual Message send(ByteView message) = 0;
    // Messaggi completi arrivati dall'ultima chiamata (SysEx interi, messaggi brevi).
    virtual std::vector<Bytes> receive() = 0;
};

// Stato della connessione (MIDI-11). Online e Unstable sono la modalità online (OFF-01).
enum class State { Offline, Checking, Online, Unstable };
const char* to_string(State s);

struct Settings {
    std::string in, out;       // porte dello strumento
    std::uint8_t device = 0;   // Device Number 0-15 (1-16 per l'utente)
    int sysex_gap_ms = 20;     // intervallo tra messaggi SysEx (MIDI-01)
    int write_settle_ms = 2350; // dopo Bulk 11 00 00: la scrittura nella memoria permanente (WaitTime degli editor Yamaha)
    int timeout_ms = 3000;     // attesa di una risposta (MIDI-04)
    int retries = 1;           // nuovi tentativi dopo un timeout
    int identity_timeout_ms = 1000;
    int check_period_ms = 1500;      // Identity Request mentre si cerca lo strumento
    int heartbeat_period_ms = 5000;  // Identity Request di controllo quando è collegato e fermo
    int lost_after_misses = 3;       // risposte mancate prima di considerarlo scollegato
};

// Identity Request universale e Identity Reply.
Bytes make_identity_request();
struct IdentityReply {
    std::uint8_t manufacturer = 0;
    std::uint16_t family = 0, member = 0;
    std::uint8_t version[4] = {};
    bool is_s90es() const { return manufacturer == 0x43 && member == 0x3206; }
};
std::optional<IdentityReply> parse_identity_reply(ByteView msg);

// Dump Request: F0 43 2n 7F 01 ah am al F7, all'indirizzo del Bulk Header.
Bytes make_dump_request(std::uint8_t device, Address header);
// Parameter Change: F0 43 1n 7F 01 ah am al dati F7.
Bytes make_parameter_change(std::uint8_t device, Address addr, ByteView data);
// Bulk Header (mm) dell'edit buffer di ogni tipo di patch: 0F, 2F, 1F, 4F, 5F, 7F.
std::uint8_t edit_buffer_bank(PatchKind k);
// Tipo di patch e posizione nei dati del blocco che contiene l'indirizzo, se esiste.
std::optional<std::pair<PatchKind, std::size_t>> locate(Address addr);

class Service {
public:
    struct Listener {
        virtual ~Listener() = default;
        virtual void state_changed(State, const Message& /*note*/) {}
        virtual void short_message(ByteView) {}  // note, controlli, program change in arrivo
        virtual void other_sysex(ByteView) {}    // SysEx non gestiti dal servizio
        virtual void progress(int /*done*/, int /*total*/) {}
    };

    using PatchCallback = std::function<void(std::optional<Patch>, const Message& /*errore*/)>;
    using DoneCallback = std::function<void(const Message& /*errore; vuoto se riuscito*/)>;

    explicit Service(Transport& t, Listener* l = nullptr) : t_(t), l_(l) {}

    // Apre le porte e comincia a cercare lo strumento. Errore se le porte non si aprono.
    Message configure(const Settings& s, Clock now);
    void disconnect();
    const Settings& settings() const { return s_; }

    // Modalità
    State state() const { return state_; }
    const Message& note() const { return note_; }
    void set_working_offline(bool on);
    bool working_offline() const { return working_offline_; }
    bool online() const { return !working_offline_ && (state_ == State::Online || state_ == State::Unstable); }
    // Scritture in memoria permesse senza forzatura (OFF-08).
    bool can_write_memory() const { return !working_offline_ && state_ == State::Online; }
    // Motivo per cui un comando che richiede lo strumento è spento; vuoto se è disponibile.
    Message unavailable_reason(bool writes_memory = false) const;

    void poll(Clock now);

    // Operazioni. Restituiscono subito un errore se non si possono avviare; altrimenti il
    // risultato arriva al callback durante poll(). Una sola operazione alla volta.
    Message send_short(ByteView msg);
    Message parameter_change(Address addr, ByteView data);
    // Modifiche dal vivo trattenute (27/12/2026): durante un trasferimento lungo del Librarian i Parameter
    // Change non partono, si accodano (per indirizzo vale l'ultimo valore, nell'ordine) e partono alla fine.
    // Al rilascio dice quante modifiche non sono arrivate allo strumento (0 se tutte)
    std::size_t hold_parameter_changes(bool on);
    // Rilettura dell'ultimo store verificato: com'è davvero nello strumento (vale dentro il callback dello store)
    const std::optional<Patch>& last_readback() const { return last_readback_; }
    bool holding_parameter_changes() const { return hold_; }
    std::size_t held_parameter_changes() const { return held_.size(); }
    // Parameter Request (Data List 3-6-6): lo strumento risponde con un Parameter Change, che arriva
    // al Listener come other_sysex
    Message parameter_request(Address addr);
    Message request_patch(PatchKind k, std::uint8_t bank, std::uint8_t number, PatchCallback cb, Clock now);
    Message request_edit_buffer(PatchKind k, PatchCallback cb, Clock now) {
        return request_patch(k, edit_buffer_bank(k), 0, std::move(cb), now);
    }
    Message send_edit_buffer(const Patch& p, DoneCallback cb, Clock now);
    // Che cosa è scelto ora sullo strumento. L'S90 ES invia solo l'edit buffer di ciò che è scelto
    // (prove del 4/12/2026): si chiedono master, voce, drum kit, performance e multi con un'attesa
    // breve, e risponde solo quello del modo corrente. Il callback riceve la patch (il tipo dice il
    // modo) o un errore se nessuno risponde. I silenzi attesi non contano come comunicazione persa.
    // prefer: il tipo del modo appena scelto dall'app, provato subito dopo il master. In MULTI lo
    // strumento risponde anche all'edit buffer della voce (la voce della parte): senza questa
    // indicazione l'app credeva di essere in VOICE (log dell'8/12/2026, player in GM).
    // Legge l'edit buffer di ciò che è scelto. prefer: il tipo atteso, chiesto per primo
    Message read_current(PatchCallback cb, Clock now, std::optional<PatchKind> prefer = std::nullopt);
    // Un solo edit buffer, con l'attesa breve e senza ripetere: il silenzio è una risposta (il modo è
    // un altro) e non conta come comunicazione persa. Per confermare il modo MASTER (16/12/2026).
    Message probe_edit_buffer(PatchKind k, PatchCallback cb, Clock now);
    // Scrive nella memoria utente e poi rilegge per verificare. force: scrive anche con la
    // comunicazione instabile (OFF-08), solo per questa operazione.
    Message store(const Patch& p, std::uint8_t bank, std::uint8_t number, bool force, DoneCallback cb, Clock now);
    // Cornice delle scritture in memoria (prova F5 sull'S90 ES del 23/12/2026): lo Store da solo resta
    // nella RAM dello strumento e si perde allo spegnimento; tra Bulk 10 00 00 e 11 00 00, con l'attesa
    // che usano anche gli editor Yamaha (WaitTime 2350 ms), finisce nella memoria permanente.
    // begin_write() apre la cornice, che parte con il primo store(); end_write() la chiude: manda
    // 11 00 00, aspetta, poi chiama il callback. Si possono annidare: conta l'ultima chiusura.
    void begin_write() { ++write_depth_; }
    Message end_write(DoneCallback cb, Clock now);
    bool busy() const { return job_.has_value() || bool(deferred_); }
    void set_playback(bool on) { playback_ = on; }
    void cancel();

private:
    struct Job {
        std::deque<Bytes> out;       // messaggi ancora da inviare
        Clock next_send = 0;
        int total = 0;
        // Ricezione
        std::optional<PatchKind> expect;
        Bytes request;               // Dump Request, per ripeterla
        std::map<std::uint32_t, Bytes> blocks;
        bool header = false, bad = false;
        bool foreign = false;        // arriva un dump di un'altra posizione: i suoi blocchi non si prendono
        Clock deadline = 0;
        int retries = 0;
        PatchCallback on_patch;
        DoneCallback on_done;
        int timeout_ms = 0;          // 0: quello delle impostazioni
        bool quiet = false;          // il silenzio è una risposta possibile: non conta come errore
        bool background = false;     // prova dell'app: una richiesta dell'utente aspetta che finisca
        std::vector<PatchKind> next; // read_current: tipi ancora da provare
        // Store con verifica
        std::optional<Patch> verify;
        std::optional<Patch> verify_alt;  // come pensiamo che lo strumento la tenga (effetti nei limiti)
        std::uint8_t bank = 0, number = 0;
        // Attesa dopo l'ultimo messaggio (scrittura nella memoria permanente)
        int settle_ms = 0;
        Clock settle_until = 0;
    };
    int write_depth_ = 0;          // cornici di scrittura aperte
    bool write_opened_ = false;    // 10 00 00 già inviato
    DoneCallback close_pending_;   // chiusura arrivata mentre un'altra operazione era in corso
    bool close_wanted_ = false;
    void start_close(DoneCallback cb, Clock now);

    std::function<void(Clock)> deferred_;  // richiesta arrivata durante una prova in secondo piano
    bool defer_patch(PatchCallback& cb, std::function<Message(PatchCallback, Clock)> start);
    bool defer_done(DoneCallback& cb, std::function<Message(DoneCallback, Clock)> start);
    void run_deferred(Clock now) {
        if (job_ || !deferred_) return;
        auto f = std::move(deferred_);
        deferred_ = nullptr;
        f(now);
    }
    void set_state(State s, Message note = {});
    void send_identity(Clock now);
    void handle(const Bytes& m, Clock now);
    void step_job(Clock now);
    void finish_request(Clock now);
    void fail_job(Message why);
    void miss(Clock now);
    void alive(bool full = false);
    Message precheck(bool writes_memory, bool force) const;

    Transport& t_;
    Listener* l_;
    Settings s_;
    State state_ = State::Offline;
    Message note_;
    bool working_offline_ = false;
    bool hold_ = false;
    std::optional<Patch> last_readback_;
    std::vector<std::pair<Address, Bytes>> held_;
    bool playback_ = false;
    bool identity_pending_ = false;
    Clock identity_deadline_ = 0, next_identity_ = 0, last_activity_ = 0;
    Clock last_poll_ = -1;  // per riconoscere un ciclo fermo (interfaccia bloccata)
    int misses_ = 0, good_ = 0;
    std::optional<Job> job_;
};

}  // namespace s90es::midi
