// Test del nucleo sui file di esempio (cartella passata come argomento).
// Ogni verifica confronta il nucleo C++ con i risultati già ottenuti nella Fase 1
// (prototipi Python in tools/, specifica 03, docs/Formati).
#include "s90es/convert_s90.hpp"
#include "s90es/detect.hpp"
#include "s90es/esall.hpp"
#include "s90es/library.hpp"
#include "s90es/sysex_file.hpp"
#include "s90es/ysfc.hpp"

#include <array>
#include <map>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace s90es;

namespace {

int failures = 0, checks = 0;
fs::path ex;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        ++checks;                                                                            \
        if (!(cond)) {                                                                       \
            ++failures;                                                                      \
            std::cerr << "  FALLITO " << __FILE__ << ":" << __LINE__ << "  " #cond << "\n"; \
        }                                                                                    \
    } while (0)

#define CHECK_EQ(a, b)                                                                                   \
    do {                                                                                                 \
        ++checks;                                                                                        \
        auto va = (a);                                                                                   \
        auto vb = (b);                                                                                   \
        if (!(va == vb)) {                                                                               \
            ++failures;                                                                                  \
            std::cerr << "  FALLITO " << __FILE__ << ":" << __LINE__ << "  " #a " = " << va << ", atteso " \
                      << vb << "\n";                                                                     \
        }                                                                                                \
    } while (0)

Bytes load(const std::string& rel) { return read_file((ex / rel).string()); }

std::vector<fs::path> files_with(const std::function<bool(const Bytes&)>& pred) {
    std::vector<fs::path> out;
    for (const auto& e : fs::recursive_directory_iterator(ex)) {
        if (!e.is_regular_file()) continue;
        // Conversione/: dati delle prove di conversione (file .w4e veri, anche imperfetti), usati solo da quelle
        if (e.path().parent_path().filename() == "reali") continue;
        auto b = read_file(e.path().string());
        if (pred(b)) out.push_back(e.path());
    }
    return out;
}

// --- SysEx --------------------------------------------------------------------------------

void test_sysex() {
    Bytes data{0x48, 0x6F};
    auto m = make_bulk_dump(0, {0x40, 0x70, 0x00}, data);
    CHECK_EQ(m.size(), std::size_t(14));
    auto d = parse_bulk_dump(m);
    CHECK(d.has_value());
    CHECK(d && d->addr == (Address{0x40, 0x70, 0x00}) && d->data == data);
    m[11] ^= 1;  // dato alterato: checksum non più valida
    CHECK(!parse_bulk_dump(m).has_value());
    CHECK_EQ(data_size(PatchKind::NormalVoice), std::size_t(956));
    CHECK_EQ(data_size(PatchKind::DrumKit), std::size_t(3915));
    CHECK_EQ(data_size(PatchKind::PlgVoice), std::size_t(349));
    CHECK_EQ(data_size(PatchKind::Performance), std::size_t(811));
    CHECK_EQ(data_size(PatchKind::Multi), std::size_t(1507));
    CHECK_EQ(data_size(PatchKind::Master), std::size_t(83));
}

// --- File SysEx di patch (LIB-64, EDC-62) --------------------------------------------------

Patch sample_patch(PatchKind k, std::uint8_t seed) {
    Bytes b(data_size(k));
    for (std::size_t i = 0; i < b.size(); ++i) b[i] = std::uint8_t((i * 7 + seed) & 0x7F);
    Patch p(k, std::move(b));
    p.set_name("Prova " + std::to_string(seed));
    return p;
}

Bytes memory_dump(const Patch& p, std::uint8_t bank, std::uint8_t number) {
    Bytes out = make_bulk_header(0, bank, number);
    auto body = p.to_messages(0);
    out.insert(out.end(), body.begin(), body.end());
    auto f = make_bulk_footer(0, bank, number);
    out.insert(out.end(), f.begin(), f.end());
    return out;
}

