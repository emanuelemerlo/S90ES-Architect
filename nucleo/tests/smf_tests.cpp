// Test del lettore di file MIDI e del Player (specifica 10).
// Un file sintetico verifica tempi, loop, mute/solo, chase e trasposizione;
// se la cartella degli esempi è presente vengono letti anche tutti i .mid.
#include "s90es/smf.hpp"
#include "s90es/catalog.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

using namespace s90es;
using namespace s90es::smf;

namespace {

int failures = 0, checks = 0;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        ++checks;                                                                            \
        if (!(cond)) {                                                                       \
            ++failures;                                                                      \
            std::cerr << "  FALLITO " << __FILE__ << ":" << __LINE__ << "  " #cond << "\n"; \
        }                                                                                    \
    } while (0)

void var(Bytes& b, std::uint32_t v) {
    std::uint8_t tmp[4];
    int n = 0;
    tmp[n++] = v & 0x7F;
    while (v >>= 7) tmp[n++] = std::uint8_t(0x80 | (v & 0x7F));
    while (n) b.push_back(tmp[--n]);
}

Bytes chunk(const char* id, const Bytes& body) {
    Bytes b(id, id + 4);
    const auto n = body.size();
    b.push_back(std::uint8_t(n >> 24));
    b.push_back(std::uint8_t(n >> 16));
    b.push_back(std::uint8_t(n >> 8));
    b.push_back(std::uint8_t(n));
    b.insert(b.end(), body.begin(), body.end());
    return b;
}

// Tipo 1, 480 tick: traccia 0 tempo 120 poi 60 a battuta 3, 3/4 da battuta 2;
// traccia 1 canale 0 con running status; traccia 2 canale 9.
Bytes synthetic() {
    Bytes hdr = {0, 1, 0, 3, 0x01, 0xE0};
    Bytes t0;
    var(t0, 0); t0.insert(t0.end(), {0xFF, 0x03, 4, 'C', 'o', 'n', 'd'});
    var(t0, 0); t0.insert(t0.end(), {0xFF, 0x51, 3, 0x07, 0xA1, 0x20});  // 500000 = 120 bpm
    var(t0, 1920); t0.insert(t0.end(), {0xFF, 0x58, 4, 3, 2, 24, 8});    // 3/4 a battuta 2
    var(t0, 1440); t0.insert(t0.end(), {0xFF, 0x51, 3, 0x0F, 0x42, 0x40});  // 60 bpm a battuta 3
    var(t0, 0); t0.insert(t0.end(), {0xFF, 0x2F, 0});
    Bytes t1;
    var(t1, 0); t1.insert(t1.end(), {0xFF, 0x03, 5, 'P', 'i', 'a', 'n', 'o'});
    var(t1, 0); t1.insert(t1.end(), {0xB0, 0, 63});
    var(t1, 0); t1.insert(t1.end(), {32, 8});           // running status
    var(t1, 0); t1.insert(t1.end(), {0xC0, 5});
    var(t1, 0); t1.insert(t1.end(), {0xB0, 7, 100});
    var(t1, 0); t1.insert(t1.end(), {0x90, 60, 100});
    var(t1, 480); t1.insert(t1.end(), {60, 0});         // running status, velocity 0 = off
    var(t1, 0); t1.insert(t1.end(), {64, 90});
    var(t1, 2880); t1.insert(t1.end(), {0x80, 64, 0});  // tick 3360
    var(t1, 0); t1.insert(t1.end(), {0xE0, 0, 0x50});
    var(t1, 480); t1.insert(t1.end(), {0x90, 67, 80});  // tick 3840
    var(t1, 480); t1.insert(t1.end(), {0x80, 67, 0});   // tick 4320
    var(t1, 0); t1.insert(t1.end(), {0xFF, 0x2F, 0});
    Bytes t2;
    var(t2, 960); t2.insert(t2.end(), {0x99, 36, 120});
    var(t2, 120); t2.insert(t2.end(), {0x89, 36, 0});
    var(t2, 0); t2.insert(t2.end(), {0xF0, 3, 0x7E, 0x7F, 0xF7});  // SysEx
    var(t2, 0); t2.insert(t2.end(), {0xFF, 0x2F, 0});
    Bytes f = chunk("MThd", hdr);
    for (auto* t : {&t0, &t1, &t2}) {
        auto c = chunk("MTrk", *t);
        f.insert(f.end(), c.begin(), c.end());
    }
    return f;
}

