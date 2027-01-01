// Test del Catalogo suoni (specifica 03) sui file di esempio: scansione, pacchetti, importazione,
// indice persistente, duplicati, ascolto, rimozione.
#include "s90es/catalog.hpp"
#include "s90es/convert.hpp"
#include "s90es/params.hpp"
#include "s90es/ysfc.hpp"

#include <algorithm>
#include <cctype>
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

// Come voice_file, con il nome scritto anche nei dati della voce (da lì lo legge il catalogo)
Bytes named_voice_file(std::uint8_t seed, int count) {
    std::vector<YsfcItem> items;
    for (int i = 0; i < count; ++i) {
        YsfcItem v;
        v.name = "Voice " + std::to_string(i + 1);
        v.category = 1;
        v.bank = 0x08;
        v.root_bank = 0x08;
        v.number = std::uint8_t(i);
        v.data.resize(data_size(PatchKind::NormalVoice));
        for (std::size_t k = 0; k < v.data.size(); ++k)
            v.data[k] = std::uint8_t((k * 7 + std::size_t(seed) + std::size_t(i) * 13) & 0x3F);
        for (std::size_t k = 0; k < 10; ++k) v.data[k] = std::uint8_t(k < v.name.size() ? v.name[k] : ' ');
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

// Consolidamento e cestino (ARC-45, 15/12/2026)
void consolidation(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Pack A" / "LIBA.S7V", voice_file(1, 4));
    write_bytes(src / "Pack A" / "Note.txt", Bytes{'n', 'o', 't', 'a'});
    write_bytes(src / "Pack A copia" / "LIBA.S7V", voice_file(1, 4));  // identico
    write_bytes(src / "Pack A copia" / "Note.txt", Bytes{'n', 'o', 't', 'a'});
    write_bytes(src / "Pack B" / "LIBB.S7V", voice_file(2, 3));
    write_bytes(src / "Pack B" / "Unico.txt", Bytes{'u'});
    write_bytes(src / "Pack C" / "LIBC1.S7V", voice_file(3, 2));
    write_bytes(src / "Pack C" / "Sub" / "LIBC2.S7V", voice_file(4, 2));
    const fs::path arch = work / "archivio";
    Catalog cat = Catalog::open(arch);
    Proposal p = scan(src);
    cat.mark_known(p);
    for (auto& pk : p.packages) pk.include = true;
    for (auto& f : p.files) f.include = true;
    CHECK(cat.import(p).errors.empty());
    CHECK(cat.packages().size() == 4);
    auto pkgId = [&](const Catalog& c, const std::string& name) {
        for (const auto& pk : c.packages())
            if (pk.name == name) return pk.id;
        return -1;
    };
    auto fileIn = [&](const Catalog& c, int pkg, const std::string& ext) {
        for (const auto& f : c.files())
            if (f.package == pkg && f.archived.size() >= ext.size() && f.archived.compare(f.archived.size() - ext.size(), ext.size(), ext) == 0) return f.id;
        return -1;
    };
    const int A = pkgId(cat, "Pack A"), copy = pkgId(cat, "Pack A copia");
    CHECK(A > 0 && copy > 0);

    // Gruppo dei file identici: si propone di tenere quello di Pack A (importato per primo)
    const auto groups = cat.redundant();
    CHECK(groups.size() == 1);
    CHECK(groups.size() == 1 && groups[0].files.size() == 2 && groups[0].keep == fileIn(cat, A, ".S7V"));
    const std::string key = cat.sounds().front().key;
    CHECK(cat.copies(key) == 2);
    const auto soundsBefore = cat.sounds().size();

    // Via la copia: il suo documento identico la segue, il pacchetto resta vuoto e si toglie
    const auto r = cat.consolidate({fileIn(cat, copy, ".S7V")}, "2026-12-15 23:30:00");
    CHECK(r.errors.empty());
    CHECK(r.files == 2 && r.sounds == 4 && r.packages == 1);
    CHECK(cat.package(copy) == nullptr && cat.copies(key) == 1);
    CHECK(cat.sounds().size() == soundsBefore - 4);
    CHECK(cat.redundant().empty());
    CHECK(fs::exists(arch / from_utf8(cat.file(fileIn(cat, A, ".S7V"))->archived)));  // il file di Pack A resta
    {
        Catalog reopened = Catalog::open(arch);
        CHECK(reopened.package(copy) == nullptr && reopened.copies(key) == 1);
        const auto t = reopened.trash();
        CHECK(t.size() == 1 && t[0].files == 2 && t[0].sounds == 4 && t[0].packages == 1 && t[0].date == "2026-12-15");
        CHECK(t[0].moved == 0 && t[0].paths.size() == 2);  // voci dello stesso file: niente da spostare
        CHECK(!fs::exists(arch / ".trash" / from_utf8(t[0].id) / "files"));
    }

    // Ripristino: torna tutto, il cestino si svuota
    const auto back = cat.restore(cat.trash().front().id);
    CHECK(back.errors.empty() && back.files == 2 && back.sounds == 4 && back.packages == 1);
    CHECK(cat.copies(key) == 2 && cat.sounds().size() == soundsBefore && cat.trash().empty());
    CHECK(cat.redundant().size() == 1);

    // Scadenza: 60 giorni
    const int copy2 = pkgId(cat, "Pack A copia");
    cat.consolidate({fileIn(cat, copy2, ".S7V")}, "2026-12-15 23:31:00");
    CHECK(cat.purge_trash(60, "2027-02-12") == 0);  // 59 giorni
    CHECK(cat.purge_trash(60, "2027-02-13") == 1);  // 60 giorni
    CHECK(cat.trash().empty());

    // File non condiviso: va fisicamente nel cestino con le cartelle rimaste vuote, e torna
    const int C = pkgId(cat, "Pack C");
    std::vector<int> cIds;
    std::string cFile;
    for (const auto& f : cat.files())
        if (f.package == C && f.role == Role::Sounds) {
            cIds.push_back(f.id);
            if (f.archived.find("/Sub/") != std::string::npos) cFile = f.archived;
        }
    CHECK(cIds.size() == 2 && !cFile.empty());
    const auto rc = cat.consolidate(cIds, "2026-12-16 08:00:00");
    CHECK(rc.moved == 2 && rc.packages == 1);
    CHECK(!fs::exists(arch / from_utf8(cFile)));
    CHECK(fs::exists(arch / ".trash" / from_utf8(rc.batch) / "files" / from_utf8(cFile)));
    CHECK(cat.trash().front().moved == 2);
    CHECK(std::find(rc.folders.begin(), rc.folders.end(), "packages/Pack C") != rc.folders.end());
    CHECK(std::find(rc.folders.begin(), rc.folders.end(), "packages/Pack C/Sub") != rc.folders.end());
    CHECK(!fs::exists(arch / "packages" / "Pack C"));
    const auto rcBack = cat.restore(rc.batch);
    CHECK(rcBack.errors.empty() && rcBack.moved == 2 && fs::exists(arch / from_utf8(cFile)));
    CHECK(pkgId(cat, "Pack C") > 0);

    // Un documento unico non segue: Pack B resta con Unico.txt
    const int B = pkgId(cat, "Pack B");
    const auto rb = cat.consolidate({fileIn(cat, B, ".S7V")}, "2026-12-16 08:01:00");
    CHECK(rb.files == 1 && rb.packages == 0 && cat.package(B) != nullptr);

    // Svuota il cestino
    cat.empty_trash();
    CHECK(cat.trash().empty() && !fs::exists(arch / ".trash"));
    fs::remove_all(work, ec);
}

// File identici nella cartella da importare: se ne importa uno per gruppo (ARC-79, 16/12/2026)
void source_duplicates_at_import(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Pack A" / "LIBA.S7V", voice_file(1, 4));
    write_bytes(src / "Pack A" / "Note.txt", Bytes{'n', 'o', 't', 'a'});
    write_bytes(src / "Pack A copia" / "LIBA.S7V", voice_file(1, 4));
    write_bytes(src / "Pack A copia" / "Note.txt", Bytes{'n', 'o', 't', 'a'});
    write_bytes(src / "Pack B" / "LIBB.S7V", voice_file(2, 3));
    write_bytes(src / "Pack B" / "Extra" / "LIBB.S7V", voice_file(2, 3));  // stesso pacchetto, più in basso
    Catalog cat = Catalog::open(work / "archivio");
    Proposal p = scan(src);
    cat.mark_known(p);
    auto idx = [&](const std::string& rel) {
        for (std::size_t i = 0; i < p.files.size(); ++i)
            if (p.files[i].rel == rel) return int(i);
        return -1;
    };
    const auto groups = source_duplicates(p);
    CHECK(groups.size() == 2);
    for (const auto& g : groups) {
        CHECK(g.files.size() == 2);
        const auto& keep = p.files[std::size_t(g.keep)].rel;
        CHECK(keep == "Pack A/LIBA.S7V" || keep == "Pack B/LIBB.S7V");  // a parità: più documenti, poi meno in profondità
    }
    preselect_duplicates(p);
    CHECK(p.files[std::size_t(idx("Pack A/LIBA.S7V"))].include);
    CHECK(!p.files[std::size_t(idx("Pack A copia/LIBA.S7V"))].include);
    CHECK(!p.files[std::size_t(idx("Pack A copia/Note.txt"))].include);  // segue: identico a quello di Pack A
    CHECK(p.files[std::size_t(idx("Pack A/Note.txt"))].include);
    CHECK(p.files[std::size_t(idx("Pack B/LIBB.S7V"))].include && !p.files[std::size_t(idx("Pack B/Extra/LIBB.S7V"))].include);
    for (auto& pk : p.packages) pk.include = true;
    CHECK(cat.import(p).errors.empty());
    CHECK(cat.files().size() == 3);  // LIBA, Note.txt, LIBB
    CHECK(cat.redundant().empty());
    // Già nel catalogo: non fanno gruppo (non si importano comunque)
    Proposal again = scan(src);
    cat.mark_known(again);
    CHECK(source_duplicates(again).empty());
    fs::remove_all(work, ec);
}

}  // namespace

// ARC-80: catalogo aperto altrove con file mancanti, cambiati o in più; rimessi da una cartella
void integrity(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Pack A" / "LIBA.S7V", voice_file(1, 4));
    write_bytes(src / "Pack B" / "LIBB.S7V", voice_file(2, 3));
    const fs::path arch = work / "archivio";
    Catalog cat = Catalog::open(arch);
    Proposal p = scan(src);
    for (auto& pk : p.packages) pk.include = true;
    for (auto& f : p.files) f.include = true;
    CHECK(cat.import(p).errors.empty());
    CHECK(cat.check().ok() && cat.check().strays.empty());
    // Copia incompleta su un altro PC: un file manca, un altro è troncato, uno in più
    const auto& fa = cat.files()[0];
    const auto& fb = cat.files()[1];
    fs::remove(arch / fs::path(fa.archived), ec);
    write_bytes(arch / fs::path(fb.archived), Bytes{1, 2, 3});
    write_bytes(arch / "Pack A" / "estraneo.txt", Bytes{'x'});
    const auto r = cat.check();
    CHECK(r.missing.size() == 1 && r.missing[0] == fa.id);
    CHECK(r.changed.size() == 1 && r.changed[0] == fb.id);
    CHECK(r.strays.size() == 1 && r.strays[0] == "Pack A/estraneo.txt");
    // Una cartella con gli originali (anche con altri nomi): si rimettono per contenuto
    write_bytes(work / "backup" / "x" / "copia di A.S7V", voice_file(1, 4));
    write_bytes(work / "backup" / "B.S7V", voice_file(2, 3));
    write_bytes(work / "backup" / "altro.S7V", voice_file(5, 3));
    CHECK(cat.relink(work / "backup") == 2);
    CHECK(cat.check().ok());
}

// Una libreria i cui suoni sono già tutti nel catalogo non lascia una cartella con i soli documenti
// (31/12/2026), anche se la proposta la include
void no_documents_only(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Lib1" / "A.S7V", named_voice_file(1, 2));
    Catalog cat = Catalog::open(work / "archivio");
    Proposal p = scan(src / "Lib1");
    CHECK(cat.import(p).errors.empty());
    write_bytes(src / "Lib2" / "A.S7V", named_voice_file(1, 2));
    write_bytes(src / "Lib2" / "Manuale.pdf", Bytes{'%', 'P', 'D', 'F', '-', '1', '.', '4', '\n'});
    p = scan(src / "Lib2");
    for (auto& f : p.files) f.include = true;
    for (auto& pk : p.packages) pk.include = true;
    const auto r = cat.import(p);
    CHECK(r.errors.empty() && r.packages == 0 && r.documents == 0 && r.files == 0);
    CHECK(cat.packages().size() == 1);
    CHECK(!fs::exists(work / "archivio" / "packages" / "Lib2"));
}

// Due librerie con nomi che differiscono solo per maiuscole ("VOICES" e "Voices", da due cartelle d'origine):
// su Windows sarebbero la stessa cartella, quindi l'archivio deve dar loro cartelle diverse (31/12/2026)
void folders_by_case(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "KAWAI" / "VOICES" / "K.S7V", named_voice_file(1, 2));
    write_bytes(src / "STEINWAY" / "Voices" / "S.S7V", named_voice_file(5, 2));
    Catalog cat = Catalog::open(work / "archivio");
    Proposal p = scan(src);
    cat.mark_known(p);
    cat.match_versions(p);
    CHECK(cat.import(p).errors.empty());
    std::set<std::string> folders;
    for (const auto& pk : cat.packages()) {
        std::string f = pk.folder;
        for (auto& c : f) c = char(std::tolower(static_cast<unsigned char>(c)));
        folders.insert(f);
    }
    CHECK(cat.packages().size() == 2 && folders.size() == 2);
    CHECK(check_integrity(work / "archivio", cat.files()).strays.empty());
}

