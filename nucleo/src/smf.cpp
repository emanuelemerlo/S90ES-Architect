#include "s90es/smf.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace s90es::smf {

namespace {

struct Reader {
    ByteView d;
    std::size_t p = 0;
    std::size_t limit;
    explicit Reader(ByteView data) : d(data), limit(data.size()) {}
    std::uint8_t u8() {
        if (p >= limit) throw FormatError(msg("smf.truncated"));
        return d[p++];
    }
    std::uint32_t be(int n) {
        std::uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = (v << 8) | u8();
        return v;
    }
    std::uint32_t var() {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            auto b = u8();
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80)) return v;
        }
        throw FormatError(msg("smf.bad_length"));
    }
    ByteView take(std::size_t n) {
        if (p > limit || n > limit - p) throw FormatError(msg("smf.truncated"));
        ByteView v(d.data() + p, n);
        p += n;
        return v;
    }
};

int data_bytes(std::uint8_t status) {
    switch (status & 0xF0) {
        case 0xC0: case 0xD0: return 1;
        default: return 2;
    }
}

}  // namespace

Song Song::parse(ByteView file) {
    Song s;
    Reader r{file};
    if (file.size() < 14 || std::string(file.begin(), file.begin() + 4) != "MThd") throw FormatError(msg("smf.not_midi"));
    r.p = 4;
    const auto hlen = r.be(4);
    s.format = int(r.be(2));
    const int ntracks = int(r.be(2));
    const int div = int(r.be(2));
    if (hlen < 6 || hlen > file.size() - 8 || ntracks <= 0 || div == 0)
        throw FormatError(msg("smf.bad_length"));
    if (div & 0x8000) throw FormatError(msg("smf.smpte"));
    s.division = div;
    r.p = 8 + hlen;
    if (s.format > 1) throw FormatError(msg("smf.format2"));
    if (s.format == 0 && ntracks != 1) throw FormatError(msg("smf.bad_length"));

    int parsedTracks = 0;
    while (parsedTracks < ntracks) {
        if (r.p > file.size() || file.size() - r.p < 8) throw FormatError(msg("smf.truncated"));
        auto id = r.take(4);
        const auto len = r.be(4);
        if (len > file.size() - r.p) throw FormatError(msg("smf.truncated"));
        if (std::string(id.begin(), id.end()) != "MTrk") {
            r.p += len;
            continue;
        }
        const std::size_t end = r.p + len;
        r.limit = end;
        TrackInfo info;
        std::uint32_t tick = 0;
        std::uint8_t running = 0;
        std::optional<std::size_t> open_sysex;  // SysEx spezzato ancora aperto (indice in s.events)
        auto note_sysex = [&s](const Bytes& d) {
            const auto classified = classify_sysex(ByteView(d.data(), d.size()));
            ++s.sysex_by_class[std::size_t(classified.cls)];
            if (classified.device >= 0 && (classified.target == "S90 ES" || classified.cls == SysexClass::MotifEs) &&
                std::find(s.sysex_devices.begin(), s.sysex_devices.end(), classified.device) == s.sysex_devices.end())
                s.sysex_devices.push_back(classified.device);
            if (classified.target != "S90 ES" && !classified.target.empty() && classified.cls != SysexClass::Universal &&
                std::find(s.sysex_targets.begin(), s.sysex_targets.end(), classified.target) == s.sysex_targets.end())
                s.sysex_targets.push_back(classified.target);
        };
        std::vector<bool> chans(16, false);
        while (r.p < end) {
            const auto delta = r.var();
            if (delta > UINT32_MAX - tick) throw FormatError(msg("smf.bad_length"));
            tick += delta;
            std::uint8_t b = r.u8();
            Event e;
            e.tick = tick;
            e.track = parsedTracks;
            if (b == 0xFF) {
                e.meta = r.u8();
                auto n = r.var();
                auto v = r.take(n);
                e.meta_data.assign(v.begin(), v.end());
                if (e.meta == 0x03 && info.name.empty()) info.name.assign(v.begin(), v.end());
                if (e.meta == 0x51 && n == 3) {
                    const auto tempo = (std::uint32_t(v[0]) << 16) | (std::uint32_t(v[1]) << 8) | v[2];
                    if (tempo == 0) throw FormatError(msg("smf.bad_length"));
                    s.tempos.push_back({tick, tempo});
                }
                if (e.meta == 0x58 && n >= 2) {
                    if (v[0] == 0 || v[1] > 6 || (std::uint32_t(s.division) * 4u) / (1u << v[1]) == 0)
                        throw FormatError(msg("smf.bad_length"));
                    s.signatures.push_back({tick, v[0], 1 << v[1]});
                }
                s.length_ticks = std::max(s.length_ticks, tick);
                if (e.meta == 0x2F) {
                    r.p = end;
                    break;
                }
                s.events.push_back(std::move(e));
                continue;
            }
            if (b == 0xF0 || b == 0xF7) {
                auto n = r.var();
                auto v = r.take(n);
                running = 0;
                // Un SysEx può essere spezzato: F0 con la prima parte, poi eventi F7 con il seguito fino a
                // quello che finisce con F7. Le parti si riuniscono nel primo evento, all'istante del primo.
                // Un evento F7 senza un SysEx aperto è un pacchetto «escape»: byte da inviare così come sono.
                if (b == 0xF7 && open_sysex) {
                    auto& first = s.events[*open_sysex];
                    first.data.insert(first.data.end(), v.begin(), v.end());
                    if (!first.data.empty() && first.data.back() == 0xF7) {
                        note_sysex(first.data);
                        open_sysex.reset();
                    }
                    continue;
                }
                if (b == 0xF0) e.data.push_back(0xF0);
                else e.escape = true;
                e.data.insert(e.data.end(), v.begin(), v.end());
                ++s.sysex;
                if (b == 0xF0 && (e.data.size() < 2 || e.data.back() != 0xF7)) {
                    open_sysex = s.events.size();  // continua negli eventi F7 seguenti
                } else if (b == 0xF0) {
                    note_sysex(e.data);
                } else if (e.data.empty() || e.data[0] < 0x80 || e.data[0] == 0xF7) {
                    ++s.sysex_by_class[std::size_t(SysexClass::Invalid)];  // dati senza stato: non si inviano
                } else if (e.data[0] == 0xF0) {
                    note_sysex(e.data);  // un SysEx intero dentro un pacchetto escape
                }
                s.events.push_back(std::move(e));
                continue;
            }
            std::uint8_t status;
            if (b & 0x80) {
                status = b;
                if (status >= 0xF0) throw FormatError(msg("smf.running_status"));
                running = b;
                e.data.push_back(status);
            } else {
                if (!running) throw FormatError(msg("smf.running_status"));
                status = running;
                e.data.push_back(status);
                e.data.push_back(b);
            }
            // Un byte di stato dove ci vuole un dato: il file è rovinato. Prima lo si trasformava in un dato
            // diverso (0x90 → 0x10) e si suonava una nota sbagliata (review del 29/12/2026)
            while (e.data.size() < std::size_t(1 + data_bytes(status))) {
                const std::uint8_t d = r.u8();
                if (d & 0x80) throw FormatError(msg("smf.bad_data"));
                e.data.push_back(d);
            }
            const int ch = status & 0x0F;
            chans[std::size_t(ch)] = true;
            if (info.channel < 0) info.channel = ch;
            if (e.is_note_on()) {
                ++info.notes;
                ++s.notes;
            }
            if ((status & 0xF0) == 0xC0 && info.program < 0) info.program = e.data[1];
            s.length_ticks = std::max(s.length_ticks, tick);
            s.events.push_back(std::move(e));
        }
        r.p = end;
        // SysEx rimasto senza la parte finale: non si invia
        if (open_sysex) {
            s.events.erase(s.events.begin() + std::ptrdiff_t(*open_sysex));
            ++s.sysex_by_class[std::size_t(SysexClass::Invalid)];
        }
        for (int c = 0; c < 16; ++c)
            if (chans[std::size_t(c)]) info.channels.push_back(c);
        s.tracks.push_back(std::move(info));
        ++parsedTracks;
        r.limit = file.size();
    }
    std::stable_sort(s.events.begin(), s.events.end(), [](const Event& a, const Event& b) { return a.tick < b.tick; });
    std::stable_sort(s.tempos.begin(), s.tempos.end());
    if (s.tempos.empty() || s.tempos.front().first != 0) s.tempos.insert(s.tempos.begin(), {0, 500000});
    std::stable_sort(s.signatures.begin(), s.signatures.end(), [](auto& a, auto& b) { return a.tick < b.tick; });
    if (s.signatures.empty() || s.signatures.front().tick != 0) s.signatures.insert(s.signatures.begin(), TimeSignature{});
    s.event_ms.reserve(s.events.size());
    for (const auto& e : s.events) s.event_ms.push_back(s.tick_to_ms(e.tick));
    return s;
}