void test_sysex_file() {
    // Salva su file e riapri: identico, dall'edit buffer
    for (auto k : {PatchKind::NormalVoice, PatchKind::DrumKit, PatchKind::PlgVoice, PatchKind::Performance,
                   PatchKind::Multi, PatchKind::Master}) {
        auto p = sample_patch(k, 3);
        auto r = read_sysex_patches(sysex_file_for(p, 0));
        CHECK_EQ(r.patches.size(), std::size_t(1));
        CHECK(!r.patches.empty() && r.patches[0].patch.kind() == k && r.patches[0].patch.data() == p.data());
        CHECK(!r.patches.empty() && !r.patches[0].memory);
    }
    // Più patch dalla memoria, con altri messaggi in mezzo e una patch tronca
    auto v1 = sample_patch(PatchKind::NormalVoice, 1), v2 = sample_patch(PatchKind::NormalVoice, 2);
    auto dk = sample_patch(PatchKind::DrumKit, 4), pf = sample_patch(PatchKind::Performance, 5);
    Bytes s = memory_dump(v1, 0x08, 5);
    for (std::uint8_t b : {0x90, 0x3C, 0x64}) s.push_back(b);                 // nota fuori dai SysEx
    Bytes gm{0xF0, 0x7E, 0x7F, 0x09, 0x01, 0xF7};                              // GM System On
    s.insert(s.end(), gm.begin(), gm.end());
    auto md = memory_dump(v2, 0x09, 127);
    s.insert(s.end(), md.begin(), md.end());
    auto dd = memory_dump(dk, 0x28, 2);
    s.insert(s.end(), dd.begin(), dd.end());
    auto broken = memory_dump(pf, 0x40, 0);
    broken.erase(broken.begin() + 200, broken.begin() + 400);                 // blocchi rovinati
    s.insert(s.end(), broken.begin(), broken.end());
    auto pd = memory_dump(pf, 0x40, 1);
    s.insert(s.end(), pd.begin(), pd.end());
    auto r = read_sysex_patches(s);
    CHECK_EQ(r.patches.size(), std::size_t(4));
    CHECK_EQ(r.incomplete, 1);
    if (r.patches.size() == 4) {
        CHECK(r.patches[0].memory == std::optional<std::uint8_t>(0x08) && r.patches[0].number == 5);
        CHECK(r.patches[1].memory == std::optional<std::uint8_t>(0x09) && r.patches[1].number == 127);
        CHECK(r.patches[2].patch.kind() == PatchKind::DrumKit && r.patches[2].number == 2);
        CHECK(r.patches[3].patch.kind() == PatchKind::Performance && r.patches[3].number == 1);
        CHECK(r.patches[3].patch.data() == pf.data());
    }
    // Senza intestazioni: due voci di fila si separano
    Bytes bare = v1.to_messages(0);
    auto b2 = v2.to_messages(0);
    bare.insert(bare.end(), b2.begin(), b2.end());
    r = read_sysex_patches(bare);
    CHECK_EQ(r.patches.size(), std::size_t(2));
    CHECK(r.patches.size() == 2 && r.patches[1].patch.data() == v2.data());

    // Riconoscimento: le voci escono anche per il Catalogo e «Aggiungi voci da un file»
    auto info = analyze(s, "prova.syx");
    CHECK(info.compat == Compatibility::NativeS90ES);
    CHECK_EQ(info.voices.size(), std::size_t(2));
    auto one = analyze(sysex_file_for(v1, 0), "Piano.voi");
    CHECK_EQ(one.voices.size(), std::size_t(1));

    // Come libreria: memoria nella sua posizione, edit buffer nella prima libera del tipo
    SysexPatches mix = read_sysex_patches(s);
    auto eb = read_sysex_patches(sysex_file_for(sample_patch(PatchKind::NormalVoice, 9), 0));
    mix.patches.push_back(eb.patches.at(0));
    auto mst = read_sysex_patches(sysex_file_for(sample_patch(PatchKind::Master, 8), 0));
    mix.patches.push_back(mst.patches.at(0));
    int left = -1;
    auto lib = library::library_from_sysex(mix, &left);
    CHECK_EQ(left, 0);
    CHECK(lib.slot({0x08, 5}).patch && lib.slot({0x08, 5}).patch->data() == v1.data());
    CHECK(lib.slot({0x09, 127}).patch && lib.slot({0x09, 127}).patch->data() == v2.data());
    CHECK(lib.slot({0x28, 2}).patch.has_value());
    CHECK(lib.slot({0x40, 1}).patch.has_value());
    CHECK(lib.slot({0x08, 0}).patch && lib.slot({0x08, 0}).patch->name() == "Prova 9");
    CHECK(lib.slot({0x7F, 0}).patch.has_value());

    // Proprietà di più posizioni in un passo (LIB-11): il master non ha categoria
    const int changed = lib.set_properties({{0x08, 5}, {0x09, 127}, {0x7F, 0}, {0x08, 99}}, std::pair{2, 1}, std::string("Dal SysEx"));
    CHECK_EQ(changed, 3);
    CHECK(lib.slot({0x08, 5}).patch->data()[12] == 2 && lib.slot({0x08, 5}).patch->data()[13] == 1);
    CHECK(lib.slot({0x09, 127}).comment == "Dal SysEx");
    CHECK(lib.slot({0x7F, 0}).comment == "Dal SysEx");
    CHECK(lib.slot({0x7F, 0}).patch->data() == mst.patches.at(0).patch.data());
    lib.undo();
    CHECK(lib.slot({0x08, 5}).patch->data() == v1.data() && lib.slot({0x09, 127}).comment.empty());
}

