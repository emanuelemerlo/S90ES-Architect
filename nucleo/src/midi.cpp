#include "s90es/midi.hpp"
#include "s90es/library.hpp"
#include "s90es/params.hpp"

#include <algorithm>

#include <cstdio>

namespace s90es::midi {

const char* to_string(State s) {
    switch (s) {
        case State::Offline: return "Offline";
        case State::Checking: return "Checking";
        case State::Online: return "Online";
        case State::Unstable: return "Unstable";
    }
    return "?";
}

Bytes make_identity_request() { return {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7}; }

std::optional<IdentityReply> parse_identity_reply(ByteView m) {
    if (m.size() != 15 || m[0] != 0xF0 || m[1] != 0x7E || m[3] != 0x06 || m[4] != 0x02 || m[14] != 0xF7)
        return std::nullopt;
    IdentityReply r;
    r.manufacturer = m[5];
    r.family = std::uint16_t((m[6] << 8) | m[7]);
    r.member = std::uint16_t((m[8] << 8) | m[9]);
    for (int i = 0; i < 4; ++i) r.version[i] = m[10 + i];
    return r;
}

Bytes make_dump_request(std::uint8_t device, Address h) {
    return {0xF0, kYamahaId, std::uint8_t(0x20 | (device & 0x0F)), kModelHi, kModelLo, h.hi, h.mid, h.lo, 0xF7};
}

Bytes make_parameter_change(std::uint8_t device, Address a, ByteView data) {
    Bytes m{0xF0, kYamahaId, std::uint8_t(0x10 | (device & 0x0F)), kModelHi, kModelLo, a.hi, a.mid, a.lo};
    m.insert(m.end(), data.begin(), data.end());
    m.push_back(0xF7);
    return m;
}

std::uint8_t edit_buffer_bank(PatchKind k) {
    switch (k) {
        case PatchKind::NormalVoice: return 0x0F;
        case PatchKind::PlgVoice: return 0x1F;
        case PatchKind::DrumKit: return 0x2F;
        case PatchKind::Performance: return 0x4F;
        case PatchKind::Multi: return 0x5F;
        case PatchKind::Master: return 0x7F;
    }
    return 0x0F;
}

std::optional<std::pair<PatchKind, std::size_t>> locate(Address a) {
    for (auto k : {PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::PlgVoice, PatchKind::Performance,
                   PatchKind::Multi, PatchKind::Master}) {
        std::size_t o = 0;
        for (const auto& b : layout(k)) {
            if (b.addr.hi == a.hi && b.addr.mid == a.mid && a.lo >= b.addr.lo && a.lo < b.addr.lo + b.size)
                return std::pair{k, o + (a.lo - b.addr.lo)};
            o += b.size;
        }
    }
    return std::nullopt;
}

namespace {

std::uint32_t key(Address a) { return (std::uint32_t(a.hi) << 16) | (std::uint32_t(a.mid) << 8) | a.lo; }

bool is_s90es_bulk(const Bytes& m) {
    return m.size() >= 12 && m[0] == 0xF0 && m[1] == kYamahaId && (m[2] & 0xF0) == 0 && m[3] == kModelHi &&
           m[4] == kModelLo;
}

std::string hex(unsigned v, int digits) {
    char b[8];
    std::snprintf(b, sizeof b, "%0*X", digits, v);
    return b;
}

}  // namespace

void Service::set_state(State s, Message note) {
    bool changed = s != state_ || note.key != note_.key;
    state_ = s;
    note_ = std::move(note);
    if (changed && l_) l_->state_changed(state_, note_);
}

Message Service::configure(const Settings& s, Clock now) {
    disconnect();
    s_ = s;
    if (s.in.empty() || s.out.empty()) {
        set_state(State::Offline);
        return {};
    }
    if (auto e = t_.open(s.in, s.out); !e.empty()) {
        set_state(State::Offline, e);
        return e;
    }
    misses_ = 0;
    set_state(State::Checking);
    send_identity(now);
    return {};
}

void Service::disconnect() {
    if (job_) fail_job(msg("midi.cancelled"));
    write_depth_ = 0;
    write_opened_ = false;
    close_wanted_ = false;
    close_pending_ = nullptr;
    t_.close();
    identity_pending_ = false;
    set_state(State::Offline);
}

void Service::set_working_offline(bool on) {
    if (working_offline_ == on) return;
    working_offline_ = on;
    if (on && job_) fail_job(msg("midi.working_offline"));
    if (l_) l_->state_changed(state_, note_);
}

Message Service::precheck(bool writes, bool force) const {
    if (working_offline_) return msg("midi.working_offline");
    if (!t_.is_open() || state_ == State::Offline || state_ == State::Checking) return msg("midi.offline");
    if (writes && state_ == State::Unstable && !force) return msg("midi.unstable_no_write");
    return {};
}

Message Service::unavailable_reason(bool writes_memory) const { return precheck(writes_memory, false); }

void Service::send_identity(Clock now) {
    if (auto e = t_.send(make_identity_request()); !e.empty()) {
        t_.close();
        set_state(State::Offline, e);
        return;
    }
    identity_pending_ = true;
    identity_deadline_ = now + s_.identity_timeout_ms;
}

void Service::alive(bool full) {
    misses_ = 0;
    // Da instabile si torna collegati dopo due risposte di controllo di fila, o dopo un
    // trasferimento di dati riuscito.
    if (state_ == State::Unstable && !full && ++good_ < 2) return;
    good_ = 0;
    if (state_ != State::Online) set_state(State::Online, msg("midi.connected"));
}

void Service::miss(Clock now) {
    ++misses_;
    if (state_ == State::Checking) {
        if (note_.key != "midi.other_instrument") set_state(State::Checking, msg("midi.no_reply"));
    } else if (misses_ >= s_.lost_after_misses) {
        if (job_) fail_job(msg("midi.no_reply"));
        set_state(State::Checking, msg("midi.no_reply"));
    } else {
        good_ = 0;
        set_state(State::Unstable, msg("midi.unstable_no_write"));
    }
    next_identity_ = now + s_.check_period_ms;
}

namespace {
constexpr Clock kStallMs = 250;
}

void Service::poll(Clock now) {
    if (!t_.is_open()) return;
    // Ciclo rimasto fermo (l'interfaccia era occupata): il tempo passato non è attesa dello strumento.
    // Le scadenze slittano della durata del blocco, altrimenti una risposta arrivata in tempo ma letta
    // tardi diventerebbe "non richiesta" e la lettura passerebbe al tipo successivo (log 4/12/2026).
    if (last_poll_ >= 0 && now - last_poll_ > kStallMs) {
        const Clock lost = now - last_poll_;
        if (job_) job_->deadline += lost;
        if (identity_pending_) identity_deadline_ += lost;
    }
    last_poll_ = now;
    for (const auto& m : t_.receive()) handle(m, now);
    if (!t_.is_open()) return;
    run_deferred(now);
    // Chiusura di una cornice di scrittura rimasta in attesa
    if (close_wanted_ && !job_) {
        close_wanted_ = false;
        start_close(std::move(close_pending_), now);
        close_pending_ = nullptr;
    }

    if (identity_pending_ && now >= identity_deadline_) {
        identity_pending_ = false;
        miss(now);
    }
    if (!identity_pending_ && !job_) {
        bool due = state_ == State::Online ? (now >= next_identity_ && now - last_activity_ >= s_.heartbeat_period_ms)
                                           : now >= next_identity_;
        if (due) {
            send_identity(now);
            next_identity_ = now + s_.check_period_ms;
        }
    }
    step_job(now);
}

void Service::handle(const Bytes& m, Clock now) {
    if (m.empty()) return;
    if (auto id = parse_identity_reply(m)) {
        identity_pending_ = false;
        last_activity_ = now;
        if (id->is_s90es()) {
            alive(state_ == State::Checking);
        } else {
            set_state(State::Checking, msg("midi.other_instrument", hex(id->manufacturer, 2), hex(id->family, 4)));
            next_identity_ = now + s_.check_period_ms;
        }
        return;
    }
    // Device Number (review del 30/12/2026): un dump di un altro strumento sulla stessa linea non è la
    // risposta attesa. Sullo strumento (30/12/2026): con Device No. 1 e con "all" risponde con 0 (33453 blocchi
    // su 33453), con un numero diverso da quello della richiesta non risponde. Lo 0 si accetta sempre: con
    // "all" e un numero dell'app diverso da 1 non è ancora provato con quale numero risponda.
    if (is_s90es_bulk(m) && (m[2] & 0x0F) != (s_.device & 0x0F) && (m[2] & 0x0F) != 0) {
        if (l_) l_->other_sysex(m);
        return;
    }
    // Blocchi dell'area System (00 mm 00: impostazioni di [UTILITY]) non fanno parte di nessuna
    // patch: vanno a chi li ha chiesti, anche se intanto è in corso la lettura di una patch
    if (is_s90es_bulk(m) && m.size() > 8 && m[7] == 0x00) {
        last_activity_ = now;
        if (l_) l_->other_sysex(m);
        return;
    }
    if (is_s90es_bulk(m) && job_ && job_->expect && job_->out.empty()) {
        last_activity_ = now;
        // Solo i messaggi di questa risposta allungano l'attesa (review del 29/12/2026): un dump di un'altra
        // posizione non la rinnova, e un suo blocco rovinato non rovina questa lettura
        const auto renew = [&] { job_->deadline = now + (job_->timeout_ms ? job_->timeout_ms : s_.timeout_ms); };
        auto d = parse_bulk_dump(m);
        if (!d) {
            if (!job_->foreign) {
                job_->bad = true;
                renew();
            }
            return;
        }
        if (!job_->foreign && d->addr.hi != 0x0E) renew();
        // La risposta deve essere della posizione chiesta (review del 27/12/2026): lo strumento ripete banco
        // e numero della Dump Request (1229 risposte su 1229 nei log). Un dump di un'altra posizione (risposta
        // in ritardo, invio fatto dallo strumento) si salta fino al suo Bulk Footer.
        const auto& rq = job_->request;
        const bool asked = rq.size() == 9 && rq[5] == 0x0E;
        if (d->addr.hi == 0x0E) {
            job_->foreign = asked && (d->addr.mid != rq[6] || d->addr.lo != rq[7]);
            if (job_->foreign) {
                if (l_) l_->other_sysex(m);
                return;
            }
            renew();
            job_->header = true;
            job_->bad = false;
            job_->blocks.clear();  // blocchi arrivati prima di questa intestazione non sono di questa risposta
        } else if (d->addr.hi == 0x0F) {
            if (job_->foreign) {
                job_->foreign = false;
                return;
            }
            finish_request(now);
        } else if (job_->foreign) {
            return;
        } else {
            job_->blocks[key(d->addr)] = std::move(d->data);
            if (l_) l_->progress(int(job_->blocks.size()), job_->total);
            // Alcuni invii arrivano senza Bulk Footer: chiudi quando ci sono tutti i blocchi.
            if (!job_->header && job_->blocks.size() == layout(*job_->expect).size()) finish_request(now);
        }
        return;
    }
    if (m[0] == 0xF0) {
        if (l_) l_->other_sysex(m);
    } else if (l_) {
        l_->short_message(m);
    }
}

void Service::step_job(Clock now) {
    if (!job_) return;
    Job& j = *job_;
    while (!j.out.empty() && now >= j.next_send) {
        Bytes m = std::move(j.out.front());
        j.out.pop_front();
        if (auto e = t_.send(m); !e.empty()) {
            fail_job(e);
            t_.close();
            set_state(State::Offline, e);
            return;
        }
        last_activity_ = now;
        j.next_send = now + s_.sysex_gap_ms;
        j.deadline = now + (j.timeout_ms ? j.timeout_ms : s_.timeout_ms);
        if (!j.expect && l_) l_->progress(j.total - int(j.out.size()), j.total);
        if (s_.sysex_gap_ms > 0) break;
    }
    if (!j.out.empty()) return;
    if (!j.expect) {
        if (j.verify) {
            // Scrittura finita: rilettura di verifica dalla stessa posizione.
            j.expect = j.verify->kind();
            j.request = make_dump_request(s_.device, {0x0E, j.bank, j.number});
            j.out.push_back(j.request);
            j.retries = s_.retries;
            j.total = int(layout(*j.expect).size());
            j.next_send = now + s_.sysex_gap_ms;
            return;
        }
        if (j.settle_ms > 0) {
            if (j.settle_until == 0) j.settle_until = now + j.settle_ms;
            if (now < j.settle_until) return;
        }
        auto done = std::move(j.on_done);
        job_.reset();
        if (done) done({});
        return;
    }
    if (now >= j.deadline) {
        if (j.retries > 0) {
            --j.retries;
            j.blocks.clear();
            j.header = j.bad = false;
            j.out.push_back(j.request);
            return;
        }
        if (!j.next.empty()) {  // read_current: prova il tipo successivo
            const PatchKind k = j.next.front();
            j.next.erase(j.next.begin());
            j.expect = k;
            j.request = make_dump_request(s_.device, {0x0E, edit_buffer_bank(k), 0});
            j.blocks.clear();
            j.header = j.bad = false;
            j.total = int(layout(k).size());
            j.out.push_back(j.request);
            j.next_send = now;
            return;
        }
        const bool quiet = j.quiet;
        fail_job(msg("midi.timeout", std::to_string(j.timeout_ms ? j.timeout_ms : s_.timeout_ms) + " ms"));
        if (!quiet) miss(now);
    }
}

void Service::finish_request(Clock now) {
    // Risposta rovinata (checksum) o incompleta: si richiede di nuovo, come dopo un timeout, finché ci sono
    // tentativi (review del 29/12/2026). Il footer da solo non rende valida una risposta.
    {
        Job& r = *job_;
        bool incomplete = false;
        if (!r.bad)
            for (const auto& b : layout(*r.expect)) {
                auto it = r.blocks.find(key(b.addr));
                if (it == r.blocks.end() || it->second.size() != b.size) {
                    incomplete = true;
                    break;
                }
            }
        if ((r.bad || incomplete) && r.retries > 0) {
            --r.retries;
            r.blocks.clear();
            r.header = r.bad = r.foreign = false;
            r.out.push_back(r.request);
            r.next_send = now + s_.sysex_gap_ms;
            return;
        }
    }
    Job j = std::move(*job_);
    job_.reset();
    Message err;
    std::optional<Patch> patch;
    if (j.bad) {
        err = msg("midi.bad_checksum");
    } else {
        Bytes data;
        for (const auto& b : layout(*j.expect)) {
            auto it = j.blocks.find(key(b.addr));
            if (it == j.blocks.end() || it->second.size() != b.size) {
                err = msg("midi.incomplete");
                break;
            }
            data.insert(data.end(), it->second.begin(), it->second.end());
        }
        if (err.empty()) patch.emplace(*j.expect, std::move(data));
    }
    if (err.empty()) alive(true);
    if (j.verify) {
        // La patch si scrive così com'è (review del 27/12/2026: non perdere mai dati). Lo strumento porta nei
        // limiti certi valori: un byte diverso va bene se è quello che ci aspettiamo che lo strumento tenga.
        // Se la nostra attesa è sbagliata, al più si segnala una differenza, senza aver cambiato niente.
        last_readback_.reset();
        if (err.empty()) {
            const auto& got = patch->data();
            const auto& sent = j.verify->data();
            const Bytes* alt = j.verify_alt ? &j.verify_alt->data() : nullptr;
            bool same = got.size() == sent.size();
            for (std::size_t i = 0; same && i < got.size(); ++i)
                same = got[i] == sent[i] || (alt && i < alt->size() && got[i] == (*alt)[i]);
            if (!same) err = msg("midi.verify_failed");
            last_readback_ = std::move(patch);
        }
        if (j.on_done) j.on_done(err);
    } else if (j.on_patch) {
        j.on_patch(err.empty() ? std::move(patch) : std::nullopt, err);
    }
}

void Service::fail_job(Message why) {
    if (!job_) return;
    Job j = std::move(*job_);
    job_.reset();
    if (j.on_patch) j.on_patch(std::nullopt, why);
    if (j.on_done) j.on_done(why);
}

void Service::cancel() { fail_job(msg("midi.cancelled")); }

Message Service::send_short(ByteView m) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    return t_.send(m);
}

