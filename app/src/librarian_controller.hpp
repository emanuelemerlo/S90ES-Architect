// Total Librarian nell'interfaccia (specifica 02): banchi utente, modifiche con annulla,
// dipendenze, file .all, scambio di banchi e patch con lo strumento.
#pragma once

#include "s90es/library.hpp"
#include "app_log.hpp"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <map>
#include <memory>
#include <optional>
#include <set>

class MidiController;
class CatalogController;

class SlotsModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles { LabelRole = Qt::UserRole + 1, NameRole, CategoryRole, CommentRole, EmptyRole, ParentRole, ChildRole, SlotRole };
    explicit SlotsModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex& = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void reset(const s90es::library::TotalLibrary* lib, std::uint8_t bank, std::set<s90es::library::SlotRef> parents,
               std::set<s90es::library::SlotRef> children, std::vector<int> order);
    // Posizione nel banco della riga mostrata (la vista può essere ordinata, LIB-12)
    int slotAt(int row) const { return row >= 0 && row < int(order_.size()) ? order_[std::size_t(row)] : row; }
    int rowOf(int slot) const;

private:
    std::vector<int> order_;
    const s90es::library::TotalLibrary* lib_ = nullptr;
    std::uint8_t bank_ = 0x08;
    std::set<s90es::library::SlotRef> parents_, children_;
};

class LibrarianController : public QObject {
    Q_OBJECT
    Q_PROPERTY(SlotsModel* slotList READ slotsModel CONSTANT)
    Q_PROPERTY(QVariantList banks READ banks NOTIFY libraryChanged)
    Q_PROPERTY(int bank READ bank WRITE setBank NOTIFY bankChanged)          // codice .all
    Q_PROPERTY(QString fileName READ fileName NOTIFY libraryChanged)
    // La libreria aperta è la copia dello strumento (ultima lettura), aperta all'avvio o con «Apri la copia»
    Q_PROPERTY(bool instrumentCopy READ instrumentCopy NOTIFY libraryChanged)
    Q_PROPERTY(bool listening READ listening NOTIFY listeningChanged)   // frase di prova in corso
    Q_PROPERTY(bool hasPath READ hasPath NOTIFY libraryChanged)  // la libreria ha già un file: «Salva» non chiede dove
    Q_PROPERTY(bool modified READ modified NOTIFY libraryChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY libraryChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY libraryChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)
    Q_PROPERTY(QString remainingText READ remainingText NOTIFY progressChanged)  // «circa 4 minuti»; vuoto finché non è stimabile
    Q_PROPERTY(bool isVoiceBank READ isVoiceBank NOTIFY bankChanged)
    Q_PROPERTY(int current MEMBER current_ NOTIFY currentChanged)  // posizione selezionata nella pagina
    // Ordinamento della vista (LIB-12): "" = per posizione, "name", "category", "comment". Non cambia la memoria
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY libraryChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending NOTIFY libraryChanged)
    Q_PROPERTY(bool hasClipboard READ hasClipboard NOTIFY clipboardChanged)
    // Opzioni (LIB-07, LIB-21): avvio "empty" o "last"; patch figlie "ask", "always", "never"
    Q_PROPERTY(QString startup READ startup WRITE setStartup NOTIFY optionsChanged)
    Q_PROPERTY(QString pasteChildren READ pasteChildren WRITE setPasteChildren NOTIFY optionsChanged)
    Q_PROPERTY(bool autoListen READ autoListen WRITE setAutoListen NOTIFY optionsChanged)  // LIB-65
    Q_PROPERTY(QString bankKind READ bankKind NOTIFY bankChanged)
    // Più librerie aperte (LIB-03): [{name, modified, path}], e quella attiva
    Q_PROPERTY(QVariantList documents READ documents NOTIFY libraryChanged)
    Q_PROPERTY(int mirrorRevision READ mirrorRevision NOTIFY mirrorChanged)
    Q_PROPERTY(int activeDocument READ activeDocument NOTIFY libraryChanged)
    // Cartella predefinita delle librerie (Documenti/S90ES Architect/Librerie) e librerie che contiene
    Q_PROPERTY(QString libraryFolder READ libraryFolder CONSTANT)
    // Copie di recupero lasciate da una sessione chiusa male: [{title, path, saved}]
    Q_PROPERTY(QVariantList recoveryItems READ recoveryItems NOTIFY recoveryChanged)  // "voice", "drum", "plg", "performance", "multi", "master"

