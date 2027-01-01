#include "s90es/convert_s90.hpp"

#include "s90es/message.hpp"
#include "s90es/ysfc.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace s90es {

namespace {

struct ByteOp {
    std::uint16_t k;    // byte d'arrivo
    std::uint8_t op;    // 0 copia, 1 valore fisso, 2 tabella
    std::uint16_t j;    // byte d'origine (o valore)
    std::uint16_t lut;  // tabella in kLut128
};
struct FxType {
    std::uint16_t in, out, map;  // tipo d'origine, tipo d'arrivo, mappa dei parametri in kFxMaps
};
struct CtrlZone {
    std::uint16_t type, lut;
};
struct FxTable {
    const FxType* types;
    std::size_t ntypes;
    std::uint16_t type0, invalid;  // mappa del tipo 0, riga dei tipi non validi
    bool pass;                     // Motif Rack: un tipo non elencato passa com'è, parametri come il tipo 0
};
struct SectionTable {
    const ByteOp* ops;
    std::size_t nops;
    FxTable fx[4];  // Reverb, Chorus, Insertion A, Insertion B
    const CtrlZone* zone_a;
    std::size_t nzone_a;
    const CtrlZone* zone_b;
    std::size_t nzone_b;
    std::uint16_t ctrl_base;
};
struct Tables {
    SectionTable voice, drum, plg;
    const std::uint16_t* arp;   // 3 × 128
    const std::uint16_t* wave;  // 16384: waveform del banco preset
    const std::int8_t* coarse;  // 16384: scarto del Coarse
    const std::uint8_t* aeg;    // 128 × 128
    const std::uint8_t* cutoff; // 2 × 256 × 128
    const std::uint8_t* key89;  // 16384 × 2: byte +8/+9 dei tasti dei drum kit
    const std::uint8_t* key26;  // 128: byte +0x26 dei tasti
    const std::uint16_t* drum_wave;  // 16384: waveform nei tasti (di solito come gli Element)
    const std::uint8_t* drum_on;     // 16384 o nullptr: 0 = la waveform spegne il tasto (Motif Rack)
    // Waveform utente (campioni): banco e waveform sostitutiva negli Element e nei tasti; -1 = nessuna regola
    int voice_user_bank, voice_user_wave, drum_user_bank, drum_user_wave;
    int key9_zero_lo, key9_zero_hi;  // banco 1 e +8 = 63: +9 in questo intervallo va a 0 (0, 0 = nessuno)
};

#include "convert_s90_data.inc"

const Tables& tables(ClassicModel m) {
    return m == ClassicModel::Motif ? kW2E : m == ClassicModel::MotifRack ? kW6E : kW4E;
}

// Posizioni degli effetti: tipo d'origine, tipo d'arrivo, primo parametro d'origine e d'arrivo.
struct Layout {
    int fx[4][4];
    std::vector<std::pair<int, int>> ctrl;  // destinazioni dei controller: byte d'origine, byte d'arrivo
    bool keep_invalid_ins_a;                // voci PLG: tipo dell'Insertion A non valido lasciato com'è
};

const Layout& voice_layout(ClassicModel m) {
    static const Layout classic = [] {
        Layout x{{{0x55, 0x67, 0x57, 0x69}, {0x6D, 0x8B, 0x6F, 0x8D}, {0x86, 0xB0, 0x88, 0xB2}, {0x9C, 0xD2, 0x9E, 0xD4}}, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xC0 + 5 * i, 0xF6 + 5 * i});
        return x;
    }();
    static const Layout rack = [] {
        Layout x{{{0x55, 0x67, 0x57, 0x69}, {0x79, 0x8B, 0x7B, 0x8D}, {0x9E, 0xB0, 0xA0, 0xB2}, {0xC0, 0xD2, 0xC2, 0xD4}}, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xE4 + 5 * i, 0xF6 + 5 * i});
        return x;
    }();
    return m == ClassicModel::MotifRack ? rack : classic;
}
const Layout& drum_layout(ClassicModel m) {
    static const Layout classic = [] {
        Layout x{{{0x4E, 0x5E, 0x50, 0x60}, {0x66, 0x82, 0x68, 0x84}, {0x7F, 0xA7, 0x81, 0xA9}, {0x95, 0xC9, 0x97, 0xCB}}, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xB9 + 5 * i, 0xED + 5 * i});
        return x;
    }();
    static const Layout rack = [] {  // Motif Rack: stessi byte d'arrivo, d'origine 0x10 prima
        Layout x{{{0x4E, 0x5E, 0x50, 0x60}, {0x72, 0x82, 0x74, 0x84}, {0x97, 0xA7, 0x99, 0xA9}, {0xB9, 0xC9, 0xBB, 0xCB}}, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xDD + 5 * i, 0xED + 5 * i});
        return x;
    }();
    return m == ClassicModel::MotifRack ? rack : classic;
}
const Layout& plg_layout(ClassicModel m) {
    static const Layout classic{{{0x4F, 0x5F, 0x51, 0x61}, {0x67, 0x83, 0x69, 0x85}, {0x80, 0xA8, 0x82, 0xAA}, {0x96, 0xCA, 0x98, 0xCC}},
                                {{0xBA, 0xEE}, {0xBF, 0xF3}}, true};
    static const Layout rack{{{0x4F, 0x5F, 0x51, 0x61}, {0x73, 0x83, 0x75, 0x85}, {0x98, 0xA8, 0x9A, 0xAA}, {0xBA, 0xCA, 0xBC, 0xCC}},
                             {{0xDE, 0xEE}, {0xE3, 0xF3}}, true};
    return m == ClassicModel::MotifRack ? rack : classic;
}