Message Service::parameter_change(Address a, ByteView data) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    const std::uint8_t ab[3] = {a.hi, a.mid, a.lo};
    if (!seven_bit(ab) || !seven_bit(data)) return msg("sysex.not_7bit");
    if (hold_) {
        held_.erase(std::remove_if(held_.begin(), held_.end(), [&](const auto& h) { return h.first == a; }), held_.end());
        held_.push_back({a, Bytes(data.begin(), data.end())});
        return {};
    }
    return t_.send(make_parameter_change(s_.device, a, data));
}

std::size_t Service::hold_parameter_changes(bool on) {
    if (on == hold_) return 0;
    hold_ = on;
    if (on) return 0;
    auto held = std::move(held_);
    held_.clear();
    if (!precheck(false, false).empty()) return held.size();  // scollegato: quelle modifiche restano solo nell'app
    // Un invio che non riesce (porta sparita) ferma il resto, come per gli altri invii: si dice quante
    // modifiche non sono arrivate (review del 29/12/2026)
    for (std::size_t i = 0; i < held.size(); ++i)
        if (auto e = t_.send(make_parameter_change(s_.device, held[i].first, held[i].second)); !e.empty()) {
            t_.close();
            set_state(State::Offline, e);
            return held.size() - i;
        }
    return 0;
}