bool near(double a, double b) { return std::fabs(a - b) < 0.01; }

int count(const std::vector<Player::Out>& v, std::uint8_t status_hi) {
    int n = 0;
    for (auto& o : v)
        if (!o.data.empty() && (o.data[0] & 0xF0) == status_hi) ++n;
    return n;
}

void test_parse() {
    const auto f = synthetic();
    const auto s = Song::parse(ByteView(f.data(), f.size()));
    CHECK(s.format == 1);
    CHECK(s.division == 480);
    CHECK(s.tracks.size() == 3);
    CHECK(s.tracks[0].name == "Cond");
    CHECK(s.tracks[1].name == "Piano");
    CHECK(s.tracks[1].channel == 0);
    CHECK(s.tracks[1].program == 5);
    CHECK(s.tracks[1].notes == 3);
    CHECK(s.tracks[2].channel == 9);
    CHECK(s.length_ticks == 4320);
    CHECK(s.tempos.size() == 2);
    CHECK(near(s.bpm_at(0), 120) && near(s.bpm_at(3360), 60));
    // 3360 tick a 120 bpm = 3500 ms; poi 960 tick a 60 bpm = 2000 ms.
    CHECK(near(s.tick_to_ms(480), 500));
    CHECK(near(s.tick_to_ms(3360), 3500));
    CHECK(near(s.length_ms(), 5500));
    CHECK(s.ms_to_tick(500) == 480);
    CHECK(s.ms_to_tick(4500) == 3840);
    // Battute: 1 in 4/4 (1920 tick), poi 3/4 (1440 tick).
    auto p = s.position(1920 + 1440 + 480 + 10);
    CHECK(p.bar == 3 && p.beat == 2 && p.tick == 10);
    CHECK(s.tick_of_bar(1) == 0 && s.tick_of_bar(2) == 1920 && s.tick_of_bar(4) == 1920 + 2 * 1440);
    bool sysex = false;
    for (auto& e : s.events)
        if (!e.data.empty() && e.data[0] == 0xF0) sysex = e.data.size() == 4 && e.data.back() == 0xF7;
    CHECK(sysex);
    CHECK(s.sysex == 1 && s.notes == 4 && s.count(SysexClass::Universal) == 1);
    {  // gli universali si inviano di default, e si possono spegnere
        Player universal_player(s);
        int n = 0;
        for (auto& o : universal_player.advance(10000)) n += o.data[0] == 0xF0;
        CHECK(n == 1);
        Player q(s);
        q.set_sysex_policy({false, false, false, -1});
        n = 0;
        for (auto& o : q.advance(10000)) n += o.data[0] == 0xF0;
        CHECK(n == 0);
    }
    CHECK(std::string(gm_name(0)) == "Acoustic Grand Piano" && std::string(gm_name(127)) == "Gunshot");
    // MIDI Clock: 24 impulsi per semiminima anche con divisione 100 (review del 29/12/2026)
    {
        Bytes hdr{0, 0, 0, 1, 0, 100};
        Bytes t;
        var(t, 0); t.insert(t.end(), {0x90, 60, 100});
        var(t, 400); t.insert(t.end(), {0x80, 60, 0});  // quattro semiminime
        var(t, 0); t.insert(t.end(), {0xFF, 0x2F, 0});
        Bytes f = chunk("MThd", hdr);
        const auto c = chunk("MTrk", t);
        f.insert(f.end(), c.begin(), c.end());
        const auto song = Song::parse(ByteView(f.data(), f.size()));
        Player pl(song);
        pl.set_clock(true);
        int clocks = 0;
        for (auto& o : pl.advance(song.length_ms() - 0.001)) clocks += o.data == Bytes{0xF8};
        CHECK(clocks == 96);  // 4 × 24, l'ultimo prima della fine
        // Clock acceso a brano avviato: nessun impulso del tratto già suonato (review del 29/12/2026)
        {
            Player p2(song);
            const double half = song.tick_to_ms(200);
            p2.advance(half);
            p2.set_clock(true, 200);
            int late = 0;
            double first = 1e300;
            for (auto& o : p2.advance(song.length_ms() - 0.001))
                if (o.data == Bytes{0xF8}) { ++late; first = std::min(first, o.at_ms); }
            CHECK(late == 48 && first >= half - 0.001);
        }
        // Divisione 1: impulsi regolari fra un tick e l'altro, non 24 insieme (review del 30/12/2026)
        {
            Bytes h1{0, 0, 0, 1, 0, 1};
            Bytes t1;
            var(t1, 0); t1.insert(t1.end(), {0x90, 60, 100});
            var(t1, 4); t1.insert(t1.end(), {0x80, 60, 0});
            var(t1, 0); t1.insert(t1.end(), {0xFF, 0x2F, 0});
            Bytes f1 = chunk("MThd", h1);
            const auto c1 = chunk("MTrk", t1);
            f1.insert(f1.end(), c1.begin(), c1.end());
            const auto s1 = Song::parse(ByteView(f1.data(), f1.size()));
            Player p1(s1);
            p1.set_clock(true);
            std::vector<double> at;
            for (auto& o : p1.advance(s1.length_ms() - 0.001))
                if (o.data == Bytes{0xF8}) at.push_back(o.at_ms);
            bool even = at.size() == 96;
            for (std::size_t i = 1; even && i < at.size(); ++i) even = near(at[i] - at[i - 1], 500.0 / 24);
            CHECK(even);
        }
        // Byte di stato dove ci vuole un dato: file rifiutato
        Bytes t2;
        var(t2, 0); t2.insert(t2.end(), {0x90, 0x90, 100});
        var(t2, 0); t2.insert(t2.end(), {0xFF, 0x2F, 0});
        Bytes f2 = chunk("MThd", hdr);
        const auto c2 = chunk("MTrk", t2);
        f2.insert(f2.end(), c2.begin(), c2.end());
        bool threw = false;
        try { Song::parse(ByteView(f2.data(), f2.size())); } catch (const FormatError&) { threw = true; }
        CHECK(threw);
    }
    // SysEx spezzato (F0 + continuazioni F7), pacchetti escape e un SysEx senza fine (review del 27/12/2026)
    {
        Bytes hdr{0, 0, 0, 1, 0, 96};
        Bytes t;
        var(t, 0); t.insert(t.end(), {0xF0, 3, 0x7E, 0x7F, 0x09});      // prima parte (GM On)
        var(t, 10); t.insert(t.end(), {0xF7, 2, 0x01, 0xF7});           // continuazione finale
        var(t, 0); t.insert(t.end(), {0xF7, 3, 0x43, 0x10, 0x4C});      // escape senza stato: non si invia
        var(t, 0); t.insert(t.end(), {0xF7, 0});                         // escape vuoto
        var(t, 0); t.insert(t.end(), {0xF7, 1, 0xFA});                   // escape con un messaggio di sistema (Start)
        var(t, 0); t.insert(t.end(), {0xF0, 2, 0x43, 0x10});            // SysEx che non finisce mai
        var(t, 0); t.insert(t.end(), {0xFF, 0x2F, 0});
        Bytes f = chunk("MThd", hdr);
        const auto c = chunk("MTrk", t);
        f.insert(f.end(), c.begin(), c.end());
        const auto song = Song::parse(ByteView(f.data(), f.size()));
        int whole = 0, escapes = 0;
        for (const auto& e : song.events) {
            if (!e.escape && !e.data.empty() && e.data[0] == 0xF0) whole += e.data == Bytes{0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};
            escapes += e.escape;
        }
        CHECK(whole == 1 && escapes == 3);
        CHECK(song.count(SysexClass::Universal) == 1);
        Player pl(song);
        std::vector<Bytes> sent;
        for (auto& o : pl.advance(10000)) sent.push_back(o.data);
        CHECK(sent.size() == 2);  // il GM On riunito e lo Start; niente dati senza stato
        CHECK(sent.size() == 2 && sent[0] == (Bytes{0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7}) && sent[1] == Bytes{0xFA});
        // Riscritto in formato 0, i pacchetti escape restano tali
        const auto w = write_format0(song, false);
        const auto again = Song::parse(ByteView(w.data(), w.size()));
        int esc2 = 0;
        for (const auto& e : again.events) esc2 += e.escape;
        CHECK(esc2 == 2);  // quello vuoto non si scrive
    }
    bool threw = false;
    try {
        Bytes bad = {'R', 'I', 'F', 'F', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96};
        Song::parse(ByteView(bad.data(), bad.size()));
    } catch (const FormatError&) { threw = true; }
    CHECK(threw);
    threw = false;
    try {
        auto t = f;
        t.resize(10);
        Song::parse(ByteView(t.data(), t.size()));
    } catch (const FormatError&) { threw = true; }
    CHECK(threw);
    threw = false;
    try {
        Bytes header = {0, 0, 0, 1, 0, 1};
        Bytes track;
        var(track, 0); track.insert(track.end(), {0xFF, 0x58, 4, 4, 6, 24, 8});  // 4/64 con divisione 1: zero tick per battito
        var(track, 0); track.insert(track.end(), {0xFF, 0x2F, 0});
        Bytes malformed = chunk("MThd", header);
        auto trackChunk = chunk("MTrk", track);
        malformed.insert(malformed.end(), trackChunk.begin(), trackChunk.end());
        Song::parse(ByteView(malformed.data(), malformed.size()));
    } catch (const FormatError&) { threw = true; }
    CHECK(threw);

    // Un evento non può leggere i byte successivi al chunk MTrk.
    threw = false;
    try {
        Bytes header = {0, 0, 0, 1, 1, 0xE0};
        Bytes truncatedTrack = {0, 0x90, 60};
        Bytes malformed = chunk("MThd", header);
        auto track = chunk("MTrk", truncatedTrack);
        auto following = chunk("JUNK", Bytes{1, 2, 3, 4});
        malformed.insert(malformed.end(), track.begin(), track.end());
        malformed.insert(malformed.end(), following.begin(), following.end());
        Song::parse(ByteView(malformed.data(), malformed.size()));
    } catch (const FormatError&) { threw = true; }
    CHECK(threw);

    // Il numero di tracce dichiarato deve essere presente nel file.
    threw = false;
    try {
        Bytes header = {0, 1, 0, 2, 1, 0xE0};
        Bytes endTrack = {0, 0xFF, 0x2F, 0};
        Bytes malformed = chunk("MThd", header);
        auto track = chunk("MTrk", endTrack);
        malformed.insert(malformed.end(), track.begin(), track.end());
        Song::parse(ByteView(malformed.data(), malformed.size()));
    } catch (const FormatError&) { threw = true; }
    CHECK(threw);
}

