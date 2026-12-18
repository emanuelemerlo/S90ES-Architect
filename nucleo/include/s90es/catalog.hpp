// Catalogo suoni (specifica 03): scansione delle cartelle, proposta di importazione per pacchetti,
// archivio interno, indice persistente dei suoni con impronte, duplicati e metadati dell'utente.
//
// I percorsi sono std::filesystem::path; verso l'esterno i nomi sono stringhe UTF-8
// (utf8() / from_utf8()), così funzionano anche i nomi con lettere accentate su Windows.
#pragma once

#include "s90es/detect.hpp"
#include "s90es/message.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace s90es::catalog {

namespace fs = std::filesystem;

std::string utf8(const fs::path& p);
fs::path from_utf8(const std::string& s);
Bytes read_path(const fs::path& p);
// Scrittura sicura (ARC/LIB, «scrittura atomica»): file temporaneo accanto alla destinazione, poi
// sostituzione. Il file esistente non si svuota né si cancella mai prima che il nuovo sia completo;
// con backup = true la versione precedente resta in "<nome>.bak".
void write_atomic(const fs::path& p, ByteView data, bool backup);

// ---- Categorie delle voci (byte 12 e 13 della parte Common), dai dati distribuiti con ES Tools ----
std::string category_code(std::uint8_t main);                    // "Ap", "--" se nessuna
std::string category_name(std::uint8_t main, std::uint8_t sub);  // "Ap:A.PIANO"
int category_count();                                            // 17, compreso "--"

// Impronta del contenuto di un file o di dati: FNV-1a a 64 bit in esadecimale (16 caratteri).
std::string content_hash(ByteView data);

// ---- Scansione e proposta di importazione (ARC-01, ARC-02, ARC-70...ARC-75) ----

enum class Role { Sounds, Document, Midi, Audio, Other };
const char* to_string(Role r);

struct ScannedFile {
    fs::path path;             // percorso completo
    std::string rel;           // relativo alla cartella scandita, separatore '/'
    std::uintmax_t size = 0;
    std::string hash;
    Role role = Role::Other;
    Compatibility compat = Compatibility::Unknown;
    std::string model;
    Message note;
    int sounds = 0;            // voci leggibili (già convertite per l'S90 ES)
    int package = -1;          // indice in Proposal::packages
    bool include = false;      // selezione predefinita (ARC-73)
    bool already = false;      // file identico già nel catalogo (ARC-75)
};

struct ProposedPackage {
    std::string name;          // dalla cartella, modificabile
    std::string folder;        // cartella relativa, "" = la cartella scandita
    bool include = true;
};

struct Proposal {
    fs::path root;
    std::vector<ScannedFile> files;
    std::vector<ProposedPackage> packages;
    bool cancelled = false;
    // Lettura incompleta: cartelle o file non leggibili (permessi, errori del disco). Non è un
    // annullamento: la proposta copre solo ciò che si è potuto leggere.
    bool incomplete = false;
    std::vector<std::string> errors;  // "percorso: motivo"

    int count(Role r, bool only_included = false) const;
    int sounds(bool only_included = false) const;
};

struct ScanOptions {
    std::uintmax_t max_read = 64ull << 20;  // oltre questa dimensione il file non si legge (ARC-06)
    std::vector<std::string> skip_extensions;  // in minuscolo, con il punto
};

// Avanzamento: (fatti, totale, file corrente); restituire false annulla.
using Progress = std::function<bool(std::size_t, std::size_t, const std::string&)>;

// Scansione ricorsiva. I pacchetti sono le cartelle di primo livello che contengono suoni
// (scendendo finché una cartella contiene una sola sottocartella con suoni e nessun file di suoni).
// I file nella cartella scandita formano un pacchetto con il suo nome.
Proposal scan(const fs::path& root, const Progress& progress = {}, const ScanOptions& options = {});