// --- Contenitore YSFC: lettura e riscrittura identica ------------------------------------

void test_ysfc_roundtrip() {
    auto files = files_with([](const Bytes& b) { return looks_like_ysfc(b) && !is_sample_file(b); });
    int ok = 0;
    for (const auto& p : files) {
        auto b = read_file(p.string());
        try {
            if (YsfcFile::parse(b).serialize() == b) ++ok;
            else std::cerr << "  riscrittura diversa: " << p << "\n";
        } catch (const FormatError& e) {
            std::cerr << "  non letto: " << p << ": " << e.what() << "\n";
        }
    }
    std::cout << "  YSFC riscritti identici: " << ok << "/" << files.size() << "\n";
    CHECK(files.size() > 70);
    CHECK_EQ(ok, int(files.size()));
}

// Costruzione da zero: ogni file YSFC (S90 ES, Motif ES, MO) rifatto dai suoi oggetti è identico
void test_ysfc_build() {
    // Obbligatori i file S90 ES; per Motif ES e MO si conta e basta: alcuni esempi sono fatti da altri
    // programmi (id non in sequenza) e i .M7A del MO hanno un'altra disposizione della directory.
    auto files = files_with([](const Bytes& b) { return looks_like_ysfc(b) && !is_sample_file(b); });
    int ok = 0, tried = 0, other_ok = 0, other = 0;
    for (const auto& p : files) {
        auto b = read_file(p.string());
        auto f = YsfcFile::parse(b);
        if (f.model() == YsfcModel::Other) continue;
        const bool s90 = f.model() == YsfcModel::S90ES;
        (s90 ? tried : other)++;
        Bytes again;
        try {
            again = build_ysfc(f.model_code(), f.file_type(), ysfc_groups(f), ysfc_root_id(f));
        } catch (const FormatError& e) {
            if (s90) std::cerr << "  non ricostruito: " << p.filename() << ": " << e.what() << "\n";
            continue;
        }
        if (again == b) (s90 ? ok : other_ok)++;
        else if (s90) {
            std::size_t i = 0;
            while (i < again.size() && i < b.size() && again[i] == b[i]) ++i;
            std::cerr << "  ricostruzione diversa: " << p.filename() << " al byte " << i << "\n";
        }
    }
    std::cout << "  S90 ES ricostruiti da zero identici: " << ok << "/" << tried << "; Motif ES e MO: " << other_ok << "/" << other << "\n";
    CHECK(tried >= 20);
    CHECK_EQ(ok, tried);
    CHECK(other_ok >= 10);

    // .S7V dalle patch di un .S7E: stessi byte salvo il tipo nell'intestazione
    auto e = load("YAMAHA S90/FOLKIII.S7E");
    auto y = YsfcFile::parse(e);
    std::vector<Patch> nv, dk, pl;
    for (const auto& o : y.objects("NVC")) nv.push_back(y.patch(o, PatchKind::NormalVoice));
    for (const auto& o : y.objects("DVC")) dk.push_back(y.patch(o, PatchKind::DrumKit));
    for (const auto& o : y.objects("PVC")) pl.push_back(y.patch(o, PatchKind::PlgVoice));
    auto s7e = build_voice_file(nv, dk, pl, true);
    std::size_t diff = 0;
    for (std::size_t i = 0; i < std::min(s7e.size(), e.size()); ++i) diff += s7e[i] != e[i];
    CHECK_EQ(s7e.size(), e.size());
    CHECK_EQ(diff, std::size_t(0));
    auto s7v = build_voice_file(nv, dk, pl, false);
    CHECK_EQ(YsfcFile::parse(s7v).file_type(), std::string("VOICE"));
    CHECK(std::equal(s7v.begin() + 16, s7v.end(), e.begin() + 16));
}