Message Service::parameter_request(Address a) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    const Bytes m{0xF0, 0x43, std::uint8_t(0x30 | (s_.device & 0x0F)), 0x7F, 0x01, a.hi, a.mid, a.lo, 0xF7};
    return t_.send(m);
}

Message Service::request_patch(PatchKind k, std::uint8_t bank, std::uint8_t number, PatchCallback cb, Clock now) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    if (playback_) return msg("midi.playback");
    if (job_ && defer_patch(cb, [this, k, bank, number](PatchCallback c, Clock t) { return request_patch(k, bank, number, std::move(c), t); }))
        return {};
    if (job_) return msg("midi.busy");
    Job j;
    j.expect = k;
    j.request = make_dump_request(s_.device, {0x0E, bank, number});
    j.out.push_back(j.request);
    j.retries = s_.retries;
    j.total = int(layout(k).size());
    j.next_send = now;
    j.on_patch = std::move(cb);
    job_ = std::move(j);
    step_job(now);
    return {};
}

Message Service::read_current(PatchCallback cb, Clock now, std::optional<PatchKind> prefer) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    if (playback_) return msg("midi.playback");
    if (job_ && defer_patch(cb, [this, prefer](PatchCallback c, Clock t) { return read_current(std::move(c), t, prefer); }))
        return {};
    if (job_) return msg("midi.busy");
    Job j;
    // Risponde solo l'edit buffer del modo in cui si trova lo strumento (prove del 4/12/2026), con
    // un'eccezione: in MULTI risponde anche la voce (della parte). Ogni richiesta senza risposta costa
    // un'attesa di 0,8 s (l'intestazione arriva in circa 100 ms).
    // Senza indicazioni: prima il master, poi il multi prima della voce (prove B1 dell'8/12/2026).
    // Con il tipo atteso (il modo è noto all'app, vedi MidiController) si chiede quello per primo:
    // se il modo è un altro non risponde, e si prosegue con il master e gli altri.
    std::vector<PatchKind> order{PatchKind::Master, PatchKind::Multi, PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::Performance};
    if (prefer) {
        std::erase(order, *prefer);
        order.insert(order.begin(), *prefer);
    }
    j.expect = order.front();
    j.request = make_dump_request(s_.device, {0x0E, edit_buffer_bank(order.front()), 0});
    j.out.push_back(j.request);
    j.retries = 0;
    // Silenzio atteso: la risposta più lenta è arrivata dopo 181 ms (prove del 15/12/2026, P2), 400 ms bastano
    j.timeout_ms = std::min(s_.timeout_ms, 400);
    j.quiet = true;
    j.next.assign(order.begin() + 1, order.end());
    j.total = int(layout(order.front()).size());
    j.next_send = now;
    j.on_patch = std::move(cb);
    job_ = std::move(j);
    step_job(now);
    return {};
}

