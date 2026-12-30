// Test del servizio MIDI con il simulatore dell'S90 ES (specifiche 01 e 11).
// Non usano file esterni: il tempo è simulato, quindi sono rapidi e deterministici.
#include "s90es/params.hpp"
#include "s90es/simulator.hpp"

#include <iostream>
#include <string>

using namespace s90es;
using namespace s90es::midi;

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

struct Log : Service::Listener {
    std::vector<State> states;
    std::vector<Bytes> shorts;
    void state_changed(State s, const Message&) override { states.push_back(s); }
    void short_message(ByteView m) override { shorts.emplace_back(m.begin(), m.end()); }
    std::vector<Bytes> sysex;
    void other_sysex(ByteView m) override { sysex.emplace_back(m.begin(), m.end()); }
};

struct Rig {
    Simulator sim;
    Log log;
    Service svc{sim, &log};
    Clock now = 0;
    Settings set;
    Rig() {
        set.in = set.out = Simulator::kPortName;
        set.sysex_gap_ms = 2;
    }
    void run(Clock ms) {
        for (Clock end = now + ms; now < end; now += 5) svc.poll(now);
    }
    bool connect() {
        auto e = svc.configure(set, now);
        run(50);
        return e.empty() && svc.state() == State::Online;
    }
};

Patch sample_voice(const char* name) {
    Patch p(PatchKind::NormalVoice, Bytes(data_size(PatchKind::NormalVoice)));
    for (std::size_t i = 0; i < p.data().size(); ++i) p.data()[i] = std::uint8_t((i * 7 + 3) & 0x7F);
    p.set_name(name);
    return p;
}

void test_messages() {
    CHECK(make_identity_request() == (Bytes{0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7}));
    Bytes reply{0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x43, 0x00, 0x41, 0x32, 0x06, 0x00, 0x00, 0x00, 0x7F, 0xF7};
    auto r = parse_identity_reply(reply);
    CHECK(r && r->is_s90es());
    reply[8] = 0x33;
    CHECK(parse_identity_reply(reply) && !parse_identity_reply(reply)->is_s90es());
    CHECK(make_dump_request(1, {0x0E, 0x0F, 0x00}) == (Bytes{0xF0, 0x43, 0x21, 0x7F, 0x01, 0x0E, 0x0F, 0x00, 0xF7}));
    CHECK(edit_buffer_bank(PatchKind::DrumKit) == 0x2F && edit_buffer_bank(PatchKind::Master) == 0x7F);
    // Bulk Dump con un byte oltre 127: rifiutato anche con il checksum giusto; e non si costruisce
    {
        Bytes ok = make_bulk_dump(0, {0x40, 0x00, 0x00}, Bytes{1, 2, 3});
        CHECK(parse_bulk_dump(ok).has_value());
        Bytes bad = ok;
        bad[10] = 0x81;
        bad[bad.size() - 2] = checksum(ByteView(bad).subspan(5, bad.size() - 7));
        CHECK(!parse_bulk_dump(bad));
        bool threw = false;
        try { make_bulk_dump(0, {0x40, 0x00, 0x00}, Bytes{0x80}); } catch (const FormatError&) { threw = true; }
        CHECK(threw);
    }
    auto l = locate({0x41, 0x02, 0x05});  // Element 3, Oscillator, byte 5
    CHECK(l && l->first == PatchKind::NormalVoice && l->second == 312 + 2 * 161 + 5);
    CHECK(!locate({0x05, 0x00, 0x00}));
    CHECK(english(msg("midi.timeout", "3000 ms")) == "The instrument did not reply in time (3000 ms)");
    Message m = msg("detect.damaged");
    m.cause = std::make_shared<const Message>(msg("ysfc.bad_chunk", "DVCE"));
    CHECK(english(m) == "Damaged or invalid file: Invalid chunk: DVCE");
}

void test_connection() {
    Rig r;
    CHECK(r.svc.state() == State::Offline);
    CHECK(r.svc.unavailable_reason().key == "midi.offline");
    CHECK(r.connect());
    CHECK(r.svc.online() && r.svc.can_write_memory());
    CHECK(r.log.states.size() >= 2 && r.log.states.back() == State::Online);

    // Porta inesistente
    Rig bad;
    bad.set.in = "UM-ONE";
    CHECK(!bad.svc.configure(bad.set, 0).empty());
    CHECK(bad.svc.state() == State::Offline);

    // Strumento spento: resta in verifica, poi si collega quando si accende.
    Rig off;
    off.sim.powered = false;
    off.svc.configure(off.set, 0);
    off.run(3000);
    CHECK(off.svc.state() == State::Checking && off.svc.note().key == "midi.no_reply");
    CHECK(!off.svc.online());
    off.sim.powered = true;
    off.run(3000);
    CHECK(off.svc.state() == State::Online);
}