double Song::tick_to_ms(std::uint32_t tick) const { return frac_tick_to_ms(double(tick)); }

double Song::frac_tick_to_ms(double tick) const {
    double ms = 0;
    for (std::size_t i = 0; i < tempos.size(); ++i) {
        const auto [t0, us] = tempos[i];
        const double t1 = i + 1 < tempos.size() ? double(tempos[i + 1].first) : 1e300;
        if (tick <= t0) break;
        const double span = std::min(tick, t1) - t0;
        ms += double(span) * us / 1000.0 / division;
        if (tick <= t1) break;
    }
    return ms;
}

std::uint32_t Song::ms_to_tick(double ms) const {
    double acc = 0;
    for (std::size_t i = 0; i < tempos.size(); ++i) {
        const auto [t0, us] = tempos[i];
        const double per_tick = us / 1000.0 / division;
        if (i + 1 < tempos.size()) {
            const double seg = double(tempos[i + 1].first - t0) * per_tick;
            if (ms < acc + seg) return t0 + std::uint32_t((ms - acc) / per_tick + 1e-6);
            acc += seg;
        } else {
            return t0 + std::uint32_t(std::max(0.0, ms - acc) / per_tick + 1e-6);
        }
    }
    return 0;
}

Position Song::position(std::uint32_t tick) const {
    Position p;
    int bar = 1;
    for (std::size_t i = 0; i < signatures.size(); ++i) {
        const auto& sg = signatures[i];
        const std::uint32_t beat = std::uint32_t(division) * 4 / std::uint32_t(sg.denominator);
        const std::uint32_t bar_ticks = beat * std::uint32_t(sg.numerator);
        const std::uint32_t next = i + 1 < signatures.size() ? signatures[i + 1].tick : UINT32_MAX;
        if (tick < next || i + 1 == signatures.size()) {
            const std::uint32_t in = tick - sg.tick;
            p.bar = bar + int(in / bar_ticks);
            p.beat = 1 + int((in % bar_ticks) / beat);
            p.tick = int(in % beat);
            return p;
        }
        bar += int((next - sg.tick + bar_ticks - 1) / bar_ticks);
    }
    return p;
}

