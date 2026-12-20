#include "audition.hpp"

#include "midi_controller.hpp"

#include <QCoreApplication>

#include <algorithm>

namespace {

using Note = Audition::Note;

// «Inno alla gioia» (Beethoven, pubblico dominio): prima frase, semiminima = q ms
// Accorciata il 18/12/2026: la prima metà della frase, chiusa sulla tonica (otto semiminime)
std::vector<Note> ode(int base, int q, int vel, bool legato) {
    const int m[] = {4, 4, 5, 7, 7, 5, 4, 2, 0};
    std::vector<Note> out;
    int t = 0;
    for (std::size_t i = 0; i < std::size(m); ++i) {
        const int d = i + 1 == std::size(m) ? 2 * q : q;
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
        for (auto [bar, root] : {std::pair{0, 48}, {1, 43}, {2, 48}}) chord(v, bar * 4 * q, {root, root + 7, root + 12}, bar == 2 ? 2 * q : 4 * q - 40, 70);
        return v;
    }
    // Organo: melodia con gli accordi tenuti
    if (c == "Or") {
        v = ode(72, q, 90, true);
        chord(v, 0, {55, 60, 64}, 4 * q, 78);
        chord(v, 4 * q, {55, 59, 62}, 4 * q, 78);
        chord(v, 8 * q, {55, 60, 64}, 2 * q + 300, 78);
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
        const int line[] = {36, 36, 43, 36, 41, 41, 43, 47, 36};
        int t = 0;
        for (int n : line) { v.push_back({t, n, 260, 96}); t += 300; }  // una battuta e la tonica
        v.back().length = 900;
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
        for (int i = 0; i < 8; ++i) {
            v.push_back({i * e, 42, 120, i % 2 ? 70 : 90});
            if (i % 4 == 0) v.push_back({i * e, 36, 150, 110});
            if (i % 4 == 2) v.push_back({i * e, 38, 150, 105});
        }
        v.push_back({8 * e, 36, 300, 115});
        v.push_back({8 * e, 49, 1200, 110});
        return v;
    }
    // Effetti sonori e Musical FX: una nota lunga in mezzo e una in basso
    if (c == "Se" || c == "Me") {
        v.push_back({0, 60, 2200, 100});
        v.push_back({2400, 48, 1800, 100});
        return v;
    }
    // Performance, multi, master: basso, accordo e melodia insieme, per sentire strati e divisioni
    if (c == "perf") {
        v = ode(76, q, 90, false);
        chord(v, 0, {36}, 4 * q, 96);
        chord(v, 0, {60, 64, 67}, 4 * q, 80);
        chord(v, 4 * q, {31}, 4 * q, 96);
        chord(v, 4 * q, {59, 62, 67}, 4 * q, 80);
        chord(v, 8 * q, {36}, 2 * q + 300, 96);
        chord(v, 8 * q, {60, 64, 67}, 2 * q + 300, 80);
        return v;
    }
    // Categoria sconosciuta: arpeggio e accordo
    int t = 0;
    for (int n : {60, 64, 67, 72, 67, 64}) { v.push_back({t, n, 280, 92}); t += 300; }
    chord(v, t, {48, 60, 64, 67}, 1600, 92);
    return v;
}

std::vector<Note> Audition::preview(const QString& style, const QString& c) {
    if (c == "Dr" || (style != "slow" && style != "fast" && style != "chords")) return phrase(c);
    const bool bass = c == "Ba";
    const int shift = bass ? -24 : 0;
    std::vector<Note> v;
    auto slow = [&](int t0) {  // cinque note legate e la tonica tenuta (circa 3 s)
        const int q = 480;
        const int m[] = {60, 62, 64, 67, 69, 72};
        for (int i = 0; i < 6; ++i) v.push_back({t0 + i * q, m[i] + shift, i == 5 ? 1000 : q - 20, 88});
        return t0 + 5 * q + 1000;
    };
    auto fast = [&](int t0) {  // semicrome, un'ottava su e giù (circa 2 s)
        const int d = 115;
        const int up[] = {0, 2, 4, 5, 7, 9, 11, 12};
        int t = t0;
        for (int x : up) { v.push_back({t, 60 + x + shift, d - 15, 92}); t += d; }
        for (int i = int(std::size(up)) - 2; i >= 0; --i) { v.push_back({t, 60 + up[i] + shift, i ? d - 15 : 700, i ? 84 : 92}); t += d; }
        return t - d + 700;
    };
    auto chords = [&](int t0) {  // Do, La minore, Fa, Sol: mezza battuta ciascuno a 100 bpm
        const int d = 1200;
        const std::initializer_list<int> ch[] = {{48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 62, 67}};
        int t = t0;
        for (const auto& c4 : ch) {
            int k = 0;
            for (int n : c4) {
                if (bass && k++) break;  // il basso suona solo la fondamentale
                v.push_back({t, n + shift, d - 40, 84});
            }
            t += d;
        }
        for (int n : {48, 60, 64, 67, 72}) {
            v.push_back({t, n + shift, 2000, 84});
            if (bass) break;
        }
        return t + 2000;
    };
    if (style == "slow") slow(0);
    else if (style == "fast") fast(0);
    else chords(0);
    return v;
}

void Audition::play(const QString& category, const QString& style, int arpTempo) {
    stop();
    if (!midi_->online()) return;
    start(arpTempo > 0 ? arpPhrase(arpTempo, category) : preview(style, category));
}

std::vector<Note> Audition::arpPhrase(int tempo, const QString& c) {
    std::vector<Note> v;
    const int bar = int(4 * 60000.0 / std::clamp(tempo, 1, 300) + 0.5);  // 4/4
    const int overlap = 15;  // il Note Off dopo il Note On successivo: le dita non si staccano
    if (c == "Dr") {  // i pattern dei drum kit partono da qualsiasi tasto: uno solo, due battute
        v.push_back({0, 48, 2 * bar, 100});
        return v;
    }
    // Do, La minore, Fa, Sol: le note in comune restano tenute (rilasciarle e ripremerle farebbe
    // ripartire l'arpeggio in certi modi), le altre cambiano sul battere
    const bool bass = c == "Ba";
    const std::vector<std::vector<int>> ch = bass ? std::vector<std::vector<int>>{{36}, {33}, {29}, {31}}
                                                  : std::vector<std::vector<int>>{{48, 60, 64, 67}, {45, 60, 64, 69}, {41, 60, 65, 69}, {43, 59, 62, 67}};
    std::map<int, int> held;  // nota -> inizio
    for (std::size_t i = 0; i <= ch.size(); ++i) {
        const int t = int(i) * bar;
        const std::vector<int> next = i < ch.size() ? ch[i] : std::vector<int>{};
        for (auto it = held.begin(); it != held.end();) {
            if (std::find(next.begin(), next.end(), it->first) == next.end()) {
                v.push_back({it->second, it->first, t - it->second + (i < ch.size() ? overlap : 0), 90});
                it = held.erase(it);
            } else {
                ++it;
            }
        }
        for (int n : next) held.emplace(n, t);
    }
    std::sort(v.begin(), v.end(), [](const Note& a, const Note& b) { return a.at < b.at; });
    return v;
}

Audition::Audition(MidiController* midi, QObject* parent) : QObject(parent), midi_(midi) {
    timer_.setTimerType(Qt::PreciseTimer);
    timer_.setInterval(5);
    connect(&timer_, &QTimer::timeout, this, &Audition::step);
    // Chiudendo l'app a metà frase le note accese si spengono
    connect(qApp, &QCoreApplication::aboutToQuit, this, &Audition::stop);
}

void Audition::play(const QString& category) {
    stop();
    if (!midi_->online()) return;
    start(phrase(category));
}

void Audition::start(const std::vector<Note>& notes) {
    events_.clear();
    for (const auto& n : notes) {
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
        // Una nota che riparte prima di spegnersi (melodie legate, accordi che si toccano) si spegne
        // prima di riaccendersi, e il suo Note Off parte solo con l'ultima: con due Note On e un
        // solo Note Off lo strumento teneva accesa una voce (18/12/2026)
        if (e.velocity > 0) {
            int& n = held_[e.note];
            if (n > 0) midi_->noteOff(e.note);
            midi_->noteOn(e.note, e.velocity);
            ++n;
        } else if (auto it = held_.find(e.note); it != held_.end()) {
            if (--it->second <= 0) {
                midi_->noteOff(e.note);
                held_.erase(it);
            }
        }
    }
    if (next_ >= events_.size()) { timer_.stop(); emit playingChanged(); }
}

void Audition::stop() {
    const bool was = timer_.isActive();
    timer_.stop();
    for (const auto& [n, count] : held_) midi_->noteOff(n);
    held_.clear();
    events_.clear();
    next_ = 0;
    if (was) emit playingChanged();
}
