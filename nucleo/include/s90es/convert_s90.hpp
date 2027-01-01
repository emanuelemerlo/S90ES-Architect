// Conversione dei file del Voice Editor S90 (.W4E) verso l'S90 ES (specifica 14).
// Stesso risultato, byte per byte, del convertitore del Voice Editor S90 ES di Yamaha: le tabelle sono
// misurate facendo girare quel convertitore (docs/Conversione), il codice è nostro.
#pragma once

#include "s90es/patch.hpp"

#include <vector>

namespace s90es {

inline constexpr std::size_t kS90VoiceRecord = 0x42 + 0xBF + 4 * 0x98;  // 833
inline constexpr std::size_t kS90DrumRecord = 0x42 + 0x93 + 73 * 0x32;  // 3863
inline constexpr std::size_t kS90PlgRecord = 0x42 + 0x80 + 0x67;        // 297

// Un record del file .W4E -> patch S90 ES.
Patch s90_voice_to_s90es(ByteView record);
Patch s90_drum_to_s90es(ByteView record);
Patch s90_plg_to_s90es(ByteView record);

// File del Voice Editor S90 (.W4E, intestazione "A0682 VCE EDITOR"): 128 voci, 16 drum kit, 3 × 64 voci PLG.
struct S90EditorFile {
    static bool looks_like(ByteView file);
    static S90EditorFile parse(ByteView file);  // patch già convertite
    std::vector<Patch> voices;  // 128
    std::vector<Patch> drums;   // 16
    std::vector<Patch> plg;     // 192 (banchi PLG 1-3)
};

}  // namespace s90es
