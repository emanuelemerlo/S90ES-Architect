// Total Library (specifica 02): i banchi utente dell'S90 ES in un documento, salvato nel formato
// .all di ES Tools. Modifiche con annulla e ripeti, dipendenze tra patch (performance e multi usano
// voci utente) con riferimenti aggiornati quando una voce si sposta, trasferimenti con lo strumento.
#pragma once

#include "s90es/convert_s90.hpp"
#include "s90es/esall.hpp"
#include "s90es/midi.hpp"
#include "s90es/sysex_file.hpp"
#include "s90es/ysfc.hpp"

#include <functional>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace s90es::library {

// Banchi di una Total Library S90 ES, nell'ordine del file .all.
struct BankInfo {
    std::uint8_t code;      // codice nel file .all
    std::uint8_t memory;    // banco del Bulk Header nello strumento (il Master è 70 in memoria, 7F nel .all)
    PatchKind kind;
    int size;
    const char* name;       // "USER1", "USER2", "DR USER", "PLG1", ..., "PERFORMANCE", "MULTI", "MASTER"
    std::uint8_t msb, lsb;  // Bank Select per i riferimenti dalle parti (0 se non riferibile)
};
const std::vector<BankInfo>& banks();
const BankInfo* bank_info(std::uint8_t code);

struct SlotRef {
    std::uint8_t bank = 0;  // codice .all
    int index = 0;
    bool operator==(const SlotRef&) const = default;
    bool operator<(const SlotRef& o) const { return bank != o.bank ? bank < o.bank : index < o.index; }
};
std::string slot_label(const SlotRef& s);  // "USER1:005 (A05)"

// Riferimento di una parte a una voce: posizione nei dati della parte e voce indicata.
struct PartRef {
    std::size_t offset;     // offset del Bank MSB nei dati della patch padre
    SlotRef target;
};
// Voci utente usate da una performance o da un multi (LIB-30). Il master è da verificare: nessuno.
std::vector<PartRef> part_refs(const Patch& parent);
// Il tipo di patch ha una categoria (byte 12 e 13 dei dati): voci normali, drum kit, voci PLG, performance.
bool has_category(PatchKind k);

struct Slot {
    std::optional<Patch> patch;
    std::string comment;
    bool operator==(const Slot& o) const;
};

class TotalLibrary {
public:
    TotalLibrary();  // libreria vuota con tutti i banchi
    static TotalLibrary open(const std::filesystem::path& file);
    void save(const std::filesystem::path& file);
    // Importa le voci normali di un file (nativo o adattabile) a partire da USER1:001 (LIB-04).
    // Restituisce quante voci sono entrate.
    int import_voices(const std::vector<Patch>& voices, SlotRef start = {0x08, 0});

    const std::filesystem::path& path() const { return path_; }
    bool modified() const { return modified_; }
    // Contenuto che non va salvato per forza (la copia dello strumento aperta all'avvio)
    void mark_unmodified() { modified_ = false; }
    // Copia di recupero riaperta: torna a puntare al file d'origine, con le modifiche da salvare
    void mark_modified() { modified_ = true; }
    void set_path(const std::filesystem::path& p) { path_ = p; }
    // Contenuto del file .all/.s90es, senza scriverlo (copie di recupero)
    Bytes serialize() const { return file_.serialize(); }

    Slot slot(const SlotRef& s) const;
    std::string name(const SlotRef& s) const;  // nome della patch, "" se vuota