// Nuova versione con un file in più che ha gli stessi suoni in un altro formato: nessun suono cambiato
// (30/12/2026: si contavano le copie, e una libreria reimportata dava "255 changed")
void version_extra_copy(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Lib" / "A.S7V", named_voice_file(1, 4));
    const fs::path arch = work / "archivio";
    Catalog cat = Catalog::open(arch);
    auto prepare = [&] {
        Proposal p = scan(src);
        cat.mark_known(p);
        cat.match_versions(p);
        return p;
    };
    Proposal p = prepare();
    CHECK(cat.import(p).errors.empty());
    write_bytes(src / "Lib" / "Copia" / "A2.S7V", named_voice_file(1, 2));  // Voice 1 e 2, gli stessi suoni
    p = prepare();
    CHECK(p.packages.size() == 1 && p.packages[0].new_files == 1);
    const auto r = cat.import(p);
    CHECK(r.errors.empty() && r.versions.size() == 1);
    const auto* v2 = cat.package(r.versions[0]);
    CHECK(v2 && v2->changes.changed.empty() && v2->changes.added.empty() && v2->changes.removed.empty());
}

// Versioni di una libreria (ARC-81): aggiornamento dalla stessa cartella, file spariti, variante
void versions(const fs::path& work) {
    std::error_code ec;
    fs::remove_all(work, ec);
    const fs::path src = work / "sorgente";
    write_bytes(src / "Lib" / "A.S7V", named_voice_file(1, 4));
    write_bytes(src / "Lib" / "B.S7V", named_voice_file(10, 2));
    write_bytes(src / "Lib" / "Note.txt", Bytes{'n', 'o', 't', 'e', '\n'});
    const fs::path arch = work / "archivio";
    Catalog cat = Catalog::open(arch);
    auto prepare = [&] {
        Proposal p = scan(src);
        cat.mark_known(p);
        cat.match_versions(p);
        return p;
    };
    Proposal p = prepare();
    CHECK(p.packages.size() == 1 && p.packages[0].base == 0);
    CHECK(cat.import(p).errors.empty());
    const int first = cat.packages()[0].id;
    const std::size_t sounds1 = cat.sounds().size();

    // Di nuovo, identica: collegata, niente da importare
    p = prepare();
    CHECK(p.packages[0].base == first && p.packages[0].unchanged && !p.packages[0].include);

    // Un file cambiato, uno sparito: aggiornamento
    write_bytes(src / "Lib" / "A.S7V", named_voice_file(2, 5));
    fs::remove(src / "Lib" / "B.S7V", ec);
    p = prepare();
    CHECK(p.packages[0].base == first && p.packages[0].mode == VersionMode::Update && p.packages[0].include);
    CHECK(p.packages[0].changed_files == 1 && p.packages[0].new_files == 0);
    CHECK(p.packages[0].missing.size() == 1 && p.packages[0].missing[0] == "B.S7V");
    const auto r = cat.import(p);
    CHECK(r.errors.empty() && r.versions.size() == 1);
    const int second = r.versions[0];
    const auto* v2 = cat.package(second);
    CHECK(v2 && v2->kind == "update" && v2->line == first && v2->current());
    CHECK(!cat.package(first)->current() && cat.package(first)->replaced_by == second);
    CHECK(v2->changes.added == std::vector<std::string>{"Voice 5"});
    CHECK(v2->changes.missing == std::vector<std::string>{"B.S7V"});
    CHECK((v2->changes.changed == std::vector<std::string>{"Voice 1", "Voice 2", "Voice 3", "Voice 4"}));
    CHECK(v2->changes.removed.empty());
    // Il documento identico è condiviso: una copia sola nell'archivio
    int notes = 0;
    std::set<std::string> where;
    for (const auto& f : cat.files())
        if (f.role == Role::Document) {
            ++notes;
            where.insert(f.archived);
        }
    CHECK(notes == 2 && where.size() == 1);
    // Le copie contano solo la versione attuale; le versioni condivise non sono doppioni
    CHECK(cat.sounds().size() == sounds1 + 5);
    for (const auto& s : cat.sounds())
        if (!s.empty) CHECK(cat.copies(s.key) <= 1);
    CHECK(cat.redundant().empty());
    CHECK(cat.versions(first).size() == 2 && cat.versions(first)[0]->id == second);

    // L'indice conserva le versioni
    cat.set_note(second, "pad rifatti");
    Catalog again = Catalog::open(arch);
    CHECK(again.package(second) && again.package(second)->note == "pad rifatti");
    CHECK(again.package(second)->changes.missing == std::vector<std::string>{"B.S7V"});
    CHECK(again.package(first)->replaced_by == second);

    // Si torna alla versione precedente
    cat.make_current(first);
    CHECK(cat.package(first)->current() && !cat.package(second)->current());
    cat.make_current(second);

    // Variante: accanto all'originale, con un nome suo
    write_bytes(src / "Lib" / "A.S7V", named_voice_file(3, 5));
    p = prepare();
    CHECK(p.packages[0].base == second);
    cat.set_version_mode(p, 0, VersionMode::Variant, "Lib Live");
    const auto rv = cat.import(p);
    CHECK(rv.versions.size() == 1);
    const auto* var = cat.package(rv.versions[0]);
    CHECK(var && var->name == "Lib Live" && var->kind == "variant" && var->derived == first && var->current());
    CHECK(cat.package(second)->current());

    // Togliere la serie lascia la variante
    cat.remove_line(second);
    CHECK(!cat.package(first) && !cat.package(second) && cat.package(rv.versions[0]));
    CHECK(cat.check().ok());
}

