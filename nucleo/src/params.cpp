#include "s90es/params.hpp"

#include <cstdio>

#include "s90es/midi.hpp"

#include <algorithm>
#include <map>

namespace s90es::params {

namespace {

struct Table {
    const char* name;
    const Value* values;
    std::size_t count;
};

#include "params_data.inc"

}  // namespace

std::span<const Param> all() { return {kParams, sizeof kParams / sizeof kParams[0]}; }

const Param* find(std::string_view id) {
    for (const auto& p : all())
        if (id == p.id) return &p;
    return nullptr;
}

std::vector<const Param*> by_area(Area a) {
    std::vector<const Param*> v;
    for (const auto& p : all())
        if (p.area == a) v.push_back(&p);
    return v;
}

std::span<const Value> table(std::string_view name) {
    for (const auto& t : kTables)
        if (name == t.name) return {t.values, t.count};
    return {};
}

std::vector<int> instances(Area a) {
    std::vector<int> v;
    auto range = [&](int from, int to) {
        for (int i = from; i <= to; ++i) v.push_back(i);
    };
    switch (a) {
        case Area::VoiceElement: range(0, 3); break;
        case Area::DrumKey: range(0x00, 0x48); break;
        case Area::PerformancePart: range(0, 3); range(0x60, 0x62); break;
        case Area::MultiPart: range(0, 15); range(0x60, 0x62); break;
        case Area::MasterZone: range(0, 3); break;
        case Area::PerformanceAudio: case Area::MultiAudio: range(0x40, 0x44); break;
        default: v.push_back(0); break;
    }
    return v;
}

std::optional<PatchKind> patch_kind(Area a) {
    switch (a) {
        case Area::VoiceCommon: case Area::VoiceElement: return PatchKind::NormalVoice;
        case Area::DrumCommon: case Area::DrumKey: return PatchKind::DrumKit;
        case Area::PlgVoice: return PatchKind::PlgVoice;
        case Area::PerformanceCommon: case Area::PerformancePart: case Area::PerformanceAudio: return PatchKind::Performance;
        case Area::MultiCommon: case Area::MultiPart: case Area::MultiAudio: return PatchKind::Multi;
        case Area::MasterCommon: case Area::MasterZone: return PatchKind::Master;
        default: return std::nullopt;
    }
}

Address address(const Param& p, int instance) {
    return {p.hi, std::uint8_t(p.per_instance ? instance : p.mid), p.lo};
}

std::optional<std::size_t> offset(const Param& p, int instance) {
    auto l = midi::locate(address(p, instance));
    if (!l) return std::nullopt;
    auto k = patch_kind(p.area);
    if (!k || l->first != *k) return std::nullopt;
    if (l->second + p.size > data_size(*k)) return std::nullopt;
    return l->second;
}

// Detune delle parti (31/37 pp 10): due byte da 4 bit, «1st bit3-0 → bit7-4, 2nd bit3-0 → bit3-0»
// (Data List). Verificato sui dati dello strumento: il valore centrale arriva come 08 00.
bool nibbles(const Param& p) { return p.size == 2 && std::string_view(p.datalist) == "Detune MSB"; }

int raw(const Patch& patch, const Param& p, int instance) {
    auto o = offset(p, instance);
    if (!o || patch.kind() != *patch_kind(p.area)) return 0;
    const auto& d = patch.data();
    if (p.size == 2) return nibbles(p) ? ((d[*o] & 0x0F) << 4) | (d[*o + 1] & 0x0F) : (d[*o] << 7) | d[*o + 1];
    return d[*o];
}

int get(const Patch& patch, const Param& p, int instance) {
    const int v = raw(patch, p, instance);
    return p.mask ? (v & p.mask) >> p.shift : v;
}

Bytes stored(const Patch& patch, const Param& p, int instance) {
    auto o = offset(p, instance);
    if (!o || patch.kind() != *patch_kind(p.area)) return encode(p, 0);
    const auto& d = patch.data();
    return Bytes(d.begin() + std::ptrdiff_t(*o), d.begin() + std::ptrdiff_t(*o + p.size));
}

void set(Patch& patch, const Param& p, int instance, int value) {
    auto o = offset(p, instance);
    if (!o || patch.kind() != *patch_kind(p.area)) return;
    if (p.mask) {
        Param whole = p;
        whole.mask = 0;
        whole.shift = 0;
        const int v = (raw(patch, p, instance) & ~int(p.mask)) | ((value << p.shift) & p.mask);
        set(patch, whole, instance, v);
        return;
    }
    auto& d = patch.data();
    if (p.size == 2) {
        const auto b = encode(p, value);
        d[*o] = b[0];
        d[*o + 1] = b[1];
    } else {
        value = std::clamp(value, 0, 127);
        d[*o] = std::uint8_t(value);
    }
}

Bytes encode(const Param& p, int value) {
    if (p.size == 2 && nibbles(p)) {
        value = std::clamp(value, 0, 255);
        return {std::uint8_t(value >> 4), std::uint8_t(value & 0x0F)};
    }
    value = std::clamp(value, 0, p.size == 2 ? 16383 : 127);
    if (p.size == 2) return {std::uint8_t(value >> 7), std::uint8_t(value & 0x7F)};
    return {std::uint8_t(value)};
}

int minimum(const Param& p) {
    auto t = table(p.table);
    if (!t.empty()) {
        int m = t[0].code;
        for (const auto& v : t) m = std::min(m, v.code);
        return m;
    }
    return p.min;
}

int maximum(const Param& p) {
    auto t = table(p.table);
    if (!t.empty()) {
        int m = t[0].code;
        for (const auto& v : t) m = std::max(m, v.code);
        return m;
    }
    return p.max;
}

std::string display(const Param& p, int value) {
    const std::string_view t = p.table;
    if (t == "NOTENAME") {
        static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return std::string(names[value % 12]) + std::to_string(value / 12 - 2);  // C3 = 60, come lo strumento
    }
    if (t == "PAN") {
        int v = value - 64;
        if (value == 0) return "rnd";
        return v == 0 ? "C" : (v < 0 ? "L" + std::to_string(-v) : "R" + std::to_string(v));
    }
    for (const auto& v : table(p.table))
        if (v.code == value) return v.label;
    if (p.control == Control::Switch) return value ? "on" : "off";
    // Con lo zero al centro il «+» dice anche lo scostamento dallo zero, come sul display dello strumento
    const int shown = value + p.display_offset;
    return (p.display_offset < 0 && shown > 0 ? "+" : "") + std::to_string(shown);
}

// ---- Effetti ----

std::optional<EffectSlot> effect_slot(const Param& p) {
    // Parametri a due byte agli indirizzi 02, 04 ... 20 del blocco, con il Type all'inizio del blocco
    if (p.size != 2 || p.lo < 0x02 || p.lo > 0x20 || (p.lo & 1) || p.control == Control::List) return std::nullopt;
    for (const auto& t : all()) {
        if (t.area != p.area || t.hi != p.hi || t.mid != p.mid || t.lo != 0x00 || t.per_instance != p.per_instance) continue;
        const std::string_view tab(t.table);
        if (tab.size() < 6 || tab.substr(tab.size() - 6) != "_TYPES") return std::nullopt;
        // Il Master Effect è un effetto a sé come le Insertion: ha anche il Dry/Wet (lo strumento lo tiene,
        // fra 1 e 127; prova del 27/12/2026: inviato 0, riletto 1)
        return EffectSlot{&t, p.lo / 2, tab == "INSFX_TYPES" || tab == "MASTER_FX_TYPES"};
    }
    return std::nullopt;
}

const EffectType* effect_type(int code) {
    for (const auto& t : kFxTypes)
        if (t.code == code) return &t;
    return nullptr;
}

const EffectParam* effect_param(int type_code, int index, bool insertion) {
    const auto* t = effect_type(type_code);
    if (!t) return nullptr;
    for (int i = t->first; i < t->first + t->count; ++i) {
        const auto& e = kFxParams[i];
        if (e.index == index && (insertion || !e.insertion_only)) return &e;
    }
    return nullptr;
}

int conform_effects(Patch& patch) {
    int changed = 0;
    for (const auto& prm : all()) {
        if (patch_kind(prm.area) != patch.kind()) continue;
        const auto slot = effect_slot(prm);
        if (!slot) continue;
        auto insts = prm.per_instance ? instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            const auto o = offset(prm, i);
            if (!o || *o + prm.size > patch.data().size()) continue;
            const int code = get(patch, *slot->type, i);
            if (!effect_type(code)) continue;
            const int v = get(patch, prm, i);
            const auto* e = effect_param(code, slot->index, slot->insertion);
            const int want = e ? std::clamp(v, e->min, e->max) : 0;
            if (want != v) {
                set(patch, prm, i, want);
                ++changed;
            }
        }
    }
    // EQ delle parti PLG della performance (31 6x 2E-3B): lette dallo strumento sono a 0, ma quando riceve la
    // performance lo strumento porta frequenze e guadagni al minimo (prova del 27/12/2026, 128 performance)
    if (patch.kind() == PatchKind::Performance) {
        for (const auto& prm : all()) {
            if (prm.area != Area::PerformancePart || prm.lo < 0x2E || prm.lo > 0x3B || prm.control == Control::Reserved) continue;
            for (int i : instances(prm.area)) {
                if (i < 0x60) continue;
                const auto o = offset(prm, i);
                if (!o || *o + prm.size > patch.data().size()) continue;
                const int v = get(patch, prm, i);
                const int want = std::clamp(v, prm.min, prm.max);  // i limiti del parametro, non della tabella delle frequenze
                if (want != v) {
                    set(patch, prm, i, want);
                    ++changed;
                }
            }
        }
    }
    return changed;
}