std::uint32_t Song::tick_of_bar(int target) const {
    int bar = 1;
    for (std::size_t i = 0; i < signatures.size(); ++i) {
        const auto& sg = signatures[i];
        const std::uint32_t bar_ticks = std::uint32_t(division) * 4 / std::uint32_t(sg.denominator) * std::uint32_t(sg.numerator);
        const std::uint32_t next = i + 1 < signatures.size() ? signatures[i + 1].tick : UINT32_MAX;
        if (next == UINT32_MAX) return sg.tick + std::uint32_t(std::max(0, target - bar)) * bar_ticks;
        const int bars_here = int((next - sg.tick + bar_ticks - 1) / bar_ticks);
        if (target < bar + bars_here) return sg.tick + std::uint32_t(target - bar) * bar_ticks;
        bar += bars_here;
    }
    return 0;
}

double Song::bpm_at(std::uint32_t tick) const {
    std::uint32_t us = 500000;
    for (const auto& [t, u] : tempos)
        if (t <= tick) us = u;
    return 60'000'000.0 / us;
}

namespace {
void put_var(Bytes& o, std::uint32_t v) {
    std::uint8_t b[5];
    int n = 0;
    b[n++] = std::uint8_t(v & 0x7F);
    while (v >>= 7) b[n++] = std::uint8_t(0x80 | (v & 0x7F));
    while (n) o.push_back(b[--n]);
}
void put_be(Bytes& o, std::uint32_t v, int bytes) {
    for (int k = bytes - 1; k >= 0; --k) o.push_back(std::uint8_t(v >> (8 * k)));
}
}  // namespace

