// Test della Total Library (specifica 02): file .all, modifiche con annulla, dipendenze, trasferimenti.
#include "s90es/catalog.hpp"
#include "s90es/library.hpp"
#include "s90es/simulator.hpp"

#include <iostream>

using namespace s90es;
using namespace s90es::library;
namespace fs = std::filesystem;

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

Patch voice(const std::string& name, int seed) {
    Patch p(PatchKind::NormalVoice, Bytes(data_size(PatchKind::NormalVoice)));
    for (std::size_t i = 0; i < p.data().size(); ++i) p.data()[i] = std::uint8_t((i * 13 + seed) & 0x7F);
    p.set_name(name);
    return p;
}

// Performance con la parte 1 sulla voce USER1:<prog> e la parte 2 spenta che punta a USER1:<off>.
Patch performance(int prog, int off) {
    Patch p(PatchKind::Performance, Bytes(data_size(PatchKind::Performance)));
    p.set_name("Perf");
    auto& d = p.data();
    d[365 + 0] = 63; d[365 + 1] = 8; d[365 + 2] = std::uint8_t(prog); d[365 + 0x1F] = 1;
    d[365 + 58 + 0] = 63; d[365 + 58 + 1] = 8; d[365 + 58 + 2] = std::uint8_t(off); d[365 + 58 + 0x1F] = 0;
    return p;
}

int prog_of_part1(const TotalLibrary& lib) { return lib.slot({0x40, 0}).patch->data()[365 + 2]; }

}  // namespace