void test_heartbeat_and_loss() {
    Rig r;
    CHECK(r.connect());
    r.sim.drop_identity = 1;  // una risposta persa: comunicazione instabile
    r.run(7000);
    CHECK(r.svc.state() == State::Unstable || r.svc.state() == State::Online);
    bool saw_unstable = false;
    for (auto s : r.log.states) saw_unstable = saw_unstable || s == State::Unstable;
    CHECK(saw_unstable);
    r.run(7000);
    CHECK(r.svc.state() == State::Online);  // le risposte successive lo riportano online

    r.sim.powered = false;  // strumento spento: dopo tre risposte mancate è perso
    r.run(20000);
    CHECK(r.svc.state() == State::Checking);
    CHECK(r.svc.unavailable_reason().key == "midi.offline");
    r.sim.powered = true;
    r.run(3000);
    CHECK(r.svc.state() == State::Online);
}

void test_requests() {
    Rig r;
    CHECK(r.connect());
    r.sim.edit_buffer(PatchKind::NormalVoice) = sample_voice("Ap:Natural");
    std::optional<Patch> got;
    Message err = msg("x");
    CHECK(r.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto p, auto& e) { got = p; err = e; }, r.now).empty());
    CHECK(r.svc.busy());
    CHECK(r.svc.request_edit_buffer(PatchKind::Master, nullptr, r.now).key == "midi.busy");
    r.run(200);
    CHECK(err.empty() && got && got->name() == "Ap:Natural");
    CHECK(got && got->data() == r.sim.edit_buffer(PatchKind::NormalVoice).data());

    // Altri tipi: drum kit, performance, multi, master. Come sullo strumento (prove del 4/12/2026)
    // l'edit buffer risponde solo nel suo modo: in VOICE la performance non arriva, dopo il Mode Change sì.
    {
        Message none;
        std::optional<Patch> p;
        r.svc.request_edit_buffer(PatchKind::Performance, [&](auto q, auto& e) { p = q; none = e; }, r.now);
        r.run(8000);
        CHECK(!p && none.key == "midi.timeout");
    }
    // In VOICE risponde solo il tipo scelto: con una voce normale il drum kit no; scelto un kit, sì (prove B1 e C2)
    {
        Message none;
        std::optional<Patch> p;
        r.svc.request_edit_buffer(PatchKind::DrumKit, [&](auto q, auto& e) { p = q; none = e; }, r.now);
        r.run(8000);
        CHECK(!p && none.key == "midi.timeout");
        for (auto b : {Bytes{0xB0, 0x00, 63}, Bytes{0xB0, 0x20, 32}, Bytes{0xC0, 0}}) r.svc.send_short(b);
        r.run(100);
        r.svc.request_edit_buffer(PatchKind::DrumKit, [&](auto q, auto&) { p = q; }, r.now);
        r.run(3000);
        CHECK(p && p->kind() == PatchKind::DrumKit);
    }
    for (auto [k, mode] : {std::pair{PatchKind::Performance, 1}, {PatchKind::Multi, 3}, {PatchKind::Master, 4}}) {
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{std::uint8_t(mode)});
        r.run(100);
        std::optional<Patch> p;
        r.svc.request_edit_buffer(k, [&](auto q, auto&) { p = q; }, r.now);
        r.run(2000);
        CHECK(p && p->kind() == k && p->name() == "Simulator");
    }
    // Modifiche trattenute durante un trasferimento del Librarian: per indirizzo resta l'ultima, partono al rilascio
    {
        r.svc.hold_parameter_changes(true);
        CHECK(r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{1}).empty());
        CHECK(r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{3}).empty());
        CHECK(r.svc.held_parameter_changes() == 1);
        r.svc.hold_parameter_changes(false);
        CHECK(r.svc.held_parameter_changes() == 0 && !r.svc.holding_parameter_changes());
        r.run(100);
        std::optional<Patch> p;
        r.svc.request_edit_buffer(PatchKind::Multi, [&](auto q, auto&) { p = q; }, r.now);
        r.run(2000);
        CHECK(p && p->kind() == PatchKind::Multi);  // il modo Multi (3), l'ultimo valore, è arrivato
    }
    r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{0});
    for (auto b : {Bytes{0xB0, 0x00, 63}, Bytes{0xB0, 0x20, 0}, Bytes{0xC0, 0}}) r.svc.send_short(b);  // di nuovo una voce normale
    r.run(100);
    // L'edit buffer del simulatore ha valori plausibili (nessuno fuori intervallo), e il Program Change
    // in modo VOICE lo sostituisce con la voce della memoria, come sullo strumento
    {
        Rig r2;
        CHECK(r2.connect());
        std::optional<Patch> p;
        r2.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto q, auto&) { p = q; }, r2.now);
        r2.run(500);
        CHECK(p && s90es::params::count_out_of_range(*p) == 0);
        auto user = s90es::params::default_patch(PatchKind::NormalVoice, "User One");
        r2.sim.set_memory(0x08, 3, user);
        const Bytes b0{0xB0, 0x00, 63}, b1{0xB0, 0x20, 8}, pc{0xC0, 3};
        r2.svc.send_short(b0);
        r2.svc.send_short(b1);
        r2.svc.send_short(pc);
        p.reset();
        r2.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto q, auto&) { p = q; }, r2.now);
        r2.run(500);
        CHECK(p && p->name() == "User One");
    }

    // Che cosa è scelto sullo strumento: risponde solo l'edit buffer del modo corrente
    {
        std::optional<Patch> cur;
        Message e;
        CHECK(r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now).empty());
        r.run(3000);
        CHECK(cur && cur->kind() == PatchKind::NormalVoice);
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{1});
        r.run(100);
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now);
        r.run(6000);
        CHECK(cur && cur->kind() == PatchKind::Performance && r.svc.state() == State::Online);
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{4});
        r.run(100);
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now);
        r.run(8000);
        CHECK(cur && cur->kind() == PatchKind::Master && r.svc.state() == State::Online);
        // In MASTER la voce attesa non risponde: si passa al master
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now, PatchKind::NormalVoice);
        r.run(8000);
        CHECK(cur && cur->kind() == PatchKind::Master);
        // MULTI: risponde anche l'edit buffer della voce; con il modo indicato si legge il multi
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{3});
        r.run(100);
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now);
        r.run(8000);
        CHECK(cur && cur->kind() == PatchKind::Multi);   // il multi si prova prima della voce
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now, PatchKind::Multi);
        r.run(8000);
        CHECK(cur && cur->kind() == PatchKind::Multi && r.svc.state() == State::Online);
        // Tipo atteso sbagliato (performance in MULTI): non risponde, si prosegue e si trova il multi
        cur.reset();
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now, PatchKind::Performance);
        r.run(8000);
        CHECK(cur && cur->kind() == PatchKind::Multi);
        // Conferma del MASTER (16/12/2026): fuori da MASTER il master tace, senza errori né ripetizioni
        {
            bool done = false;
            cur.reset();
            CHECK(r.svc.probe_edit_buffer(PatchKind::Master, [&](auto p, auto&) { cur = p; done = true; }, r.now).empty());
            r.run(1000);
            CHECK(done && !cur && r.svc.state() == State::Online && !r.svc.busy());
        }
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{4});
        r.run(100);
        {
            cur.reset();
            r.svc.probe_edit_buffer(PatchKind::Master, [&](auto p, auto&) { cur = p; }, r.now);
            r.run(2000);
            CHECK(cur && cur->kind() == PatchKind::Master);
        }
        // Una richiesta durante la prova in secondo piano aspetta che finisca, invece di "occupato"
        {
            std::optional<Patch> probe, asked;
            Message askErr;
            r.svc.probe_edit_buffer(PatchKind::Performance, [&](auto p, auto&) { probe = p; }, r.now);
            CHECK(r.svc.request_edit_buffer(PatchKind::Master, [&](auto p, auto& m) { asked = p; askErr = m; }, r.now).empty());
            CHECK(r.svc.request_edit_buffer(PatchKind::Master, [](auto, auto&) {}, r.now).key == "midi.busy");  // una sola in attesa
            r.run(3000);
            CHECK(!probe && asked && asked->kind() == PatchKind::Master && askErr.empty() && !r.svc.busy());
        }
        // Interfaccia bloccata (log 4/12/2026): la richiesta parte con l'ora dell'ultimo ciclo, poi il
        // ciclo resta fermo 2,4 s. La risposta letta dopo il blocco vale ancora: niente tipo successivo.
        cur.reset();
        r.run(10);
        r.svc.read_current([&](auto p, auto& m) { cur = p; e = m; }, r.now - 5);
        r.now += 2400;
        r.sim.slow_polls = 1;  // la risposta arriva dopo la prima lettura successiva al blocco
        r.run(400);
        CHECK(cur && cur->kind() == PatchKind::Master);
        r.svc.parameter_change({0x0A, 0x00, 0x01}, Bytes{0});
        r.run(100);
    }

    // Impostazioni dello strumento (area System): il blocco 00 00 00 arriva al Listener anche mentre
    // si legge una patch, e la lettura della patch non ne risente
    {
        r.log.sysex.clear();
        std::optional<Patch> got;
        CHECK(r.svc.request_patch(PatchKind::NormalVoice, 0x08, 3, [&](auto p, auto&) { got = p; }, r.now).empty());
        const Bytes req{0xF0, 0x43, 0x20, 0x7F, 0x01, 0x00, 0x00, 0x00, 0xF7};
        CHECK(r.svc.send_short(ByteView(req.data(), req.size())).empty());
        r.run(2000);
        bool block = false;
        for (const auto& m : r.log.sysex)
            if (auto d = parse_bulk_dump(ByteView(m.data(), m.size())); d && d->addr.hi == 0 && d->addr.mid == 0 && d->data.size() == 60) block = true;
        CHECK(block);
        CHECK(got.has_value());
        // Parameter Change del sistema: il blocco riletto ha il valore nuovo
        const Bytes v{90};
        CHECK(r.svc.parameter_change({0x00, 0x00, 0x13}, ByteView(v.data(), v.size())).empty());
        r.run(50);
        CHECK(r.sim.system_block(0x00).size() == 60 && r.sim.system_block(0x00)[0x13] == 90);
    }

    // Checksum errato sempre: dopo i tentativi, errore
    r.sim.corrupt_checksum = true;
    Message e2;
    r.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto, auto& e) { e2 = e; }, r.now);
    r.run(2000);
    CHECK(e2.key == "midi.bad_checksum");
    r.sim.corrupt_checksum = false;
    // Checksum errato una volta: si richiede di nuovo e la lettura riesce (review del 29/12/2026)
    {
        r.sim.corrupt_dump = true;
        Message e;
        std::optional<Patch> got;
        e.key = "x";
        r.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto p, auto& m) { got = p; e = m; }, r.now);
        r.run(2000);
        CHECK(e.empty() && got.has_value());
    }

    // Device Number diverso: nessuna risposta, nuovo tentativo, poi timeout
    r.sim.device = 3;
    Message e3;
    r.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto, auto& e) { e3 = e; }, r.now);
    r.run(7000);
    CHECK(e3.key == "midi.timeout");
    r.sim.device = 16;  // "all": risponde a qualsiasi numero
    Message e4 = msg("x");
    r.run(6000);
    r.svc.request_edit_buffer(PatchKind::NormalVoice, [&](auto, auto& e) { e4 = e; }, r.now);
    r.run(500);
    CHECK(e4.empty());
}