const std::uint8_t* lut(std::uint16_t i) { return kLut128 + std::size_t(i) * 128; }

int zone_value(const CtrlZone* z, std::size_t n, int type, int x, int base) {
    for (std::size_t i = 0; i < n; ++i)
        if (z[i].type == type) {
            const int v = lut(z[i].lut)[x];
            return v != base ? v : -1;
        }
    return -1;
}

// Parte comune a voci, drum kit e voci PLG: spostamento dei byte, effetti, controller, arpeggio.
Bytes convert_common(const Tables& tb, const SectionTable& s, const Layout& l, ByteView src, std::size_t dst_size) {
    Bytes out(dst_size, 0);
    for (std::size_t i = 0; i < s.nops; ++i) {
        const auto& o = s.ops[i];
        if (o.op == 0) out[o.k] = src[o.j];
        else if (o.op == 1) out[o.k] = std::uint8_t(o.j);
        else out[o.k] = lut(o.lut)[src[o.j] & 0x7F];
    }
    int shown[4] = {};
    for (int bi = 0; bi < 4; ++bi) {
        const auto& b = s.fx[bi];
        const std::size_t st = std::size_t(l.fx[bi][0]), dt = std::size_t(l.fx[bi][1]);
        const std::size_t sp = std::size_t(l.fx[bi][2]), dp = std::size_t(l.fx[bi][3]);
        const int t = (src[st] & 0x7F) << 7 | (src[st + 1] & 0x7F);
        const FxType* ft = std::lower_bound(b.types, b.types + b.ntypes, t, [](const FxType& e, int v) { return e.in < v; });
        const bool listed = ft != b.types + b.ntypes && ft->in == t;
        const bool valid = listed || b.pass;
        const int v = listed ? ft->out : valid ? t : 0;
        const int sh = (!valid && bi == 2 && l.keep_invalid_ins_a) ? t : v;
        shown[bi] = sh;
        out[dt] = std::uint8_t(sh >> 7);
        out[dt + 1] = std::uint8_t(sh & 0x7F);
        const std::uint32_t* map = kFxMaps + 32 * std::size_t(t == 0 ? b.type0 : listed ? ft->map : valid ? b.type0 : b.invalid);
        for (std::size_t i = 0; i < 32; ++i) {
            const std::uint32_t e = map[i];
            const unsigned op = e >> 24, a = (e >> 16) & 0xFF;
            std::uint8_t x;
            if (op == 0) x = src[sp + a];
            else if (op == 1) x = std::uint8_t(a);
            else {
                const int val = (src[sp + 2 * a] & 0x7F) << 7 | (src[sp + 2 * a + 1] & 0x7F);
                x = val < 256 ? std::uint8_t(kTab256[256 * std::size_t(e & 0xFFFF) + std::size_t(val)]) : 0;
            }
            out[dp + i] = x;
        }
        // Insertion B 0x750: primo parametro 0/1/2 -> 11/8/5
        if (bi == 3 && t == 0x750 && src[sp + 1] <= 2) {
            static constexpr std::uint8_t k750[] = {11, 8, 5};
            out[dp + 1] = k750[src[sp + 1]];
        }
    }
    for (auto [from, to] : l.ctrl) {
        const int x = src[std::size_t(from)] & 0x7F, base = lut(s.ctrl_base)[x];
        int v = zone_value(s.zone_a, s.nzone_a, shown[2], x, base);
        if (v < 0) v = zone_value(s.zone_b, s.nzone_b, shown[3], x, base);
        out[std::size_t(to)] = std::uint8_t(v < 0 ? base : v);
    }
    const int bank = src[0x13], num = src[0x14] & 0x7F;
    const int arp = bank < 3 ? tb.arp[bank * 128 + num] : 0;
    out[0x14] = std::uint8_t(arp >> 7);
    out[0x15] = std::uint8_t(arp & 0x7F);
    return out;
}

