#include "audition.hpp"

#include "midi_controller.hpp"

#include <algorithm>

namespace {

using Note = Audition::Note;

// «Inno alla gioia» (Beethoven, pubblico dominio): prima frase, semiminima = q ms
std::vector<Note> ode(int base, int q, int vel, bool legato) {
    const int m[] = {4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 4, 2, 2};
    const int len[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2};
    std::vector<Note> out;
    int t = 0;
    for (std::size_t i = 0; i < std::size(m); ++i) {
        int d = len[i] * q;
        if (i == 12) d = q * 3 / 2;          // E puntata
        if (i == 13) d = q / 2;              // D croma
        out.push_back({t, base + m[i], legato ? d + 15 : d * 9 / 10, vel});
        t += d;
    }
    return out;
}

void chord(std::vector<Note>& v, int at, std::initializer_list<int> notes, int length, int vel, int strum = 0) {
    int k = 0;
    for (int n : notes) v.push_back({at + strum * k++, n, length - strum * (k - 1), vel});
}

}  // namespace

std::vector<Note> Audition::phrase(const QString& c) {
    std::vector<Note> v;
    const int q = 420;
    // Pianoforte, tastiere, percussioni cromatiche: melodia con il basso a ogni battuta
    if (c == "Ap" || c == "Kb" || c == "Cp") {
        v = ode(64, q, 88, false);
        for (auto [bar, root] : {std::pair{0, 48}, {1, 43}, {2, 48}, {3, 43}}) chord(v, bar * 4 * q, {root, root + 7, root + 12}, 4 * q - 40, 70);
        return v;
    }
    // Organo: melodia con gli accordi tenuti
    if (c == "Or") {
        v = ode(72, q, 90, true);
        chord(v, 0, {55, 60, 64}, 8 * q, 78);
        chord(v, 8 * q, {55, 59, 62}, 4 * q, 78);
        chord(v, 12 * q, {55, 60, 64}, 4 * q + 400, 78);
        return v;
    }
    // Chitarra: accordi arpeggiati dal basso (Do, La minore, Fa, Sol)
    if (c == "Gt") {
        const std::initializer_list<int> ch[] = {{48, 52, 55, 60, 64}, {45, 52, 57, 60, 64}, {41, 48, 53, 57, 60}, {43, 50, 55, 59, 62}};
        int t = 0;
        for (const auto& c4 : ch) for (int r = 0; r < 2; ++r) { chord(v, t, c4, 900, r ? 80 : 92, 28); t += 950; }
        chord(v, t, {48, 52, 55, 60, 64}, 2000, 92, 40);
        return v;
    }
    // Basso: un giro di due battute in crome
    if (c == "Ba") {
        const int line[] = {36, 36, 43, 36, 45, 43, 40, 43, 41, 41, 48, 41, 43, 43, 47, 43, 36};
        int t = 0;
        for (int n : line) { v.push_back({t, n, 260, 96}); t += 300; }
        v.back().length = 1200;
        return v;
    }
    // Archi, ottoni, ance, cori: accordi lunghi con la voce in alto che si muove
    if (c == "St" || c == "Br" || c == "Rp" || c == "Co") {
        const int dur = 2600;
        chord(v, 0, {48, 55, 64, 72}, dur + 60, 80);
        chord(v, dur, {41, 53, 60, 69}, dur + 60, 82);
        chord(v, 2 * dur, {43, 55, 62, 71}, dur + 60, 84);
        chord(v, 3 * dur, {48, 55, 64, 72}, dur + 1500, 80);
        return v;
    }
    // Pad: due accordi molto lunghi (l'attacco e la coda contano più delle note)
    if (c == "Pd") {
        chord(v, 0, {48, 55, 60, 64, 67}, 4500, 80);
        chord(v, 4500, {45, 52, 57, 60, 64}, 5500, 80);
        return v;
    }
    // Lead: la melodia un'ottava sopra, legata
    if (c == "Ld") return ode(72, q, 96, true);
    // Synth comp: accordi a colpi in crome
    if (c == "Sc") {
        int t = 0;
        for (auto c3 : {std::initializer_list<int>{60, 64, 67}, {57, 60, 65}, {59, 62, 67}})
            for (int r = 0; r < 4; ++r) { chord(v, t, c3, 180, r % 2 ? 78 : 96); t += 300; }
        chord(v, t, {60, 64, 67, 72}, 1500, 96);
        return v;
    }
    // Drum kit: due battute a 110 bpm (cassa 36, rullante 38, charleston 42, piatto 49)
    if (c == "Dr") {
        const int e = 273;  // croma
        v.push_back({0, 49, 900, 100});
        for (int i = 0; i < 16; ++i) {
            v.push_back({i * e, 42, 120, i % 2 ? 70 : 90});
            if (i % 4 == 0) v.push_back({i * e, 36, 150, 110});
            if (i % 4 == 2) v.push_back({i * e, 38, 150, 105});
        }
        v.push_back({16 * e, 36, 300, 115});
        v.push_back({16 * e, 49, 1200, 110});
        return v;
    }
    // Effetti sonori e Musical FX: una nota lunga in mezzo e una in basso
    if (c == "Se" || c == "Me") {
        v.push_back({0, 60, 3000, 100});
        v.push_back({3300, 48, 2500, 100});
        return v;
    }
    // Performance, multi, master: basso, accordo e melodia insieme, per sentire strati e divisioni
    if (c == "perf") {
        v = ode(76, q, 90, false);
        chord(v, 0, {36}, 8 * q, 96);
        chord(v, 0, {60, 64, 67}, 4 * q, 80);
        chord(v, 4 * q, {59, 62, 67}, 4 * q, 80);
        chord(v, 8 * q, {31}, 8 * q, 96);
        chord(v, 8 * q, {60, 64, 67}, 4 * q, 80);
        chord(v, 12 * q, {59, 62, 67}, 4 * q + 300, 80);
        return v;
    }
    // Categoria sconosciuta: arpeggio e accordo
    int t = 0;
    for (int n : {60, 64, 67, 72, 67, 64}) { v.push_back({t, n, 280, 92}); t += 300; }
    chord(v, t, {48, 60, 64, 67}, 1600, 92);
    return v;
}