// Una richiesta dell'utente mentre è in corso una prova in secondo piano (al massimo 400 ms): invece di
// rispondere "occupato" parte appena la prova finisce. Una sola in attesa; le altre ricevono midi.busy.
bool Service::defer_patch(PatchCallback& cb, std::function<Message(PatchCallback, Clock)> start) {
    if (!job_ || !job_->background || deferred_) return false;
    deferred_ = [start = std::move(start), cb = std::move(cb)](Clock t) mutable {
        auto keep = cb;
        if (auto e = start(std::move(cb), t); !e.empty() && keep) keep(std::nullopt, e);
    };
    return true;
}

bool Service::defer_done(DoneCallback& cb, std::function<Message(DoneCallback, Clock)> start) {
    if (!job_ || !job_->background || deferred_) return false;
    deferred_ = [start = std::move(start), cb = std::move(cb)](Clock t) mutable {
        auto keep = cb;
        if (auto e = start(std::move(cb), t); !e.empty() && keep) keep(e);
    };
    return true;
}

Message Service::probe_edit_buffer(PatchKind k, PatchCallback cb, Clock now) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    if (playback_) return msg("midi.playback");
    if (job_) return msg("midi.busy");
    Job j;
    j.expect = k;
    j.request = make_dump_request(s_.device, {0x0E, edit_buffer_bank(k), 0});
    j.out.push_back(j.request);
    j.retries = 0;
    j.timeout_ms = std::min(s_.timeout_ms, 400);
    j.quiet = true;
    j.background = true;
    j.total = int(layout(k).size());
    j.next_send = now;
    j.on_patch = std::move(cb);
    job_ = std::move(j);
    step_job(now);
    return {};
}

