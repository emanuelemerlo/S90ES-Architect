// Formati degli altri modelli della famiglia ES, conversioni verso l'S90 ES e impronta del suono.
// Regole e verifiche: docs/Formati e specifica 03.
#pragma once

#include "s90es/patch.hpp"

#include <string>
#include <vector>

namespace s90es {

inline constexpr std::size_t kVoiceCommon = 312;
inline constexpr std::size_t kElementS90ES = 161;
inline constexpr std::size_t kElementMotifES = 159;
inline constexpr std::size_t kVoiceMotifES = kVoiceCommon + 4 * kElementMotifES;  // 948
inline constexpr std::size_t kVoiceRackES = kVoiceMotifES + 4;                    // 952

struct ConversionReport {
    std::vector<int> disabled_elements;  // Element (1-4) spenti perché usavano una waveform utente
    bool changed() const { return !disabled_elements.empty(); }
};

// Voce normale Motif ES o MO6/MO8 (948 byte) -> S90 ES (956). Per ogni Element inserisce
// Half Damper Switch (00) dopo l'Oscillator e AEG Sustain Time (7F) dopo l'Amplitude.
// Un Element su waveform utente non ha equivalente: viene spento (waveform preset 1).
Patch motif_es_voice_to_s90es(ByteView voice948, ConversionReport* report = nullptr);

// Voce Motif Rack ES (952 byte) -> Motif ES (948): toglie i 4 byte dopo la parte Common.
Bytes rack_es_voice_to_motif_es(ByteView voice952);

// Impronta del suono di una voce S90 ES: dati senza ciò che non cambia il timbro
// (nome, categoria, funzione delle manopole CS, contenuto degli Element spenti).
// Due voci con la stessa impronta suonano uguali (specifica 03, ARC-42).
Bytes sound_key(const Patch& voice);
std::uint64_t sound_hash(const Patch& voice);

// File editor Motif Rack ES (.w9e, intestazione "A0793 VCE"): formato a offset fissi.
struct RackEsFile {
    static bool looks_like(ByteView file);
    static RackEsFile parse(ByteView file);
    std::vector<std::string> voice_names;  // 256
    std::vector<Bytes> voices;             // 256 voci da 952 byte
};

}  // namespace s90es
