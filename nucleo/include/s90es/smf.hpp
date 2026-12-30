// File MIDI standard (tipo 0 e 1) e riproduzione (specifica 10, MIDI Player).
//
// Song legge il file e calcola la mappa dei tempi; Player decide quali messaggi inviare in un
// intervallo di tempo, senza thread né orologio propri: chi lo usa gli passa il tempo trascorso.
// Così i tempi si verificano nei test e il thread di riproduzione resta semplice (MPL-10).
#pragma once

#include "s90es/bytes.hpp"
#include "s90es/sysex.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace s90es::smf {

struct Event {
    std::uint32_t tick = 0;
    int track = 0;
    Bytes data;           // messaggio MIDI completo (SysEx con F0 iniziale); vuoto per i meta
    int meta = -1;        // tipo del meta evento, -1 se è un messaggio MIDI
    Bytes meta_data;
    // Pacchetto SysEx «escape» del file (evento F7 che non continua un SysEx): byte da inviare così come sono,
    // senza F7 davanti. Il tipo è segnato qui, non dedotto dal primo byte (review del 27/12/2026)
    bool escape = false;
    bool is_note_on() const { return data.size() == 3 && (data[0] & 0xF0) == 0x90 && data[2] > 0; }
    bool is_note_off() const {
        return data.size() == 3 && ((data[0] & 0xF0) == 0x80 || ((data[0] & 0xF0) == 0x90 && data[2] == 0));
    }
    int channel() const { return escape || data.empty() || data[0] < 0x80 || data[0] >= 0xF0 ? -1 : data[0] & 0x0F; }
};

struct TrackInfo {
    std::string name;
    int channel = -1;     // primo canale usato, -1 se nessuno
    int yamaha_writes = 0;               // di cui Bulk Dump o Parameter Change Yamaha (scrivono nello strumento)
    int notes = 0;
    int program = -1;     // primo Program Change
    std::vector<int> channels;
};

struct TimeSignature {
    std::uint32_t tick = 0;
    int numerator = 4, denominator = 4;
};

struct Position {
    int bar = 1, beat = 1, tick = 0;  // misura e movimento da 1, tick nel movimento
};

class Song {
public:
    static Song parse(ByteView file);

    int format = 1;
    int division = 480;                  // tick per semiminima
    std::vector<Event> events;           // tutti gli eventi, in ordine di tick (stabile per traccia)
    std::vector<TrackInfo> tracks;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> tempos;  // (tick, microsecondi per semiminima)
    std::vector<TimeSignature> signatures;
    std::uint32_t length_ticks = 0;
    std::vector<double> event_ms;        // istante di ogni evento in millisecondi
    int sysex = 0;                       // messaggi SysEx nel file (es. Bulk Dump dentro un .mid)
    std::array<int, kSysexClasses> sysex_by_class{};  // conteggio per SysexClass (MPL-17)
    std::vector<int> sysex_devices;      // Device Number dei SysEx S90 ES e Motif ES
    std::vector<std::string> sysex_targets;  // destinatari diversi dall'S90 ES ("Motif ES / Motif Rack ES", "Roland"...)
    int count(SysexClass c) const { return sysex_by_class[std::size_t(c)]; }
    int notes = 0;

    double tick_to_ms(std::uint32_t tick) const;
    double frac_tick_to_ms(double tick) const;  // anche fra due tick (impulsi di MIDI Clock)
    std::uint32_t ms_to_tick(double ms) const;
    double length_ms() const { return tick_to_ms(length_ticks); }
    Position position(std::uint32_t tick) const;
    std::uint32_t tick_of_bar(int bar) const;  // inizio della misura (da 1)
    double bpm_at(std::uint32_t tick) const;
};

// Il brano come file MIDI Format 0, l'unico che il Sequence Play dell'S90 ES legge da una memoria
// USB (MPL-19). Tutte le tracce in una, stessi tick e stessa risoluzione; dei nomi di traccia resta
// quello della prima. only_s90_sysex toglie i SysEx che l'S90 ES non usa (altri modelli e costruttori).
Bytes write_format0(const Song& s, bool only_s90_sysex = true);

// Nome dello strumento General MIDI (programma 0-127).
const char* gm_name(int program);

class Player {
public:
    explicit Player(const Song& s);

    // Riproduzione: tempo del brano in millisecondi, già scalato dal tempo impostato.
    // advance() restituisce i messaggi da inviare fino a "song_ms" (escluso).
    struct Out {
        Bytes data;
        int track = -1;     // traccia di origine (-1 per i messaggi generati: chase, note off, clock)
        double at_ms = 0;   // istante nel brano
    };
    std::vector<Out> advance(double song_ms);
    // Prossimo istante utile (ms del brano), per dormire fino a lì; < 0 se il brano è finito.
    double next_ms() const;