// File identici byte per byte nella cartella da importare (ARC-79, 16/12/2026): lo stesso file in più
// sottocartelle. Indici in Proposal::files, `keep` è quello proposto (pacchetto con più documenti,
// poi percorso più corto, poi ordine alfabetico). Documenti esclusi (seguono il loro pacchetto) e
// file già nel catalogo esclusi (non si importano comunque).
struct SourceDuplicates {
    std::string hash;
    std::vector<int> files;  // il primo è `keep`
    int keep = -1;
};
std::vector<SourceDuplicates> source_duplicates(const Proposal& p);
// Di ogni gruppo con almeno un file scelto si importa solo `keep`; poi follow_documents
void preselect_duplicates(Proposal& p);
// Un pacchetto senza file scelti (a parte i documenti) non porta i documenti identici a uno scelto in
// un altro pacchetto: sarebbe un pacchetto di soli doppioni
void follow_documents(Proposal& p);

// ---- Indice e archivio ----

struct PackageRec {
    int id = 0;
    std::string name;
    std::string folder;     // cartella nell'archivio, relativa
    std::string source;     // cartella di origine
    std::string added;      // data dell'importazione, AAAA-MM-GG
};

struct FileRec {
    int id = 0;
    int package = 0;
    std::string archived;   // percorso nell'archivio, relativo, separatore '/'
    std::string original;   // percorso di origine
    std::string hash;
    std::uintmax_t size = 0;
    Role role = Role::Other;
    Compatibility compat = Compatibility::Unknown;
    std::string model;
};

struct SoundRec {
    int file = 0;           // FileRec::id
    int index = 0;          // posizione tra le voci estratte dal file
    std::string where;      // posizione nel file, per esempio "08:000"
    std::string name;
    std::uint8_t main = 0, sub = 0;  // categoria
    std::string key;        // impronta del suono (ARC-42)
    std::string exact;      // impronta dei byte (ARC-41)
    bool converted = false; // adattato da un altro modello
    bool empty = false;     // voce vuota o di inizializzazione (ARC-44)
};

struct Meta {
    bool favorite = false;
    int rating = 0;         // 0-5
    std::string comment;
    bool empty() const { return !favorite && rating == 0 && comment.empty(); }
};

// ---- Consolidamento e cestino (ARC-45, 15/12/2026) ----

// File identici byte per byte (stessa impronta del file) presenti più volte nell'indice: copie dello
// stesso pacchetto in più cartelle. `keep` è quello proposto da tenere; gli altri si possono togliere.
struct RedundantGroup {
    std::string hash;
    std::vector<int> files;  // FileRec::id, il primo è `keep`
    int keep = 0;
};

struct TrashResult {
    std::string batch;   // cartella del cestino usata
    int files = 0;       // file tolti dall'indice
    int sounds = 0;      // copie di suoni tolte
    int packages = 0;    // pacchetti rimasti vuoti e tolti
    int moved = 0;       // file spostati nel cestino (quelli non più usati da altre voci dell'indice)
    std::vector<std::string> folders;  // cartelle rimaste vuote, ora solo nel cestino
    std::vector<std::string> errors;
};

struct TrashBatch {
    std::string id;      // nome della cartella in .trash
    std::string date;    // AAAA-MM-GG
    int files = 0, sounds = 0, packages = 0;  // voci tolte dall'indice
    int moved = 0;                            // file fisici spostati nel cestino (le voci doppie dello stesso file non ne spostano)
    std::uintmax_t bytes = 0;
    std::vector<std::string> paths;   // file delle voci tolte, relativi all'archivio
    std::vector<std::string> folders; // cartelle rimaste vuote
};

struct ImportResult {
    int packages = 0, files = 0, sounds = 0, documents = 0, duplicates = 0, excluded = 0;
    std::vector<Message> errors;
    bool cancelled = false;
};

// Controllo del catalogo (ARC-80): i file dell'indice ci sono nella cartella? Serve quando il catalogo
// si apre da un'altra cartella o da un altro PC (copia incompleta, file spostati a mano).
struct IntegrityReport {
    std::vector<int> missing;          // FileRec::id: il file non c'è
    std::vector<int> changed;          // FileRec::id: c'è, ma con un'altra dimensione
    std::vector<std::string> strays;   // file nella cartella che l'indice non conosce (relativi, '/')
    bool ok() const { return missing.empty() && changed.empty(); }
};