// Banco preset: waveform del vecchio modello -> S90 ES, Coarse corretto e limitato a 16-112.
void convert_wave(const std::uint16_t* waves, const std::int8_t* coarse, const std::uint8_t* s, int wave_src,
                  int coarse_src, std::uint8_t* d, int wave_dst, int coarse_dst) {
    const int w = (s[wave_src] & 0x7F) << 7 | (s[wave_src + 1] & 0x7F);
    d[wave_dst] = std::uint8_t(waves[w] >> 7);
    d[wave_dst + 1] = std::uint8_t(waves[w] & 0x7F);
    d[coarse_dst] = std::uint8_t(std::clamp(s[coarse_src] + coarse[w], 16, 112));
}

// Posizioni nell'Element d'origine: banco, waveform, Coarse, tempo e livello AEG, frequenza e moltiplicatore
// del filtro. Il Motif Rack ha gli stessi campi spostati (e il moltiplicatore a +0x9D, nell'Element dopo:
// per l'ultimo, nei byte in fondo al record), letti dalla stessa tabella.
struct ElementLayout {
    std::size_t base, stride;
    int bank, wave, coarse, aeg_time, aeg_level, cut_hi, cut_lo, cut_flag, cut_mult;
};
constexpr ElementLayout kClassicElement{0x101, 0x98, 1, 3, 0x3A, 0x20, 0x24, 0x58, 0x59, 0x93, 0x97};
constexpr ElementLayout kRackElement{0x126, 0x9B, 5, 7, 0x3F, 0x25, 0x29, 0x5E, 0x5F, 0x99, 0x9D};

}  // namespace

std::size_t classic_record_size(ClassicModel m, PatchKind kind) {
    const bool rack = m == ClassicModel::MotifRack;
    switch (kind) {
    case PatchKind::NormalVoice: return rack ? kRackVoiceRecord : kClassicVoiceRecord;
    case PatchKind::DrumKit: return rack ? kRackDrumRecord : kClassicDrumRecord;
    case PatchKind::PlgVoice: return rack ? kRackPlgRecord : kClassicPlgRecord;
    default: return 0;
    }
}

