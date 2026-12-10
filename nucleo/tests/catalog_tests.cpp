// Test del Catalogo suoni (specifica 03) sui file di esempio: scansione, pacchetti, importazione,
// indice persistente, duplicati, ascolto, rimozione.
#include "s90es/catalog.hpp"
#include "s90es/convert.hpp"
#include "s90es/params.hpp"
#include "s90es/ysfc.hpp"

#include <fstream>

#include <iostream>
#include <set>

using namespace s90es;
using namespace s90es::catalog;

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

int package_index(const Proposal& p, const std::string& name) {
    for (std::size_t i = 0; i < p.packages.size(); ++i)
        if (p.packages[i].name == name) return int(i);
    return -1;
}

// Senza i file di esempio (repository pubblico): una piccola cartella costruita qui, con due
// librerie di voci, un documento e un file MIDI, per provare scansione, archivio e rimozione.
void write_bytes(const fs::path& p, const Bytes& b) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

Bytes voice_file(std::uint8_t seed, int count) {
    std::vector<YsfcItem> items;
    for (int i = 0; i < count; ++i) {
        YsfcItem v;
        v.name = "Voice " + std::to_string(i + 1);
        v.category = 1;
        v.bank = 0x08;
        v.root_bank = 0x08;
        v.number = std::uint8_t(i);
        v.data.resize(data_size(PatchKind::NormalVoice));
        for (std::size_t k = 0; k < v.data.size(); ++k)  // suoni diversi tra loro, valori MIDI validi
            v.data[k] = std::uint8_t((k * 7 + std::size_t(seed) + std::size_t(i) * 13) & 0x3F);
        items.push_back(std::move(v));
    }
    return build_ysfc(" 8E24", "VOICE", {{"NVC", items}});
}

