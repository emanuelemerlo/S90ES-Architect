#include "s90es/detect.hpp"
#include "s90es/sysex_file.hpp"

#include "s90es/convert_s90.hpp"
#include "s90es/esall.hpp"
#include "s90es/ysfc.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>

namespace s90es {

const char* to_string(Compatibility c) {
    switch (c) {
        case Compatibility::NativeS90ES: return "Native S90 ES";
        case Compatibility::Adaptable: return "Compatible/adaptable";
        case Compatibility::NotCompatible: return "Not compatible";
        case Compatibility::Unknown: return "Not recognised";
    }
    return "?";
}

namespace {

std::string upper_ext(const std::string& name) {
    auto p = name.rfind('.');
    std::string e = p == std::string::npos ? "" : name.substr(p);
    std::transform(e.begin(), e.end(), e.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    return e;
}

bool starts_with(ByteView b, const char* s) {
    std::size_t n = std::strlen(s);
    return b.size() >= n && std::memcmp(b.data(), s, n) == 0;
}

bool contains(ByteView b, const char* s, std::size_t limit) {
    std::string hay(b.begin(), b.begin() + std::ptrdiff_t(std::min(limit, b.size())));
    return hay.find(s) != std::string::npos;
}

// Codici modello dei file Yamaha (primi 5 byte).
struct YamahaModel {
    const char* name;
    Compatibility compat;
};
const std::map<std::string, YamahaModel>& yamaha_models() {
    static const std::map<std::string, YamahaModel> m = {
        {" 8E24", {"S90 ES", Compatibility::NativeS90ES}}, {"A0745", {"Motif ES", Compatibility::Adaptable}},
        {" 8E57", {"MO6/MO8", Compatibility::Adaptable}},  {"A0793", {"Motif Rack ES", Compatibility::Adaptable}},
        {"A0728", {"Motif Rack", Compatibility::NotCompatible}}, {"A0682", {"S90", Compatibility::NotCompatible}},
        {"A0636", {"Motif", Compatibility::NotCompatible}},
    };
    return m;
}

void analyze_ysfc(ByteView b, FileInfo& info) {
    auto f = YsfcFile::parse(b);
    auto it = yamaha_models().find(f.model_code());
    info.format = FileFormat::Ysfc;
    info.model = it != yamaha_models().end() ? it->second.name : f.model_code();
    info.compat = it != yamaha_models().end() ? it->second.compat : Compatibility::NotCompatible;
    if (info.compat == Compatibility::NotCompatible) {
        info.note = msg("detect.other_model", info.model);
        return;
    }
    // Tipi di file senza suoni: song, pattern, arpeggi, waveform (campioni).
    auto type = f.file_type();
    if (type == "SONG" || type == "PATTERN" || type == "ARPEGGIO" || type == "WAVEFORM") {
        info.compat = Compatibility::NotCompatible;
        info.note = type == "WAVEFORM" ? msg("detect.samples") : msg("detect.unhandled_type", info.model, type);
        return;
    }
    for (const auto& o : f.objects("NVC")) {
        char where[16];
        std::snprintf(where, sizeof where, "%02X:%03d", o.bank, o.number);
        auto d = f.object_data(o);
        if (d.size() == data_size(PatchKind::NormalVoice)) {
            info.voices.push_back({where, Patch(PatchKind::NormalVoice, Bytes(d.begin(), d.end())), {}, false});
        } else if (d.size() == kVoiceMotifES) {
            ExtractedVoice v{where, Patch(PatchKind::NormalVoice, Bytes(data_size(PatchKind::NormalVoice))), {}, true};
            v.voice = motif_es_voice_to_s90es(d, &v.conversion);
            info.voices.push_back(std::move(v));
        } else {
            throw FormatError(msg("detect.voice_size", std::to_string(d.size())));
        }
    }
}

}  // namespace

FileInfo analyze(ByteView b, const std::string& file_name) {
    FileInfo info;
    std::string ext = upper_ext(file_name);
    try {
        if (b.empty()) {
            info.note = msg("detect.empty");
            return info;
        }
        if (ClassicEditorFile::looks_like(b)) {
            // File del Voice Editor S90 o Motif: conversione come il Voice Editor S90 ES di Yamaha (spec 14)
            info.format = FileFormat::ClassicEditor;
            info.compat = Compatibility::Adaptable;
            auto f = ClassicEditorFile::parse(b);
            info.model = classic_model_name(f.model);
            for (std::size_t i = 0; i < f.voices.size(); ++i) {
                char where[32];
                std::snprintf(where, sizeof where, "%zu:%03zu", i / 128 + 1, i % 128);
                info.voices.push_back({where, std::move(f.voices[i]), {}, true});
            }
            return info;
        }
        if (looks_like_ysfc(b)) {
            // File di campioni (.W8x, .S8x, .M8A) e altri contenitori senza voci utilizzabili.
            if (is_sample_file(b) || (ext.size() == 4 && ext[2] == '8')) {
                auto it = yamaha_models().find(std::string(b.begin(), b.begin() + 5));
                info.format = FileFormat::Ysfc;
                info.model = it != yamaha_models().end() ? it->second.name : "";
                info.compat = Compatibility::NotCompatible;
                info.note = msg("detect.samples");
                return info;
            }
            analyze_ysfc(b, info);
            return info;
        }
        if (starts_with(b, "YAMAHA-YSFC")) {
            info.format = FileFormat::Ysfc;
            info.model = "Motif XS/XF";
            info.compat = Compatibility::NotCompatible;
            info.note = msg("detect.xs_xf");
            return info;
        }
        if (RackEsFile::looks_like(b)) {
            info.format = FileFormat::RackEs;
            info.model = "Motif Rack ES";
            info.compat = Compatibility::Adaptable;
            auto f = RackEsFile::parse(b);
            for (std::size_t i = 0; i < f.voices.size(); ++i) {
                char where[32];
                std::snprintf(where, sizeof where, "%c:%03zu", char('1' + i / 128), i % 128);
                ExtractedVoice v{where, Patch(PatchKind::NormalVoice, Bytes(data_size(PatchKind::NormalVoice))), {}, true};
                v.voice = motif_es_voice_to_s90es(rack_es_voice_to_motif_es(f.voices[i]), &v.conversion);
                info.voices.push_back(std::move(v));
            }
            return info;
        }
        if (b.size() >= 5) {
            auto it = yamaha_models().find(std::string(b.begin(), b.begin() + 5));
            if (it != yamaha_models().end()) {
                info.model = it->second.name;
                info.compat = Compatibility::NotCompatible;
                info.note = msg("detect.no_voices", info.model);
                return info;
            }
        }
        if (starts_with(b, "\x13\x47\xC0\xAB")) {
            info.compat = Compatibility::NotCompatible;
            info.note = msg("detect.logic_project");
            return info;
        }
        if (contains(b, "Delete Notes", 4000) && contains(b, "Fix Velocity", 4000)) {
            info.compat = Compatibility::NotCompatible;
            info.note = msg("detect.sequencer");
            return info;
        }
        if (starts_with(b, "PLG-AN")) {
            info.compat = Compatibility::NotCompatible;
            info.note = msg("detect.plg150an_editor");
            return info;
        }
        if (looks_like_esall(b)) {
            info.format = FileFormat::EsAll;
            auto f = EsAllFile::parse(b);
            info.model = f.model;
            if (f.model != "S90 ES") {
                info.compat = Compatibility::NotCompatible;
                info.note = msg("detect.total_library_of", f.model);
                return info;
            }
            info.compat = Compatibility::NativeS90ES;
            for (std::uint8_t code : {std::uint8_t(0x08), std::uint8_t(0x09)}) {
                const auto* bank = f.bank(code);
                if (!bank) continue;
                for (std::size_t i = 0; i < bank->positions.size(); ++i) {
                    auto p = f.patch(code, i);
                    if (!p) continue;
                    char where[32];
                    std::snprintf(where, sizeof where, "%02X:%03zu", code, i);
                    info.voices.push_back({where, *p, {}, false});
                }
            }
            return info;
        }
        if (b[0] == 0xF0) {
            info.format = FileFormat::SysEx;
            bool plg_an = false, s90es = false, yamaha = false;
            std::size_t limit = std::min<std::size_t>(b.size(), 200000);
            for (std::size_t i = 0; i + 4 < limit; ++i) {
                if (b[i] != 0xF0 || b[i + 1] != 0x43 || b[i + 2] > 0x3F) continue;
                yamaha = true;
                if (b[i + 3] == 0x5C) plg_an = true;
                if (b[i + 3] == 0x7F && b[i + 4] == 0x01) s90es = true;
            }
            if (plg_an) {
                info.compat = Compatibility::NotCompatible;
                info.model = "PLG150-AN";
                info.note = msg("detect.sysex_plg150an");
            } else if (s90es) {
                info.compat = Compatibility::NativeS90ES;
                info.model = "S90 ES";
                info.note = msg("detect.sysex_s90es");
                // Voci normali dei Bulk Dump (LIB-64): dalla memoria o dall'edit buffer
                const auto found = read_sysex_patches(b);
                int n = 0;
                for (const auto& sp : found.patches) {
                    if (sp.patch.kind() != PatchKind::NormalVoice) continue;
                    char where[32];
                    if (sp.memory)
                        std::snprintf(where, sizeof where, "%02X:%03d", unsigned(*sp.memory), sp.number);
                    else
                        std::snprintf(where, sizeof where, "EB:%03d", n);
                    ++n;
                    info.voices.push_back({where, sp.patch, {}, false});
                }
            } else {
                info.compat = yamaha ? Compatibility::NotCompatible : Compatibility::Unknown;
                info.note = msg(yamaha ? "detect.sysex_yamaha_other" : "detect.sysex_other_maker");
            }
            return info;
        }
        if (starts_with(b, "S400") && ext == ".MIX") {
            info.compat = Compatibility::NotCompatible;
            info.note = msg("detect.mix_sequencer");
            return info;
        }
        static const std::map<std::string, std::string> others = {
            {".MID", "detect.kind_midi"}, {".WAV", "detect.kind_audio"}, {".PDF", "detect.kind_document"},
            {".DOC", "detect.kind_document"}, {".TXT", "detect.kind_text"}, {".RTF", "detect.kind_document"},
            {".JPG", "detect.kind_image"}, {".ZIP", "detect.kind_archive"}, {".RAR", "detect.kind_archive"},
            {".EXE", "detect.kind_program"}};
        auto it = others.find(ext);
        info.note = msg(it != others.end() ? it->second : std::string("detect.unknown"));
    } catch (const FormatError& e) {
        info = FileInfo{};
        info.note = msg("detect.damaged");
        info.note.cause = std::make_shared<const Message>(e.message());
    }
    return info;
}

}  // namespace s90es