Patch classic_voice_to_s90es(ClassicModel m, ByteView src) {
    if (src.size() != classic_record_size(m, PatchKind::NormalVoice)) throw FormatError(msg("convert.s90_size"));
    const Tables& tb = tables(m);
    const ElementLayout& el = m == ClassicModel::MotifRack ? kRackElement : kClassicElement;
    Bytes out = convert_common(tb, tb.voice, voice_layout(m), src, data_size(PatchKind::NormalVoice));
    for (std::size_t e = 0; e < 4; ++e) {
        const std::uint8_t* s = src.data() + el.base + e * el.stride;
        std::uint8_t* d = out.data() + 0x138 + e * 0xA1;
        const int bank = s[el.bank];
        if (m == ClassicModel::MotifRack) {  // banco, waveform e Coarse: nelle operazioni c'è solo il caso generico
            d[1] = s[el.bank], d[3] = s[el.wave], d[4] = s[el.wave + 1], d[0x3D] = s[el.coarse];
        } else {
            d[3] = s[3], d[4] = s[4], d[0x3D] = s[0x3A];
        }
        if (bank == 0) {
            d[1] = 0;
            convert_wave(tb.wave, tb.coarse, s, el.wave, el.coarse, d, 3, 0x3D);
        } else if (bank == tb.voice_user_bank) {  // waveform utente: Element spento, waveform sostitutiva
            d[0] = d[1] = 0;
            d[3] = std::uint8_t(tb.voice_user_wave >> 7);
            d[4] = std::uint8_t(tb.voice_user_wave & 0x7F);
        }
        d[0x22] = tb.aeg[std::size_t(s[el.aeg_time] & 0x7F) * 128 + (s[el.aeg_level] & 0x7F)];
        const int cut = (s[el.cut_hi] & 1) << 7 | (s[el.cut_lo] & 0x7F);
        const int c2 = tb.cutoff[(std::size_t(s[el.cut_flag] != 0) * 256 + std::size_t(cut)) * 128 + (s[el.cut_mult] & 0x7F)];
        d[0x5C] = std::uint8_t(c2 >> 7);
        d[0x5D] = std::uint8_t(c2 & 0x7F);
    }
    return Patch(PatchKind::NormalVoice, std::move(out));
}

Patch classic_drum_to_s90es(ClassicModel m, ByteView src) {
    if (src.size() != classic_record_size(m, PatchKind::DrumKit)) throw FormatError(msg("convert.s90_size"));
    const Tables& tb = tables(m);
    Bytes out = convert_common(tb, tb.drum, drum_layout(m), src, data_size(PatchKind::DrumKit));
    const std::size_t sk = m == ClassicModel::MotifRack ? 0x42 + 0xBB : 0x42 + 0x93, dk = 0x52 + 0xB7;
    for (std::size_t key = 0; key < 73; ++key) {
        const std::uint8_t* s = src.data() + sk + key * 0x32;
        std::uint8_t* d = out.data() + dk + key * 0x32;
        std::memcpy(d, s, 0x32);
        if (s[1] == 0) {
            convert_wave(tb.drum_wave, tb.coarse, s, 6, 0x1F, d, 6, 0x1F);
            if (tb.drum_on && !tb.drum_on[(s[6] & 0x7F) << 7 | (s[7] & 0x7F)]) d[0] = 0;  // waveform che spegne il tasto
        } else if (s[1] == tb.drum_user_bank) {  // waveform utente: tasto spento, waveform sostitutiva
            d[0] = d[1] = 0;
            d[6] = std::uint8_t(tb.drum_user_wave >> 7);
            d[7] = std::uint8_t(tb.drum_user_wave & 0x7F);
        }
        const std::size_t i89 = (std::size_t(s[8] & 0x7F) * 128 + (s[9] & 0x7F)) * 2;
        d[8] = tb.key89[i89];
        d[9] = tb.key89[i89 + 1];
        if (s[1] == 1 && s[8] == 63 && s[9] >= tb.key9_zero_lo && s[9] <= tb.key9_zero_hi && tb.key9_zero_hi > 0) d[9] = 0;
        d[0x26] = tb.key26[s[0x26] & 0x7F];
    }
    return Patch(PatchKind::DrumKit, std::move(out));
}

Patch classic_plg_to_s90es(ClassicModel m, ByteView src) {
    if (src.size() != classic_record_size(m, PatchKind::PlgVoice)) throw FormatError(msg("convert.s90_size"));
    const Tables& tb = tables(m);
    return Patch(PatchKind::PlgVoice, convert_common(tb, tb.plg, plg_layout(m), src, data_size(PatchKind::PlgVoice)));
}