Bytes write_format0(const Song& s, bool only_s90_sysex) {
    Bytes trk;
    std::uint32_t last = 0;
    bool named = false;
    for (const auto& e : s.events) {
        if (e.meta == 0x03) {  // un solo nome: quello della prima traccia che ne ha uno
            if (named) continue;
            named = true;
        }
        if (e.meta < 0 && e.data.empty()) continue;
        if (e.meta < 0 && e.data[0] == 0xF0 && only_s90_sysex) {
            const auto c = classify_sysex(ByteView(e.data.data(), e.data.size())).cls;
            if (c == SysexClass::OtherYamaha || c == SysexClass::OtherMaker || c == SysexClass::MotifEs ||
                c == SysexClass::Invalid)
                continue;
        }
        put_var(trk, e.tick - last);
        last = e.tick;
        if (e.meta >= 0) {
            trk.push_back(0xFF);
            trk.push_back(std::uint8_t(e.meta));
            put_var(trk, std::uint32_t(e.meta_data.size()));
            trk.insert(trk.end(), e.meta_data.begin(), e.meta_data.end());
        } else if (e.escape) {
            trk.push_back(0xF7);  // pacchetto escape: resta tale
            put_var(trk, std::uint32_t(e.data.size()));
            trk.insert(trk.end(), e.data.begin(), e.data.end());
        } else if (e.data[0] == 0xF0) {
            trk.push_back(0xF0);
            put_var(trk, std::uint32_t(e.data.size() - 1));
            trk.insert(trk.end(), e.data.begin() + 1, e.data.end());
        } else if (e.data[0] & 0x80) {
            trk.insert(trk.end(), e.data.begin(), e.data.end());  // stato sempre scritto, niente running status
        } else {
            trk.push_back(0xF7);  // pacchetto SysEx «escape» del file originale
            put_var(trk, std::uint32_t(e.data.size()));
            trk.insert(trk.end(), e.data.begin(), e.data.end());
        }
    }
    put_var(trk, s.length_ticks > last ? s.length_ticks - last : 0);
    trk.insert(trk.end(), {0xFF, 0x2F, 0x00});
    Bytes out = {'M', 'T', 'h', 'd'};
    put_be(out, 6, 4);
    put_be(out, 0, 2);
    put_be(out, 1, 2);
    put_be(out, std::uint32_t(s.division), 2);
    out.insert(out.end(), {'M', 'T', 'r', 'k'});
    put_be(out, std::uint32_t(trk.size()), 4);
    out.insert(out.end(), trk.begin(), trk.end());
    return out;
}

const char* gm_name(int p) {
    static const char* const n[128] = {
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano", "Electric Piano 1",
        "Electric Piano 2", "Harpsichord", "Clavinet", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
        "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
        "Reed Organ", "Accordion", "Harmonica", "Tango Accordion", "Nylon Guitar", "Steel Guitar", "Jazz Guitar",
        "Clean Guitar", "Muted Guitar", "Overdriven Guitar", "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass",
        "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2", "Violin",
        "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
        "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs",
        "Synth Voice", "Orchestra Hit", "Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section",
        "Synth Brass 1", "Synth Brass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn",
        "Bassoon", "Clarinet", "Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle",
        "Ocarina", "Square Lead", "Sawtooth Lead", "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead",
        "Fifths Lead", "Bass + Lead", "New Age Pad", "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad",
        "Halo Pad", "Sweep Pad", "Rain", "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes",
        "Sci-fi", "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai", "Tinkle Bell", "Agogo",
        "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal", "Guitar Fret Noise",
        "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot"};
    return p >= 0 && p < 128 ? n[p] : "";
}