// --- Total Library .all --------------------------------------------------------------------

void test_esall() {
    auto files = files_with([](const Bytes& b) { return looks_like_esall(b); });
    CHECK(files.size() >= 3);
    for (const auto& p : files) {
        auto b = read_file(p.string());
        auto f = EsAllFile::parse(b);
        CHECK(f.serialize() == b);
        // Ogni posizione piena si ricostruisce identica dai dati della patch.
        int slots = 0, same = 0;
        for (const auto& bank : f.banks) {
            for (std::size_t i = 0; i < bank.positions.size(); ++i) {
                auto pt = f.patch(bank.code, i);
                if (!pt) continue;
                ++slots;
                if (pt->to_messages(0) == bank.positions[i].sysex) ++same;
            }
        }
        std::cout << "  " << p.filename().string() << ": " << slots << " patch, ricostruite identiche " << same << "\n";
        CHECK_EQ(same, slots);
    }

    // Stessa modifica fatta in ES Tools: nome della prima voce USER1 e commento.
    auto orig = EsAllFile::parse(load("FOLKIII 30U1.all"));
    auto p = *orig.patch(0x08, 0);
    p.set_name("Test Claude");  // troncato a 10 caratteri, come fa ES Tools
    orig.set_patch(0x08, 0, p);
    orig.bank(0x08)->positions[0].comment = "Test Claude";
    CHECK(orig.serialize() == load("FOLKIII 30U1 modificato (nome e commento).all"));
}

// --- Stessi dati nei due formati -------------------------------------------------------------

void test_ysfc_vs_esall() {
    auto y = YsfcFile::parse(load("YAMAHA S90/FOLKIII.S7E"));
    auto a = EsAllFile::parse(load("FOLKIII 30U1.all"));
    auto nv = y.objects("NVC");
    CHECK_EQ(nv.size(), std::size_t(256));
    int same = 0;
    for (std::size_t i = 0; i < nv.size(); ++i)
        if (y.patch(nv[i], PatchKind::NormalVoice).data() == a.patch(i < 128 ? 0x08 : 0x09, i % 128)->data()) ++same;
    CHECK_EQ(same, 256);
    auto dk = y.objects("DVC");
    int dsame = 0;
    for (std::size_t i = 0; i < dk.size(); ++i)
        if (y.patch(dk[i], PatchKind::DrumKit).data() == a.patch(0x28, i)->data()) ++dsame;
    CHECK_EQ(dsame, 32);
    auto pv = y.objects("PVC");
    int psame = 0;
    for (std::size_t i = 0; i < pv.size(); ++i)
        if (y.patch(pv[i], PatchKind::PlgVoice).data() == a.patch(std::uint8_t(0x18 + i / 64), i % 64)->data()) ++psame;
    CHECK_EQ(psame, 192);
}

// --- Rinomina coerente in un file YSFC --------------------------------------------------------