void test_send_and_store() {
    Rig r;
    CHECK(r.connect());
    auto v = sample_voice("MyPad");
    r.svc.set_playback(true);
    CHECK(r.svc.request_edit_buffer(PatchKind::NormalVoice, nullptr, r.now).key == "midi.playback");
    CHECK(r.svc.read_current(nullptr, r.now).key == "midi.playback");
    CHECK(r.svc.send_edit_buffer(v, nullptr, r.now).empty());  // ammesso: prova su una parte col brano che suona
    CHECK(r.svc.store(v, 0x08, 5, false, nullptr, r.now).key == "midi.playback");
    r.svc.set_playback(false);
    r.run(500);  // finisce l'invio fatto durante la riproduzione
    Message done = msg("x");
    CHECK(r.svc.send_edit_buffer(v, [&](auto& e) { done = e; }, r.now).empty());
    r.run(500);
    CHECK(done.empty());
    CHECK(r.sim.edit_buffer(PatchKind::NormalVoice).data() == v.data());
    CHECK(r.sim.writes() == 0);  // l'edit buffer non è la memoria

    Message stored = msg("x");
    CHECK(r.svc.store(v, 0x08, 5, false, [&](auto& e) { stored = e; }, r.now).empty());
    r.run(1000);
    CHECK(stored.empty());
    CHECK(r.sim.memory(0x08, 5) && r.sim.memory(0x08, 5)->data() == v.data());
    CHECK(r.sim.writes() == 1);

    // Cornice di scrittura (Bulk 10 00 00 … 11 00 00): la chiusura aspetta la scrittura permanente
    Message framed = msg("x"), closed = msg("x");
    r.svc.begin_write();
    CHECK(r.svc.store(v, 0x08, 6, false, [&](auto& e) {
        framed = e;
        r.svc.end_write([&](auto& c) { closed = c; }, r.now);
    }, r.now).empty());
    r.run(1000);
    CHECK(framed.empty());
    CHECK(closed.key == "x");  // attende ancora (2350 ms)
    r.run(2000);
    CHECK(closed.empty());
    CHECK(r.sim.memory(0x08, 6) && r.sim.memory(0x08, 6)->data() == v.data());
    // Cornice mai aperta: la chiusura risponde subito, senza inviare nulla
    Message empty = msg("x");
    r.svc.begin_write();
    r.svc.end_write([&](auto& c) { empty = c; }, r.now);
    CHECK(empty.empty());

    // Si scrive la patch com'è (review del 27/12/2026). Lo strumento porta gli effetti nei limiti: la
    // verifica lo accetta e la rilettura dice com'è davvero; se non li tocca, niente è stato cambiato da noi.
    {
        auto fx = s90es::params::default_patch(PatchKind::NormalVoice, "FxCheck");
        s90es::params::set(fx, *s90es::params::find("400300"), 0, 1600);  // Insertion A: Wah+Distortion+Delay
        s90es::params::set(fx, *s90es::params::find("40031C"), 0, 15);    // Release fuori dai limiti (52-67)
        Patch expected = fx;
        CHECK(s90es::params::conform_effects(expected) > 0);  // ha effetti da portare nei limiti
        r.sim.conform_on_store = true;
        Message e1 = msg("x");
        std::optional<Patch> back;
        CHECK(r.svc.store(fx, 0x08, 7, false, [&](auto& e) { e1 = e; back = r.svc.last_readback(); }, r.now).empty());
        r.run(1000);
        CHECK(e1.empty() && back && back->data() == expected.data());
        r.sim.conform_on_store = false;
        Message e2 = msg("x");
        CHECK(r.svc.store(fx, 0x08, 8, false, [&](auto& e) { e2 = e; back = r.svc.last_readback(); }, r.now).empty());
        r.run(1000);
        CHECK(e2.empty() && r.sim.memory(0x08, 8)->data() == fx.data() && back->data() == fx.data());
    }
    // Una risposta in ritardo di un'altra posizione non si prende per quella chiesta
    {
        r.sim.set_memory(0x08, 20, sample_voice("Asked"));
        r.sim.set_memory(0x08, 21, sample_voice("Other"));
        r.sim.late_dump = true;
        std::optional<Patch> got;
        CHECK(r.svc.request_patch(PatchKind::NormalVoice, 0x08, 20, [&](auto p, auto&) { got = p; }, r.now).empty());
        r.run(2000);
        CHECK(got && got->name() == "Asked");
    }
    // Dump della posizione chiesta ma con un altro Device Number: non è la risposta (review del 30/12/2026)
    {
        r.sim.set_memory(0x08, 22, sample_voice("Mine"));
        r.sim.other_device_dump = true;
        bool done = false;
        std::optional<Patch> got;
        CHECK(r.svc.request_patch(PatchKind::NormalVoice, 0x08, 22, [&](auto p, auto&) { done = true; got = p; }, r.now).empty());
        r.run(200);
        CHECK(!done);  // il dump dell'altro strumento non chiude la richiesta
        r.run(8000);   // la richiesta ripetuta ha la risposta giusta
        CHECK(got && got->name() == "Mine");
        r.svc.configure(r.set, r.now);
        r.run(50);
    }
    // Memoria permanente: banco di un altro tipo o posizione che non c'è, niente scrittura
    {
        CHECK(r.svc.store(v, 0x40, 0, false, nullptr, r.now).key == "midi.bad_target");   // una voce nel banco delle performance
        CHECK(r.svc.store(v, 0x08, 200, false, nullptr, r.now).key == "midi.bad_target");  // USER1 ha 128 posizioni
    }
    // Byte oltre 127: non partono
    {
        auto broken = sample_voice("Broken");
        broken.data()[40] = 0x80;
        CHECK(r.svc.store(broken, 0x08, 9, false, nullptr, r.now).key == "sysex.not_7bit");
        CHECK(r.svc.send_edit_buffer(broken, nullptr, r.now).key == "sysex.not_7bit");
        CHECK(r.svc.parameter_change({0x41, 0x00, 0x00}, Bytes{0x80}).key == "sysex.not_7bit");
    }
    // Cornice che non si chiude (porte sparite dopo la scrittura): la chiusura dà errore, niente falso successo
    {
        Message w = msg("x"), c = msg("x");
        r.svc.begin_write();
        CHECK(r.svc.store(v, 0x08, 10, false, [&](auto& e) {
            w = e;
            r.sim.unplugged = true;
            r.svc.end_write([&](auto& ce) { c = ce; }, r.now);
        }, r.now).empty());
        r.run(4000);
        CHECK(w.empty() && !c.empty() && c.key != "x");
        r.sim.unplugged = false;
        r.svc.configure(r.set, r.now);
        r.run(200);
    }

    // Parameter Change: Element 1, Oscillator, Element Switch (41 00 00)
    CHECK(r.svc.parameter_change({0x41, 0x00, 0x00}, Bytes{0x00}).empty());
    CHECK(r.sim.edit_buffer(PatchKind::NormalVoice).data()[312] == 0x00);

    // Messaggi brevi verso e dallo strumento
    CHECK(r.svc.send_short(Bytes{0x90, 60, 100}).empty());
    CHECK(!r.sim.short_messages().empty() && r.sim.short_messages().back()[1] == 60);
}

