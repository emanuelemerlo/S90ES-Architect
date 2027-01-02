// File SysEx dell'S90 ES (LIB-64, EDC-62): Bulk Dump salvati da un programma o catturati dalla linea.
//
// Un file può contenere una o più patch di qualunque tipo, ognuna come lo strumento la trasmette:
// Bulk Header 0E mm nn, i blocchi agli indirizzi dell'edit buffer, Bulk Footer 0F mm nn. mm è il banco
// della memoria (08 USER1, 28 DR USER, 40 Performance...) oppure quello dell'edit buffer (0F voce,
// 2F drum kit, 4F performance, 5F multi, 7F master). Alcuni invii arrivano senza intestazione.
// Anche i file di una sola patch di ES Tools (.voi, .drm, .prf, .mix, .mst) sono così: il bulk
// dell'edit buffer come risponde lo strumento.
#pragma once

#include "s90es/midi.hpp"
#include "s90es/patch.hpp"

#include <optional>
#include <vector>

namespace s90es {

struct SysexPatch {
    Patch patch;
    std::optional<std::uint8_t> memory;  // banco della memoria (codice del Bulk Header), se non è l'edit buffer
    int number = -1;                     // posizione nel banco, se memory
};

struct SysexPatches {
    std::vector<SysexPatch> patches;
    int incomplete = 0;  // patch con blocchi mancanti o di dimensione sbagliata: scartate
};

// Legge tutte le patch S90 ES complete di un flusso di messaggi. Gli altri messaggi (Parameter Change,
// SysEx di altri strumenti, note, messaggi non chiusi) si ignorano.
SysexPatches read_sysex_patches(ByteView stream);

// La patch come la trasmette lo strumento dall'edit buffer: intestazione, blocchi, chiusura.
// Rimandata allo strumento va nell'edit buffer; riletta con read_sysex_patches torna identica.
Bytes sysex_file_for(const Patch& p, std::uint8_t device = 0);

}  // namespace s90es
