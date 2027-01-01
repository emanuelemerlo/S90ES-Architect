// Conversione dei file dei modelli classici (S90 .W4E, Motif .W2E, Motif Rack .W6E) verso l'S90 ES (specifica 14).
// Stesso risultato, byte per byte, del convertitore del Voice Editor S90 ES di Yamaha (per il Motif: la sua catena
// Motif / Motif Rack -> Motif ES -> S90 ES): le tabelle sono misurate facendo girare quel convertitore, il codice è nostro.
#pragma once

#include "s90es/patch.hpp"

#include <optional>
#include <string>
#include <vector>

namespace s90es {

// S90 e Motif: 128 voci, 16 drum kit, 3 × 64 voci PLG. Motif Rack: 256 voci, 32 drum kit, 2 × 64 voci PLG.
enum class ClassicModel { S90, Motif, MotifRack };

inline constexpr std::size_t kClassicVoiceRecord = 0x42 + 0xBF + 4 * 0x98;  // 865
inline constexpr std::size_t kClassicDrumRecord = 0x42 + 0x93 + 73 * 0x32;  // 3863
inline constexpr std::size_t kClassicPlgRecord = 0x42 + 0x80 + 0x67;        // 297
// Motif Rack: il record comprende i byte in fondo fino al passo del file, che il convertitore Yamaha legge
inline constexpr std::size_t kRackVoiceRecord = 0x396, kRackDrumRecord = 0xF3F, kRackPlgRecord = 0x151;
std::size_t classic_record_size(ClassicModel m, PatchKind kind);

// Un record del file -> patch S90 ES.
Patch classic_voice_to_s90es(ClassicModel m, ByteView record);
Patch classic_drum_to_s90es(ClassicModel m, ByteView record);
Patch classic_plg_to_s90es(ClassicModel m, ByteView record);

// File di S90 ("A0682") o Motif ("A0636"): Voice Editor (.W4E .W2E), Voice (.W4V .W2V) e All (.W4A .W2A).
// Dei file All si prendono voci, drum kit e voci PLG. Motif Rack: file del Voice Editor (.W6E, "A0728 VCE").
struct ClassicEditorFile {
    static std::optional<ClassicModel> model_of(ByteView file);
    static bool looks_like(ByteView file) { return model_of(file).has_value(); }
    static ClassicEditorFile parse(ByteView file);  // patch già convertite
    ClassicModel model = ClassicModel::S90;
    std::vector<Patch> voices;  // 128 (Motif Rack 256)
    std::vector<Patch> drums;   // 16 (Motif Rack 32)
    std::vector<Patch> plg;     // 192, banchi PLG 1-3 (Motif Rack 128, banchi 1-2)
};

std::string classic_model_name(ClassicModel m);  // "S90", "Motif", "Motif Rack"

}  // namespace s90es