int main(int argc, char** argv) {
    const fs::path work = fs::temp_directory_path() / "s90es_library_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    fs::create_directories(work);

    // Banchi e nomi delle posizioni
    CHECK(banks().size() == 9);
    CHECK(slot_label({0x08, 4}) == "USER1:005 (A05)");
    CHECK(slot_label({0x28, 31}) == "DR USER:032");
    CHECK(bank_info(0x7F)->memory == 0x70);

    // Libreria nuova: salvata e riaperta identica
    TotalLibrary lib;
    CHECK(!lib.slot({0x08, 0}).patch);
    lib.set_patch({0x08, 0}, voice("Piano", 1));
    lib.set_comment({0x08, 0}, "per il live");
    CHECK(lib.modified());
    lib.save(work / "nuova.all");
    CHECK(!lib.modified());
    auto again = TotalLibrary::open(work / "nuova.all");
    CHECK(again.name({0x08, 0}) == "Piano");
    CHECK(again.slot({0x08, 0}).comment == "per il live");
    CHECK(again.slot({0x08, 0}).patch->data() == voice("Piano", 1).data());

    // Salvataggio atomico: un secondo salvataggio lascia la versione precedente in .bak, nessun .tmp
    {
        auto copy = again;
        copy.set_patch({0x08, 1}, voice("Organ", 2));
        copy.save(work / "nuova.all");
        CHECK(fs::exists(work / "nuova.all.bak"));
        CHECK(!fs::exists(work / "nuova.all.tmp"));
        auto previous = TotalLibrary::open(work / "nuova.all.bak");
        CHECK(previous.name({0x08, 0}) == "Piano" && !previous.slot({0x08, 1}).patch);
        CHECK(TotalLibrary::open(work / "nuova.all").name({0x08, 1}) == "Organ");
        // Destinazione non scrivibile (una cartella con quel nome): errore, e il file esistente resta intatto
        fs::create_directories(work / "cartella.all");
        bool threw = false;
        try { copy.save(work / "cartella.all"); } catch (const FormatError&) { threw = true; }
        CHECK(threw);
        CHECK(fs::is_directory(work / "cartella.all"));
    }

    // File .all reale: riscritto identico senza modifiche
    if (argc > 1) {
        const fs::path all = fs::path(argv[1]) / "FOLKIII 30U1.all";
        if (fs::exists(all)) {
            auto folk = TotalLibrary::open(all);
            folk.save(work / "folk.all");
            CHECK(catalog::read_path(all) == catalog::read_path(work / "folk.all"));
            CHECK(!folk.name({0x08, 0}).empty());
            CHECK(folk.slot({0x28, 0}).patch.has_value());
            // Modifica, annulla: torna identico al file
            auto old = folk.name({0x08, 0});
            folk.rename({0x08, 0}, "USER1");
            CHECK(folk.name({0x08, 0}) == "USER1");
            folk.undo();
            CHECK(folk.name({0x08, 0}) == old);
            folk.save(work / "folk2.all");
            CHECK(catalog::read_path(all) == catalog::read_path(work / "folk2.all"));
            folk.redo();
            CHECK(folk.name({0x08, 0}) == "USER1");
        } else {
            std::cerr << "  (file FOLKIII 30U1.all assente: verifica saltata)\n";
        }
    }

    // Annulla e ripeti
    TotalLibrary u;
    for (int i = 0; i < 12; ++i) u.set_patch({0x08, i}, voice("V" + std::to_string(i), i));
    CHECK(u.name({0x08, 11}) == "V11");
    u.clear({0x08, 11});
    CHECK(u.name({0x08, 11}).empty());
    u.undo();
    CHECK(u.name({0x08, 11}) == "V11");
    u.redo();
    CHECK(u.name({0x08, 11}).empty());
    CHECK(u.can_undo() && !u.can_redo());

    // Dipendenze: la performance usa USER1:006 (parte 1 accesa), la parte 2 spenta non conta
    u.set({0x40, 0}, {performance(5, 7), {}});
    CHECK(u.children({0x40, 0}).size() == 1 && u.children({0x40, 0})[0] == (SlotRef{0x08, 5}));
    {
        // Controllo (ARC-64): la voce usata c'è; svuotata, la parte la cerca invano
        CHECK(u.check().empty());
        auto e = u;
        e.clear({0x08, 5});
        auto is = e.check();
        CHECK(is.size() == 1 && is[0].kind == TotalLibrary::Issue::Kind::MissingVoice && is[0].where == (SlotRef{0x40, 0}) &&
              is[0].target == (SlotRef{0x08, 5}));
        CHECK(e.used(0x08) == u.used(0x08) - 1);
    }
    CHECK(u.parents({0x08, 5}).size() == 1);
    CHECK(u.parents({0x08, 7}).empty());

    // Scambio: il riferimento segue la voce (LIB-31), e l'annulla lo riporta
    u.swap({0x08, 5}, {0x08, 9});
    CHECK(u.name({0x08, 9}) == "V5");
    CHECK(prog_of_part1(u) == 9);
    u.undo();
    CHECK(prog_of_part1(u) == 5 && u.name({0x08, 5}) == "V5");

    // Spostamento: V5 in prima posizione, le altre scorrono
    u.move(0x08, {5}, 0);
    CHECK(u.name({0x08, 0}) == "V5");
    CHECK(u.name({0x08, 1}) == "V0");
    CHECK(u.name({0x08, 6}) == "V4" || u.name({0x08, 5}) == "V4");
    CHECK(prog_of_part1(u) == 0);
    u.undo();
    CHECK(u.name({0x08, 5}) == "V5" && prog_of_part1(u) == 5);

    // Spostamento di più voci verso il fondo
    u.move(0x08, {0, 1}, 3);
    CHECK(u.name({0x08, 3}) == "V0" && u.name({0x08, 4}) == "V1" && u.name({0x08, 0}) == "V2");
    u.undo();

    // Incolla
    u.paste({u.slot({0x08, 0}), u.slot({0x08, 1})}, {0x09, 126});
    CHECK(u.name({0x09, 126}) == "V0" && u.name({0x09, 127}) == "V1");
    u.paste({u.slot({0x08, 0}), u.slot({0x08, 1})}, {0x09, 127});  // la seconda non entra
    CHECK(u.name({0x09, 127}) == "V0");
    bool threw = false;
    try {
        u.set_patch({0x40, 1}, voice("x", 1));
    } catch (const FormatError&) {
        threw = true;
    }
    CHECK(threw);

    // Ordinare le posizioni scelte (LIB-14): il riferimento della performance segue la voce
    {
        TotalLibrary a;
        a.set_patch({0x08, 0}, voice("Cc", 1));
        a.set_patch({0x08, 1}, voice("Aa", 2));
        a.set_patch({0x08, 2}, voice("Bb", 3));
        a.set({0x40, 0}, {performance(0, 7), {}});
        a.arrange(0x08, {0, 1, 2}, {1, 2, 0});
        CHECK(a.name({0x08, 0}) == "Aa" && a.name({0x08, 1}) == "Bb" && a.name({0x08, 2}) == "Cc");
        CHECK(a.slot({0x40, 0}).patch->data()[365 + 2] == 2);
        a.undo();
        CHECK(a.name({0x08, 0}) == "Cc" && a.slot({0x40, 0}).patch->data()[365 + 2] == 0);
        a.arrange(0x08, {0, 1}, {0, 0});  // non è una permutazione: nessun cambiamento
        CHECK(a.name({0x08, 0}) == "Cc");

        // Duplicati (LIB-24): stessi dati; il nome conta solo se richiesto
        a.set_patch({0x09, 4}, voice("Cc", 1));
        a.set_patch({0x09, 5}, voice("Other", 1));
        std::vector<SlotRef> all;
        for (int i = 0; i < 128; ++i) { all.push_back({0x08, i}); all.push_back({0x09, i}); }
        auto d1 = a.duplicates(all, false);
        CHECK(d1.size() == 1 && d1[0].size() == 2 && d1[0][1] == (SlotRef{0x09, 4}));
        auto d2 = a.duplicates(all, true);
        CHECK(d2.size() == 1 && d2[0].size() == 3);
        // Le posizioni vuote dello strumento («Init …») non sono duplicati
        a.set_patch({0x09, 10}, voice("Init Voice", 5));
        a.set_patch({0x09, 11}, voice("Init Voice", 5));
        CHECK(a.duplicates(all, false).size() == 1);
        a.clear({0x09, 10});
        a.clear({0x09, 11});
        // Tengo USER2:005, tolgo USER1:001: la performance ora usa USER2:005
        a.remove_duplicates({{{0x08, 0}, {0x09, 4}}});
        CHECK(!a.slot({0x08, 0}).patch);
        auto pd = a.slot({0x40, 0}).patch->data();
        CHECK(pd[365] == 63 && pd[365 + 1] == 9 && pd[365 + 2] == 4);
        a.undo();
        CHECK(a.name({0x08, 0}) == "Cc" && a.slot({0x40, 0}).patch->data()[365 + 2] == 0);

        // Copia con le figlie (LIB-21) verso una libreria che non ha la voce
        auto c = a.clip({0x40, 0});
        CHECK(c.children.size() == 1);
        TotalLibrary b;
        b.set_patch({0x08, 0}, voice("Busy", 9));
        auto r = b.paste_family({c}, {0x40, 3}, true);
        CHECK(r.pasted == 1 && r.children_added == 1);
        // USER1:001 era occupata: la voce va nella prima libera (USER1:002) e la parte la segue
        CHECK(b.name({0x08, 1}) == "Cc");
        CHECK(b.slot({0x40, 3}).patch->data()[365 + 2] == 1);
        b.undo();
        CHECK(!b.slot({0x40, 3}).patch && !b.slot({0x08, 1}).patch);
        // Senza figlie: solo la performance
        r = b.paste_family({c}, {0x40, 3}, false);
        CHECK(r.pasted == 1 && r.children_added == 0 && !b.slot({0x08, 1}).patch);
        // Stessa libreria: la voce c'è già nella stessa posizione
        r = a.paste_family({c}, {0x40, 1}, true);
        CHECK(r.children_same == 1 && r.children_added == 0);
    }

    // Importazione di voci da USER1:127 in poi: passa a USER2
    TotalLibrary imp;
    std::vector<Patch> vs;
    for (int i = 0; i < 5; ++i) vs.push_back(voice("I" + std::to_string(i), i));
    CHECK(imp.import_voices(vs, {0x08, 126}) == 5);
    CHECK(imp.name({0x08, 127}) == "I1" && imp.name({0x09, 0}) == "I2" && imp.name({0x09, 2}) == "I4");

    // Trasferimenti con il simulatore
    midi::Simulator sim;
    midi::Service svc(sim);
    midi::Settings set;
    set.in = set.out = midi::Simulator::kPortName;
    set.sysex_gap_ms = 1;
    midi::Clock now = 0;
    svc.configure(set, now);
    auto run = [&](Transfer& t) {
        for (int k = 0; k < 200000 && !t.step(now); ++k) {
            now += 2;
            svc.poll(now);
        }
    };
    for (int k = 0; k < 20; ++k) svc.poll(now += 5);
    CHECK(svc.state() == midi::State::Online);

    std::vector<Transfer::Item> writes;
    for (int i = 0; i < 4; ++i) writes.push_back({{0x08, i}, u.slot({0x08, i}).patch});
    writes.push_back({{0x40, 0}, u.slot({0x40, 0}).patch});
    Transfer tw(svc, writes);
    run(tw);
    CHECK(tw.done() == 5 && tw.errors() == 0);
    CHECK(sim.writes() == 5);
    CHECK(sim.memory(0x08, 2) && sim.memory(0x08, 2)->data() == u.slot({0x08, 2}).patch->data());

    std::vector<Transfer::Item> reads;
    for (int i = 0; i < 4; ++i) reads.push_back({{0x08, i}, std::nullopt});
    reads.push_back({{0x28, 0}, std::nullopt});
    reads.push_back({{0x7F, 3}, std::nullopt});
    Transfer tr(svc, reads);
    run(tr);
    CHECK(tr.done() == 6 && tr.errors() == 0);
    CHECK(tr.results()[1].read && tr.results()[1].read->data() == u.slot({0x08, 1}).patch->data());
    CHECK(tr.results()[4].read && tr.results()[4].read->kind() == PatchKind::DrumKit);
    CHECK(tr.results()[5].read && tr.results()[5].read->kind() == PatchKind::Master);

    // Servizio occupato da un'altra lettura quando parte il trasferimento: aspetta e non segna errori
    bool other = false;
    CHECK(svc.request_patch(PatchKind::NormalVoice, 0x08, 5, [&](std::optional<Patch>, const Message&) { other = true; }, now).empty());
    std::vector<Transfer::Item> later;
    for (int i = 0; i < 3; ++i) later.push_back({{0x08, i}, std::nullopt});
    Transfer tb(svc, later);
    run(tb);
    CHECK(other);
    CHECK(tb.done() == 3 && tb.errors() == 0);

    // Annullamento a metà
    std::vector<Transfer::Item> many;
    for (int i = 0; i < 50; ++i) many.push_back({{0x09, i}, std::nullopt});
    Transfer tc(svc, many);
    for (int k = 0; k < 40 && !tc.step(now); ++k) svc.poll(now += 2);
    tc.cancel();
    run(tc);
    CHECK(tc.cancelled() && tc.done() < 50);

    // Strumento non disponibile: si ferma subito
    svc.set_working_offline(true);
    Transfer toff(svc, reads);
    run(toff);
    CHECK(toff.cancelled() && toff.done() == 1 && toff.errors() == 1);
    svc.set_working_offline(false);

    // File dello strumento come libreria: aperto e riscritto identico (.S7A con sé stesso come modello, .S7E)
    if (argc > 1 && fs::exists(fs::path(argv[1]) / "FilippoPooh.S7A")) {
        auto read = [](const fs::path& p) { return catalog::read_path(p); };
        auto no_init = [](PatchKind) -> Patch { throw std::runtime_error("posizione vuota inattesa"); };
        const auto a = read(fs::path(argv[1]) / "FilippoPooh.S7A");
        const auto fa = YsfcFile::parse(a);
        auto la = library_from_ysfc(fa);
        CHECK(!la.modified());
        CHECK(has_non_voice_patches(la));
        CHECK(la.slot({0x40, 0}).patch && la.slot({0x7F, 0}).patch && la.slot({0x28, 31}).patch);
        CHECK(all_file_from_library(la, fa, no_init) == a);
        // una voce cambiata arriva nel file e il resto resta uguale
        auto v = *la.slot({0x09, 5}).patch;
        v.set_name("Cambiata");
        la.set_patch({0x09, 5}, v);
        const auto a2 = YsfcFile::parse(all_file_from_library(la, fa, no_init));
        auto again = library_from_ysfc(a2);
        CHECK(again.name({0x09, 5}) == "Cambiata");
        CHECK(again.slot({0x40, 3}).patch->data() == la.slot({0x40, 3}).patch->data());

        const auto e = read(fs::path(argv[1]) / "YAMAHA S90" / "FOLKIII.S7E");
        auto le = library_from_ysfc(YsfcFile::parse(e));
        CHECK(!has_non_voice_patches(le));
        CHECK(voice_file_from_library(le, true, no_init) == e);
    }

    fs::remove_all(work, ec);
    std::cout << (failures ? "ERRORI: " : "Tutte le verifiche superate: ") << (checks - failures) << "/" << checks
              << "\n";
    return failures ? 1 : 0;
}