public:
    LibrarianController(MidiController* midi, CatalogController* catalog, QObject* parent = nullptr);

    SlotsModel* slotsModel() { return &model_; }
    // Per il Voice Editor
    std::optional<s90es::Patch> slotPatch(int index) const { return lib().slot(ref(index)).patch; }
    std::optional<s90es::Patch> patchAt(int code, int index) const { return lib().slot({std::uint8_t(code), index}).patch; }
    QString slotLabel(int index) const;
    void putPatch(int bank, int index, const s90es::Patch& p);
    // PRF-11: la voce nella copia dello strumento e nella libreria aperta; copiarne alcune nella libreria
    std::optional<s90es::Patch> instrumentPatch(const s90es::library::SlotRef& s) const { return mirror_.slot(s).patch; }
    std::optional<s90es::Patch> libraryPatch(const s90es::library::SlotRef& s) const { return lib().slot(s).patch; }
    void putVoices(const std::vector<std::pair<s90es::library::SlotRef, s90es::Patch>>& voices);
    QVariantList banks() const;
    int bank() const { return bank_; }
    void setBank(int code);
    QString fileName() const;
    bool hasPath() const { return !lib().path().empty(); }
    bool modified() const { return lib().modified(); }
    bool canUndo() const { return lib().can_undo(); }
    bool canRedo() const { return lib().can_redo(); }
    bool busy() const { return transfer_ != nullptr; }
    QVariantList documents() const;
    int activeDocument() const { return active_; }
    Q_INVOKABLE void switchTo(int doc);
    Q_INVOKABLE void newDocument();                 // una libreria nuova in più
    Q_INVOKABLE bool documentModified(int doc) const;
    Q_INVOKABLE void closeDocument(int doc);        // senza chiedere: la pagina chiede prima se è modificata
    // Trascinamento (LIB-13): nella stessa libreria e nello stesso banco sposta le posizioni scelte davanti
    // a "target" (le parti seguono le voci); verso un'altra libreria le copia, con le voci usate secondo
    // l'opzione delle patch figlie, dalla posizione "target" del banco dello stesso tipo
    Q_INVOKABLE void dropRows(const QVariantList& rows, int toDoc, int target);  // target -1: primo tratto libero
    double progress() const;
    QString progressText() const { return progressText_; }
    QString remainingText() const;
    bool isVoiceBank() const;
    QString sortKey() const { return sortKey_; }
    bool sortDescending() const { return sortDesc_; }
    bool hasClipboard() const { return !clipboard_.empty(); }
    QString startup() const { return startup_; }
    void setStartup(const QString& v);
    QString pasteChildren() const { return pasteChildren_; }
    bool autoListen() const { return autoListen_; }
    void setAutoListen(bool on);
    void setPasteChildren(const QString& v);
    QString bankKind() const;
    void start();  // opzioni di avvio (LIB-07): riapre l'ultima libreria se richiesto

    // Documento
    Q_INVOKABLE void newLibrary();
    Q_INVOKABLE void newNamed(const QString& name);           // nuova libreria con il nome scelto
    // Rinomina: una libreria salvata rinomina il suo file (stessa cartella); vuoto se riuscito, altrimenti il motivo
    Q_INVOKABLE QString renameDocument(int doc, const QString& name);
    Q_INVOKABLE QString documentTitle(int doc) const;
    QString libraryFolder() const;
    Q_INVOKABLE QVariantList folderLibraries() const;          // [{name, path, date, open}] della cartella predefinita
    // Recupero (salvataggio automatico ogni minuto delle librerie modificate)
    QVariantList recoveryItems() const { return recovery_; }
    Q_INVOKABLE void restoreRecovery();
    Q_INVOKABLE void discardRecovery();
    Q_INVOKABLE void cleanExit();                              // uscita regolare: niente da recuperare
    Q_INVOKABLE bool open(const QUrl& file);
    Q_INVOKABLE bool save();
    // allTemplate: per un .S7A, il file All dello strumento da cui prendere sistema, arpeggi e catena
    Q_INVOKABLE bool saveAs(const QUrl& file, const QString& allTemplate = {});
    Q_INVOKABLE bool saveAllWithTemplate(const QUrl& allTemplate);  // dopo allTemplateNeeded
    Q_INVOKABLE int importFile(const QUrl& file, int index);  // voci di un file nativo o adattabile

    // Modifiche
    Q_INVOKABLE void rename(int index, const QString& name);
    Q_INVOKABLE void setComment(int index, const QString& text);
    Q_INVOKABLE void clear(const QVariantList& rows);
    Q_INVOKABLE void move(const QVariantList& rows, int to);
    Q_INVOKABLE void copy(const QVariantList& rows);
    Q_INVOKABLE void paste(int index);
    // Incolla deciso dall'utente quando l'opzione è "ask" (segnale pasteChildrenNeeded)
    Q_INVOKABLE void pasteWith(int index, bool withChildren);
    // Vista e selezione (LIB-12, LIB-14, LIB-15)
    Q_INVOKABLE void sortBy(const QString& key);           // stessa chiave: inverte; "" torna all'ordine delle posizioni
    Q_INVOKABLE int slotAt(int row) const { return model_.slotAt(row); }
    Q_INVOKABLE int rowOf(int slot) const { return model_.rowOf(slot); }
    Q_INVOKABLE void sortSelected(const QVariantList& rows, const QString& key, bool descending);
    // Ricerca su tutti i banchi: nome, categoria, commento. {code, bank, index, label, name, category, comment, field}
    Q_INVOKABLE QVariantList search(const QString& text) const;
    // Scambio tra posizioni, anche di banchi diversi dello stesso tipo (LIB-22)
    Q_INVOKABLE void swapWith(int index, int code, int target);
    // Duplicati (LIB-24): gruppi [{items: [{code, index, label, name, comment}]}]; scope vuoto = tutta la libreria
    Q_INVOKABLE QVariantList findDuplicates(const QVariantList& rows, bool ignoreName) const;
    // remove: [{code, index, keepCode, keepIndex}]
    Q_INVOKABLE void removeDuplicates(const QVariantList& remove);
    // Esportazioni (LIB-05, LIB-06)
    // Proprietà (LIB-11): categoria e commento di più posizioni in un passo; categoryIndex -1 la lascia com'è
    Q_INVOKABLE QVariantList categoryChoices() const;
    Q_INVOKABLE bool anyCategory(const QVariantList& rows) const;
    Q_INVOKABLE int setProperties(const QVariantList& rows, int categoryIndex, bool changeComment, const QString& comment);
    Q_INVOKABLE bool exportNames(const QUrl& file);
    Q_INVOKABLE bool exportCakewalk(const QUrl& file);
    // Seleziona la posizione sullo strumento (LIB-45): Bank Select e Program Change, o Mode Change e Program Change
    Q_INVOKABLE void selectOnInstrument(int index);
    Q_INVOKABLE bool selectable(int index) const;
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE QVariantMap details(int index) const;
    // Dal Catalogo suoni: nella posizione indicata (-1 = prima posizione vuota di USER1/USER2).
    Q_INVOKABLE QString addCatalogSound(int catalogRow, int index);
    // Scelta della posizione (revisione 3/12, bug 9 e 14)
    // Banchi della libreria per un tipo ("voice", "drum", "performance", "master", "multi"): {code, name, size}
    Q_INVOKABLE QVariantList targetBanks(const QString& kind) const;
    // Tipo del suono del catalogo ("voice", "drum", ...)
    Q_INVOKABLE QString catalogKind(int catalogRow) const;
    // Posizioni di un banco: {name, empty}
    Q_INVOKABLE QVariantList bankSlots(int code) const;
    // Nome di una posizione della libreria (vuoto se libera) e, per i Master, il modo che richiama
    // ("VOICE", "PERFORM", "MULTI/SEQPLAY"; vuoto se non noto): pannello in modo PERFORM/MASTER/MULTI (bug 3, 4, 7)
    Q_INVOKABLE QString slotName(int code, int index) const;
    // ---- Copia dello strumento: la memoria dell'S90 ES come l'app l'ha vista l'ultima volta ----
    // Si salva da sola nella cartella dei dati dell'app e si ricarica all'avvio; si aggiorna con ogni
    // lettura e scrittura dello strumento (bande, Store, allineamento). Dà i nomi al pannello e al dial.
    Q_INVOKABLE QString instrumentName(int code, int index) const;  // copia, poi libreria aperta
    // Nome come sul display dello strumento: le performance con la categoria («Co:PianoMarvl»)
    Q_INVOKABLE QString instrumentLabel(int code, int index) const;
    // Che cosa richiama un master: «Voice:PRE1:001(A01)», «Performance:USER:001(A01)», «Multi:USER:01»
    Q_INVOKABLE QString masterRecallText(int index) const;
    Q_INVOKABLE QVariantMap mirrorInfo() const;   // {positions, total, updated (testo), complete}
    Q_INVOKABLE void refreshMirror();             // rilegge tutta la memoria utente nella copia
    Q_INVOKABLE void openMirrorCopy();            // apre la copia come nuova libreria
    // Copia di sicurezza prima di scrivere nello strumento: la copia della memoria in un file della
    // cartella delle librerie, che poi non cambia più ("S90 ES copia 2026-12-13 15-20.s90es"); "" se non riesce
    Q_INVOKABLE QString saveSafetyCopy();
    Q_INVOKABLE QVariantMap safetyCopyInfo() const;   // {file, date} dell'ultima copia salvata
    // Rilegge la memoria dello strumento e aggiorna nella copia aperta solo le posizioni cambiate
    Q_INVOKABLE void verifyInstrumentCopy();
    bool instrumentCopy() const { return active_ >= 0 && active_ < int(docs_.size()) && docs_[std::size_t(active_)].get() == instrumentDoc_; }
    QList<int> instrumentSlotsNamed(int code, const QString& name) const;
    Q_INVOKABLE QString masterMode(int index) const;
    Q_INVOKABLE QString addCatalogSoundAt(int catalogRow, int code, int index);
    // Più suoni del catalogo in una libreria aperta (ARC-60). doc -1 = libreria nuova.
    // code -1: le prime posizioni libere dei banchi del tipo giusto; altrimenti da code:index in avanti,
    // sovrascrivendo. withOrigin: l'origine va nel commento (ARC-62).
    // freeOnly: da code/index in avanti solo nelle posizioni libere (anche nei banchi seguenti dello stesso tipo);
    // altrimenti di seguito sostituendo. code -1: prime libere. Risultato con places [{code, index, n, name, overwrite}]
    Q_INVOKABLE QVariantMap planCatalogAdd(const QVariantList& rows, int doc, int code, int index, bool freeOnly = false);
    Q_INVOKABLE QVariantList slotNames(int doc, int code) const;   // [{name, empty, label}] di un banco
    Q_INVOKABLE QString addCatalogSounds(const QVariantList& rows, int doc, int code, int index, bool withOrigin, bool freeOnly = false);
    // Controllo prima di salvare o trasmettere (ARC-64): {kind, text, code, slot}
    Q_INVOKABLE QVariantList checkLibrary() const;

    // Strumento
    Q_INVOKABLE void sendToEditBuffer(int index, bool phrase = true);  // phrase false: solo il suono (ascolto automatico)
    Q_INVOKABLE void receiveFromEditBuffer(int index);
    Q_INVOKABLE void receiveBanks(const QVariantList& codes);
    Q_INVOKABLE void transmitBanks(const QVariantList& codes, bool force);
    // withChildren: anche le voci utente usate dalle performance e dai multi scelti (LIB-33)
    Q_INVOKABLE void receiveSelected(const QVariantList& rows, bool withChildren = false);
    Q_INVOKABLE void transmitSelected(const QVariantList& rows, bool force, bool withChildren = false);
    Q_INVOKABLE int childCount(const QVariantList& rows) const;  // voci usate dalle posizioni scelte
    Q_INVOKABLE void cancelTransfer();

    int mirrorRevision() const { return mirrorRevision_; }