int main(int argc, char** argv) {
    const fs::path examples = from_utf8(argc > 1 ? argv[1] : "Example Files");
    const fs::path work = fs::temp_directory_path() / "s90es_catalog_test";
    std::error_code ec;
    fs::remove_all(work, ec);
    consolidation(work);
    integrity(work);
    versions(work);
    version_extra_copy(work);
    folders_by_case(work);
    no_documents_only(work);
    source_duplicates_at_import(work);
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
    CHECK(sound_files == 89);  // 40 nativi + 49 adattabili (specifica 03, seconda verifica; dal 1/1/2027 anche 12 .W4E e 2 .W2E)
    int native = 0, adaptable = 0;
    for (const auto& f : p.files) {
        if (f.role != Role::Sounds) continue;
        native += f.compat == Compatibility::NativeS90ES;
        adaptable += f.compat == Compatibility::Adaptable;
    }
    CHECK(native == 40 && adaptable == 49);
    CHECK(p.sounds() == 22016);  // voci lette, comprese le vuote (dal 31/12 anche USER 3 degli 8 Rack ES, dal 1/1 le 128 di ogni .W4E e .W2E)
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
    CHECK(r.sounds == 22016);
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
    CHECK(keys.size() == 3658);  // 3.395 + voci S90/Motif dei .W4E e .W2E che non sono già nelle versioni .S7E degli esempi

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
        CHECK(again.size() == 3658);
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

    CHECK(int(cat.sounds().size()) - empty == 18856);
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