void test_player() {
    const auto f = synthetic();
    const auto s = Song::parse(ByteView(f.data(), f.size()));
    {
        Player p(s);
        auto a = p.advance(1);  // eventi a 0 ms
        CHECK(count(a, 0x90) == 1 && count(a, 0xC0) == 1);
        CHECK(p.next_ms() > 499 && p.next_ms() < 501);
        auto b = p.advance(600);  // nota 60 off, nota 64 on (500 ms)
        CHECK(count(b, 0x80) == 1 && count(b, 0x90) == 1);
        auto k = p.advance(1100);  // cassa on e off (1000 e 1125 ms): solo il primo
        CHECK(count(k, 0x90) == 1 && count(k, 0x80) == 0);
        auto c = p.advance(10000);
        CHECK(p.finished());
        CHECK(p.silence().empty());  // tutte le note sono state spente
        (void)c;
    }
    {  // mute: le note che suonano si spengono, le nuove non partono
        Player p(s);
        p.advance(600);
        auto off = p.set_mute(0, true);
        CHECK(off.size() == 1 && off[0].data[0] == 0x80 && off[0].data[1] == 64);
        auto rest = p.advance(10000);
        for (auto& o : rest) CHECK(!((o.data[0] & 0xF0) == 0x90 && (o.data[0] & 0x0F) == 0));
    }
    {  // solo: suona solo il canale in solo
        Player p(s);
        p.set_solo(9, true);
        CHECK(!p.audible(0) && p.audible(9));
        auto out = p.advance(10000);
        int ch0 = 0, ch9 = 0;
        for (auto& o : out)
            if ((o.data[0] & 0xF0) == 0x90) ((o.data[0] & 0x0F) == 9 ? ch9 : ch0)++;
        CHECK(ch0 == 0 && ch9 == 1);
    }
    {  // trasposizione: non tocca il canale 10; il note off usa la nota inviata
        Player p(s);
        p.set_transpose(2);
        auto a = p.advance(1);
        bool ok = false;
        for (auto& o : a)
            if (o.data[0] == 0x90) ok = o.data[1] == 62;
        CHECK(ok);
        p.set_transpose(5);  // cambia mentre la nota suona
        auto b = p.advance(1100);
        bool off62 = false, drum36 = false;
        for (auto& o : b) {
            if (o.data[0] == 0x80 && o.data[1] == 62) off62 = true;
            if (o.data[0] == 0x99 && o.data[1] == 36) drum36 = true;
        }
        CHECK(off62 && drum36);
    }
    {  // chase: saltando a 3840 arrivano banco, programma, volume e pitch bend
        Player p(s);
        auto out = p.seek(3840);
        bool msb = false, lsb = false, prog = false, vol = false, bend = false;
        for (auto& o : out) {
            if (o.data == Bytes{0xB0, 0, 63}) msb = true;
            if (o.data == Bytes{0xB0, 32, 8}) lsb = true;
            if (o.data == Bytes{0xC0, 5}) prog = true;
            if (o.data == Bytes{0xB0, 7, 100}) vol = true;
            if (o.data == Bytes{0xE0, 0, 0x50}) bend = true;
        }
        CHECK(msb && lsb && prog && vol && bend);
        CHECK(p.tick() == 3840);
        auto a = p.advance(s.tick_to_ms(3840) + 1);
        CHECK(count(a, 0x90) == 1);
    }
    {  // loop A-B: arrivati a B si spengono le note e si torna ad A
        Player p(s);
        p.set_loop(std::make_pair(std::uint32_t(480), std::uint32_t(1920)));
        p.advance(1);
        CHECK(near(p.next_ms(), 500));
        p.advance(1000);
        auto out = p.advance(2100);  // B = 1920 tick = 2000 ms
        auto j = p.take_jump();
        CHECK(j && near(*j, 500));
        CHECK(!p.take_jump());
        CHECK(p.tick() == 480);
        CHECK(count(out, 0x80) >= 1);  // nota 64 spenta
        auto again = p.advance(501);
        CHECK(count(again, 0x90) == 1);  // nota 64 ripresa
        CHECK(!p.finished());
        // Il giro del loop non rimanda Bank Select e Program Change uguali: lo strumento non
        // ricarica la voce a ogni ripetizione
        CHECK(count(out, 0xC0) == 0);
        p.forget();  // dopo Stop, o se lo strumento è cambiato da fuori: di nuovo tutto
        CHECK(count(p.seek(480), 0xC0) == 1);
        CHECK(count(p.seek(480), 0xC0) == 0);
    }
    {  // Filtro: il brano suona sulle voci e sul mix del Multi (MPL-18)
        Player p(s);
        p.set_filter({true, true});
        auto out = p.advance(s.length_ms() + 1);
        int prog = 0, bank = 0, vol = 0;
        for (auto& o : out) {
            if ((o.data[0] & 0xF0) == 0xC0) ++prog;
            if ((o.data[0] & 0xF0) == 0xB0 && (o.data[1] == 0 || o.data[1] == 32)) ++bank;
            if ((o.data[0] & 0xF0) == 0xB0 && o.data[1] == 7) ++vol;
        }
        CHECK(prog == 0 && bank == 0 && vol == 0);
        CHECK(count(out, 0x90) > 0 && count(out, 0xE0) > 0);  // note e pitch bend passano
        p.forget();
        CHECK(count(p.seek(3840), 0xC0) == 0);  // nemmeno nel chase
        CHECK(p.passes({0xB0, 64, 127}) && p.passes({0xB0, 1, 10}) && !p.passes({0xB0, 91, 40}));
    }
    {  // Sustain abbassato: lo stop lo rilascia, altrimenti le note continuerebbero
        Bytes hdr = {0, 0, 0, 1, 0x01, 0xE0}, t;
        var(t, 0); t.insert(t.end(), {0xB0, 64, 127});
        var(t, 0); t.insert(t.end(), {0x90, 60, 100});
        var(t, 960); t.insert(t.end(), {0x80, 60, 0});
        var(t, 0); t.insert(t.end(), {0xFF, 0x2F, 0});
        Bytes f = chunk("MThd", hdr);
        const auto tr = chunk("MTrk", t);
        f.insert(f.end(), tr.begin(), tr.end());
        const auto ped = Song::parse(ByteView(f.data(), f.size()));
        Player p(ped);
        p.advance(10);
        const auto st = p.silence();
        bool off = false, released = false;
        for (const auto& o : st) {
            if (o.data == Bytes{0x80, 60, 0}) off = true;
            if (o.data == Bytes{0xB0, 64, 0}) released = true;
        }
        CHECK(off && released);
        CHECK(p.silence().empty());  // una volta sola
    }
    {  // MIDI Clock: 24 impulsi per semiminima
        Player p(s);
        p.set_clock(true);
        auto out = p.advance(500);  // una semiminima a 120 bpm
        int ticks = 0;
        for (auto& o : out)
            if (o.data == Bytes{0xF8}) ++ticks;
        CHECK(ticks == 24);
    }
    {
        Player p(s);
        const auto out = p.advance(s.length_ms());
        CHECK(p.finished());
        CHECK(count(out, 0x80) >= 1);  // Note Off all'ultimo tick incluso
    }
    {
        Bytes hdr = {0, 0, 0, 1, 0x01, 0xE0}, track;
        var(track, 0); track.insert(track.end(), {0x90, 60, 100});
        var(track, 1920); track.insert(track.end(), {0xFF, 0x2F, 0});  // durata dopo l'ultimo evento MIDI
        Bytes file = chunk("MThd", hdr);
        const auto tr = chunk("MTrk", track);
        file.insert(file.end(), tr.begin(), tr.end());
        const auto song = Song::parse(ByteView(file.data(), file.size()));
        Player p(song);
        p.set_clock(true);
        p.advance(1);
        CHECK(p.next_ms() > 0 && p.next_ms() < song.length_ms());
        const auto end = p.advance(song.length_ms());
        int ticks = 0;
        for (const auto& o : end)
            if (o.data == Bytes{0xF8}) ++ticks;
        CHECK(ticks > 0);
        CHECK(p.finished());
        CHECK(p.next_ms() < 0);
    }
    {  // Clock acceso e ultima Note Off su un impulso di clock: la nota si spegne e il brano finisce
        Bytes hdr = {0, 0, 0, 1, 0x01, 0xE0}, track;
        var(track, 0); track.insert(track.end(), {0x90, 60, 100});
        var(track, 480); track.insert(track.end(), {0x80, 60, 0});
        var(track, 0); track.insert(track.end(), {0xFF, 0x2F, 0});
        Bytes file = chunk("MThd", hdr);
        const auto tr = chunk("MTrk", track);
        file.insert(file.end(), tr.begin(), tr.end());
        const auto song = Song::parse(ByteView(file.data(), file.size()));
        Player p(song);
        p.set_clock(true);
        p.advance(100);
        const auto end = p.advance(song.length_ms() + 5);
        CHECK(count(end, 0x80) == 1);
        CHECK(p.finished());
        CHECK(p.next_ms() < 0);
    }
    {
        auto pn = Player::panic();
        CHECK(pn.size() == 48 && pn[0].data == (Bytes{0xB0, 120, 0}) && pn[1].data == (Bytes{0xB0, 123, 0}));
    }
}

