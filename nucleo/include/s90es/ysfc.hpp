// Contenitore YSFC dei file nativi Yamaha della famiglia Motif ES / S90 ES
// (.S7A .S7V .S7E, .W7A .W7V .W7E, .M7A). Struttura in docs/Formati.
//
//   0x000  intestazione di 128 byte (codice modello, tipo file, versione, "YSFC" a 0x30)
//   0x080  directory: coppie tag (4) + offset (4, big-endian), poi riempimento fino a 0x200
//   blocchi contigui: tag (4), lunghezza totale (4, BE), 24 byte di riempimento, contenuto
//
// Ogni tipo di oggetto ha un blocco indice E*** (voci da 32 byte) e un blocco dati D***
// (tabella di record da 32 byte, poi i dati). Il blocco DROT elenca tutti gli oggetti.
#pragma once

#include "s90es/patch.hpp"

#include <optional>
#include <string>
#include <vector>

namespace s90es {

enum class YsfcModel { S90ES, MotifES, MO, Other };

struct YsfcChunk {
    std::string tag;  // 4 caratteri
    Bytes raw;        // blocco intero, intestazione compresa
    // false per i segnaposto: voce di directory che punta a un'area senza intestazione
    // (per esempio DWFM vuoto in fondo ai file S90), conservata così com'è.
    bool proper = true;
};

// Oggetto elencato in un blocco indice.
struct YsfcObject {
    std::string kind_tag;     // "NVC", "DVC", "PVC", "PFM", "MLT", "MST", ...
    std::size_t entry = 0;    // posizione della voce nel blocco indice
    std::string name;         // nome nell'indice
    std::uint8_t bank = 0;    // codice banco (08, 09, 28, 18-1A, ...)
    std::uint8_t number = 0;  // posizione nel banco
    std::uint32_t id = 0;     // identificativo condiviso con DROT
    std::size_t data_offset = 0;  // posizione dei dati nel blocco D***
    std::size_t size = 0;
};

class YsfcFile {
public:
    static YsfcFile parse(ByteView file);  // FormatError se la struttura non è valida
    Bytes serialize() const;               // stessi byte del file letto, se non modificato

    std::string model_code() const;  // primi 5 caratteri: " 8E24", "A0745", " 8E57"...
    std::string file_type() const;   // "ALL", "VCE EDITOR", "VOICE"...
    YsfcModel model() const;

    const std::vector<YsfcChunk>& chunks() const { return chunks_; }
    const YsfcChunk* chunk(const std::string& tag) const;

    // Oggetti di un tipo, nell'ordine dell'indice (le voci vuote sono saltate).
    std::vector<YsfcObject> objects(const std::string& kind_tag) const;
    ByteView object_data(const YsfcObject& o) const;

    // Sostituisce i dati di un oggetto (stessa dimensione) e allinea il nome nell'indice e in DROT.
    void set_object_data(const YsfcObject& o, ByteView data);

    // Patch S90 ES di un oggetto. Le voci Motif ES/MO (948 byte) vanno convertite (convert.hpp);
    // per i drum kit si prendono i 73 tasti usati dei 96 del record.
    Patch patch(const YsfcObject& o, PatchKind kind) const;

private:
    YsfcChunk* chunk_mut(const std::string& tag);
    Bytes header_;
    std::uint8_t dir_fill_ = 0;
    std::vector<YsfcChunk> chunks_;
};

// ---- Costruzione da zero (file per lo strumento, penna USB) ----------------------------------
//
// Struttura ricavata dai file di esempio e verificata ricostruendoli identici (tests.cpp):
//   intestazione: codice modello (5), spazio, tipo (10), "Ver 01.00" (16), FF x16, "YSFC", FF fino a 0x80
//   directory: E*** di tutti i gruppi, poi DROT e i D*** nello stesso ordine
//   E***: voci da 32 byte = nome (16), 00, banco, 00, numero, dimensione, posizione del record in D***, id
//   D***: record da 32 byte = id, 0, posizione dei dati, FF x20; poi i dati, ognuno portato a multipli
//         di 16 byte con FF
//   DROT: record 0 = 0, numero di oggetti, lunghezza del blocco; poi un elemento per oggetto =
//         tag E***, id, categoria, banco della radice, 00, numero, FF x4, nome (16). Gli id vanno da 1 nell'ordine dei gruppi.
// Ogni file di esempio ha tutte le posizioni dei banchi occupate: niente voci vuote.
struct YsfcItem {
    std::string name;  // 16 byte; più corto si completa con 00 ("system" e "seq chain" vanno passati con gli spazi)
    std::uint8_t category = 0, bank = 0, number = 0;
    Bytes data;  // record del file (drum kit: 96 tasti, vedi ysfc_record)
    // Banco nella radice: per voci normali e PLG è lo stesso dell'indice; per gli altri l'indice ha 00
    // e la radice il codice del tipo (drum kit 28, performance 40, multi 41, master 00).
    std::uint8_t root_bank = 0;
};
struct YsfcGroup {
    std::string kind_tag;  // "NVC", "DVC", ... ; "WFM" senza oggetti (blocco vuoto, come nei file Yamaha)
    std::vector<YsfcItem> items;
};
// root_id: id della voce "root" di EROT (0 in tutti i file Yamaha; un solo esempio, fatto da un altro programma, ne ha uno)
Bytes build_ysfc(const std::string& model_code, const std::string& file_type, const std::vector<YsfcGroup>& groups,
                 std::uint32_t root_id = 0);
std::uint32_t ysfc_root_id(const YsfcFile& f);

// Gruppi di un file letto, nell'ordine della directory (per ricostruirlo o riprenderne sistema e arpeggi).
std::vector<YsfcGroup> ysfc_groups(const YsfcFile& f);

// Record del file per una patch: i dati come sono, salvo i drum kit, completati con i 23 tasti
// non usati (96 nel file, 73 nello strumento; record fisso, uguale in tutti i file di esempio).
Bytes ysfc_record(const Patch& p);
// Voce PLG vuota («----------») per le posizioni PLG libere.
Patch empty_plg_voice();
// Voce dell'indice per una patch: nome, categoria (byte 12 dei dati per voci e performance), banco e numero.
// bank è il codice del banco per voci normali (08, 09) e PLG (18-1A); per gli altri tipi si ricava dal tipo.
YsfcItem ysfc_item(const Patch& p, std::uint8_t bank, std::uint8_t number);

// File con le sole voci utente (USER1, USER2, drum kit utente, PLG1-3): .S7V (tipo "VOICE", caricato
// dallo strumento come All Voice) o .S7E (tipo "VCE EDITOR", il file del Voice Editor Yamaha).
// I vettori vanno pieni: 256 voci normali, 32 drum kit, 192 voci PLG (64 per scheda).
Bytes build_voice_file(const std::vector<Patch>& normal, const std::vector<Patch>& drums,
                       const std::vector<Patch>& plg, bool voice_editor);

bool looks_like_ysfc(ByteView file);
// File di campioni (tipo "SAMPLE": .W8x, .S8x, .M8A, .W3x...): contenitore con un'altra
// directory, non letto. L'S90 ES non ha memoria campioni.
bool is_sample_file(ByteView file);

}  // namespace s90es