void test_modes() {
    Rig r;
    CHECK(r.connect());
    auto v = sample_voice("Safe");

    // Lavora offline: niente invii, anche se collegato (OFF-02)
    r.svc.set_working_offline(true);
    CHECK(!r.svc.online());
    CHECK(r.svc.send_short(Bytes{0x90, 60, 100}).key == "midi.working_offline");
    CHECK(r.svc.store(v, 0x08, 1, true, nullptr, r.now).key == "midi.working_offline");
    r.svc.set_working_offline(false);
    CHECK(r.svc.online());

    // Comunicazione instabile: Store solo forzandolo (OFF-08)
    r.sim.drop_identity = 1;
    r.run(6500);
    CHECK(r.svc.state() == State::Unstable);
    CHECK(r.svc.online() && !r.svc.can_write_memory());
    CHECK(r.svc.unavailable_reason(true).key == "midi.unstable_no_write");
    CHECK(r.svc.store(v, 0x08, 1, false, nullptr, r.now).key == "midi.unstable_no_write");
    CHECK(r.sim.writes() == 0);
    CHECK(r.svc.send_short(Bytes{0x90, 64, 90}).empty());  // l'ascolto resta
    Message forced = msg("x");
    CHECK(r.svc.store(v, 0x08, 1, true, [&](auto& e) { forced = e; }, r.now).empty());
    r.run(1000);
    CHECK(forced.empty() && r.sim.writes() == 1);
    CHECK(r.svc.state() == State::Online);  // la rilettura riuscita lo riporta online
}

void test_unplug() {
    Rig r;
    CHECK(r.connect());
    Message e = msg("x");
    r.svc.send_edit_buffer(sample_voice("Cut"), [&](auto& m) { e = m; }, r.now);
    r.sim.unplugged = true;
    r.run(200);
    CHECK(e.key == "midi.port_unavailable");
    CHECK(r.svc.state() == State::Offline);
}

}  // namespace

int main() {
    test_messages();
    test_connection();
    test_heartbeat_and_loss();
    test_requests();
    test_send_and_store();
    test_modes();
    test_unplug();
    std::cout << (failures ? "ERRORI: " : "Tutte le verifiche superate: ") << (checks - failures) << "/" << checks
              << "\n";
    return failures ? 1 : 0;
}
