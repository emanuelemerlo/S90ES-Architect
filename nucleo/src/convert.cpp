#include "s90es/convert.hpp"

#include "s90es/params.hpp"

#include <cstring>
#include <string_view>
#include <vector>

namespace s90es {

Patch motif_es_voice_to_s90es(ByteView v, ConversionReport* report) {
    if (v.size() != kVoiceMotifES) throw FormatError(msg("convert.motif_es_size"));
    Bytes out(v.begin(), v.begin() + kVoiceCommon);
    out.reserve(data_size(PatchKind::NormalVoice));
    for (int i = 0; i < 4; ++i) {
        auto src = v.subspan(kVoiceCommon + std::size_t(i) * kElementMotifES, kElementMotifES);
        Bytes e(src.begin(), src.end());
        if (e[1] == 0x01) {  // waveform utente (campione): l'S90 ES non ha memoria campioni
            e[0] = 0x00;     // Element spento
            e[1] = 0x00;     // banco waveform preset
            e[3] = 0x00;     // waveform 1 (MSB e LSB), come il Voice Editor Yamaha (spec 14, F-1)
            e[4] = 0x01;
            if (report) report->disabled_elements.push_back(i + 1);
        }
        out.insert(out.end(), e.begin(), e.begin() + 29);
        out.push_back(0x00);  // Half Damper Switch, 41 ee 1D
        out.insert(out.end(), e.begin() + 29, e.begin() + 59);
        out.push_back(0x7F);  // AEG Sustain Time, 41 ee 3E
        out.insert(out.end(), e.begin() + 59, e.end());
    }
    return Patch(PatchKind::NormalVoice, std::move(out));
}

Bytes rack_es_voice_to_motif_es(ByteView v) {
    if (v.size() != kVoiceRackES) throw FormatError(msg("convert.rack_es_size"));
    Bytes out(v.begin(), v.begin() + kVoiceCommon);
    out.insert(out.end(), v.begin() + kVoiceCommon + 4, v.end());
    // Come il convertitore Yamaha W9E→W7E (spec 14, F-2): Knob Function 2 e, per Element, i parametri che
    // il Rack ES non usa ai valori del Motif ES (nei file Rack ES veri sono già così)
    out[0x34] = 2;
    for (std::size_t i = 0; i < 4; ++i) {
        auto* e = out.data() + kVoiceCommon + i * kElementMotifES;
        e[1] = 0;
        e[2] = std::uint8_t(i);  // Element Group Number
        e[5] = 1;                // Rcv Note Off
        e[6] = 1;                // Key Assign
        e[7] = 0;                // Alternate Group
        e[0x13] = 0x7F;          // Reverb Send
        e[0x14] = 0x7F;          // Chorus Send
        e[0x17] = 0;
    }
    return out;
}

namespace {

// Byte della voce che appartengono a un parametro documentato (non riservato): gli altri non
// fanno parte del suono. Si calcola una volta.
const std::vector<bool>& documented_bytes() {
    static const std::vector<bool> mask = [] {
        std::vector<bool> m(data_size(PatchKind::NormalVoice), false);
        for (const auto& prm : params::all()) {
            if (params::patch_kind(prm.area) != PatchKind::NormalVoice || prm.control == params::Control::Reserved) continue;
        // Element Group Number (41 xx 02): solo nella Data List, ES Tools non lo usa; non cambia il suono
        if (std::string_view(prm.id) == "41xx02") continue;
            auto inst = params::instances(prm.area);
            if (inst.empty()) inst.push_back(0);
            for (int i : inst)
                if (auto o = params::offset(prm, i))
                    for (int b = 0; b < prm.size && *o + std::size_t(b) < m.size(); ++b) m[*o + std::size_t(b)] = true;
        }
        return m;
    }();
    return mask;
}

}  // namespace

// Impronta del suono (ARC-42), versione 4: contano solo i parametri che si sentono.
// Fuori: nome, categoria, funzione delle manopole, Element spenti, byte non documentati o
// riservati (che editor e versioni di firmware scrivono in modi diversi), parametri degli effetti
// che il tipo scelto non usa (restano i valori del tipo precedente).
namespace {
// Parametri degli effetti delle voci, con il loro Type e la posizione: calcolati una volta (1/1/2027: cercarli
// fra tutti i parametri per ogni voce era la parte più lenta dell'importazione nel catalogo)
struct FxByte {
    const params::Param* type;
    int index;
    bool insertion;
    std::size_t offset;
    int size;
};
const std::vector<FxByte>& effect_bytes() {
    static const std::vector<FxByte> v = [] {
        std::vector<FxByte> out;
        for (const auto& prm : params::all()) {
            if (params::patch_kind(prm.area) != PatchKind::NormalVoice) continue;
            const auto slot = params::effect_slot(prm);
            if (!slot) continue;
            if (auto o = params::offset(prm, 0)) out.push_back({slot->type, slot->index, slot->insertion, *o, prm.size});
        }
        return out;
    }();
    return v;
}
// EQ degli Element (44 ee 01-07): parametro, quale byte dell'id (per la regola di params::relevant)
struct EqByte {
    const params::Param* prm;
    char which;  // '1'..'7', o 0 se il parametro non è uno dei sette
};
const std::vector<EqByte>& element_eq() {
    static const std::vector<EqByte> v = [] {
        std::vector<EqByte> out;
        for (const auto& prm : params::all()) {
            const std::string_view id(prm.id);
            if (prm.area != params::Area::VoiceElement || id.substr(0, 4) != "44xx") continue;
            const bool seven = id.size() == 6 && id[4] == '0' && id[5] >= '1' && id[5] <= '7';
            out.push_back({&prm, seven ? id[5] : char(0)});
        }
        return out;
    }();
    return v;
}
}  // namespace

Bytes sound_key(const Patch& p) {
    if (p.kind() != PatchKind::NormalVoice) return p.data();
    Bytes v = p.data();
    const auto& mask = documented_bytes();
    // Parametri degli effetti inutilizzati: si guardano sul suono originale, prima di azzerare
    const params::Param* last_type = nullptr;
    int code = 0;
    for (const auto& fb : effect_bytes()) {
        if (fb.type != last_type) {
            last_type = fb.type;
            code = params::get(p, *fb.type, 0);
        }
        if (params::effect_param(code, fb.index, fb.insertion)) continue;
        for (int b = 0; b < fb.size && fb.offset + std::size_t(b) < v.size(); ++b) v[fb.offset + std::size_t(b)] = 0;
    }
    // Byte dell'EQ degli Element che il tipo scelto non usa: lo strumento li azzera (versione 4 dell'impronta).
    // Stessa regola di params::relevant: tipo 0 tutti, tipo 1 solo 01, 02 e 04, gli altri tipi nessuno.
    static const params::Param* eq_type = params::find("44xx00");
    for (int e = 0; e < 4; ++e) {
        const int t = eq_type ? params::get(p, *eq_type, e) : 0;
        for (const auto& eb : element_eq()) {
            if (!eb.which || !eq_type || t == 0) continue;
            if (t == 1 && (eb.which == '1' || eb.which == '2' || eb.which == '4')) continue;
            if (auto o = params::offset(*eb.prm, e))
                for (int b = 0; b < eb.prm->size && *o + std::size_t(b) < v.size(); ++b) v[*o + std::size_t(b)] = 0;
        }
    }
    for (std::size_t i = 0; i < v.size() && i < mask.size(); ++i)
        if (!mask[i]) v[i] = 0;
    std::memset(v.data(), 0, 10);       // nome, 40 70 00-09
    v[12] = v[13] = 0;                  // categoria principale e secondaria, 40 70 0C-0D
    v[52] = 0;                          // funzione delle manopole CS, 40 70 34
    for (int i = 0; i < 4; ++i) {
        std::size_t o = kVoiceCommon + std::size_t(i) * kElementS90ES;
        if (p.data()[o] == 0) std::memset(v.data() + o, 0, kElementS90ES);  // Element spento
    }
    return v;
}

std::uint64_t sound_hash(const Patch& p) {
    std::uint64_t h = 14695981039346656037ULL;  // FNV-1a 64 bit
    for (auto b : sound_key(p)) {
        h ^= b;
        h *= 1099511628211ULL;
    }
    return h;
}

namespace {
constexpr std::size_t kRackNames = 0x80, kRackNameStride = 14, kRackVoices = 0x2000;
}

bool RackEsFile::looks_like(ByteView b) {
    return b.size() >= kRackVoices + 384 * kVoiceRackES && std::memcmp(b.data(), "A0793 VCE", 9) == 0;
}

RackEsFile RackEsFile::parse(ByteView b) {
    if (!looks_like(b)) throw FormatError(msg("convert.not_rack_es"));
    RackEsFile f;
    // Tre banchi utente da 128 voci (spec 14, F-3): il Voice Editor Yamaha legge solo i primi due, perché
    // lo S90 ES ne ha due, ma il terzo contiene voci vere (per esempio Number1.w9e)
    for (std::size_t i = 0; i < 384; ++i) {
        auto n = b.subspan(kRackNames + i * kRackNameStride, 10);
        std::string s(n.begin(), n.end());
        while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
        f.voice_names.push_back(s);
        auto v = b.subspan(kRackVoices + i * kVoiceRackES, kVoiceRackES);
        f.voices.emplace_back(v.begin(), v.end());
    }
    return f;
}

}  // namespace s90es