signals:
    void recoveryChanged();
    void saveAsNeeded();        // Salva non può scrivere in questo formato: si sceglie con Salva con nome
    void allTemplateNeeded();   // per il .S7A serve un file All salvato dallo strumento
    void mirrorChanged();
    void listeningChanged();
    void libraryChanged();
    void bankChanged();
    void busyChanged();
    void progressChanged();
    void message(const QString& text);
    void currentChanged();
    void clipboardChanged();
    void optionsChanged();
    void pasteChildrenNeeded(int index, int missing);  // chiede se incollare anche le voci usate

private:
    struct Placement {
        int row;
        s90es::library::SlotRef where;
        bool overwrite;
    };
    struct Plan {
        std::vector<Placement> put;
        int left = 0, wrongKind = 0, adapted = 0, unreadable = 0;
    };
    Plan plan(const QVariantList& rows, const s90es::library::TotalLibrary& dst, int code, int index, bool freeOnly = false);
    const std::optional<s90es::Patch>& catalogPatch(int row);
    std::map<int, std::optional<s90es::Patch>> catPatches_;  // letture dal catalogo durante la scelta
    QVariantList catRowsCached_;
    void refresh();
    void startTransfer(std::vector<s90es::library::Transfer::Item> items, bool force, const QString& what,
                       const QString& direction);
    void finishTransfer();
    s90es::library::SlotRef ref(int index) const { return {std::uint8_t(bank_), index}; }

    MidiController* midi_;
    CatalogController* catalog_;
    // Librerie aperte (LIB-03): una è quella attiva, su cui lavorano tutti i comandi
    std::vector<std::unique_ptr<s90es::library::TotalLibrary>> docs_;
    std::map<const s90es::library::TotalLibrary*, QString> titles_;  // nome delle librerie senza file
    QVariantList recovery_;
    QUrl pendingAll_;
    QString writeLibrary(const std::filesystem::path& p, const QString& allTemplate = {});
    QString savedText() const;
    QTimer autosave_;
    QString recoveryDir() const;
    void writeRecovery();
    void loadRecoveryList();
    s90es::library::TotalLibrary mirror_;
    QTimer mirrorSave_;
    bool mirrorOnly_ = false;
    bool listening() const;
    Q_INVOKABLE void stopListening();
    class Audition* audition_ = nullptr;
    bool verifying_ = false;                                   // refreshMirror chiesto da verifyInstrumentCopy
    const s90es::library::TotalLibrary* instrumentDoc_ = nullptr;  // documento aperto come copia dello strumento
    void fillFromMirror(s90es::library::TotalLibrary& L);
    QString docTitle(const s90es::library::TotalLibrary& L) const;
    int mirrorRevision_ = 0;  // trasferimento che aggiorna solo la copia (refreshMirror)
    void noteInstrument(const s90es::library::SlotRef& where, const s90es::Patch& p);
    void publishName(const s90es::library::SlotRef& where, const s90es::Patch& p);
    void loadMirror();
    QString mirrorPath() const;
    int active_ = 0;
    s90es::library::TotalLibrary& lib() { return *docs_[std::size_t(active_)]; }
    const s90es::library::TotalLibrary& lib() const { return *docs_[std::size_t(active_)]; }
    bool blank(const s90es::library::TotalLibrary& l) const;
    SlotsModel model_;
    int bank_ = 0x08;
    int current_ = -1;
    std::vector<s90es::library::TotalLibrary::Clip> clipboard_;
    QString sortKey_;
    bool sortDesc_ = false;
    QString startup_ = QStringLiteral("empty"), pasteChildren_ = QStringLiteral("ask");
    bool autoListen_ = false;
    void remember();  // ultima libreria aperta o salvata (LIB-07)
    std::unique_ptr<s90es::library::Transfer> transfer_;
    AppLog::Trace transferTrace_;
    QString transferWhat_;
    QString progressText_;
    // Tempo rimanente: durata attesa di ogni elemento (secondi, per tipo e direzione), corretta con la velocità vista
    std::vector<double> expected_;
    QElapsedTimer transferClock_;
    QTimer timer_;
};
