// Catalogo suoni nell'interfaccia (specifica 03): importazione guidata, elenco dei suoni con
// ricerca, filtri e copie raggruppate, metadati, ascolto e scrittura nello strumento.
#pragma once

#include "s90es/catalog.hpp"

#include <QAbstractListModel>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <atomic>
#include <memory>
#include <set>
#include <vector>

class MidiController;

class SoundsModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { NameRole = Qt::UserRole + 1, CategoryRole, CodeRole, PackageRole, WhereRole, CopiesRole, FavoriteRole,
                 RatingRole, CommentRole, NativeRole, ConvertedRole, KeyRole, FileRole,
                 DepthRole, VersionsRole, ExpandedRole, DiffRole, TotalCopiesRole, CategoryLongRole };
    // Riga dell'elenco. Con «una riga per suono» i suoni con lo stesso nome stanno sotto una riga
    // di testa (depth 0, versions > 1) che si apre sulle versioni (depth 1), ognuna con le differenze.
    struct Row {
        int sound = -1;
        int depth = 0;
        int versions = 1;
        bool expanded = false;
        QString diff;        // versioni: in cosa differisce dalla versione di riferimento
        int totalCopies = 0; // testa: copie di tutte le versioni
    };
    explicit SoundsModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex& = {}) const override { return int(rows_.size()); }
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void reset(const s90es::catalog::Catalog* cat, std::vector<Row> rows);
    int soundAt(int row) const { return row >= 0 && row < int(rows_.size()) ? rows_[std::size_t(row)].sound : -1; }
    const Row* rowAt(int row) const { return row >= 0 && row < int(rows_.size()) ? &rows_[std::size_t(row)] : nullptr; }
    void refreshRow(int row);
    void refreshAll();

signals:
    void countChanged();

private:
    const s90es::catalog::Catalog* cat_ = nullptr;
    std::vector<Row> rows_;
};

