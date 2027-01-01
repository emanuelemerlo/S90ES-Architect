#include "s90es/convert_s90.hpp"

#include "s90es/message.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace s90es {

namespace {

struct ByteOp {
    std::uint16_t k;   // byte d'arrivo
    std::uint8_t op;   // 0 copia, 1 valore fisso, 2 tabella
    std::uint16_t j;   // byte d'origine (o valore)
    std::uint16_t lut; // tabella in kLut128
};
struct FxType {
    std::uint16_t in, out, map;  // tipo d'origine, tipo d'arrivo, mappa dei parametri in kFxMaps
};
struct CtrlZone {
    std::uint16_t type, lut;
};

#include "convert_s90_data.inc"

struct Block {
    int src_type, dst_type, src_par, dst_par;
    const FxType* types;
    std::size_t ntypes;
    const std::uint16_t* fx0;  // mappa del tipo 0, riga dei tipi non validi
};

struct Section {
    const ByteOp* ops;
    std::size_t nops;
    Block blocks[4];  // Reverb, Chorus, Insertion A, Insertion B
    const CtrlZone* zone_a;
    std::size_t nzone_a;
    const CtrlZone* zone_b;
    std::size_t nzone_b;
    std::uint16_t ctrl_base;
    std::vector<std::pair<int, int>> ctrl;  // destinazioni dei controller: byte d'origine, byte d'arrivo
    bool keep_invalid_ins_a;                // voci PLG: tipo dell'Insertion A non valido lasciato com'è
};

template <std::size_t N>
constexpr std::size_t count(const FxType (&)[N]) { return N; }
template <std::size_t N>
constexpr std::size_t count(const CtrlZone (&)[N]) { return N; }

#define S90_BLOCKS(sec, r, c, a, b)                                                                  \
    {{r[0], r[1], r[2], r[3], kFx_##sec##_rev, count(kFx_##sec##_rev), kFx0_##sec##_rev},          \
     {c[0], c[1], c[2], c[3], kFx_##sec##_cho, count(kFx_##sec##_cho), kFx0_##sec##_cho},          \
     {a[0], a[1], a[2], a[3], kFx_##sec##_insA, count(kFx_##sec##_insA), kFx0_##sec##_insA},       \
     {b[0], b[1], b[2], b[3], kFx_##sec##_insB, count(kFx_##sec##_insB), kFx0_##sec##_insB}}

const Section& voice_section() {
    static const Section s = [] {
        constexpr int r[] = {0x55, 0x67, 0x57, 0x69}, c[] = {0x6D, 0x8B, 0x6F, 0x8D}, a[] = {0x86, 0xB0, 0x88, 0xB2},
                      b[] = {0x9C, 0xD2, 0x9E, 0xD4};
        Section x{kOps_voice, std::size(kOps_voice), S90_BLOCKS(voice, r, c, a, b),
                  kCtrl_voice_insA, count(kCtrl_voice_insA), kCtrl_voice_insB, count(kCtrl_voice_insB),
                  kCtrlBase_voice, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xC0 + 5 * i, 0xF6 + 5 * i});
        return x;
    }();
    return s;
}

const Section& drum_section() {
    static const Section s = [] {
        constexpr int r[] = {0x4E, 0x5E, 0x50, 0x60}, c[] = {0x66, 0x82, 0x68, 0x84}, a[] = {0x7F, 0xA7, 0x81, 0xA9},
                      b[] = {0x95, 0xC9, 0x97, 0xCB};
        Section x{kOps_drum, std::size(kOps_drum), S90_BLOCKS(drum, r, c, a, b),
                  kCtrl_drum_insA, count(kCtrl_drum_insA), kCtrl_drum_insB, count(kCtrl_drum_insB),
                  kCtrlBase_drum, {}, false};
        for (int i = 0; i < 6; ++i) x.ctrl.push_back({0xB9 + 5 * i, 0xED + 5 * i});
        return x;
    }();
    return s;
}

const Section& plg_section() {
    static const Section s = [] {
        constexpr int r[] = {0x4F, 0x5F, 0x51, 0x61}, c[] = {0x67, 0x83, 0x69, 0x85}, a[] = {0x80, 0xA8, 0x82, 0xAA},
                      b[] = {0x96, 0xCA, 0x98, 0xCC};
        Section x{kOps_plg, std::size(kOps_plg), S90_BLOCKS(plg, r, c, a, b),
                  kCtrl_plg_insA, count(kCtrl_plg_insA), kCtrl_plg_insB, count(kCtrl_plg_insB),
                  kCtrlBase_plg, {{0xBA, 0xEE}, {0xBF, 0xF3}}, true};
        return x;
    }();
    return s;
}

const std::uint8_t* lut(std::uint16_t i) { return kLut128 + std::size_t(i) * 128; }

int zone_value(const CtrlZone* z, std::size_t n, int type, int x, int base) {
    for (std::size_t i = 0; i < n; ++i)
        if (z[i].type == type) {
            int v = lut(z[i].lut)[x];
            return v != base ? v : -1;
        }
    return -1;
}

// Parte comune a voci, drum kit e voci PLG: spostamento dei byte, effetti, controller, arpeggio.
Bytes convert_common(const Section& s, ByteView src, std::size_t dst_size) {
    Bytes out(dst_size, 0);
    for (std::size_t i = 0; i < s.nops; ++i) {
        const auto& o = s.ops[i];
        if (o.op == 0) out[o.k] = src[o.j];
        else if (o.op == 1) out[o.k] = std::uint8_t(o.j);
        else out[o.k] = lut(o.lut)[src[o.j] & 0x7F];
    }
    int shown[4] = {};
    for (int bi = 0; bi < 4; ++bi) {
        const auto& b = s.blocks[bi];
        const int t = (src[b.src_type] & 0x7F) << 7 | (src[b.src_type + 1] & 0x7F);
        const FxType* ft = std::lower_bound(b.types, b.types + b.ntypes, t,
                                            [](const FxType& e, int v) { return e.in < v; });
        const bool valid = ft != b.types + b.ntypes && ft->in == t;
        const int v = valid ? ft->out : 0;
        const int sh = (!valid && bi == 2 && s.keep_invalid_ins_a) ? t : v;
        shown[bi] = sh;
        out[b.dst_type] = std::uint8_t(sh >> 7);
        out[b.dst_type + 1] = std::uint8_t(sh & 0x7F);
        const std::uint32_t* map = kFxMaps + 32 * std::size_t(t == 0 ? b.fx0[0] : valid ? ft->map : b.fx0[1]);
        for (int i = 0; i < 32; ++i) {
            const std::uint32_t e = map[i];
            const int op = int(e >> 24), a = int((e >> 16) & 0xFF);
            std::uint8_t x;
            if (op == 0) x = src[b.src_par + a];
            else if (op == 1) x = std::uint8_t(a);
            else {
                const int val = (src[b.src_par + 2 * a] & 0x7F) << 7 | (src[b.src_par + 2 * a + 1] & 0x7F);
                x = val < 256 ? std::uint8_t(kTab256[256 * std::size_t(e & 0xFFFF) + std::size_t(val)]) : 0;
            }
            out[b.dst_par + i] = x;
        }
        // Insertion B 0x750: primo parametro 0/1/2 -> 11/8/5
        if (bi == 3 && t == 0x750 && src[b.src_par + 1] <= 2) {
            static constexpr std::uint8_t k750[] = {11, 8, 5};
            out[b.dst_par + 1] = k750[src[b.src_par + 1]];
        }
    }
    for (auto [from, to] : s.ctrl) {
        const int x = src[from] & 0x7F, base = lut(s.ctrl_base)[x];
        int v = zone_value(s.zone_a, s.nzone_a, shown[2], x, base);
        if (v < 0) v = zone_value(s.zone_b, s.nzone_b, shown[3], x, base);
        out[std::size_t(to)] = std::uint8_t(v < 0 ? base : v);
    }
    const int bank = src[0x13], num = src[0x14] & 0x7F;
    const int arp = bank < 3 ? kArp[bank * 128 + num] : 0;
    out[0x14] = std::uint8_t(arp >> 7);
    out[0x15] = std::uint8_t(arp & 0x7F);
    return out;
}

// Tasto del drum kit, banco preset: waveform S90 -> S90 ES e Coarse corretto, limitato a 16-112.
void convert_wave(const std::uint8_t* s, std::uint8_t* d, int wave, int coarse) {
    if (s[1] != 0) return;
    const int w = (s[wave] & 0x7F) << 7 | (s[wave + 1] & 0x7F);
    const int nw = w < 1348 ? kWave[w] : 0;
    d[wave] = std::uint8_t(nw >> 7);
    d[wave + 1] = std::uint8_t(nw & 0x7F);
    const int c = s[coarse] + (w < 1348 ? kCoarseDelta[w] : 0);
    d[coarse] = std::uint8_t(std::clamp(c, 16, 112));
}

}  // namespace

Patch s90_voice_to_s90es(ByteView src) {
    if (src.size() != kS90VoiceRecord) throw FormatError(msg("convert.s90_size"));
    Bytes out = convert_common(voice_section(), src, data_size(PatchKind::NormalVoice));
    for (std::size_t e = 0; e < 4; ++e) {
        const std::uint8_t* s = src.data() + 0x101 + e * 0x98;
        std::uint8_t* d = out.data() + 0x138 + e * 0xA1;
        d[3] = s[3], d[4] = s[4], d[0x3D] = s[0x3A];
        if (s[1] == 0) {  // banco preset: waveform S90 -> S90 ES e Coarse corretto (16-112)
            const int w = (s[3] & 0x7F) << 7 | (s[4] & 0x7F);
            const int nw = w < 1348 ? kWave[w] : 0;
            d[3] = std::uint8_t(nw >> 7);
            d[4] = std::uint8_t(nw & 0x7F);
            d[0x3D] = std::uint8_t(std::clamp(s[0x3A] + (w < 1348 ? kCoarseDelta[w] : 0), 16, 112));
        }
        d[0x22] = kAeg[std::size_t(s[0x20] & 0x7F) * 128 + (s[0x24] & 0x7F)];
        const int cut = (s[0x58] & 1) << 7 | (s[0x59] & 0x7F);
        const int c2 = kCutoff[(std::size_t(s[0x93] != 0) * 256 + std::size_t(cut)) * 128 + (s[0x97] & 0x7F)];
        d[0x5C] = std::uint8_t(c2 >> 7);
        d[0x5D] = std::uint8_t(c2 & 0x7F);
    }
    return Patch(PatchKind::NormalVoice, std::move(out));
}

Patch s90_drum_to_s90es(ByteView src) {
    if (src.size() != kS90DrumRecord) throw FormatError(msg("convert.s90_size"));
    Bytes out = convert_common(drum_section(), src, data_size(PatchKind::DrumKit));
    constexpr std::size_t sk = 0x42 + 0x93, dk = 0x52 + 0xB7;
    for (std::size_t key = 0; key < 73; ++key) {
        const std::uint8_t* s = src.data() + sk + key * 0x32;
        std::uint8_t* d = out.data() + dk + key * 0x32;
        std::memcpy(d, s, 0x32);
        convert_wave(s, d, 6, 0x1F);
        if (s[9] == 0) d[8] = d[9] = 0;
        else d[9] = kKey9[s[9] & 0x7F];
        d[0x26] = kKey26[s[0x26] & 0x7F];
    }
    return Patch(PatchKind::DrumKit, std::move(out));
}

Patch s90_plg_to_s90es(ByteView src) {
    if (src.size() != kS90PlgRecord) throw FormatError(msg("convert.s90_size"));
    return Patch(PatchKind::PlgVoice, convert_common(plg_section(), src, data_size(PatchKind::PlgVoice)));
}

namespace {
constexpr std::size_t kW4eSize = 0x45780;
}

bool S90EditorFile::looks_like(ByteView b) {
    // Dimensione del Voice Editor; qualche file in giro ha pochi byte in più in fondo (p.es. wb1.w4e, +1): si ignorano.
    static constexpr char head[] = "A0682 VCE EDITOR";
    return b.size() >= kW4eSize && b.size() <= kW4eSize + 16 && std::memcmp(b.data(), head, 16) == 0;
}

S90EditorFile S90EditorFile::parse(ByteView b) {
    if (!looks_like(b)) throw FormatError(msg("convert.s90_file"));
    S90EditorFile f;
    for (std::size_t i = 0; i < 128; ++i) f.voices.push_back(s90_voice_to_s90es(b.subspan(0x6720 + i * 0x370, kS90VoiceRecord)));
    for (std::size_t i = 0; i < 16; ++i) f.drums.push_back(s90_drum_to_s90es(b.subspan(0x22140 + i * 0x13A0, kS90DrumRecord)));
    for (std::size_t base : {0x37360u, 0x3BF60u, 0x40B60u})
        for (std::size_t i = 0; i < 64; ++i) f.plg.push_back(s90_plg_to_s90es(b.subspan(base + i * 0x130, kS90PlgRecord)));
    return f;
}

}  // namespace s90es