void test_ysfc_bounds() {
    YsfcItem item;
    item.name = "bounds";
    item.data.resize(data_size(PatchKind::NormalVoice));
    Bytes source = build_ysfc(" 8E24", "VOICE", {{"NVC", {item}}});
    auto directory_offset = [&](const char* tag) {
        for (std::size_t p = 0x80; p + 8 <= 0x200; p += 8)
            if (std::string(source.begin() + std::ptrdiff_t(p), source.begin() + std::ptrdiff_t(p + 4)) == tag)
                return std::size_t(read_be32(source, p + 4));
        throw std::runtime_error("YSFC chunk missing in test fixture");
    };
    auto write_be = [](Bytes& bytes, std::size_t p, std::uint32_t value) {
        bytes[p] = std::uint8_t(value >> 24);
        bytes[p + 1] = std::uint8_t(value >> 16);
        bytes[p + 2] = std::uint8_t(value >> 8);
        bytes[p + 3] = std::uint8_t(value);
    };
    const auto entry = directory_offset("ENVC") + 0x20;
    const auto record = directory_offset("DNVC") + 0x20;
    bool threw = false;

    auto badRecord = source;
    write_be(badRecord, entry + 24, std::numeric_limits<std::uint32_t>::max());
    try { (void)YsfcFile::parse(badRecord).objects("NVC"); }
    catch (const FormatError&) { threw = true; }
    CHECK(threw);

    threw = false;
    auto badData = source;
    write_be(badData, entry + 20, 0x40);
    write_be(badData, record + 8, 0xFFFFFFF0);
    try { (void)YsfcFile::parse(badData).objects("NVC"); }
    catch (const FormatError&) { threw = true; }
    CHECK(threw);

    auto f = YsfcFile::parse(source);
    auto o = f.objects("NVC").at(0);
    threw = false;
    o.data_offset = std::numeric_limits<std::size_t>::max();
    try { (void)f.object_data(o); }
    catch (const FormatError&) { threw = true; }
    CHECK(threw);

    threw = false;
    o = f.objects("NVC").at(0);
    o.size = 9;
    try { f.set_object_data(o, Bytes(9)); }
    catch (const FormatError&) { threw = true; }
    CHECK(threw);

    threw = false;
    o = f.objects("NVC").at(0);
    o.entry = std::numeric_limits<std::size_t>::max();
    try { f.set_object_data(o, Bytes(data_size(PatchKind::NormalVoice))); }
    catch (const FormatError&) { threw = true; }
    CHECK(threw);
}

void test_ysfc_rename() {
    auto b = load("FilippoPooh.S7A");
    auto f = YsfcFile::parse(b);
    auto o = f.objects("NVC").at(5);
    auto p = f.patch(o, PatchKind::NormalVoice);
    p.set_name("Rinominata");
    f.set_object_data(o, p.data());
    auto g = YsfcFile::parse(f.serialize());
    auto o2 = g.objects("NVC").at(5);
    CHECK_EQ(o2.name, std::string("Rinominata"));
    CHECK_EQ(g.patch(o2, PatchKind::NormalVoice).name(), std::string("Rinominata"));
    CHECK_EQ(g.serialize().size(), b.size());

    // Nomi leggibili all'inizio dei record di performance, multi e master (verifica dei layout).
    for (auto [tag, kind] : {std::pair{"PFM", PatchKind::Performance}, std::pair{"MLT", PatchKind::Multi},
                             std::pair{"MST", PatchKind::Master}}) {
        auto objs = f.objects(tag);
        CHECK(!objs.empty());
        if (objs.empty()) continue;
        CHECK_EQ(f.object_data(objs[0]).size(), data_size(kind));
        CHECK_EQ(f.patch(objs[0], kind).name(), objs[0].name);
    }
}

// --- Conversioni: stessi risultati della Fase 1 (specifica 03) -------------------------------

int same_sounds(const std::string& from, const std::string& to) {
    auto a = analyze(load(from), from), b = analyze(load(to), to);
    int n = 0;
    for (std::size_t i = 0; i < std::min(a.voices.size(), b.voices.size()); ++i)
        if (sound_key(a.voices[i].voice) == sound_key(b.voices[i].voice)) ++n;
    std::cout << "  " << from << " -> " << n << "/" << a.voices.size() << "\n";
    return n;
}