// Lo stesso controllo su una copia dei dati (per farlo in un altro thread)
IntegrityReport check_integrity(const fs::path& root, const std::vector<FileRec>& files);

class Catalog {
public:
    // Apre (o crea, se manca) l'archivio nella cartella indicata; l'indice è catalog.idx.
    static Catalog open(const fs::path& archive_root);
    void save() const;

    const fs::path& root() const { return root_; }
    const std::vector<PackageRec>& packages() const { return packages_; }
    const std::vector<FileRec>& files() const { return files_; }
    const std::vector<SoundRec>& sounds() const { return sounds_; }

    const PackageRec* package(int id) const;
    const FileRec* file(int id) const;
    bool has_file(const std::string& hash) const;
    // Numero di copie dello stesso suono (impronta) nel catalogo.
    int copies(const std::string& key) const;
    // Documenti del pacchetto (ARC-26, ARC-79).
    std::vector<const FileRec*> documents(int package) const;

    // Segna nella proposta i file già presenti e li toglie dalla selezione (ARC-75).
    void mark_known(Proposal& p) const;
    // Copia i file scelti nell'archivio e li indicizza (ARC-77, ARC-78). Salva l'indice.
    ImportResult import(const Proposal& p, const Progress& progress = {});
    // Toglie un pacchetto e i suoi file non condivisi (ARC-78). Salva l'indice.
    void remove_package(int id);

    // File identici presenti più volte (solo suoni, MIDI, audio e altro; i documenti seguono i loro file)
    std::vector<RedundantGroup> redundant() const;
    // Toglie dall'indice i file indicati e i loro suoni; i documenti di un pacchetto che resta senza
    // file, identici a un documento che resta altrove, li seguono. I file fisici non più usati e le
    // cartelle rimaste vuote vanno nel cestino (.trash/<data-ora>), da cui si possono ripristinare.
    // `now` è "AAAA-MM-GG HH:MM:SS". Salva l'indice.
    TrashResult consolidate(const std::vector<int>& file_ids, const std::string& now);
    std::vector<TrashBatch> trash() const;
    TrashResult restore(const std::string& batch);   // salva l'indice
    // Cancella le cartelle del cestino più vecchie di `days` giorni rispetto a `today` (AAAA-MM-GG)
    int purge_trash(int days, const std::string& today);
    void empty_trash();

    // ARC-80: confronta l'indice con la cartella (esistenza e dimensione, senza leggere i file)
    IntegrityReport check() const;
    // Cerca in `folder` (e sottocartelle) i file mancanti o cambiati, per contenuto (impronta), e li
    // rimette al loro posto nell'archivio. Restituisce quanti ne ha rimessi. L'indice non cambia.
    int relink(const fs::path& folder, const Progress& progress = {});

    // Voce S90 ES del suono, letta dal file nell'archivio (per l'ascolto e l'invio).
    std::optional<Patch> sound_patch(const SoundRec& s) const;

    Meta meta(const std::string& key) const;
    void set_meta(const std::string& key, const Meta& m);  // salva l'indice

    // Impronte calcolate con una regola più vecchia (indice in versione 1): vanno ricalcolate.
    bool needs_rekey() const { return needs_rekey_; }
    // L'indice mancava ed è stato ripreso dalla copia di sicurezza (catalog.idx.bak)
    bool recovered() const { return recovered_; }
    // Ricalcola le impronte rileggendo i file dell'archivio; preferiti, valutazioni e commenti
    // passano alle nuove impronte (si uniscono se due suoni diventano uno). Salva l'indice.
    // Restituisce quanti file non si sono potuti rileggere (le loro impronte restano invariate).
    std::size_t rekey(const Progress& progress = {});

private:
    void index_sounds(const FileRec& f, const FileInfo& info);
    fs::path root_;
    std::vector<PackageRec> packages_;
    std::vector<FileRec> files_;
    std::vector<SoundRec> sounds_;
    std::map<std::string, Meta> meta_;
    std::map<std::string, int> copies_;
    int next_package_ = 1, next_file_ = 1;
    bool needs_rekey_ = false;
    bool recovered_ = false;
};

}  // namespace s90es::catalog
