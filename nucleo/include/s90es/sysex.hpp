// Messaggi System Exclusive Yamaha dell'S90 ES (specifica 01, docs/Formati).
//
// Bulk Dump:  F0 43 0n 7F 01 bh bl ah am al <dati> cs F7
//   n = device number, bh bl = numero di byte di dati (7 bit ciascuno),
//   ah am al = indirizzo, cs = checksum dei byte da bh all'ultimo dato.
// Model ID 7F 01 (la Data List riporta 7F 00 per errore, vedi docs/Formati).
#pragma once

#include "s90es/bytes.hpp"

#include <optional>
#include <string>
#include <vector>

namespace s90es {

inline constexpr std::uint8_t kYamahaId = 0x43;
inline constexpr std::uint8_t kModelHi = 0x7F;
inline constexpr std::uint8_t kModelLo = 0x01;

struct Address {
    std::uint8_t hi = 0, mid = 0, lo = 0;
    friend bool operator==(const Address&, const Address&) = default;
};

// Checksum Yamaha: somma dei byte, complemento a due, 7 bit.
std::uint8_t checksum(ByteView bytes);
// Tutti i byte a 7 bit (0-127): dentro un SysEx un byte da 128 in su sarebbe un byte di stato
bool seven_bit(ByteView bytes);

// Costruisce un Bulk Dump completo.
Bytes make_bulk_dump(std::uint8_t device, Address addr, ByteView data);

struct BulkDump {
    std::uint8_t device = 0;
    Address addr;
    Bytes data;
};

// Interpreta un singolo messaggio F0..F7; nullopt se non è un Bulk Dump S90 ES valido
// (intestazione, lunghezza o checksum errati).
std::optional<BulkDump> parse_bulk_dump(ByteView msg);

// Divide un flusso di byte nei messaggi F0..F7 che contiene.
// FormatError se un messaggio non è chiuso.
std::vector<ByteView> split_messages(ByteView stream);

// Bulk Control (header/footer) per scrivere in una posizione della memoria utente:
// indirizzo 0E mm nn (header) e 0F mm nn (footer), senza dati.
// mm = banco (08 USER1, 09 USER2, 28 Drum USER, 18-1A PLG, 40 Performance, 41 Multi, 70 Master),
// nn = numero. Da verificare sullo strumento.
Bytes make_bulk_header(std::uint8_t device, std::uint8_t bank, std::uint8_t number);
Bytes make_bulk_footer(std::uint8_t device, std::uint8_t bank, std::uint8_t number);

// ---- Classificazione di un SysEx qualsiasi (MPL-17): a chi è destinato e che cosa fa ----
// Serve per i SysEx contenuti nei file (per esempio un .mid con un Bulk Dump) prima di inviarli.
enum class SysexClass : std::uint8_t {
    S90Memory,      // S90 ES, Bulk Header 0E: scrive in una posizione della memoria utente
    S90System,      // S90 ES, area System (indirizzo 00): impostazioni Utility
    S90EditBuffer,  // S90 ES, Bulk Dump verso l'edit buffer o dentro un blocco di memoria
    S90Parameter,   // S90 ES, Parameter Change: cambio temporaneo
    S90Request,     // S90 ES, richiesta di dati: non cambia nulla, ma provoca risposte
    MotifEs,        // Yamaha Model ID 7F 00 (Motif ES, Motif Rack ES): compatibilità da verificare
    OtherYamaha,    // altri modelli Yamaha (XG 4C, altri Model ID)
    Universal,      // Universal Real Time / Non Real Time (7E, 7F): GM System On, Master Volume...
    OtherMaker,     // altri costruttori (Roland 41, Korg 42...)
    Invalid,        // messaggio troppo corto o non chiuso da F7
};
inline constexpr int kSysexClasses = 10;

struct SysexInfo {
    SysexClass cls = SysexClass::Invalid;
    int device = -1;       // Device Number dei messaggi Yamaha, -1 se non c'è
    bool memory = false;   // scrive nella memoria utente (Bulk Header 0E), anche per Motif ES
    std::string target;    // destinatario leggibile: "S90 ES", "Motif ES / Motif Rack ES", "Yamaha XG", "Roland"...
};
SysexInfo classify_sysex(ByteView msg);

// Stesso messaggio con un altro Device Number (solo Yamaha; il checksum non include quel byte).
Bytes with_device(ByteView msg, std::uint8_t device);

}  // namespace s90es
