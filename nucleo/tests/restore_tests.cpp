// Test del ripristino dopo un brano (MPL-21): che cosa si annota e che cosa si rimanda.
#include "s90es/restore.hpp"
#include "s90es/params.hpp"

#include <algorithm>
#include <iostream>

using namespace s90es;
using namespace s90es::smf;
namespace pr = s90es::params;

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

void note(Footprint& f, std::initializer_list<std::uint8_t> b) {
    const Bytes m(b);
    f.note(ByteView(m.data(), m.size()));
}

bool has(const RestorePlan& p, const char* id, int part) {
    const auto a = pr::address(*pr::find(id), part);
    return std::any_of(p.params.begin(), p.params.end(), [&](const auto& x) { return x.first == a; });
}

Bytes value(const RestorePlan& p, const char* id, int part) {
    const auto a = pr::address(*pr::find(id), part);
    for (const auto& x : p.params)
        if (x.first == a) return x.second;
    return {};
}

Patch multi() {
    auto m = pr::default_patch(PatchKind::Multi, "Prova");
    const auto* ch = pr::find("37xx03");
    for (int part = 0; part < 16; ++part) pr::set(m, *ch, part, part);
    pr::set(m, *ch, 2, 0);  // parte 3 anche sul canale 1
    pr::set(m, *pr::find("37xx0D"), 0, 90);
    pr::set(m, *pr::find("37xx12"), 1, 33);
    return m;
}

}  // namespace

int main() {
    const auto m = multi();

    {  // Niente inviato: niente da fare
        Footprint f;
        CHECK(f.empty());
        const auto p = restore_plan(f, &m);
        CHECK(p.channel.empty() && p.params.empty() && !p.full && !p.missing);
    }
    {  // Volume sul canale 1: le due parti del canale, Reset All Controllers sul canale
        Footprint f;
        note(f, {0xB0, 7, 20});
        note(f, {0x90, 60, 100});
        note(f, {0x80, 60, 0});
        const auto p = restore_plan(f, &m);
        CHECK(p.channel.size() == 1 && p.channel[0] == Bytes({0xB0, 121, 0}));
        CHECK(has(p, "37xx0D", 0) && has(p, "37xx0D", 2) && !has(p, "37xx0D", 1));
        CHECK(value(p, "37xx0D", 0) == Bytes({90}));
        CHECK(p.parts == 2 && !p.full);
        CHECK(p.params.size() == 2);
    }
    {  // Mandata al riverbero e cambio di voce sul canale 2
        Footprint f;
        note(f, {0xB1, 91, 127});
        note(f, {0xB1, 0, 63});
        note(f, {0xB1, 32, 0});
        note(f, {0xC1, 5});
        const auto p = restore_plan(f, &m);
        CHECK(has(p, "37xx12", 1) && value(p, "37xx12", 1) == Bytes({33}));
        CHECK(has(p, "37xx00", 1) && has(p, "37xx01", 1) && has(p, "37xx02", 1));
        CHECK(!has(p, "37xx13", 1));
    }
    {  // Solo controller che Reset All Controllers rimette: nessun Parameter Change
        Footprint f;
        note(f, {0xB3, 11, 40});
        note(f, {0xB3, 1, 90});
        note(f, {0xE3, 0, 80});
        note(f, {0xB3, 64, 127});
        const auto p = restore_plan(f, &m);
        CHECK(p.channel.size() == 1 && p.channel[0][0] == 0xB3);
        CHECK(p.params.empty() && !p.missing);
    }
    {  // RPN: Pitch Bend Sensitivity sì, NRPN no
        Footprint f;
        note(f, {0xB4, 101, 0});
        note(f, {0xB4, 100, 0});
        note(f, {0xB4, 6, 12});
        note(f, {0xB5, 99, 1});
        note(f, {0xB5, 98, 8});
        note(f, {0xB5, 6, 70});
        const auto p = restore_plan(f, &m);
        CHECK(has(p, "37xx09", 4) && has(p, "37xx0A", 4));
        CHECK(!f.channel(5).touched());
        CHECK(p.channel.size() == 1);
    }
    {  // SysEx dal brano: il multi intero; la parte zittita torna muta
        Footprint f;
        note(f, {0xF0, 0x43, 0x10, 0x4C, 0x02, 0x01, 0x00, 0x01, 0xF7});
        note(f, {0xB0, 7, 20});
        const auto p = restore_plan(f, &m, {1});
        CHECK(p.full);
        CHECK(!has(p, "37xx0D", 0));  // c'è già nel multi intero
        CHECK(has(p, "37xx0D", 1) && value(p, "37xx0D", 1) == Bytes({0}));
    }
    {  // Parte zittita nell'app, il brano cambia il volume: resta a 0
        Footprint f;
        note(f, {0xB0, 7, 100});
        const auto p = restore_plan(f, &m, {0});
        CHECK(value(p, "37xx0D", 0) == Bytes({0}));
        CHECK(value(p, "37xx0D", 2) == Bytes({100}));
    }
    {  // Multi non noto: Reset All Controllers sì, i parametri delle parti mancano
        Footprint f;
        note(f, {0xB0, 10, 0});
        const auto p = restore_plan(f, nullptr);
        CHECK(p.channel.size() == 1 && p.params.empty() && p.missing);
        Footprint g;
        note(g, {0xB0, 11, 0});
        CHECK(!restore_plan(g, nullptr).missing);
    }
    {  // Messaggi di modo e di sistema non contano
        Footprint f;
        note(f, {0xB0, 123, 0});
        note(f, {0xF8});
        CHECK(f.empty());
    }

    std::cout << checks - failures << "/" << checks << " controlli superati\n";
    return failures == 0 ? 0 : 1;
}
