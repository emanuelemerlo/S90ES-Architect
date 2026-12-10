// Patch dell'S90 ES come sequenza di blocchi indirizzati.
//
// I dati di una patch sono i payload dei Bulk Dump concatenati nell'ordine della Data List:
// è lo stesso formato dei record nei file nativi Yamaha (docs/Formati). La patch conserva
// sempre tutti i byte, anche quelli che il catalogo non descrive.
#pragma once

#include "s90es/sysex.hpp"

#include <string>
#include <vector>

namespace s90es {

enum class PatchKind { NormalVoice, DrumKit, PlgVoice, Performance, Multi, Master };

const char* to_string(PatchKind k);

struct Block {
    Address addr;
    std::uint16_t size = 0;
};

// Sequenza dei blocchi di una patch S90 ES, con gli indirizzi dell'edit buffer.
// Voce normale, drum kit e voce PLG: verificati sui file .all di ES Tools.
// Performance, multi e master: dalla Data List, da verificare su file reali.
const std::vector<Block>& layout(PatchKind k);

// Dimensione totale dei dati: 956, 3915 (73 tasti), 349, 811, 1507, 83.
std::size_t data_size(PatchKind k);

class Patch {
public:
    Patch(PatchKind kind, Bytes data);  // FormatError se la dimensione non è quella attesa

    // Ricostruisce la patch da una sequenza di Bulk Dump. Gli indirizzi devono seguire il layout.
    static Patch from_messages(PatchKind kind, ByteView stream);

    // Bulk Dump verso l'edit buffer, uno per blocco.
    Bytes to_messages(std::uint8_t device = 0) const;

    PatchKind kind() const { return kind_; }
    const Bytes& data() const { return data_; }
    Bytes& data() { return data_; }

    // Nome: 10 caratteri all'inizio dei dati per ogni tipo di patch
    // (blocco Extra xx 70 00 per le voci, Common per performance, multi e master).
    std::string name() const;
    void set_name(const std::string& name);  // tronca a 10 caratteri, riempie con spazi

private:
    PatchKind kind_;
    Bytes data_;
};

}  // namespace s90es