// ---- Player ----

bool Player::sends(const SysexInfo& i) const {
    switch (i.cls) {
        case SysexClass::Universal: return sysex_.universal;
        case SysexClass::S90Memory: case SysexClass::S90System: case SysexClass::S90EditBuffer:
        case SysexClass::S90Parameter: return sysex_.s90;
        case SysexClass::MotifEs: return sysex_.motif_es;
        default: return false;  // richieste, altri strumenti, messaggi non validi
    }
}

Player::Player(const Song& s) : song_(s) {
    for (auto& ch : sent_) ch.fill(-1);
}

bool Player::audible(int ch) const {
    if (ch < 0) return true;
    const bool any_solo = std::any_of(solo_.begin(), solo_.end(), [](bool b) { return b; });
    return any_solo ? solo_[std::size_t(ch)] : !mute_[std::size_t(ch)];
}

std::vector<Player::Out> Player::release_inaudible() {
    std::vector<Out> out;
    for (int ch = 0; ch < 16; ++ch) {
        if (audible(ch)) continue;
        for (int n = 0; n < 128; ++n) {
            auto& s = sent_[std::size_t(ch)][std::size_t(n)];
            if (s < 0) continue;
            out.push_back({{std::uint8_t(0x80 | ch), std::uint8_t(s), 0}, -1, 0});
            s = -1;
        }
    }
    return out;
}

std::vector<Player::Out> Player::set_mute(int ch, bool on) {
    mute_[std::size_t(ch & 15)] = on;
    return release_inaudible();
}

std::vector<Player::Out> Player::set_solo(int ch, bool on) {
    solo_[std::size_t(ch & 15)] = on;
    return release_inaudible();
}

std::vector<Player::Out> Player::advance(double song_ms) {
    std::vector<Out> out;
    double limit = std::min(song_ms, song_.length_ms());
    std::optional<double> loop_end;
    if (loop_ && loop_->second > loop_->first) {
        loop_end = song_.tick_to_ms(loop_->second);
        limit = std::min(limit, *loop_end);
    }
    while (true) {
        const double ev_ms = next_ < song_.events.size() ? song_.event_ms[next_] : 1e300;
        // Nessun clock alla fine del brano o dopo: alla stessa posizione degli ultimi eventi li bloccava
        // (le ultime note restavano accese e il player non finiva mai, "Cleansing" 23/12/2026)
        const double ck_ms = clock_ && next_clock_ < song_.length_ticks ? song_.frac_tick_to_ms(next_clock_) : 1e300;
        const bool take_clock = ck_ms <= ev_ms;
        const double at = take_clock ? ck_ms : ev_ms;
        const bool final_event = !take_clock && at == limit && limit == song_.length_ms();
        if (at == 1e300 || (at >= limit && !final_event) || (loop_end && at >= *loop_end)) break;
        if (take_clock) {
            out.push_back({{0xF8}, -1, ck_ms});
            // L'impulso k cade al tick k·divisione/24: 24 per semiminima con ogni divisione, anche quelle
            // che non sono multiple di 24 (review del 29/12/2026: con 100 ne uscivano 25)
            ++clock_k_;
            next_clock_ = clock_tick(clock_k_);
            continue;
        }
        const auto& e = song_.events[next_++];
        tick_ = e.tick;
        if (e.meta >= 0 || e.data.empty()) continue;
        // Pacchetto escape: si invia solo se è un messaggio con il suo byte di stato (un SysEx intero, un
        // messaggio di sistema); dati senza stato non partono mai come messaggio a sé
        if (e.escape && e.data[0] != 0xF0) {
            if (e.data[0] >= 0x80 && e.data[0] != 0xF7) out.push_back({e.data, e.track, ev_ms});
            continue;
        }
        const int ch = e.channel();
        if (e.is_note_on()) {
            if (!audible(ch)) continue;
            auto& s = sent_[std::size_t(ch)][e.data[1]];
            if (s >= 0) out.push_back({{std::uint8_t(0x80 | ch), std::uint8_t(s), 0}, e.track, ev_ms});  // ribattuta
            const int n = ch == 9 ? e.data[1] : std::clamp(int(e.data[1]) + transpose_, 0, 127);
            s = n;
            out.push_back({{e.data[0], std::uint8_t(n), e.data[2]}, e.track, ev_ms});
        } else if (e.is_note_off()) {
            auto& s = sent_[std::size_t(ch)][e.data[1]];
            if (s < 0) continue;
            out.push_back({{std::uint8_t(0x80 | ch), std::uint8_t(s), 0}, e.track, ev_ms});
            s = -1;
        } else if (e.data[0] == 0xF0) {
            const ByteView v(e.data.data(), e.data.size());
            const auto info = classify_sysex(v);
            if (!sends(info)) continue;
            out.push_back({sysex_.device >= 0 && info.device >= 0 ? with_device(v, std::uint8_t(sysex_.device)) : e.data,
                           e.track, ev_ms});
        } else {
            if (!passes(e.data)) continue;
            note_sent(e.data);
            out.push_back({e.data, e.track, ev_ms});
        }
    }
    if (loop_end && song_ms >= *loop_end) {
        auto more = seek(loop_->first);
        for (auto& m : more) m.at_ms = *loop_end;
        out.insert(out.end(), more.begin(), more.end());
        jump_ = song_.tick_to_ms(loop_->first);
    } else {
        tick_ = std::max(tick_, song_.ms_to_tick(std::min(song_ms, song_.length_ms())));
    }
    return out;
}