int synthetic(const fs::path& work) {
    const fs::path src = work / "sorgente";
    write_bytes(src / "Libreria A" / "LIBA.S7V", voice_file(1, 4));
    write_bytes(src / "Libreria A" / "Note.txt", Bytes{'c', 'i', 'a', 'o', '\n'});
    write_bytes(src / "Libreria B" / "LIBB.S7V", voice_file(1, 2));  // stessi suoni dei primi due di A
    write_bytes(src / "Libreria B" / "Demo.mid", Bytes{'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96});

    Proposal p = scan(src);
    CHECK(!p.cancelled && !p.incomplete);
    CHECK(p.count(Role::Sounds) == 2);
    CHECK(p.count(Role::Document) == 1);
    CHECK(p.count(Role::Midi) == 1);
    CHECK(p.packages.size() == 2);
    CHECK(package_index(p, "Libreria A") >= 0 && package_index(p, "Libreria B") >= 0);

    const fs::path arch = work / "archivio";
    Catalog cat = Catalog::open(arch);
    cat.mark_known(p);
    ImportResult r = cat.import(p);
    CHECK(r.errors.empty());
    CHECK(r.files >= 2);
    CHECK(cat.packages().size() == 2);
    std::size_t non_empty = 0;
    for (const auto& snd : cat.sounds()) non_empty += !snd.empty;
    CHECK(non_empty >= 6);
    // Lo stesso suono in due librerie: due copie
    bool shared = false;
    for (const auto& snd : cat.sounds())
        if (!snd.empty && cat.copies(snd.key) == 2) shared = true;
    CHECK(shared);

    // Metadati persistenti e seconda importazione senza nulla di nuovo
    const std::string key = cat.sounds().front().key;
    cat.set_meta(key, {true, 3, "prova"});
    Catalog again = Catalog::open(arch);
    CHECK(again.meta(key).favorite && again.meta(key).rating == 3);
    Proposal p2 = scan(src);
    again.mark_known(p2);
    int selected = 0;
    for (const auto& f : p2.files) selected += f.include;
    CHECK(selected == 0);

    // Rimozione di un pacchetto: i file originali restano
    const auto victim = again.packages().front();
    again.remove_package(victim.id);
    CHECK(again.package(victim.id) == nullptr);
    CHECK(fs::exists(src / "Libreria A" / "LIBA.S7V"));

    std::error_code ec;
    fs::remove_all(work, ec);
    std::cout << "(file di esempio assenti: verifiche su una cartella sintetica) " << checks << " verifiche, " << failures << " fallite\n";
    return failures ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path examples = from_utf8(argc > 1 ? argv[1] : "Example Files");
    const fs::path work = fs::temp_directory_path() / "s90es_catalog_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    if (!fs::is_directory(examples)) return synthetic(work);

    // Categorie e impronte
    CHECK(category_name(1, 1) == "Ap:A.PIANO");
    CHECK(category_name(16, 3) == "Co:OTHER");
    CHECK(category_name(0, 0) == "--");
    CHECK(category_code(10) == "Pd");
    CHECK(content_hash(Bytes{}) == "cbf29ce484222325");
    CHECK(from_utf8("Orchestr'ale/à.txt").filename() == from_utf8("à.txt"));

    bool invalid_scan_rejected = false;
    try {
        (void)scan(work / "missing_folder");
    } catch (const FormatError&) {
        invalid_scan_rejected = true;
    }
    CHECK(invalid_scan_rejected);

    // Scansione
    std::size_t last_total = 0;
    Proposal p = scan(examples, [&](std::size_t, std::size_t total, const std::string&) {
        last_total = total;
        return true;
    });
    CHECK(!p.cancelled);
    CHECK(last_total >= 200);
    CHECK(p.files.size() == last_total);
    const int sound_files = p.count(Role::Sounds);
    CHECK(sound_files == 75);  // 40 nativi + 35 adattabili (specifica 03, seconda verifica)
    int native = 0, adaptable = 0;
    for (const auto& f : p.files) {
        if (f.role != Role::Sounds) continue;
        native += f.compat == Compatibility::NativeS90ES;
        adaptable += f.compat == Compatibility::Adaptable;
    }
    CHECK(native == 40 && adaptable == 35);
    CHECK(p.sounds() == 19200);  // 10.240 + 8.960 voci lette (comprese le vuote)
    CHECK(p.count(Role::Document) > 0);
    CHECK(p.count(Role::Midi) > 0);

    // Pacchetti: Pop Xpanded/Pop Xpanded si scende di un livello; le versioni restano insieme
    int pop = package_index(p, "Pop Xpanded");
    CHECK(pop >= 0 && p.packages[std::size_t(pop)].folder == "Pop Xpanded/Pop Xpanded");
    int air = package_index(p, "S90 ES Air");
    CHECK(air >= 0 && p.packages[std::size_t(air)].folder == "S90 ES Air");
    int orch = package_index(p, "S90 ES Orchestr'ale");
    CHECK(orch >= 0);
    for (const auto& f : p.files)
        if (f.rel.rfind("S90 ES Orchestr'ale/", 0) == 0) CHECK(f.package == orch);
    // Selezione predefinita: suoni sì, MIDI no
    for (const auto& f : p.files) {
        if (f.role == Role::Sounds) CHECK(f.include);
        if (f.role == Role::Midi || f.role == Role::Audio) CHECK(!f.include);
    }

    // Annullamento
    Proposal stopped = scan(examples, [](std::size_t done, std::size_t, const std::string&) { return done < 5; });
    CHECK(stopped.cancelled && stopped.files.size() == 5);

    // Importazione nell'archivio
    Catalog cat = Catalog::open(work);
    CHECK(cat.sounds().empty());
    cat.mark_known(p);
    int already = 0;
    for (const auto& f : p.files) already += f.already;
    CHECK(already == 0);
    ImportResult r = cat.import(p);
    CHECK(r.errors.empty());
    CHECK(!r.cancelled);
    CHECK(r.sounds == 19200);
    CHECK(r.packages >= 10);
    CHECK(r.documents == p.count(Role::Document, true));
    CHECK(r.files + r.excluded + r.duplicates - r.duplicates == r.files + r.excluded);
    CHECK(fs::exists(work / "catalog.idx"));
    CHECK(fs::exists(work / "packages"));

    // Un indice manomesso non deve permettere di referenziare file fuori dall'archivio.
    const fs::path hostile = work.parent_path() / "s90es_catalog_hostile_test";
    fs::remove_all(hostile, ec);
    fs::create_directories(hostile, ec);
    {
        std::ofstream out(hostile / "catalog.idx", std::ios::binary);
        out << "S90ES-ARCHITECT-CATALOG\t4\nP\t1\tUnsafe\t../outside\tsource\t2025-01-01\n";
    }
    bool unsafe_rejected = false;
    try {
        (void)Catalog::open(hostile);
    } catch (const FormatError&) {
        unsafe_rejected = true;
    }
    CHECK(unsafe_rejected);
    fs::remove_all(hostile, ec);

    // Impronte e duplicati: 3.395 suoni distinti (escluse le voci vuote). Con l'impronta della
    // versione 1, su tutti i byte, erano 4.066: le altre 671 differivano solo in byte non
    // documentati, in parametri di effetti non usati dal tipo scelto, in Element Group Number o
    // (versione 4) nei byte dell'EQ che il tipo non usa: 37 suoni in meno rispetto alla versione 3.
    std::set<std::string> keys;
    int empty = 0;
    for (const auto& s : cat.sounds()) {
        if (s.empty) ++empty;
        else keys.insert(s.key);
    }
    CHECK(keys.size() == 3395);

    // Impronta: i byte che non cambiano il suono non contano
    {
        const SoundRec* first = nullptr;
        for (const auto& s : cat.sounds())
            if (!s.empty) { first = &s; break; }
        auto v = cat.sound_patch(*first);
        CHECK(v.has_value());
        const auto h = sound_hash(*v);
        Patch a = *v;
        a.data()[14] ^= 0x15;  // 40 70 0E: non documentato
        CHECK(sound_hash(a) == h);
        Patch b = *v;
        params::set(b, *params::find("400001"), 0, (params::get(b, *params::find("400001"), 0) + 1) % 128);  // Volume
        CHECK(sound_hash(b) != h);
    }

    // Indice della versione 1: le impronte si ricalcolano e i metadati le seguono
    {
        const std::string anyKey = cat.sounds().front().key;
        cat.set_meta(anyKey, {true, 4, "prova"});
        std::string idx;
        {
            std::ifstream in(work / "catalog.idx", std::ios::binary);
            idx.assign(std::istreambuf_iterator<char>(in), {});
        }
        idx.replace(0, idx.find('\n'), "S90ES-STUDIO-CATALOG\t1");  // indice della 0.20 circa, nome precedente
        // Impronte vecchie finte: si devono ricalcolare
        std::string fake;
        for (std::size_t pos = 0; (pos = idx.find(anyKey, pos)) != std::string::npos; pos += anyKey.size())
            idx.replace(pos, anyKey.size(), "00000000deadbeef");
        {
            std::ofstream out(work / "catalog.idx", std::ios::binary | std::ios::trunc);
            out << idx;
        }
        auto old = Catalog::open(work);
        CHECK(old.needs_rekey());
        CHECK(old.meta("00000000deadbeef").favorite);
        old.rekey();
        CHECK(!old.needs_rekey());
        CHECK(old.meta(anyKey).favorite && old.meta(anyKey).rating == 4);
        std::set<std::string> again;
        for (const auto& s : old.sounds()) if (!s.empty) again.insert(s.key);
        CHECK(again.size() == 3395);
        auto reopened = Catalog::open(work);
        CHECK(!reopened.needs_rekey());
    }
    // Indice: salvataggio con copia di sicurezza; se l'indice manca si riparte dalla copia
    {
        CHECK(fs::exists(work / "catalog.idx.bak"));
        const auto before = Catalog::open(work).sounds().size();
        fs::remove(work / "catalog.idx");
        auto restored = Catalog::open(work);
        CHECK(restored.recovered());
        CHECK(restored.sounds().size() == before);
        CHECK(fs::exists(work / "catalog.idx"));
        CHECK(!fs::exists(work / "catalog.idx.tmp"));
    }
    // Ricalcolo delle impronte con un file mancante: si salta, il resto si aggiorna
    {
        std::string idx;
        {
            std::ifstream in(work / "catalog.idx", std::ios::binary);
            idx.assign(std::istreambuf_iterator<char>(in), {});
        }
        idx.replace(0, idx.find('\n'), "S90ES-STUDIO-CATALOG\t2");  // versione precedente, nome precedente
        {
            std::ofstream out(work / "catalog.idx", std::ios::binary | std::ios::trunc);
            out << idx;
        }
        auto old = Catalog::open(work);
        std::string victim;
        for (const auto& f : old.files())
            if (f.role == Role::Sounds) { victim = f.archived; break; }
        const auto moved = work / "spostato.tmp";
        fs::rename(work / from_utf8(victim), moved);
        const auto skipped = old.rekey();
        CHECK(skipped == 1);
        CHECK(!old.needs_rekey());
        fs::rename(moved, work / from_utf8(victim));
    }
    // Indice con l'intestazione del nome precedente dell'app (fino alla 0.35): si legge senza
    // ricalcolo e al primo salvataggio prende l'intestazione nuova
    {
        std::string idx;
        {
            std::ifstream in(work / "catalog.idx", std::ios::binary);
            idx.assign(std::istreambuf_iterator<char>(in), {});
        }
        idx.replace(0, idx.find('\n'), "S90ES-STUDIO-CATALOG\t4");
        {
            std::ofstream out(work / "catalog.idx", std::ios::binary | std::ios::trunc);
            out << idx;
        }
        auto legacy = Catalog::open(work);
        CHECK(!legacy.needs_rekey() && !legacy.sounds().empty());
        legacy.set_meta(legacy.sounds().front().key, {false, 3, "rinomina"});
        std::ifstream in(work / "catalog.idx", std::ios::binary);
        std::string first;
        std::getline(in, first);
        CHECK(first == "S90ES-ARCHITECT-CATALOG\t4");
    }

    CHECK(int(cat.sounds().size()) - empty == 17287);
    int max_copies = 0;
    for (const auto& k : keys) max_copies = std::max(max_copies, cat.copies(k));
    CHECK(max_copies > 1);

    // Ascolto: la voce si rilegge dall'archivio identica a quella indicizzata
    int checked = 0;
    for (const auto& s : cat.sounds()) {
        if (s.empty || checked >= 50) continue;
        auto v = cat.sound_patch(s);
        CHECK(v && content_hash(v->data()) == s.exact);
        ++checked;
    }

    // Metadati legati all'impronta (ARC-31), persistenti
    const std::string key = *keys.begin();
    cat.set_meta(key, {true, 4, "pad per il live"});
    Catalog again = Catalog::open(work);
    CHECK(again.sounds().size() == cat.sounds().size());
    CHECK(again.packages().size() == cat.packages().size());
    CHECK(again.meta(key).favorite && again.meta(key).rating == 4 && again.meta(key).comment == "pad per il live");
    CHECK(again.copies(key) == cat.copies(key));

    // Seconda importazione della stessa cartella: tutto già presente (ARC-75)
    Proposal p2 = scan(examples);
    again.mark_known(p2);
    int selected = 0, known = 0;
    for (const auto& f : p2.files) {
        selected += f.include;
        known += f.already;
    }
    CHECK(selected == 0);
    CHECK(known >= r.files - r.duplicates);
    ImportResult r2 = again.import(p2);
    CHECK(r2.files == 0 && r2.sounds == 0);

    // Documenti del pacchetto
    bool docs_found = false;
    for (const auto& pk : again.packages()) docs_found = docs_found || !again.documents(pk.id).empty();
    CHECK(docs_found);

    // Rimozione di un pacchetto (ARC-78)
    const auto before_sounds = again.sounds().size();
    const auto victim = again.packages().front();
    again.remove_package(victim.id);
    CHECK(again.package(victim.id) == nullptr);
    CHECK(again.sounds().size() < before_sounds);
    Catalog after = Catalog::open(work);
    CHECK(after.sounds().size() == again.sounds().size());
    CHECK(!fs::exists(work / from_utf8(victim.folder)));

    fs::remove_all(work, ec);
    std::cout << (failures ? "ERRORI: " : "Tutte le verifiche superate: ") << (checks - failures) << "/" << checks
              << "\n";
    return failures ? 1 : 0;
}