    // Modifiche (ognuna è un passo di annulla). Una voce che si sposta aggiorna le parti che la usano.
    void set(const SlotRef& s, const Slot& v, const std::string& label = "set");
    // Più posizioni in un solo passo di annulla (per esempio i banchi ricevuti dallo strumento).
    void set_many(const std::vector<std::pair<SlotRef, Slot>>& values, const std::string& label);
    // Prima posizione vuota dei banchi indicati, se c'è.
    std::optional<SlotRef> first_empty(const std::vector<std::uint8_t>& bank_codes) const;
    void set_patch(const SlotRef& s, const Patch& p);
    void rename(const SlotRef& s, const std::string& name);
    void set_comment(const SlotRef& s, const std::string& comment);
    // Proprietà di più posizioni in un passo (LIB-11): categoria (principale 0-16, sottocategoria 0-3; voci,
    // drum kit, voci PLG e performance) e commento. Un valore assente resta com'è. Restituisce le posizioni cambiate.
    int set_properties(const std::vector<SlotRef>& refs, std::optional<std::pair<int, int>> category,
                       std::optional<std::string> comment);
    void clear(const SlotRef& s);
    void swap(const SlotRef& a, const SlotRef& b);
    // Sposta le posizioni scelte a partire da "to" nello stesso banco, come un trascinamento (LIB-13).
    void move(std::uint8_t bank, std::vector<int> from, int to);
    // Copia (LIB-20): le patch sovrascrivono le posizioni da "to" in avanti, senza superare il banco.
    void paste(const std::vector<Slot>& clip, const SlotRef& to);
    // Riordina le posizioni "rows" dello stesso banco: in rows[k] va la patch che era in order[k] (LIB-14).
    // order è una permutazione di rows. Le parti che usano le voci spostate seguono.
    void arrange(std::uint8_t bank, const std::vector<int>& rows, const std::vector<int>& order);

    // ---- Copia con le patch figlie (LIB-21) ----
    // Una patch copiata porta con sé le voci utente che usa, come erano nella libreria d'origine.
    struct Clip {
        Slot slot;
        std::vector<std::pair<SlotRef, Slot>> children;
    };
    Clip clip(const SlotRef& s) const;
    struct PasteResult {
        int pasted = 0;
        int children_same = 0;     // già presenti nella stessa posizione
        int children_reused = 0;   // presenti altrove: le parti puntano lì
        int children_added = 0;    // aggiunte nella prima posizione libera
        int children_missing = 0;  // nessuna posizione libera: la parte punta ancora alla vecchia posizione
    };
    // Come paste(); con with_children le voci usate entrano anche nella libreria, se mancano, e le parti
    // della patch incollata puntano alla loro nuova posizione. Un solo passo di annulla.
    PasteResult paste_family(const std::vector<Clip>& clip, const SlotRef& to, bool with_children);

    // ---- Duplicati (LIB-24) ----
    // Criterio: stesso tipo e stessi dati; con ignore_name il nome (10 caratteri) non conta. Il commento
    // non conta mai. Ogni gruppo ha almeno due posizioni, nell'ordine della libreria.
    std::vector<std::vector<SlotRef>> duplicates(const std::vector<SlotRef>& scope, bool ignore_name) const;
    // Svuota le posizioni "remove"; le parti che le usavano puntano alla copia tenuta (keep). Un passo.
    void remove_duplicates(const std::vector<std::pair<SlotRef, SlotRef>>& remove_keep);

    bool can_undo() const { return !undo_.empty(); }
    bool can_redo() const { return !redo_.empty(); }
    std::string undo_label() const { return undo_.empty() ? "" : undo_.back().label; }
    void undo();
    void redo();

    // Dipendenze (LIB-30, LIB-32)
    std::vector<SlotRef> children(const SlotRef& parent) const;  // voci usate
    std::vector<SlotRef> parents(const SlotRef& child) const;    // performance e multi che la usano

    // ---- Controllo prima di salvare o trasmettere (ARC-64) ----
    struct Issue {
        enum class Kind {
            MissingVoice,  // una parte usa una voce utente vuota (where = performance o multi, target = voce)
            NeedsBoard,    // il banco PLG contiene voci: servono le schede (where = prima posizione usata, count)
            UsesPlgVoice,  // una parte usa una voce PLG utente (where = padre, target = voce PLG)
        };
        Kind kind;
        SlotRef where;
        SlotRef target{};
        int count = 0;
    };
    std::vector<Issue> check() const;
    // Posizioni piene e vuote di un banco
    int used(std::uint8_t bank) const;

private:
    struct Change {
        SlotRef where;
        Slot before, after;
    };
    struct Step {
        std::string label;
        std::vector<Change> changes;
    };
    Slot& at(const SlotRef& s);
    void apply(Step step);
    // Aggiorna i riferimenti delle parti per le voci spostate (vecchia -> nuova posizione).
    void reindex(Step& step, const std::vector<std::pair<SlotRef, SlotRef>>& moved);