std::string effect_display(const EffectParam& e, int value) {
    std::string out;
    if (*e.table) {
        Param p{};
        p.table = e.table;
        p.min = e.min;
        p.max = e.max;
        out = display(p, value);
    } else {
        const double v = double(value + e.offset) * e.multi / e.divide;
        char b[32];
        if (e.divide > 1) std::snprintf(b, sizeof b, e.divide >= 100 ? "%.2f" : "%.1f", v);
        else std::snprintf(b, sizeof b, "%s%d", e.offset < 0 && v > 0 ? "+" : "", int(v));
        out = b;
    }
    if (*e.unit) out += std::string(" ") + e.unit;
    return out;
}

}  // namespace s90es::params

namespace s90es::params {

Patch default_patch(PatchKind k, const std::string& name) {
    Patch p(k, Bytes(data_size(k), 0));
    for (const auto& prm : all()) {
        if (patch_kind(prm.area) != k || effect_slot(prm)) continue;
        auto insts = prm.per_instance ? instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!offset(prm, i)) continue;
            int v = prm.def != kNoDefault ? prm.def : 0;
            if (v < minimum(prm) || v > maximum(prm)) v = prm.def != kNoDefault ? std::clamp(v, minimum(prm), maximum(prm)) : minimum(prm);
            set(p, prm, i, v);
        }
    }
    p.set_name(name);
    return p;
}