Bytes bytes(std::initializer_list<int> l) {
    Bytes b;
    for (int v : l) b.push_back(std::uint8_t(v));
    return b;
}

void test_classify() {
    auto c = [](const Bytes& b) { return classify_sysex(ByteView(b.data(), b.size())); };
    // S90 ES: Bulk Header verso la memoria, Bulk Dump, Parameter Change, area System, richiesta
    auto h = c(make_bulk_header(3, 0x08, 5));
    CHECK(h.cls == SysexClass::S90Memory && h.memory && h.device == 3 && h.target == "S90 ES");
    // Bulk Header verso l'edit buffer del multi (brani con il loro multi): non scrive in memoria
    auto eb = c(make_bulk_header(0, 0x5F, 0));
    CHECK(eb.cls == SysexClass::S90EditBuffer && !eb.memory);
    Bytes data(10, 0);
    CHECK(c(make_bulk_dump(0, {0x0F, 0x40, 0x00}, ByteView(data.data(), data.size()))).cls == SysexClass::S90EditBuffer);
    CHECK(c(bytes({0xF0, 0x43, 0x10, 0x7F, 0x01, 0x41, 0x00, 0x00, 0x01, 0xF7})).cls == SysexClass::S90Parameter);
    CHECK(c(bytes({0xF0, 0x43, 0x10, 0x7F, 0x01, 0x00, 0x00, 0x06, 0x01, 0xF7})).cls == SysexClass::S90System);
    CHECK(c(bytes({0xF0, 0x43, 0x20, 0x7F, 0x01, 0x0E, 0x08, 0x00, 0xF7})).cls == SysexClass::S90Request);
    // Motif ES (Model ID 7F 00), con Bulk Header: scrive in memoria
    auto m = c(bytes({0xF0, 0x43, 0x00, 0x7F, 0x00, 0x00, 0x00, 0x0E, 0x40, 0x00, 0x32, 0xF7}));
    CHECK(m.cls == SysexClass::MotifEs && m.memory);
    // XG, universali, altri costruttori, non validi
    CHECK(c(bytes({0xF0, 0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7})).target == "Yamaha XG");
    CHECK(c(bytes({0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7})).cls == SysexClass::Universal);
    auto gs = c(bytes({0xF0, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7}));
    CHECK(gs.cls == SysexClass::OtherMaker && gs.target == "Roland");
    CHECK(c(bytes({0xF0, 0x43, 0x10})).cls == SysexClass::Invalid);
    // Device Number riscritto, checksum invariato
    auto hb = make_bulk_header(3, 0x08, 5);
    auto w = with_device(ByteView(hb.data(), hb.size()), 1);
    CHECK(w[2] == 0x01 && w.back() == hb.back() && w[w.size() - 2] == hb[hb.size() - 2]);
}