    EsAllFile file_;
    std::filesystem::path path_;
    bool modified_ = false;
    std::vector<Step> undo_, redo_;
};

// ---- Trasferimenti di banchi con lo strumento (LIB-40, LIB-41, LIB-42) ----

class Transfer {
public:
    struct Item {
        SlotRef where;
        std::optional<Patch> write;  // vuoto = lettura
    };
    struct Result {
        SlotRef where;
        std::optional<Patch> read;
        Message error;
        std::optional<Patch> stored;  // scrittura: com'è stata riletta dallo strumento
    };
    Transfer(midi::Service& s, std::vector<Item> items, bool force = false);
    // Va chiamato a ogni poll del servizio. Restituisce true quando ha finito.
    bool step(midi::Clock now);
    void cancel() { cancelled_ = true; }
    bool cancelled() const { return cancelled_; }
    int done() const { return int(results_.size()); }
    int total() const { return int(items_.size()); }
    int errors() const;
    const std::vector<Result>& results() const { return results_; }
    // Chiusura della cornice di scrittura (11 00 00) non riuscita: le scritture non sono certe
    const Message& close_error() const { return close_error_; }

private:
    Message close_error_;
    midi::Service& svc_;
    std::vector<Item> items_;
    std::vector<Result> results_;
    bool force_, waiting_ = false, cancelled_ = false;
    bool writing_ = false;   // cornice di scrittura aperta (Bulk 10 00 00 … 11 00 00)
};

// ---- File dello strumento (.S7A, .S7V, .S7E) come libreria ----------------------------------
//
// Apertura: ogni voce, drum kit, voce PLG, performance, multi e master del file nella sua posizione;
// i blocchi che la libreria non tiene (sistema, arpeggi utente, catena) restano nel file d'origine.
TotalLibrary library_from_ysfc(const YsfcFile& f);
// File del Voice Editor S90 (.W4E) o Motif (.W2E) convertito per l'S90 ES (spec 14): voci in USER1, drum kit in DR USER
// (1-16), voci PLG nei tre banchi PLG USER. La libreria non resta legata al file (non si riscrive un .W4E).
TotalLibrary library_from_classic_editor(const ClassicEditorFile& f);
// File SysEx dell'S90 ES (LIB-64): le patch della memoria utente nella loro posizione, quelle dell'edit
// buffer (o di un banco preset) nella prima posizione libera del loro tipo. unplaced: patch rimaste fuori
// perché i banchi del loro tipo sono pieni.
TotalLibrary library_from_sysex(const SysexPatches& f, int* unplaced = nullptr);
// Il file contiene patch che la libreria tiene (per avvisare se un .S7V/.S7E perderebbe qualcosa)
bool has_non_voice_patches(const TotalLibrary& lib);
bool has_comments(const TotalLibrary& lib);
// Scrittura. Le posizioni vuote prendono la patch iniziale del tipo (init). Voci: .S7V o .S7E.
// All (.S7A): servono i blocchi di sistema, arpeggi e catena di un .S7A vero (template), che restano
// tali e quali; la libreria sostituisce voci, drum kit, PLG, performance, multi e master.
Bytes voice_file_from_library(const TotalLibrary& lib, bool voice_editor, const std::function<Patch(PatchKind)>& init);
Bytes all_file_from_library(const TotalLibrary& lib, const YsfcFile& all_template, const std::function<Patch(PatchKind)>& init);

}  // namespace s90es::library