double Player::next_ms() const {
    double n = next_ < song_.events.size() ? song_.event_ms[next_] : -1;
    if (clock_ && next_clock_ < song_.length_ticks) {
        const double clock_ms = song_.frac_tick_to_ms(next_clock_);
        n = n < 0 ? clock_ms : std::min(n, clock_ms);
    }
    if (loop_ && loop_->second > loop_->first) {
        const double b = song_.tick_to_ms(loop_->second);
        n = n < 0 ? b : std::min(n, b);
    }
    return n;
}

void Player::note_sent(const Bytes& m) {
    if (m.size() < 2 || m[0] < 0x80 || m[0] >= 0xF0) return;
    auto& c = shown_[std::size_t(m[0] & 0x0F)];
    switch (m[0] & 0xF0) {
        case 0xB0:
            if (m.size() < 3) return;
            if (m[1] == 0) c.msb = m[2];
            else if (m[1] == 32) c.lsb = m[2];
            else c.cc[m[1]] = m[2];
            break;
        case 0xC0: c.program = m[1]; break;
        case 0xE0:
            if (m.size() >= 3) c.bend = (m[2] << 7) | m[1];
            break;
        default: break;
    }
}

bool Player::passes(const Bytes& m) const {
    if (m.empty() || m[0] < 0x80 || m[0] >= 0xF0) return true;
    const int st = m[0] & 0xF0;
    if (st == 0xC0) return !filter_.programs;
    if (st != 0xB0 || m.size() < 2) return true;
    const int cc = m[1];
    if (cc == 0 || cc == 32) return !filter_.programs;
    if (cc == 7 || cc == 10 || (cc >= 71 && cc <= 74) || cc == 91 || cc == 93 || cc == 94) return !filter_.mixer;
    return true;
}

void Player::forget() {
    for (auto& c : shown_) c = Shown{};
}

std::vector<Player::Out> Player::silence() {
    std::vector<Out> out;
    for (int ch = 0; ch < 16; ++ch) {
        for (int n = 0; n < 128; ++n) {
            auto& s = sent_[std::size_t(ch)][std::size_t(n)];
            if (s < 0) continue;
            out.push_back({{std::uint8_t(0x80 | ch), std::uint8_t(s), 0}, -1, 0});
            s = -1;
        }
        // Un pedale abbassato terrebbe le note anche dopo il note off
        for (const int ped : {64, 66}) {
            auto& v = shown_[std::size_t(ch)].cc[std::size_t(ped)];
            if (v < 64) continue;
            out.push_back({{std::uint8_t(0xB0 | ch), std::uint8_t(ped), 0}, -1, 0});
            v = 0;
        }
    }
    return out;
}