Message Service::send_edit_buffer(const Patch& p, DoneCallback cb, Clock now) {
    if (auto e = precheck(false, false); !e.empty()) return e;
    if (!seven_bit(p.data())) return msg("sysex.not_7bit");
    // Anche durante la riproduzione del MIDI Player (18/12/2026): è il modo di provare un suono su una
    // parte mentre suona il brano. Il trasporto invia un messaggio intero alla volta, tra un evento e
    // l'altro del brano; restano escluse letture e scritture in memoria.
    if (job_ && defer_done(cb, [this, p](DoneCallback c, Clock t) { return send_edit_buffer(p, std::move(c), t); }))
        return {};
    if (job_) return msg("midi.busy");
    Job j;
    // Bulk Header e Footer dell'edit buffer (0E/0F mm 00), come il Bulk che lo strumento stesso invia
    // ([JOB] → BULK). Prove del 4/12/2026: i soli blocchi, senza Header, non cambiano l'edit buffer.
    const auto eb = edit_buffer_bank(p.kind());
    j.out.push_back(make_bulk_header(s_.device, eb, 0));
    Bytes all = p.to_messages(s_.device);
    for (auto m : split_messages(all)) j.out.emplace_back(m.begin(), m.end());
    j.out.push_back(make_bulk_footer(s_.device, eb, 0));
    j.total = int(j.out.size());
    j.next_send = now;
    j.on_done = std::move(cb);
    job_ = std::move(j);
    step_job(now);
    return {};
}

