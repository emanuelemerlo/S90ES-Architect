// Total Library di ES Tools (.all). Struttura in docs/Formati:
//
//   modello come stringa MFC ("S90 ES")
//   banchi ripetuti: codice (1), secondo codice (1), numero di posizioni (4, LE)
//   posizione: lunghezza (4, LE; 0 = vuota), messaggi SysEx completi, commento (stringa MFC)
//
// Stringa MFC: 1 byte di lunghezza; se vale FF seguono 2 byte LE (e FFFF + 4 byte per testi enormi).
#pragma once

#include "s90es/patch.hpp"

#include <optional>
#include <string>
#include <vector>

namespace s90es {

struct EsAllSlot {
    Bytes sysex;          // vuoto = posizione libera
    std::string comment;  // testo in Latin-1, come scritto da ES Tools
    bool empty() const { return sysex.empty(); }
};

struct EsAllBank {
    std::uint8_t code = 0;   // 08, 09, 28, 18-1A, 40, 41, 7F
    std::uint8_t code2 = 0;  // 3F, oppure 7F per i master
    std::vector<EsAllSlot> positions;
};

// Tipo di patch contenuto in un banco, dal codice.
std::optional<PatchKind> bank_kind(std::uint8_t code);
const char* bank_name(std::uint8_t code);

class EsAllFile {
public:
    static EsAllFile parse(ByteView file);
    Bytes serialize() const;

    std::string model;  // "S90 ES"
    std::vector<EsAllBank> banks;

    EsAllBank* bank(std::uint8_t code);
    const EsAllBank* bank(std::uint8_t code) const;

    // Patch di una posizione (nullopt se vuota); FormatError se i messaggi non seguono il layout.
    std::optional<Patch> patch(std::uint8_t bank_code, std::size_t slot) const;
    // Scrive una patch nella posizione, come Bulk Dump verso l'edit buffer (device 0, come ES Tools).
    void set_patch(std::uint8_t bank_code, std::size_t slot, const Patch& p);
};

// Riconosce un .all di ES Tools: stringa MFC iniziale con il nome di un modello ES.
bool looks_like_esall(ByteView file);

}  // namespace s90es