std::vector<Player::Out> Player::panic() {
    std::vector<Out> out;
    // All Sound Off taglia anche le code di riverbero e delay (Data List 3-2-1); All Notes Off per
    // chi non lo riceve; Reset All Controllers rimette pedali, pitch bend, modulazione, espressione
    for (int ch = 0; ch < 16; ++ch) {
        out.push_back({{std::uint8_t(0xB0 | ch), 120, 0}, -1, 0});
        out.push_back({{std::uint8_t(0xB0 | ch), 123, 0}, -1, 0});
        out.push_back({{std::uint8_t(0xB0 | ch), 121, 0}, -1, 0});
    }
    return out;
}

std::vector<Player::Out> Player::seek(std::uint32_t tick) {
    auto out = silence();
    // Stato dei canali al punto di partenza (chase): banco, programma, controller, pitch bend.
    struct Chan {
        int msb = -1, lsb = -1, program = -1, bend = -1;
        std::map<int, int> cc;
    };
    std::array<Chan, 16> st;
    std::size_t i = 0;
    for (; i < song_.events.size() && song_.events[i].tick < tick; ++i) {
        const auto& e = song_.events[i];
        const int ch = e.channel();
        if (ch < 0) continue;
        auto& c = st[std::size_t(ch)];
        switch (e.data[0] & 0xF0) {
            case 0xB0:
                if (e.data[1] == 0) c.msb = e.data[2];
                else if (e.data[1] == 32) c.lsb = e.data[2];
                else if (e.data[1] < 120) c.cc[e.data[1]] = e.data[2];
                break;
            case 0xC0: c.program = e.data[1]; break;
            case 0xE0: c.bend = (e.data[2] << 7) | e.data[1]; break;
            default: break;
        }
    }
    for (int ch = 0; ch < 16; ++ch) {
        const auto& c = st[std::size_t(ch)];
        auto& sh = shown_[std::size_t(ch)];
        const auto s = std::uint8_t(0xB0 | ch);
        // Solo ciò che differisce da quanto lo strumento ha già ricevuto (log del JD-Xi Alchemist:
        // il Program Change uguale a ogni giro del loop fa ricaricare la voce)
        if (c.program >= 0 && !filter_.programs && (c.program != sh.program || (c.msb >= 0 && c.msb != sh.msb) || (c.lsb >= 0 && c.lsb != sh.lsb))) {
            if (c.msb >= 0) out.push_back({{s, 0, std::uint8_t(c.msb)}, -1, 0});
            if (c.lsb >= 0) out.push_back({{s, 32, std::uint8_t(c.lsb)}, -1, 0});
            out.push_back({{std::uint8_t(0xC0 | ch), std::uint8_t(c.program)}, -1, 0});
            if (c.msb >= 0) sh.msb = c.msb;
            if (c.lsb >= 0) sh.lsb = c.lsb;
            sh.program = c.program;
        }
        for (const auto& [n, v] : c.cc) {
            if (sh.cc[std::size_t(n)] == v || !passes({s, std::uint8_t(n), std::uint8_t(v)})) continue;
            out.push_back({{s, std::uint8_t(n), std::uint8_t(v)}, -1, 0});
            sh.cc[std::size_t(n)] = v;
        }
        if (c.bend >= 0 && c.bend != sh.bend) {
            out.push_back({{std::uint8_t(0xE0 | ch), std::uint8_t(c.bend & 0x7F), std::uint8_t(c.bend >> 7)}, -1, 0});
            sh.bend = c.bend;
        }
    }
    next_ = i;
    tick_ = tick;
    const std::uint64_t div = std::uint64_t(std::max(1, int(song_.division)));
    clock_k_ = (std::uint64_t(tick) * 24 + div - 1) / div;  // il primo impulso non prima di tick
    next_clock_ = clock_tick(clock_k_);
    return out;
}

}  // namespace s90es::smf