namespace {
constexpr std::size_t kEditorSize = 0x45780;

std::optional<ClassicModel> model_code(ByteView b) {
    if (b.size() < 16) return std::nullopt;
    if (std::memcmp(b.data(), "A0682 ", 6) == 0) return ClassicModel::S90;
    if (std::memcmp(b.data(), "A0636 ", 6) == 0) return ClassicModel::Motif;
    return std::nullopt;
}
// File del Voice Editor ("VCE EDITOR") o file Voice dello strumento ("VOICE"): stessa disposizione fissa
bool fixed_layout(ByteView b) {
    return b.size() >= kEditorSize && b.size() <= kEditorSize + 16 &&
           (std::memcmp(b.data() + 6, "VCE EDITOR", 10) == 0 || std::memcmp(b.data() + 6, "VOICE     ", 10) == 0);
}
bool all_file(ByteView b) { return b.size() > 0x200 && std::memcmp(b.data() + 6, "ALL       ", 10) == 0; }
}  // namespace

constexpr std::size_t kRackEditorSize = 0x63E00;
bool rack_editor(ByteView b) {
    return b.size() >= kRackEditorSize && b.size() <= kRackEditorSize + 16 && std::memcmp(b.data(), "A0728 VCE", 9) == 0;
}

std::optional<ClassicModel> ClassicEditorFile::model_of(ByteView b) {
    // Voice Editor (.W4E .W2E), Voice (.W4V .W2V), All (.W4A .W2A) di S90 e Motif; Voice Editor del Motif Rack
    // (.W6E). Qualche file in giro ha pochi byte in più in fondo (p.es. wb1.w4e, +1): si ignorano.
    if (rack_editor(b)) return ClassicModel::MotifRack;
    const auto m = model_code(b);
    if (!m || !(fixed_layout(b) || all_file(b))) return std::nullopt;
    return m;
}

ClassicEditorFile ClassicEditorFile::parse(ByteView b) {
    const auto m = model_of(b);
    if (!m) throw FormatError(msg("convert.s90_file"));
    ClassicEditorFile f;
    f.model = *m;
    if (*m == ClassicModel::MotifRack) {
        for (std::size_t i = 0; i < 256; ++i)
            f.voices.push_back(classic_voice_to_s90es(*m, b.subspan(0x1600 + i * kRackVoiceRecord, kRackVoiceRecord)));
        for (std::size_t i = 0; i < 32; ++i)
            f.drums.push_back(classic_drum_to_s90es(*m, b.subspan(0x3AC00 + i * kRackDrumRecord, kRackDrumRecord)));
        for (std::size_t base : {0x593E0u, 0x5E820u})
            for (std::size_t i = 0; i < 64; ++i)
                f.plg.push_back(classic_plg_to_s90es(*m, b.subspan(base + i * kRackPlgRecord, kRackPlgRecord)));
        return f;
    }
    if (fixed_layout(b)) {
        for (std::size_t i = 0; i < 128; ++i)
            f.voices.push_back(classic_voice_to_s90es(*m, b.subspan(0x6720 + i * 0x370, kClassicVoiceRecord)));
        for (std::size_t i = 0; i < 16; ++i)
            f.drums.push_back(classic_drum_to_s90es(*m, b.subspan(0x22140 + i * 0x13A0, kClassicDrumRecord)));
        for (std::size_t base : {0x37360u, 0x3BF60u, 0x40B60u})
            for (std::size_t i = 0; i < 64; ++i)
                f.plg.push_back(classic_plg_to_s90es(*m, b.subspan(base + i * 0x130, kClassicPlgRecord)));
        return f;
    }
    // File All: contenitore YSFC con gli stessi record (i drum kit hanno 96 tasti: si usano i primi 73, come il
    // Voice Editor). Performance, master e song dei vecchi modelli non si convertono.
    const auto y = YsfcFile::parse(b);
    auto take = [&](const char* tag, std::size_t size, std::vector<Patch>& out, auto conv) {
        for (const auto& o : y.objects(tag)) {
            ByteView d = y.object_data(o);
            if (d.size() < size) throw FormatError(msg("convert.s90_size"));
            out.push_back(conv(*m, d.first(size)));
        }
    };
    take("NVC", kClassicVoiceRecord, f.voices, classic_voice_to_s90es);
    take("DVC", kClassicDrumRecord, f.drums, classic_drum_to_s90es);
    take("PVC", kClassicPlgRecord, f.plg, classic_plg_to_s90es);
    return f;
}

std::string classic_model_name(ClassicModel m) {
    return m == ClassicModel::Motif ? "Motif" : m == ClassicModel::MotifRack ? "Motif Rack" : "S90";
}

}  // namespace s90es