Audition::Audition(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(5);
    connect(&timer_, &QTimer::timeout, this, &Audition::step);
}

void Audition::play(const QString& category) {
    stop();
    if (!midi_->online()) return;
    events_.clear();
    for (const auto& n : phrase(category)) {
        events_.push_back({n.at, n.note, std::clamp(n.velocity, 1, 127)});
        events_.push_back({n.at + std::max(30, n.length), n.note, 0});
    }
    // A pari tempo prima i Note Off, poi i Note On (una nota ripetuta non si spegne subito)
    std::stable_sort(events_.begin(), events_.end(), [](const Event& a, const Event& b) {
        return a.at != b.at ? a.at < b.at : (a.velocity == 0) > (b.velocity == 0);
    });
    next_ = 0;
    clock_.start();
    timer_.start();
    emit playingChanged();
}

void Audition::step() {
    const qint64 now = clock_.elapsed();
    while (next_ < events_.size() && events_[next_].at <= now) {
        const auto& e = events_[next_++];
        if (e.velocity > 0) { midi_->noteOn(e.note, e.velocity); held_.insert(e.note); }
        else if (held_.count(e.note)) { midi_->noteOff(e.note); held_.erase(e.note); }
    }
    if (next_ >= events_.size()) { timer_.stop(); emit playingChanged(); }
}

void Audition::stop() {
    const bool was = timer_.isActive();
    timer_.stop();
    for (int n : held_) midi_->noteOff(n);
    held_.clear();
    events_.clear();
    next_ = 0;
    if (was) emit playingChanged();
}