void test_conversions() {
    const std::string air = "S90 ES Air/AIRS90ESEditor.s7e", orch = "S90 ES Orchestr'ale/OrchAle.s7e",
                      myst = "S90 ES Mystic Spheres/S90 ES MYSTC Spheres.s7e",
                      pop = "Pop Xpanded/Pop Xpanded/S90ES_PopXpanded/POPXPAND.S7A";
    CHECK_EQ(same_sounds("AIR MotifES/AIR.W7E", air), 256);
    CHECK_EQ(same_sounds("S90 ES Orchestr'ale/MO/OrchAle.w7e", orch), 256);
    CHECK_EQ(same_sounds("S90 ES Mystic Spheres/MO6_MO8_Mystic/MYSTC_MO.W7E", myst), 255);
    CHECK_EQ(same_sounds("Pop Xpanded/Pop Xpanded/MO6_MO8_PopXpanded/POPXPAND.M7A", pop), 256);
    CHECK_EQ(same_sounds("S90 ES Mystic Spheres/MOTIF-RACK ES_Mystic/MYSTC_MR.w9e", myst), 256);
    CHECK_EQ(same_sounds("S90 ES Orchestr'ale/Rack Es/OrchAle.w9e", orch), 256);
    CHECK_EQ(same_sounds("AIRRACKES.w9e", air), 249);
    CHECK_EQ(same_sounds("Pop Xpanded/Pop Xpanded/MOTIF-RACK ES/Pop Xpanded.w9e", pop), 127);

    // Come il Voice Editor Yamaha (spec 14): le voci Rack ES convertite sono identiche byte per byte alla
    // versione S90 ES della stessa libreria (F-2, Knob Function); il terzo banco si legge (F-3)
    {
        auto a = analyze(load("S90 ES Mystic Spheres/MOTIF-RACK ES_Mystic/MYSTC_MR.w9e"), "MYSTC_MR.w9e");
        auto b = analyze(load(myst), myst);
        CHECK_EQ(a.voices.size(), std::size_t(384));
        int identical = 0;
        for (std::size_t i = 0; i < 256; ++i) identical += a.voices[i].voice.data() == b.voices[i].voice.data();
        CHECK_EQ(identical, 256);
    }
}

// S90 (.W4E) -> S90 ES (spec 14): ogni record deve dare gli stessi byte del convertitore Yamaha emulato.
// I vettori (voci vere di Breadbut, voci incrociate, voci, drum kit e voci PLG casuali) li genera
// docs/Conversione/gen_vectors_w4e.py.
// Vettori: record d'origine e risultato Yamaha; restituisce quanti per tipo (voce, drum kit, PLG) e quanti uguali.
std::array<std::pair<int, int>, 3> run_vectors(const std::string& file, ClassicModel m) {
    Bytes v = load(file);
    CHECK(v.size() > 4 && std::equal(v.begin(), v.begin() + 4, "S90V"));
    std::array<std::pair<int, int>, 3> r{};
    std::size_t pos = 4;
    while (pos + 1 < v.size()) {
        const int kind = v[pos++];
        const PatchKind pk = kind == 0 ? PatchKind::NormalVoice : kind == 1 ? PatchKind::DrumKit : PatchKind::PlgVoice;
        const std::size_t in = classic_record_size(m, pk);
        ByteView rec(v.data() + pos, in), want(v.data() + pos + in, data_size(pk));
        pos += in + data_size(pk);
        Patch p = kind == 0 ? classic_voice_to_s90es(m, rec) : kind == 1 ? classic_drum_to_s90es(m, rec) : classic_plg_to_s90es(m, rec);
        ++r[std::size_t(kind)].first;
        r[std::size_t(kind)].second += std::equal(p.data().begin(), p.data().end(), want.begin(), want.end());
    }
    return r;
}

void test_conversions_s90() {
    for (auto [file, m] : {std::pair{"Conversione/w4e_vettori.bin", ClassicModel::S90},
                           std::pair{"Conversione/w2e_vettori.bin", ClassicModel::Motif}}) {
        auto r = run_vectors(file, m);
        CHECK(r[0].first >= 2000 && r[1].first >= 190 && r[2].first >= 2300);
        for (auto [n, same] : r) CHECK_EQ(same, n);
    }
    {
        auto r = run_vectors("Conversione/w6e_vettori.bin", ClassicModel::MotifRack);
        CHECK(r[0].first >= 2800 && r[1].first >= 250 && r[2].first >= 1000);
        for (auto [n, same] : r) CHECK_EQ(same, n);
        auto f = ClassicEditorFile::parse(load("B_sKnees.W6E"));
        CHECK(f.model == ClassicModel::MotifRack && f.voices.size() == 256 && f.drums.size() == 32 && f.plg.size() == 128);
        CHECK(f.voices[128].name() == "Dave's B3");
    }
    auto f = ClassicEditorFile::parse(load("breadbut.w4e"));
    CHECK(f.voices.size() == 128 && f.drums.size() == 16 && f.plg.size() == 192);
    auto g = ClassicEditorFile::parse(load("Conversione/reali/VINTGCL.W2E"));
    CHECK(g.model == ClassicModel::Motif && g.voices.size() == 128);
}