bool has_bits(const Param& p) {
    if (p.mask) return false;
    for (const auto& q : all())
        if (q.mask && q.area == p.area && q.hi == p.hi && q.mid == p.mid && q.lo == p.lo) return true;
    return false;
}

bool relevant(const Patch& patch, const Param& p, int instance) {
    // EQ di Element e tasti (44/4A ee 01-07): «EQ L/H» usa frequenze e guadagni, «P.EQ» solo risonanza,
    // prima frequenza e primo guadagno, Boost6/12/18 e thru nessuno. Lo strumento azzera i byte non usati
    // quando riceve la voce (prove del 4/12/2026: un drum kit rimandato torna con quei byte a 0).
    const std::string_view id = p.id;
    if ((id.starts_with("44xx") || id.starts_with("4Axx")) && id.size() == 6 && id[4] == '0' && id[5] >= '1' && id[5] <= '7') {
        const auto* type = find(id.starts_with("44") ? "44xx00" : "4Axx00");
        if (!type) return true;
        const int t = get(patch, *type, instance);
        if (t == 0) return true;
        if (t == 1) return id[5] == '1' || id[5] == '2' || id[5] == '4';
        return false;
    }
    // EQ delle parti PLG della performance (31 6x 30-3B): lo strumento le lascia a 0
    if (p.area == Area::PerformancePart && instance >= 0x60 && p.lo >= 0x2E && p.lo <= 0x3B && raw(patch, p, instance) == 0) return false;
    return true;
}

int count_out_of_range(const Patch& p, std::vector<std::string>* examples, std::size_t max_examples) {
    int n = 0;
    for (const auto& prm : all()) {
        if (prm.control == Control::Reserved || patch_kind(prm.area) != p.kind() || effect_slot(prm)) continue;
        auto insts = prm.per_instance ? instances(prm.area) : std::vector<int>{0};
        for (int i : insts) {
            if (!offset(prm, i) || !relevant(p, prm, i)) continue;
            const int v = get(p, prm, i);
            if (v >= minimum(prm) && v <= maximum(prm)) continue;
            ++n;
            if (examples && examples->size() < max_examples)
                examples->push_back(std::string(prm.id) + " " + prm.name + (prm.per_instance ? "[" + std::to_string(i) + "]" : "") + " = " + std::to_string(v) +
                                    " (" + std::to_string(minimum(prm)) + "…" + std::to_string(maximum(prm)) + ")");
        }
    }
    return n;
}

}  // namespace s90es::params