class CatalogController : public QObject {
    Q_OBJECT
    Q_PROPERTY(SoundsModel* sounds READ sounds CONSTANT)
    Q_PROPERTY(QVariantList packages READ packages NOTIFY catalogChanged)
    // Categorie principali: {main, code, name, count, shown}; count tiene conto degli altri filtri
    Q_PROPERTY(QVariantList categories READ categories NOTIFY catalogChanged)
    Q_PROPERTY(int totalSounds READ totalSounds NOTIFY catalogChanged)
    Q_PROPERTY(int distinctSounds READ distinctSounds NOTIFY catalogChanged)
    // Elenco attuale: nomi (righe di testa) e suoni (versioni comprese)
    Q_PROPERTY(int shownNames READ shownNames NOTIFY catalogChanged)
    Q_PROPERTY(int shownSounds READ shownSounds NOTIFY catalogChanged)
    // Cartella del catalogo (APP-08): predefinita o scelta nelle impostazioni
    Q_PROPERTY(QString archivePath READ archivePath NOTIFY catalogChanged)
    Q_PROPERTY(QString defaultArchivePath READ defaultArchivePath CONSTANT)
    Q_PROPERTY(bool archiveIsDefault READ archiveIsDefault NOTIFY catalogChanged)
    Q_PROPERTY(QString sharedArchivePath READ sharedArchivePath CONSTANT)   // vuota se il sistema non ne ha una
    Q_PROPERTY(QString archiveScope READ archiveScope NOTIFY catalogChanged)  // "user", "shared", "custom"
    // Filtri (ARC-21...ARC-24)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY filterChanged)
    Q_PROPERTY(int hiddenCategoryCount READ hiddenCategoryCount NOTIFY filterChanged)
    Q_PROPERTY(int origin READ origin WRITE setOrigin NOTIFY filterChanged)          // 0 tutte, 1 S90 ES, 2 adattati
    Q_PROPERTY(int minRating READ minRating WRITE setMinRating NOTIFY filterChanged) // 0 = qualsiasi
    Q_PROPERTY(bool withComment READ withComment WRITE setWithComment NOTIFY filterChanged)
    Q_PROPERTY(int activeFilters READ activeFilters NOTIFY filterChanged)
    // Ordinamento per colonna: "" = predefinito (prima i nativi, poi per nome)
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY filterChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending NOTIFY filterChanged)
    Q_PROPERTY(int packageFilter READ packageFilter WRITE setPackageFilter NOTIFY filterChanged)  // 0 = tutti
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY filterChanged)
    Q_PROPERTY(bool groupCopies READ groupCopies WRITE setGroupCopies NOTIFY filterChanged)
    // Almeno un gruppo di versioni aperto: il comando unico diventa «Comprimi versioni»
    Q_PROPERTY(bool versionsExpanded READ versionsExpanded NOTIFY filterChanged)
    // Raccolte (ARC-60, ARC-61): selezioni libere di suoni, senza limiti, salvate nell'archivio
    Q_PROPERTY(QVariantList collections READ collections NOTIFY collectionsChanged)  // {name, count, missing}
    Q_PROPERTY(int collectionFilter READ collectionFilter WRITE setCollectionFilter NOTIFY filterChanged)  // -1 = nessuna
    // Lavori in corso
    // Cestino del consolidamento (ARC-45): giorni prima della cancellazione, lotti presenti
    Q_PROPERTY(int trashDays READ trashDays WRITE setTrashDays NOTIFY trashChanged)
    Q_PROPERTY(int trashCount READ trashCount NOTIFY trashChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // All'avvio l'indice si legge in sottofondo: finché dura il catalogo è vuoto (18/12/2026)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // Anteprima alla scelta di un suono (18/12/2026): "off", "send" (solo invio), "category",
    // "slow", "fast", "chords", "all". Si ricorda tra le sessioni.
    Q_PROPERTY(QString previewStyle READ previewStyle WRITE setPreviewStyle NOTIFY previewStyleChanged)
    // Prova nella parte del Multi (18/12/2026, verificata con la prova F4): con una parte scelta e lo
    // strumento in MULTI, il suono scelto va a quella parte (EDIT PART SELECT + edit buffer della voce),
    // anche mentre suona un brano, senza scrivere in memoria. 0 = spenta.
    Q_PROPERTY(int partTarget READ partTarget WRITE setPartTarget NOTIFY partChanged)
    Q_PROPERTY(QString partTried READ partTried NOTIFY partChanged)
    Q_PROPERTY(bool partCanRevert READ partCanRevert NOTIFY partChanged)
    Q_PROPERTY(bool quietPhrases MEMBER quietPhrases_)  // un brano suona: niente frasi di prova
    // ARC-80: file dell'indice mancanti o cambiati nella cartella (catalogo copiato da un altro PC)
    Q_PROPERTY(int integrityProblems READ integrityProblems NOTIFY integrityChanged)
    Q_PROPERTY(int integrityStrays READ integrityStrays NOTIFY integrityChanged)
    Q_PROPERTY(bool integrityChecking READ integrityChecking NOTIFY integrityChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged)
    Q_PROPERTY(QVariantList proposal READ proposal NOTIFY proposalChanged)
    Q_PROPERTY(QString proposalSummary READ proposalSummary NOTIFY proposalChanged)
    // File identici nella cartella da importare (ARC-79): gruppi, se ne importa uno ciascuno
    Q_PROPERTY(int sourceDuplicateGroups READ sourceDuplicateGroups NOTIFY proposalChanged)
    Q_PROPERTY(QString lastResult READ lastResult NOTIFY resultChanged)

public:
    CatalogController(MidiController* midi, QObject* parent = nullptr);
    ~CatalogController() override;

    SoundsModel* sounds() { return &model_; }
    // Voce S90 ES della riga (per il Librarian), con il nome.
    std::optional<s90es::Patch> patchAt(int row) const;
    QVariantList packages() const;
    QVariantList categories() const;
    int totalSounds() const;
    int distinctSounds() const;
    int shownNames() const { return shownNames_; }
    int shownSounds() const { return shownSounds_; }
    QString archivePath() const;
    static QString defaultArchivePath();
    static QString sharedArchivePath();
    QString archiveScope() const;
    bool archiveIsDefault() const;
    // Stato di una cartella candidata: "same", "catalog" (ne contiene già uno), "empty" (vuota o da creare),
    // "other" (contiene altri file), "nested" (dentro quella attuale o viceversa), "readonly"
    Q_INVOKABLE QString folderState(const QString& folder) const;
    Q_INVOKABLE QString pathOf(const QUrl& folder) const;  // percorso locale di un URL dei dialoghi
    // Passa a un'altra cartella. move = true: copia il catalogo attuale nella nuova (vuota) e lo toglie dalla
    // vecchia; false: apre il catalogo che c'è (o ne crea uno vuoto) e lascia la vecchia com'è.
    Q_INVOKABLE void changeArchive(const QString& folder, bool move);
    Q_INVOKABLE void useDefaultArchive(bool move);
    Q_INVOKABLE void openArchiveFolder() const;

    QString search() const { return search_; }
    void setSearch(const QString& s);
    int hiddenCategoryCount() const { return int(hidden_.size()); }
    int origin() const { return origin_; }
    void setOrigin(int o);
    int minRating() const { return minRating_; }
    void setMinRating(int r);
    bool withComment() const { return withComment_; }
    void setWithComment(bool on);
    int activeFilters() const;
    QString sortKey() const { return sortKey_; }
    bool sortDescending() const { return sortDesc_; }

    // Categorie (ARC-21): mostrare o nascondere, tutte, solo una
    Q_INVOKABLE void setCategoryShown(int main, bool shown);
    Q_INVOKABLE void showAllCategories();
    Q_INVOKABLE void showOnlyCategory(int main);
    Q_INVOKABLE void hideAllCategories();
    // Sottocategoria (0 = non compilata) di una categoria: mostrare o nascondere (bug 10a)
    Q_INVOKABLE void setSubShown(int main, int sub, bool shown);
    // Azzeramento per tipo ("search", "categories", "library", "favorites", "origin", "rating", "comment") o di tutto
    Q_INVOKABLE void resetFilter(const QString& kind);
    Q_INVOKABLE void resetFilters();
    // Ordinamento: un clic sulla stessa colonna inverte il verso, il terzo torna al predefinito
    Q_INVOKABLE void sortBy(const QString& key);
    // Versioni con lo stesso nome: apre o chiude la riga di testa; tutte aperte o chiuse
    Q_INVOKABLE void toggleVersions(int row);
    Q_INVOKABLE void expandAll(bool open);
    Q_INVOKABLE int rowOfSound(const QString& key, const QString& where) const;
    int packageFilter() const { return package_; }
    void setPackageFilter(int p);
    bool favoritesOnly() const { return favorites_; }
    void setFavoritesOnly(bool on);
    bool groupCopies() const { return group_; }
    bool versionsExpanded() const { return expandAll_ || !expanded_.empty(); }
    void setGroupCopies(bool on);

    bool busy() const { return busy_; }
    bool loading() const { return loading_; }
    QString previewStyle() const { return previewStyle_; }
    int partTarget() const { return partTarget_; }
    void setPartTarget(int part);
    QString partTried() const { return partTried_; }
    bool partCanRevert() const { return partOriginal_.has_value() && !partTried_.isEmpty(); }
    Q_INVOKABLE void revertPart();
    Q_INVOKABLE void keepInPart(int row, int userBank, int number, bool force);
    void setPreviewStyle(const QString& s);
    double progress() const { return progress_; }
    QString progressText() const { return progressText_; }
    QVariantList proposal() const;
    QString proposalSummary() const;
    QString lastResult() const { return lastResult_; }

    // Importazione guidata (ARC-70...ARC-78)
    Q_INVOKABLE void scanFolder(const QUrl& folder);
    Q_INVOKABLE void setPackageIncluded(int index, bool on);
    Q_INVOKABLE void setPackageName(int index, const QString& name);
    Q_INVOKABLE void setFileIncluded(int index, bool on);
    Q_INVOKABLE void runImport();
    // Gruppi: {name, size, files: [{index, package, packageIncluded, rel, include, keep}]}
    Q_INVOKABLE QVariantList sourceDuplicates() const;
    Q_INVOKABLE void proposeDuplicates(bool oneEach);  // true: uno per gruppo; false: tutti
    int sourceDuplicateGroups() const;
    Q_INVOKABLE void discardProposal();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void removePackage(int id);
    // Versioni di una libreria (ARC-81)
    Q_INVOKABLE void previewAgain(int row);
    // Frase di prova dopo un suono scelto altrove (griglia dei suoni del pannello, 20/12/2026): stesso tipo
    // d'anteprima del catalogo; niente se è «spenta» o «solo invio», se suona un brano o se non c'è lo strumento.
    // category: sigla della categoria, "Dr" per i drum kit, "perf" per performance, multi e master.
    Q_INVOKABLE void phraseFor(const QString& category, int delayMs = 250);
    Q_INVOKABLE void stopPhrase();
    Q_INVOKABLE void setVersionMode(int index, const QString& mode, const QString& variant = {});
    Q_INVOKABLE QVariantList packageVersions(int id) const;
    Q_INVOKABLE void makeVersionCurrent(int id);
    Q_INVOKABLE void setVersionNote(int id, const QString& note);
    Q_INVOKABLE void removeVersion(int id);
    // Consolidamento (ARC-45): file identici byte per byte presenti più volte. key: solo i gruppi con
    // quel suono. Ogni gruppo: {hash, name, size, files: [{id, package, path, original, keep}]}
    Q_INVOKABLE QVariantList redundantGroups(const QString& key = QString()) const;
    Q_INVOKABLE QVariantMap consolidate(const QVariantList& fileIds);  // {files, sounds, packages, folders, errors}
    // ARC-80
    int integrityProblems() const { return int(integrity_.missing.size() + integrity_.changed.size()); }
    int integrityStrays() const { return int(integrity_.strays.size()); }
    bool integrityChecking() const { return checking_; }
    Q_INVOKABLE void checkIntegrity();                    // in un altro thread
    Q_INVOKABLE QVariantMap integrity() const;            // {missing:[{id,file,package}], changed:[…], strays:[…]}
    Q_INVOKABLE void relinkFrom(const QUrl& folder);      // rimette i file cercandoli per contenuto
    Q_INVOKABLE QVariantMap forgetMissing();              // toglie dall'indice le voci dei file mancanti (cestino)
    Q_INVOKABLE QVariantList trashBatches() const;  // {id, date, expires, files, sounds, packages, size, paths}
    Q_INVOKABLE void restoreTrash(const QString& id);
    Q_INVOKABLE void emptyTrash();
    int trashDays() const;
    void setTrashDays(int days);
    int trashCount() const;

    // Suono selezionato
    Q_INVOKABLE QVariantMap details(int row) const;
    Q_INVOKABLE void setFavorite(int row, bool on);
    Q_INVOKABLE void setRating(int row, int stars);
    Q_INVOKABLE void setComment(int row, const QString& text);
    // invio all'edit buffer, senza memorizzare (ARC-50); phrase: poi suona una frase adatta alla categoria
    Q_INVOKABLE void audition(int row, bool phrase = false);
    Q_INVOKABLE void auditionLater(int row);  // con un breve ritardo, mentre si scorre (ARC-51)
    Q_INVOKABLE void store(int row, int userBank, int number, bool force);  // USER1 = 0, USER2 = 1
    Q_INVOKABLE QVariantList documents(int packageId) const;
    Q_INVOKABLE QVariantList versionsOf(int row) const;
    Q_INVOKABLE QUrl fileUrl(const QString& archived) const;

    // Raccolte
    QVariantList collections() const;
    int collectionFilter() const { return collection_; }
    void setCollectionFilter(int c);
    Q_INVOKABLE int newCollection(const QString& name);
    Q_INVOKABLE void renameCollection(int c, const QString& name);
    Q_INVOKABLE void deleteCollection(int c);
    // Restituisce il messaggio per l'utente; i suoni già presenti (stessa impronta) non si ripetono
    Q_INVOKABLE QString addToCollection(int c, const QVariantList& rows);
    Q_INVOKABLE QString removeFromCollection(const QVariantList& rows);   // dalla raccolta mostrata
    Q_INVOKABLE void moveInCollection(const QVariantList& rows, int delta);  // ordine = ordine nei banchi
    // Per la libreria: origine leggibile e adattamento
    QString originOf(int row) const;      // "Pacchetto · 08:003 · file"
    bool convertedAt(int row) const;

signals:
    void catalogChanged();
    void trashChanged();
    void filterChanged();
    void busyChanged();
    void loadingChanged();
    void previewStyleChanged();
    void partChanged();
    void integrityChanged();
    void progressChanged();
    void proposalChanged();
    void resultChanged();
    void collectionsChanged();
    void message(const QString& text);

private:
    void rebuild();
    struct CollItem {
        std::string file, where, key, name;  // impronta del file, posizione, impronta del suono, nome
    };
    struct Collection {
        QString name;
        std::vector<CollItem> items;
    };
    void loadCollections();
    void saveCollections();
    int resolve(const CollItem& it) const;  // indice del suono, -1 se manca
    void purgeTrash();                       // lotti del cestino scaduti (trashDays)
    std::vector<Collection> colls_;
    int collection_ = -1;
    bool openArchive(const QString& dir);
    void afterOpen(const QString& dir);
    void refreshTotals();
    static QString dateText(const QString& iso);
    static QString changesText(const s90es::catalog::VersionChanges& c);
    QVariantList computePackages() const;
    QVariantList packagesCache_;
    int total_ = 0, distinct_ = 0;
    void loadAtStart(const QString& dir, const QString& def, bool chosen);
    bool loading_ = false;
    QString previewStyle_;
    int partTarget_ = 0;
    QString partTried_;
    std::optional<s90es::Patch> partOriginal_;  // il Multi com'era prima delle prove
    bool quietPhrases_ = false;
    int sentTempo_ = 0;  // tempo dell'arpeggio del suono mandato, 0 se spento
    int phraseGen_ = 0;  // una frase in attesa vale solo se nel frattempo non se n'è chiesta un'altra
    struct PendingKeep { QString label; int part = 0; int userBank = 0; int number = 0; QString name; };
    std::optional<PendingKeep> pendingKeep_;
    void whenIdle(std::function<void()> f, int firstDelay);
    bool auditionPart(const s90es::Patch& v, const QString& name, const QString& cat, bool phrase);
    std::string sentKey_;    // suono già nell'edit buffer
    QString sentCategory_;
    QString loadingRoot_;
    void rekey();
    QString versionDiff(int refSound, int otherSound) const;
    void setBusy(bool b);
    void setProgress(double p, const QString& text);
    template <class F>
    void runInThread(F work);

    MidiController* midi_;
    s90es::catalog::Catalog cat_;
    SoundsModel model_;
    std::unique_ptr<s90es::catalog::Proposal> proposal_;
    QString search_;
    int package_ = 0, origin_ = 0, minRating_ = 0;
    bool withComment_ = false;
    std::set<int> hidden_;            // categorie principali nascoste
    std::vector<int> categoryCounts_;  // suoni per categoria con gli altri filtri
    std::set<int> hiddenSubs_;          // main * 4 + sub nascoste
    std::map<int, int> subCounts_;      // main * 4 + sub -> suoni
    QString sortKey_;
    std::set<QString> expanded_;           // nomi aperti
    bool expandAll_ = false;
    int shownNames_ = 0, shownSounds_ = 0;
    mutable std::map<std::string, QString> diffCache_;  // "rif|versione" -> differenze
    bool sortDesc_ = false;
    void changed();
    bool favorites_ = false, group_ = true;
    bool busy_ = false;
    s90es::catalog::IntegrityReport integrity_;
    bool checking_ = false, recheck_ = false;
    std::atomic<bool> importing_{false};
    double progress_ = 0;
    QString progressText_, lastResult_;
    std::atomic<bool> cancel_{false};
    QThread* worker_ = nullptr;
    QTimer auditionTimer_;
    int pendingAudition_ = -1;
    class Audition* phrase_ = nullptr;
};
