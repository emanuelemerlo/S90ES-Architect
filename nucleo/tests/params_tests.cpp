// Test del catalogo dei parametri come dati: completezza, posizioni nei dati, codifica,
// testi dei valori, coerenza con voci reali e con il Parameter Change del simulatore.
#include "s90es/catalog.hpp"
#include "s90es/detect.hpp"
#include "s90es/params.hpp"
#include "s90es/convert.hpp"
#include "s90es/simulator.hpp"

#include <algorithm>
#include <iostream>
#include <map>
#include <set>

using namespace s90es;
using namespace s90es::params;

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

}  // namespace

int main(int argc, char** argv) {
    // Completezza
    CHECK(all().size() > 1200);
    CHECK(find("41xx03") && std::string(find("41xx03")->name) == "Wave");
    CHECK(find("43xx01") && find("43xx01")->size == 2 && find("43xx01")->def == 160);
    CHECK(!find("FFFFFF"));
    CHECK(by_area(Area::VoiceElement).size() > 100);
    CHECK(!table("WaveList").empty() && table("WaveList").size() > 1900);
    CHECK(instances(Area::MultiPart).size() == 19);
    CHECK(instances(Area::DrumKey).size() == 73);

    // Effetti come li memorizza lo strumento (prova del 23/12/2026): Warm Room usa i parametri 1-9,
    // High Ratio (7) e Low Ratio (8) partono da 1; il 10 non serve e va a 0
    {
        auto v = default_patch(PatchKind::NormalVoice, "Fx");
        set(v, *find("400100"), 0, 152);
        set(v, *find("40010E"), 0, 0);      // Parameter 7
        set(v, *find("400114"), 0, 3);      // Parameter 10
        set(v, *find("400102"), 0, 20);     // Parameter 1, nell'intervallo
        const int n = conform_effects(v);
        CHECK(n >= 2);
        CHECK(get(v, *find("40010E"), 0) == 1);
        CHECK(get(v, *find("400114"), 0) == 0);
        CHECK(get(v, *find("400102"), 0) == 20);
        CHECK(conform_effects(v) == 0);     // già a posto
    }
    // Prova del 27/12/2026 (memoria completa rimandata): il Dry/Wet del Master Effect resta, il Release
    // di Wah+Dist+Delay va da 52 a 67, l'EQ delle parti PLG lo strumento lo porta nei limiti
    {
        auto pf = default_patch(PatchKind::Performance, "Fx");
        set(pf, *find("301100"), 0, 328);   // Master Effect: Control Delay
        set(pf, *find("301114"), 0, 64);    // Parameter 10: Dry/Wet
        set(pf, *find("31xx2E"), 0x60, 0);  // Low Freq della parte PLG1, come la rilegge lo strumento
        set(pf, *find("31xx30"), 0x60, 0);
        set(pf, *find("31xx38"), 0x60, 0);
        conform_effects(pf);
        CHECK(get(pf, *find("31xx38"), 0x60) == 32);
        CHECK(get(pf, *find("301114"), 0) == 64);
        CHECK(get(pf, *find("31xx2E"), 0x60) == 46);
        CHECK(get(pf, *find("31xx30"), 0x60) == 32);
        CHECK(conform_effects(pf) == 0);
        auto v = default_patch(PatchKind::NormalVoice, "Wah");
        set(v, *find("400300"), 0, 1600);   // Insertion A: Wah+Distortion+Delay
        set(v, *find("40031C"), 0, 57);     // Parameter 14: Release
        conform_effects(v);
        CHECK(get(v, *find("40031C"), 0) == 57);
        set(v, *find("40031C"), 0, 15);
        conform_effects(v);
        CHECK(get(v, *find("40031C"), 0) == 52);
    }

    // Ogni parametro delle patch trova il suo posto nei dati per ogni istanza (a parte i blocchi
    // non presenti nei dump, che si contano)
    std::map<Area, int> missing, total;
    for (const auto& p : all()) {
        if (!patch_kind(p.area)) continue;
        for (int i : instances(p.area)) {
            ++total[p.area];
            if (!offset(p, i)) ++missing[p.area];
        }
    }
    CHECK(missing[Area::VoiceCommon] == 0);
    CHECK(missing[Area::VoiceElement] == 0);
    CHECK(missing[Area::DrumCommon] == 0);
    CHECK(missing[Area::DrumKey] == 0);
    CHECK(missing[Area::PerformancePart] == 0);
    CHECK(missing[Area::MultiPart] == 0);
    CHECK(missing[Area::MasterZone] == 0);
    for (const auto& [a, n] : missing)
        if (n) std::cout << "  area " << int(a) << ": " << n << "/" << total[a] << " posizioni fuori dai dati del Bulk Dump\n";

    // Lettura, scrittura e codifica
    Patch v(PatchKind::NormalVoice, Bytes(data_size(PatchKind::NormalVoice)));
    const auto& cutoff = *find("43xx01");
    set(v, cutoff, 2, 200);
    CHECK(get(v, cutoff, 2) == 200);
    CHECK(get(v, cutoff, 1) == 0);
    CHECK(encode(cutoff, 200) == (Bytes{0x01, 0x48}));
    CHECK(address(cutoff, 2) == (Address{0x43, 0x02, 0x01}));
    const auto& pan = *find("41xx08");
    CHECK(display(pan, 64) == "C" && display(pan, 1) == "L63" && display(pan, 127) == "R63");
    CHECK(display(*find("41xx0C"), 60) == "C3" && display(*find("41xx0C"), 0) == "C-2");
    CHECK(display(*find("400005"), 66) == "+2" && display(*find("400005"), 64) == "0" && display(*find("400005"), 60) == "-4");  // PB Upper: offset -64, «+» come sullo strumento
    const auto& wave = *find("41xx03");
    CHECK(minimum(wave) >= 0 && maximum(wave) > 1900);
    CHECK(std::string(display(wave, 128)).find("Or") != std::string::npos);
    const auto& mode = *find("400003");
    CHECK(display(mode, 0) == "mono" && display(mode, 1) == "poly");

    // Coerenza con voci reali: i valori stanno nel range dichiarato (solo con i file di esempio)
    if (argc > 1 && std::filesystem::is_directory(catalog::from_utf8(argv[1]))) {
        int voices = 0, values = 0, outside = 0;
        std::map<std::string, int> out_by_param;
        for (const auto& e : std::filesystem::directory_iterator(catalog::from_utf8(argv[1]))) {
            if (!e.is_regular_file() || voices > 600) continue;
            auto info = analyze(catalog::read_path(e.path()), catalog::utf8(e.path().filename()));
            if (info.compat != Compatibility::NativeS90ES) continue;
            for (const auto& x : info.voices) {
                ++voices;
                for (const auto* p : by_area(Area::VoiceCommon)) {
                    if (p->control == Control::Text || std::string_view(p->table).size()) continue;
                    int val = get(x.voice, *p, 0);
                    ++values;
                    if (val < p->min || val > p->max) {
                        ++outside;
                        ++out_by_param[p->id];
                    }
                }
                for (const auto* p : by_area(Area::VoiceElement))
                    for (int el = 0; el < 4; ++el) {
                        if (p->control == Control::Text || std::string_view(p->table).size()) continue;
                        int val = get(x.voice, *p, el);
                        ++values;
                        if (val < p->min || val > p->max) {
                            ++outside;
                            ++out_by_param[p->id];
                        }
                    }
            }
        }
        std::cout << "  voci native: " << voices << ", valori controllati: " << values << ", fuori range: " << outside << "\n";
        for (const auto& [id, n] : out_by_param)
            if (n > voices / 10) std::cout << "    " << id << " " << find(id)->name << ": " << n << "\n";
        CHECK(voices > 100);
        CHECK(outside * 100 < values);  // meno dell'1%: i casi si annotano come "da verificare"
    }

    // Parameter Change: il simulatore scrive nello stesso punto in cui set() legge
    midi::Simulator sim;
    midi::Service svc(sim);
    midi::Settings s;
    s.in = s.out = midi::Simulator::kPortName;
    svc.configure(s, 0);
    for (int t = 5; t < 100; t += 5) svc.poll(t);
    CHECK(svc.online());
    int ok = 0, tried = 0;
    for (const auto* p : by_area(Area::VoiceElement)) {
        for (int el : {0, 3}) {
            if (!offset(*p, el)) continue;
            int value = std::clamp((p->min + p->max) / 2, 0, p->size == 2 ? 16383 : 127);
            ++tried;
            svc.parameter_change(address(*p, el), encode(*p, value));
            ok += get(sim.edit_buffer(PatchKind::NormalVoice), *p, el) == value;
        }
    }
    CHECK(tried > 200 && ok == tried);

    // Effetti: il «Parameter N» di un blocco prende nome e intervallo dal tipo scelto
    {
        const auto* rp1 = find("400102");  // Reverb Parameter 1 della voce
        auto slot = rp1 ? effect_slot(*rp1) : std::nullopt;
        CHECK(slot && std::string_view(slot->type->id) == "400100" && slot->index == 1 && !slot->insertion);
        const int hall1 = (0x01 << 7) | 0x00;
        const auto* e = effect_param(hall1, 1, false);
        CHECK(e && std::string_view(e->title) == "Reverb Time" && std::string_view(e->table) == "TABLE_4" && e->max == 69);
        CHECK(!table("TABLE_4").empty());
        // Guadagno dell'EQ: 52-76 mostrato da -12 a +12 dB
        int gains = 0;
        for (const auto& t : table("INSFX_TYPES"))
            for (int i = 1; i <= 16; ++i)
                if (const auto* g = effect_param(t.code, i, true); g && std::string_view(g->title) == "Low Gain" && g->offset == -64) {
                    CHECK(effect_display(*g, 66) == "+2 dB" && effect_display(*g, 52) == "-12 dB" && effect_display(*g, 64) == "0 dB");
                    ++gains;
                }
        CHECK(gains > 0);
        CHECK(effect_param(hall1, 10, false) == nullptr);    // Dry/Wet: solo come Insertion
        CHECK(effect_param(hall1, 10, true) != nullptr);
        const auto* ia = find("400302");  // Insertion-A Parameter 1
        auto islot = ia ? effect_slot(*ia) : std::nullopt;
        CHECK(islot && islot->insertion && islot->index == 1);
        CHECK(!effect_slot(*find("400100")));                // il Type non è un parametro dell'effetto
        CHECK(find("400122") && !effect_slot(*find("400122")));   // Reverb Return: dopo i 16 parametri
        // Tutti i blocchi con tipo hanno 16 parametri riconosciuti, in ogni area
        int slots = 0;
        for (const auto& q : all()) slots += effect_slot(q).has_value();
        CHECK(slots == 16 * 19);   // Reverb, Chorus, Insertion A/B, Master Effect di System, Performance, Multi, Voice, Drum
        // Ogni tipo che compare nelle tabelle dei tipi ha la sua descrizione
        int missingEffectTypes = 0;
        for (const char* t : {"REVERB_TYPES", "CHORUS_TYPES", "INSFX_TYPES", "MASTER_FX_TYPES"})
            for (const auto& effectType : table(t))
                missingEffectTypes += effectType.code != 0 && effect_type(effectType.code) == nullptr;  // 0 = Off/Thru
        CHECK(missingEffectTypes == 0);
        // Le tabelle usate dagli effetti esistono tutte
        int badTables = 0;
        for (const char* t : {"REVERB_TYPES", "CHORUS_TYPES", "INSFX_TYPES", "MASTER_FX_TYPES"})
            for (const auto& effectType : table(t))
                if (effect_type(effectType.code))
                    for (int i = 1; i <= 16; ++i)
                        if (const auto* ep = effect_param(effectType.code, i, true); ep && *ep->table && std::string_view(ep->table) != "PAN" &&
                                                                         table(ep->table).empty())
                            ++badTables;
        CHECK(badTables == 0);
        // Il minimo e il massimo di ogni parametro con tabella hanno una voce nella tabella
        int outside = 0;
        for (const char* t : {"REVERB_TYPES", "CHORUS_TYPES", "INSFX_TYPES", "MASTER_FX_TYPES"})
            for (const auto& effectType : table(t))
                for (int i = 1; i <= 16; ++i)
                    if (const auto* ep = effect_param(effectType.code, i, true); ep && *ep->table && std::string_view(ep->table) != "PAN") {
                        bool lo = false, hi = false;
                        for (const auto& x : table(ep->table)) { lo |= x.code == ep->min; hi |= x.code == ep->max; }
                        outside += !(lo && hi);
                    }
        CHECK(outside == 0);
    }
    // Tabelle «codice,etichetta» con codici decimali (Data List: Filter Type 00-15 esadecimale = 0-21)
    {
        auto f = table("FILTERS");
        CHECK(!f.empty() && f.back().code == 21 && std::string_view(f.back().label) == "thru");
        bool bpfw = false;
        for (const auto& filter : f) bpfw |= filter.code == 10 && std::string_view(filter.label) == "BPFw";
        CHECK(bpfw);
        auto src = table("CTRL_SRC");
        CHECK(src.size() > 2 && src[2].code == 3 && std::string_view(src[2].label) == "AT");
    }

    // Validazione del catalogo generato (revisione architetturale §3.2): un catalogo rovinato
    // deve far fallire la build, non l'editor. Range ordinati, tabelle esistenti e con voci,
    // byte dentro i dati della patch, identificativi unici.
    {
        std::set<std::string> ids;
        int bad = 0;
        for (const auto& p : all()) {
            const std::string id(p.id);
            if (!ids.insert(id).second) { ++bad; std::cout << "  doppione " << id << "\n"; }
            if (p.min > p.max) { ++bad; std::cout << "  range " << id << "\n"; }
            const bool native = std::string_view(p.datalist).find("Native") != std::string_view::npos;  // blocchi PLG
            if (p.size < 1 || (p.size > 4 && !native)) { ++bad; std::cout << "  dimensione " << id << "\n"; }
            const std::string_view tb(p.table);
            const bool formatter = tb == "PAN" || tb == "NOTENAME" || tb == "BankNo";  // valori calcolati (patch, banco), non tabelle
            if (!tb.empty() && !formatter && tb.rfind("inline:", 0) != 0 && table(p.table).empty()) {
                ++bad;
                std::cout << "  tabella mancante " << id << " " << p.table << "\n";
            }
            if (p.def != kNoDefault && (p.def < p.min || p.def > p.max) && p.control != Control::Reserved) {
                ++bad;
                std::cout << "  predefinito fuori range " << id << "\n";
            }
            if (const auto k = patch_kind(p.area))
                for (int i : instances(p.area))
                    if (auto o = offset(p, i); o && *o + std::size_t(p.size) > data_size(*k)) {
                        ++bad;
                        std::cout << "  fuori dai dati " << id << "\n";
                        break;
                    }
        }
        CHECK(bad == 0);
    }

    // Dati veri dello strumento (prove del 4/12/2026)
    {
        // Detune delle parti: due byte da 4 bit, 0 Hz = 08 00
        auto perf = default_patch(PatchKind::Performance, "Test");
        const auto& det = *find("31xx10");
        CHECK(nibbles(det) && get(perf, det, 0) == 128);
        auto o = *offset(det, 0);
        CHECK(perf.data()[o] == 0x08 && perf.data()[o + 1] == 0x00);
        perf.data()[o] = 0x07;  // -1.0 Hz arriva come 07 06
        perf.data()[o + 1] = 0x06;
        CHECK(get(perf, det, 0) == 118 && display(det, 118) == "-1.0");
        set(perf, det, 0, 140);
        CHECK(perf.data()[o] == 0x08 && perf.data()[o + 1] == 0x0C && encode(det, 140) == (Bytes{0x08, 0x0C}));

        // Byte di bit: Receive Switch della parte (31 pp 1F) = 124, bit 2-6 accesi
        const auto& rcv = *find("31xx1F");
        const auto& pb = *find("31xx1F.6");
        const auto& arp = *find("31xx1F.1");
        CHECK(rcv.control == Control::Reserved && has_bits(rcv) && pb.mask == 0x40);
        set(perf, rcv, 1, 124);
        CHECK(get(perf, pb, 1) == 1 && get(perf, arp, 1) == 0);
        set(perf, arp, 1, 1);
        CHECK(get(perf, rcv, 1) == 126 && stored(perf, arp, 1) == (Bytes{126}));
        set(perf, pb, 1, 0);
        CHECK(get(perf, rcv, 1) == 62);

        // Zone del master: canale nei bit 0-3, MIDI bit 4, TG bit 5 (48 = canale 1, MIDI e TG accesi)
        auto mst = default_patch(PatchKind::Master, "Test");
        set(mst, *find("32xx00"), 0, 48);
        CHECK(get(mst, *find("32xx00.0"), 0) == 0 && get(mst, *find("32xx00.4"), 0) == 1 && get(mst, *find("32xx00.5"), 0) == 1);
        set(mst, *find("32xx00.0"), 0, 9);
        CHECK(get(mst, *find("32xx00"), 0) == 57 && display(*find("32xx00.0"), 9) == "10");
        CHECK(display(*find("330012"), 7) == "Volume");

        // Guadagni dell'EQ che il tipo non usa: lo strumento li lascia a 0, non sono dati sbagliati
        auto v = default_patch(PatchKind::NormalVoice, "Test");
        const auto& type = *find("44xx00");
        const auto& lo = *find("44xx04");
        const auto& hi = *find("44xx07");
        set(v, type, 0, 2);  // Boost6
        set(v, lo, 0, 0);
        set(v, hi, 0, 0);
        CHECK(!relevant(v, lo, 0) && !relevant(v, hi, 0));
        set(v, type, 0, 1);  // P.EQ: solo il primo guadagno
        CHECK(relevant(v, lo, 0) && !relevant(v, hi, 0));
        CHECK(relevant(v, *find("44xx01"), 0) && relevant(v, *find("44xx02"), 0) && !relevant(v, *find("44xx05"), 0));
        set(v, type, 0, 2);
        CHECK(count_out_of_range(v) == 0 && !relevant(v, *find("44xx02"), 0) && !relevant(v, *find("44xx01"), 0));
        // Lo strumento azzera i byte non usati: l'impronta del suono non li conta
        auto w = v;
        set(w, *find("44xx02"), 0, 120);
        CHECK(w.data() != v.data() && sound_key(w) == sound_key(v));
    }

    std::cout << (failures ? "ERRORI: " : "Tutte le verifiche superate: ") << (checks - failures) << "/" << checks
              << "\n";
    return failures ? 1 : 0;
}