Message Service::end_write(DoneCallback cb, Clock now) {
    if (write_depth_ > 0) --write_depth_;
    if (write_depth_ > 0 || !write_opened_) {   // cornice ancora aperta, o nessuna scrittura fatta
        if (write_depth_ == 0) write_opened_ = false;
        if (cb) cb({});
        return {};
    }
    write_opened_ = false;
    if (job_) {   // si chiude appena finisce l'operazione in corso
        close_pending_ = std::move(cb);
        close_wanted_ = true;
        return {};
    }
    start_close(std::move(cb), now);
    return {};
}

void Service::start_close(DoneCallback cb, Clock now) {
    // Senza collegamento non si può chiudere: lo strumento non ha ricevuto niente da scrivere
    if (!t_.is_open() || state_ == State::Offline) {
        if (cb) cb(msg("midi.offline"));
        return;
    }
    Job j;
    j.out.push_back(make_bulk_dump(s_.device, {0x11, 0x00, 0x00}, {}));
    j.total = 1;
    j.next_send = now;
    j.settle_ms = s_.write_settle_ms;
    j.on_done = std::move(cb);
    job_ = std::move(j);
    step_job(now);
}

Message Service::store(const Patch& p, std::uint8_t bank, std::uint8_t number, bool force, DoneCallback cb,
                        Clock now) {
    if (auto e = precheck(true, force); !e.empty()) return e;
    if (!seven_bit(p.data())) return msg("sysex.not_7bit");
    // Memoria permanente: il banco deve esistere, essere di quel tipo di patch e avere quella posizione,
    // qualunque cosa abbia controllato chi chiama (review del 29/12/2026)
    {
        bool fits = false;
        for (const auto& b : library::banks())
            if (b.memory == bank && b.kind == p.kind() && number < b.size) fits = true;
        if (!fits) return msg("midi.bad_target");
    }
    if (playback_) return msg("midi.playback");
    if (job_ && defer_done(cb, [this, p, bank, number, force](DoneCallback c, Clock t) { return store(p, bank, number, force, std::move(c), t); }))
        return {};
    if (job_) return msg("midi.busy");
    last_readback_.reset();  // la rilettura di uno store precedente non vale per questo
    Job j;
    // Prima scrittura di una cornice: Bulk 10 00 00
    if (write_depth_ > 0 && !write_opened_) {
        j.out.push_back(make_bulk_dump(s_.device, {0x10, 0x00, 0x00}, {}));
        write_opened_ = true;
    }
    // Si scrive la patch com'è; la versione con gli effetti nei limiti serve solo a capire la rilettura
    Patch expected = p;
    if (params::conform_effects(expected)) j.verify_alt = std::move(expected);
    j.out.push_back(make_bulk_header(s_.device, bank, number));
    Bytes all = p.to_messages(s_.device);
    for (auto m : split_messages(all)) j.out.emplace_back(m.begin(), m.end());
    j.out.push_back(make_bulk_footer(s_.device, bank, number));
    j.total = int(j.out.size());
    j.next_send = now;
    j.on_done = std::move(cb);
    j.verify = p;
    j.bank = bank;
    j.number = number;
    job_ = std::move(j);
    step_job(now);
    return {};
}

}  // namespace s90es::midi