void test_examples(const std::filesystem::path& dir) {
    if (dir.empty() || !std::filesystem::exists(dir)) {
        std::cout << "  (file di esempio assenti: salto)\n";
        return;
    }
    int files = 0, ok = 0;
    for (auto& e : std::filesystem::recursive_directory_iterator(dir)) {
        auto ext = e.path().extension().string();
        for (auto& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".mid") continue;
        ++files;
        try {
            auto data = catalog::read_path(e.path());
            auto s = Song::parse(ByteView(data.data(), data.size()));
            Player p(s);
            auto out = p.advance(s.length_ms() + 1);
            auto rest = p.silence();
            // Alcuni .mid contengono solo un Bulk Dump: niente note, solo SysEx.
            const bool plays = s.notes > 0 ? count(out, 0x90) > 0 : s.sysex > 0;
            if (s.notes == 0) {  // ORGPERFS.MID: dump di Performance per il Motif Rack ES, Model ID 7F 00
                CHECK(s.count(SysexClass::MotifEs) == s.sysex);
                CHECK(s.sysex_targets.size() == 1 && s.sysex_targets[0] == "Motif ES / Motif Rack ES");
                Player performance_player(s);
                CHECK(performance_player.advance(s.length_ms() + 1).empty());  // di default non parte nulla
            }
            // Format 0 per il Sequence Play (MPL-19): stessi eventi MIDI, stessi tempi
            {
                const auto f0 = write_format0(s, false);
                const auto back = Song::parse(ByteView(f0.data(), f0.size()));
                auto midi = [](const Song& x) {
                    std::vector<std::pair<std::uint32_t, Bytes>> v;
                    for (const auto& ev : x.events) if (ev.meta < 0) v.emplace_back(ev.tick, ev.data);
                    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; });
                    return v;
                };
                CHECK(back.format == 0 && back.tracks.size() == 1 && back.division == s.division);
                CHECK(back.length_ticks == s.length_ticks && midi(back).size() == midi(s).size());
                CHECK(std::abs(back.length_ms() - s.length_ms()) < 0.5);
                if (s.count(SysexClass::MotifEs) > 0) {
                    const auto clean = write_format0(s);
                    CHECK(Song::parse(ByteView(clean.data(), clean.size())).count(SysexClass::MotifEs) == 0);
                }
            }
            if (!s.events.empty() && s.length_ms() > 0 && count(rest, 0x80) == 0 && plays) ++ok;  // al più il pedale da rilasciare
            else std::cerr << "  anomalo: " << e.path() << "\n";
        } catch (const FormatError& err) {
            std::cerr << "  errore: " << e.path() << " " << english(err.message()) << "\n";
        }
    }
    std::cout << "  file MIDI di esempio: " << ok << "/" << files << "\n";
    CHECK(ok == files);
}

}  // namespace

int main(int argc, char** argv) {
    test_parse();
    test_player();
    test_classify();
    test_examples(argc > 1 ? argv[1] : "");
    std::cout << (failures ? "ERRORI: " : "OK: ") << checks - failures << "/" << checks << " controlli\n";
    return failures ? 1 : 0;
}