// Vettori da file veri della raccolta (12 .w4e, 2 .W2E) e coppie con la versione
// .S7E che gli autori hanno distribuito: voci e drum kit identici, abbinati per nome.
void test_conversions_s90_real() {
    int n = 0, same = 0;
    for (auto [file, m] : {std::pair{"Conversione/w4e_reali.bin", ClassicModel::S90},
                           std::pair{"Conversione/w2e_reali.bin", ClassicModel::Motif}})
        for (auto [k, s] : run_vectors(file, m)) n += k, same += s;
    // file veri di S90 e Motif (Voice Editor, Voice, All), ogni record diverso una volta sola; i record dei file
    // All e Voice messi in un file del Voice Editor e convertiti da Yamaha (docs/Conversione/real_check2.py)
    CHECK_EQ(n, 1227 + 1002);
    CHECK_EQ(same, n);
    // All e Voice: stessi record del file del Voice Editor
    auto e = ClassicEditorFile::parse(load("Conversione/reali/VINTGS90.W4E"));
    auto a = ClassicEditorFile::parse(load("Conversione/reali/VINTGS90.W4A"));
    CHECK(a.model == ClassicModel::S90 && a.voices.size() == 128 && a.drums.size() == 16 && a.plg.size() == 192);
    bool same_all = true;
    for (std::size_t i = 0; i < 128; ++i) same_all = same_all && a.voices[i].data() == e.voices[i].data();
    for (std::size_t i = 0; i < 16; ++i) same_all = same_all && a.drums[i].data() == e.drums[i].data();
    CHECK(same_all);
    auto w2a = ClassicEditorFile::parse(load("Conversione/reali/KEYFAX_1.W2A"));
    auto w2v = ClassicEditorFile::parse(load("Conversione/reali/BSKNEES.W2V"));
    CHECK(w2a.model == ClassicModel::Motif && w2a.voices.size() == 128 && w2v.voices.size() == 128);
    // wb1.w4e ha un byte in più in fondo: si legge lo stesso
    CHECK(ClassicEditorFile::looks_like(load("Conversione/reali/wb1.w4e")));
    struct Pair { const char* file; const char* s7e; int voices, drums; };
    const Pair pairs[] = {
        {"Conversione/reali/davesgtr.w4e", "YAMAHA S90/DAVESGTR.S7E", 128, 16},
        {"Conversione/reali/MoTOWN100.w4e", "YAMAHA S90/TOWN.S7E", 128, 16},
        {"Conversione/reali/meatpot.w4e", "YAMAHA S90/MEAT&POT.S7E", 128, 16},
        {"Conversione/reali/MoFolksII.w4e", "YAMAHA S90/FOLKII.S7E", 128, 16},
        {"Conversione/reali/wb2.w4e", "YAMAHA S90/WB2.S7E", 128, 16},
        // Motif Rack: tutte le 256 voci e i 32 drum kit; la versione Motif (.W2V) ha le stesse 128 voci
        {"B_sKnees.W6E", "Conversione/S90 ES B_sKnees.s7e", 256, 32},
        {"Conversione/reali/BSKNEES.W2V", "Conversione/S90 ES B_sKnees.s7e", 128, 0}};
    for (const auto& pr : pairs) {
        auto f = ClassicEditorFile::parse(load(pr.file));
        auto lib = library::library_from_ysfc(YsfcFile::parse(load(pr.s7e)));
        std::multimap<std::string, Bytes> es;
        for (std::uint8_t code : {std::uint8_t(0x08), std::uint8_t(0x09), std::uint8_t(0x28)})
            for (int i = 0; i < 128; ++i)
                if (auto sl = lib.slot({code, i}); sl.patch) es.emplace(sl.patch->name(), sl.patch->data());
        auto has = [&](const Patch& p) {
            auto r = es.equal_range(p.name());
            for (auto it = r.first; it != r.second; ++it)
                if (it->second == p.data()) return true;
            return false;
        };
        int voices = 0, drums = 0;
        for (const auto& p : f.voices) voices += has(p);
        for (const auto& p : f.drums) drums += has(p);
        CHECK_EQ(voices, pr.voices);
        if (pr.drums) CHECK_EQ(drums, pr.drums);
    }
}