    // Salto di posizione: spegne le note e invia lo stato dei canali in quel punto (MPL-09).
    // Solo i valori diversi da quelli già inviati: a ogni giro del loop lo strumento non ricarica
    // la voce (Bank Select e Program Change uguali non ripartono).
    std::vector<Out> seek(std::uint32_t tick);
    // Stop o pausa: note off per le note che suonano e pedali (Sustain, Sostenuto) rilasciati (MPL-02).
    std::vector<Out> silence();
    // Dimentica cosa è stato inviato (Stop, o lo strumento cambiato da fuori): il chase successivo
    // manda di nuovo tutto lo stato dei canali.
    void forget();
    static std::vector<Out> panic();  // All Sound Off, All Notes Off e Reset All Controllers su 16 canali

    std::uint32_t tick() const { return tick_; }
    bool finished() const { return next_ >= song_.events.size() && !loop_; }

    // Canali: mute e solo (MPL-06). Con un solo attivo suonano solo i canali in solo.
    // Restituiscono i note off delle note che diventano mute.
    std::vector<Out> set_mute(int ch, bool on);
    std::vector<Out> set_solo(int ch, bool on);
    bool muted(int ch) const { return mute_[std::size_t(ch)]; }
    bool soloed(int ch) const { return solo_[std::size_t(ch)]; }
    bool audible(int ch) const;
    void set_transpose(int semitones) { transpose_ = semitones; }
    int transpose() const { return transpose_; }

    // Loop A-B in tick (MPL-04): arrivati a B si torna ad A.
    void set_loop(std::optional<std::pair<std::uint32_t, std::uint32_t>> ab) { loop_ = ab; }
    // Dopo un advance() che ha raggiunto B: istante (ms del brano) da cui ripartire con l'orologio.
    std::optional<double> take_jump() {
        auto j = jump_;
        jump_.reset();
        return j;
    }
    const std::optional<std::pair<std::uint32_t, std::uint32_t>>& loop() const { return loop_; }

    // SysEx del file (MPL-17). Di default si inviano solo gli universali (GM System On, Master
    // Volume); quelli per l'S90 ES e per il Motif ES solo se l'utente lo sceglie; quelli per altri
    // strumenti mai. device >= 0 riscrive il Device Number dei SysEx Yamaha.
    struct SysexPolicy {
        bool universal = true;
        bool s90 = false;
        bool motif_es = false;
        int device = -1;
    };
    void set_sysex_policy(const SysexPolicy& p) { sysex_ = p; }
    const SysexPolicy& sysex_policy() const { return sysex_; }
    bool sends(const SysexInfo& i) const;

    // Filtro degli eventi del file. programs: niente Bank Select e Program Change, così il brano
    // suona sulle voci del Multi scelto (MPL-18). mixer: niente volume, pan, mandate agli effetti e
    // controller del timbro (CC 7, 10, 71-74, 91, 93, 94), così resta il mix del Multi. I controller
    // di esecuzione (modulation, expression, pedali) e il pitch bend passano sempre.
    struct Filter {
        bool programs = false;
        bool mixer = false;
    };
    void set_filter(const Filter& f) { filter_ = f; }
    const Filter& filter() const { return filter_; }
    bool passes(const Bytes& m) const;

    // MIDI Clock (MPL-11): 24 impulsi per semiminima, con Start e Stop.
    // Acceso a brano avviato, il clock riparte dalla posizione corrente: senza riallineare uscivano di colpo
    // tutti gli impulsi del tratto già suonato (review del 29/12/2026)
    void set_clock(bool on, std::uint32_t current_tick = 0) {
        if (on && !clock_) {
            const std::uint64_t div = std::uint64_t(std::max(1, int(song_.division)));
            clock_k_ = (std::uint64_t(current_tick) * 24 + div - 1) / div;
            next_clock_ = clock_tick(clock_k_);
        }
        clock_ = on;
    }
    bool clock() const { return clock_; }

private:
    const Song& song_;
    std::size_t next_ = 0;
    std::uint32_t tick_ = 0;
    // Posizione frazionaria dell'impulso: con divisioni sotto 24 più impulsi cadrebbero sullo stesso tick
    // intero e uscirebbero a raffiche (review del 30/12/2026)
    double next_clock_ = 0;
    std::uint64_t clock_k_ = 0;  // numero dell'impulso di MIDI Clock che viene
    double clock_tick(std::uint64_t k) const {
        return double(k) * double(std::max(1, int(song_.division))) / 24.0;
    }
    std::array<bool, 16> mute_{}, solo_{};
    std::vector<Out> release_inaudible();
    std::array<std::array<int, 128>, 16> sent_{};  // nota inviata per ogni nota del file, -1 se spenta
    // Stato dei canali come l'ha ricevuto lo strumento (-1 = non inviato)
    struct Shown {
        int msb = -1, lsb = -1, program = -1, bend = -1;
        std::array<int, 128> cc;
        Shown() { cc.fill(-1); }
    };
    std::array<Shown, 16> shown_{};
    Filter filter_;
    void note_sent(const Bytes& m);
    std::optional<double> jump_;
    int transpose_ = 0;
    bool clock_ = false;
    SysexPolicy sysex_;
    std::optional<std::pair<std::uint32_t, std::uint32_t>> loop_;
};

}  // namespace s90es::smf