// --- Riconoscimento ----------------------------------------------------------------------------

void test_detect() {
    CHECK(analyze(load("FilippoPooh.S7A"), "FilippoPooh.S7A").compat == Compatibility::NativeS90ES);
    CHECK(analyze(load("80S_PR.W7A"), "80S_PR.W7A").compat == Compatibility::Adaptable);
    CHECK(analyze(load("80S_PR.W8A"), "80S_PR.W8A").compat == Compatibility::NotCompatible);
    CHECK(analyze(load("G_BENDS1.W3G"), "G_BENDS1.W3G").compat == Compatibility::NotCompatible);
    CHECK(analyze(load("DX Easy Edit.LSO"), "DX Easy Edit.LSO").compat == Compatibility::NotCompatible);
    CHECK(analyze(load("ES Pre123+Dr1-32.X0V"), "ES Pre123+Dr1-32.X0V").compat == Compatibility::NotCompatible);
    CHECK(analyze(load("STAGE_90.all"), "STAGE_90.all").compat == Compatibility::NativeS90ES);
    CHECK(analyze(load("breadbut.w4e"), "breadbut.w4e").compat == Compatibility::Adaptable);
    CHECK(analyze(load("breadbut.w4e"), "breadbut.w4e").voices.size() == 128);
}



// Senza file di esempio (repository pubblico): un file YSFC costruito qui si rilegge e si riscrive identico
void test_ysfc_synthetic() {
    YsfcItem voice;
    voice.name = "Synth";
    voice.category = 5;
    voice.data.assign(data_size(PatchKind::NormalVoice), 0x11);
    YsfcItem kit;
    kit.name = "Kit";
    kit.data.assign(data_size(PatchKind::DrumKit), 0x22);
    Bytes b = build_ysfc(" 8E24", "VOICE", {{"NVC", {voice}}, {"DVC", {kit}}});
    auto f = YsfcFile::parse(b);
    CHECK(f.model() == YsfcModel::S90ES);
    CHECK_EQ(f.file_type(), std::string("VOICE"));
    CHECK_EQ(f.objects("NVC").size(), std::size_t(1));
    CHECK_EQ(f.objects("DVC").size(), std::size_t(1));
    CHECK(f.serialize() == b);
    CHECK(build_ysfc(f.model_code(), f.file_type(), ysfc_groups(f), ysfc_root_id(f)) == b);
}

}  // namespace

int main(int argc, char** argv) {
    ex = argc > 1 ? argv[1] : "Example Files";
    // I file di esempio sono di terze parti e restano nel repository interno: senza, girano solo
    // le verifiche che costruiscono i dati da sé.
    const bool have_examples = fs::is_directory(ex);
    struct Test { const char* name; void (*fn)(); bool needs_files; };
    const Test tests[] = {
        {"SysEx e layout", test_sysex, false},
        {"File SysEx di patch", test_sysex_file, false},
        {"YSFC: costruzione e rilettura sintetica", test_ysfc_synthetic, false},
        {"YSFC: limiti degli oggetti", test_ysfc_bounds, false},
        {"YSFC: riscrittura", test_ysfc_roundtrip, true},
        {"YSFC: costruzione da zero", test_ysfc_build, true},
        {".all", test_esall, true},
        {"YSFC e .all a confronto", test_ysfc_vs_esall, true},
        {"YSFC: rinomina", test_ysfc_rename, true},
        {"Conversioni", test_conversions, true},
        {"Conversione S90 (.W4E)", test_conversions_s90, true},
        {"Conversione S90 (.W4E), file veri", test_conversions_s90_real, true},
        {"Riconoscimento", test_detect, true},
    };
    int skipped = 0;
    for (const auto& t : tests) {
        if (t.needs_files && !have_examples) {
            ++skipped;
            continue;
        }
        std::cout << "== " << t.name << "\n";
        try {
            t.fn();
        } catch (const std::exception& e) {
            ++failures;
            std::cerr << "  ECCEZIONE: " << e.what() << "\n";
        }
    }
    if (skipped) std::cout << "(file di esempio assenti in " << ex << ": " << skipped << " gruppi saltati)\n";
    std::cout << checks << " verifiche, " << failures << " fallite\n";
    return failures ? 1 : 0;
}
