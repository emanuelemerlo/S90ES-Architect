// Base comune degli editor (EDC, specifiche 04-08), generata dal catalogo dei parametri.
// Ogni editor è una descrizione (EditorKind): aree della Data List, pagine come sullo strumento,
// istanze (Element, Key, Part, Zone) e banchi in cui si può scrivere. Il comportamento è unico:
// modifica dal vivo con Parameter Change, lettura dell'edit buffer (immagine reale, MIDI-16),
// annulla e ripeti, confronto A/B, Store verificato, scambio con Librarian e Catalogo suoni.
#pragma once

#include <QUrl>

#include "s90es/library.hpp"
#include "s90es/params.hpp"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <map>
#include <optional>
#include <set>
#include <vector>

class MidiController;
class LibrarianController;
class CatalogController;

class PatchEditorController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool hasVoice READ hasVoice NOTIFY voiceChanged)
    Q_PROPERTY(QString name READ name NOTIFY voiceChanged)
    Q_PROPERTY(QString source READ source NOTIFY voiceChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY voiceChanged)
    Q_PROPERTY(bool confirmed READ confirmed NOTIFY voiceChanged)   // valori confermati dallo strumento
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY voiceChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY voiceChanged)
    Q_PROPERTY(bool comparing READ comparing NOTIFY voiceChanged)
    // A/B: confronto con la fotografia (se scattata) o con lo stato iniziale
    Q_PROPERTY(bool canCompare READ canCompare NOTIFY voiceChanged)
    // Confronto A/B con due fotografie (revisione 3/12, bug 13)
    // Modifiche che si perderebbero chiudendo: cambiamenti o patch nuovo mai memorizzato/salvato
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY voiceChanged)
    Q_PROPERTY(bool hasA READ hasA NOTIFY voiceChanged)
    Q_PROPERTY(bool hasB READ hasB NOTIFY voiceChanged)
    Q_PROPERTY(bool canUseB READ canUseB NOTIFY voiceChanged)              // B si abilita dalla prima modifica dopo A
    Q_PROPERTY(QString abSelected READ abSelected NOTIFY voiceChanged)     // dove va la prossima fotografia
    Q_PROPERTY(QString abLoaded READ abLoaded NOTIFY voiceChanged)         // fotografia che corrisponde ai valori attuali
    Q_PROPERTY(bool abDirty READ abDirty NOTIFY voiceChanged)              // valori diversi da tutte le fotografie
    Q_PROPERTY(bool live READ live WRITE setLive NOTIFY liveChanged)
    Q_PROPERTY(QString kind READ kindKey CONSTANT)                  // "voice", "drum", "performance"
    Q_PROPERTY(QString mode READ mode CONSTANT)                     // modo dello strumento: "VOICE", "PERFORM"
    Q_PROPERTY(QVariantList pages READ pages CONSTANT)
    Q_PROPERTY(QStringList instanceLabels READ instanceLabels CONSTANT)  // "1".."4", "C0".."C6"
    Q_PROPERTY(int firstNote READ firstNote CONSTANT)              // nota della prima istanza (Drum: C0 = 24), -1 se non sono tasti
    Q_PROPERTY(QVariantList instanceSwitches READ instanceSwitches NOTIFY voiceChanged)
    Q_PROPERTY(QStringList storeBanks READ storeBanks CONSTANT)
    Q_PROPERTY(QVariantList storeSizes READ storeSizes CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY voiceChanged)
    // Vista «tutti gli Element» nelle aree (prova): ricordata per tipo di editor
    Q_PROPERTY(bool tableView READ tableView WRITE setTableView NOTIFY tableViewChanged)
    // Punto di modifica condiviso da editor e pannello (EDIT sullo strumento)
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY focusChanged)
    Q_PROPERTY(int instanceIndex READ instanceIndex WRITE setInstanceIndex NOTIFY focusChanged)
    Q_PROPERTY(bool instancePage READ instancePage NOTIFY focusChanged)
    Q_PROPERTY(QString selected READ selected WRITE setSelected NOTIFY focusChanged)
    Q_PROPERTY(QVariantMap editFocus READ editFocus NOTIFY focusChanged)
    // Copia, incolla e scambio di Element, tasti, parti e zone (EDC-20, VCE-13, DRM-09, PRF-09, MIX-05)
    Q_PROPERTY(QString instanceClip READ instanceClip NOTIFY clipChanged)   // "" se vuoto, altrimenti "Element 2"...
    // Copia di un gruppo di parametri: inviluppi, effetti, EQ... (VCE-11, VCE-14, DRM-08, PRF-03)
    Q_PROPERTY(QString groupClip READ groupClip NOTIFY clipChanged)
    // Istanze modificate insieme (DRM-10, VCE-11): i valori numerici cambiano della stessa quantità,
    // liste e interruttori prendono lo stesso valore
    Q_PROPERTY(QVariantList linked READ linked NOTIFY focusChanged)
    // Parti zittite nell'app (Mute/Solo del mixer): lo strumento riceve volume 0, i dati non cambiano
    Q_PROPERTY(QVariantList muted READ muted NOTIFY voiceChanged)
    Q_PROPERTY(QVariantList silenced READ silenced NOTIFY voiceChanged)
    Q_PROPERTY(QVariantList soloed READ soloed NOTIFY voiceChanged)

public:
    enum class Kind { Voice, Drum, Performance, Master, Multi };

    PatchEditorController(Kind kind, MidiController* midi, LibrarianController* lib, CatalogController* cat,
                          QObject* parent = nullptr);

    bool hasVoice() const { return patch_.has_value(); }
    QString name() const;
    QString source() const { return source_; }
    bool modified() const { return patch_ && original_ && patch_->data() != original_->data(); }
    bool confirmed() const { return confirmed_; }
    bool canUndo() const { return !undo_.empty() || bool(previous_); }
    bool canRedo() const { return !redo_.empty(); }
    bool comparing() const { return comparing_; }
    bool canCompare() const { return patch_ && reference_ && patch_->data() != reference_->data(); }
    bool unsaved() const { return patch_ && (isNew_ || modified()); }
    bool hasA() const { return slotA_.has_value(); }
    bool hasB() const { return slotB_.has_value(); }
    bool canUseB() const { return slotB_ || (slotA_ && patch_ && patch_->data() != slotA_->data()); }
    QString abSelected() const { return abSlot_; }
    QString abLoaded() const;
    bool abDirty() const { return (slotA_ || slotB_) && abLoaded().isEmpty(); }
    bool live() const { return live_; }
    void setLive(bool on);
    QString kindKey() const;
    QString mode() const;
    QVariantList pages() const;
    mutable QVariantList pagesCache_;
    // Gruppi già calcolati per pagina e istanza (22/12/2026): le viste per obiettivo e il pannello
    // chiedono più volte le stesse pagine a ogni cambio; nella build Debug di Windows ricalcolarle
    // bloccava l'interfaccia. Valgono finché non cambiano i byte della patch (o il confronto, i nomi
    // dei preset, la lingua).
    mutable std::map<QString, QVariantList> groupsCache_;
    mutable s90es::Bytes groupsCacheData_;
    mutable QString groupsCacheKey_;
    QStringList instanceLabels() const;
    int firstNote() const { return kind_ == Kind::Drum ? 24 : -1; }
    QVariantList instanceSwitches() const;
    // Insertion Part Sw di Performance e Multi: quali parti usano le insertion della loro voce (max 8)
    Q_INVOKABLE QVariantList insertionParts() const;
    Q_INVOKABLE bool setInsertionPart(int index, bool on);
    QStringList storeBanks() const;
    QVariantList storeSizes() const;
    int revision() const { return revision_; }
    s90es::PatchKind patchKind() const;

    QString page() const { return page_; }
    bool tableView() const;
    void setTableView(bool on);
    void setPage(const QString& key);
    int instanceIndex() const { return instance_; }
    void setInstanceIndex(int index);
    bool instancePage() const;
    // Viste per obiettivo (prova del 22/12/2026): gruppi già esistenti di più pagine, riuniti per quello che
    // si vuole ottenere. Chiave "goal:…" usabile come pagina; vuota per i tipi senza viste.
    Q_INVOKABLE QVariantList goals() const;
    // «La mia scheda»: parametri scelti dall'utente, per tipo di patch, salvati nelle impostazioni
    Q_INVOKABLE bool inCustom(const QString& id) const { return customIds().contains(id); }
    Q_INVOKABLE void addCustom(const QStringList& ids);
    Q_INVOKABLE void removeCustom(const QStringList& ids);
    QString selected() const { return selected_; }
    void setSelected(const QString& id);
    // Per il display del pannello: modo, pagina, istanza, parametro scelto e valore, titoli F1-F6
    QVariantMap editFocus() const;

    Q_INVOKABLE void selectPageAt(int index);    // F1-F6: pagine del livello corrente
    Q_INVOKABLE void selectLevel(int index);     // -1 COMMON, 0.. Element / Key / Part
    Q_INVOKABLE void selectGroupAt(int index);   // SF1-SF5: gruppi della pagina
    Q_INVOKABLE void moveSelection(int delta);   // cursori
    Q_INVOKABLE void nudge(int delta);           // INC/DEC e manopola dati sul parametro scelto
    // EDC-32: un controller della tastiera esterna (7 volume, 10 pan, 91 reverb, 93 chorus, 74 cutoff, 71 resonance,
    // 73 attack, 72 release) imposta il parametro corrispondente; nel multi la parte sul canale del messaggio
    Q_INVOKABLE void applyControl(int channel, int cc, int value);
    Q_INVOKABLE void nudgeRange(int mode);       // EDC-63: ±1 un quarto dell'escursione, -2 minimo, 2 massimo

    // Parametri di una pagina, divisi in gruppi; instance per le pagine di Element, Key, Part o Zone.
    Q_INVOKABLE QVariantList groups(const QString& page, int index) const;
    Q_INVOKABLE QStringList tableLabels(const QString& table) const;
    Q_INVOKABLE int tableIndex(const QString& table, int value) const;
    Q_INVOKABLE int tableValue(const QString& table, int index) const;
    Q_INVOKABLE QString display(const QString& id, int value) const;

    // "index" è la posizione in instanceLabels (per le Part della Performance: 1-4, PLG1-3).
    Q_INVOKABLE void setValue(const QString& id, int index, int value);
    // Accende o spegne l'istanza (Element, parte della Performance) dal suo pulsante
    Q_INVOKABLE void toggleInstanceSwitch(int index);
    // Valore cambiato suonando, come i tasti del pannello fuori da EDIT (SF1-SF5: tipo di arpeggio): va
    // nell'edit buffer dello strumento se è collegato, anche senza Live, e non conta come modifica (cambia
    // anche l'originale), così scegliere un altro programma rilegge ancora l'editor. Solo parametri Common.
    Q_INVOKABLE void setPlayValue(const QString& id, int value);
    // Voce (banco di Presets e numero) di una parte, di una Zone o del programma del Master:
    // id è il parametro del Bank MSB, seguito da LSB e Program
    Q_INVOKABLE void setPartVoice(const QString& id, int index, int bank, int number);
    Q_INVOKABLE bool instanceVerifiable(int index) const;           // false per le parti PLG
    Q_INVOKABLE void setName(const QString& name);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void compare(bool on);  // COMPARE dello strumento: fa sentire la versione di partenza
    // A/B: scegliere uno slot pieno ne carica i valori (e li manda allo strumento); uno slot vuoto
    // diventa solo la destinazione della prossima fotografia
    Q_INVOKABLE void abSelect(const QString& slot);
    Q_INVOKABLE void abSnapshot();      // i valori attuali vanno nello slot scelto
    Q_INVOKABLE void abClear();         // toglie le due fotografie
    Q_INVOKABLE void reset();           // torna allo stato iniziale (si può annullare)

    // Strumento e altri moduli
    Q_INVOKABLE void receive();                   // legge l'edit buffer
    void takeFromInstrument(const s90es::Patch& read);  // l'edit buffer letto entra nell'editor
    void awaitFromInstrument();                   // la prossima rilettura del controller MIDI entra qui
    Q_INVOKABLE void send();                      // invia tutto all'edit buffer
    Q_INVOKABLE void store(int bank, int number, bool force);  // bank: indice in storeBanks
    // Posizione proposta dallo Store: dove la patch è stata letta (strumento, libreria) o l'ultimo Store.
    // [indice in storeBanks, numero] oppure vuota se non nota
    Q_INVOKABLE QVariantList storeHome() const;
    Q_INVOKABLE bool libraryHasMine(int index) const;  // la posizione del Librarian contiene il tipo di questo editor
    Q_INVOKABLE void editLibrarySlot(int index);
    Q_INVOKABLE bool catalogHasMine(int row) const;
    Q_INVOKABLE void editCatalogSound(int row);
    Q_INVOKABLE void backToLibrary();
    // File SysEx (EDC-62): apre il primo suono del tipo di questo editor; salva il suono come bulk dell'edit buffer
    Q_INVOKABLE void openFile(const QUrl& file);
    Q_INVOKABLE bool saveToFile(const QUrl& file);
    Q_INVOKABLE QString fileBaseName() const;             // rimette il patch nella posizione da cui è venuto
    Q_INVOKABLE void newVoice();
    // Patch iniziale di un tipo (valori predefiniti di ES Tools): editor nuovi e posizioni vuote dei file per lo strumento
    static s90es::Patch initialPatch(Kind kind);
    // Spiegazione di un parametro (param_help.json), per id o per nome e sezione; vuota se manca
    static QString parameterHelp(const QString& id, const QString& name, const QString& section, const QString& lang);
    // Informazioni per la striscia in basso e per il menu del parametro: nome, sezione, descrizione,
    // intervallo, predefinito, valore iniziale, centro, indirizzo SysEx (bug 17, linee guida UI §3, §8)
    Q_INVOKABLE QVariantList partSummary() const;
    // Intervalli di tasti e velocity per la tastiera sotto l'editor (VCE-21, MST-12, parti di Performance e Multi):
    // {index, label, name, on, lo, hi, vlo, vhi, loId, hiId, vloId, vhiId, info}; vlo = -1 se non c'è velocity
    Q_INVOKABLE QVariantList rangeSummary() const;
    // Lista dei tasti del Drum Kit: {index, label, on, wave, level, pan, panText, coarse, fine, alt, rev, cho, out, ...Id}
    Q_INVOKABLE QVariantList keySummary() const;
    Q_INVOKABLE QVariantMap paramInfo(const QString& id, int index, const QString& lang) const;
    // Copia negli appunti il Parameter Change SysEx del parametro (EDC-21); "" = il parametro scelto
    Q_INVOKABLE void copyParamSysex(const QString& id, int index);
    // Apre in questo editor la patch usata altrove (PRF-12, MIX-14, MST-02, EDC-19): voce o kit
    // (bank, number) oppure performance o multi utente (bank -1, number). In linea si sceglie sullo
    // strumento e si rilegge l'edit buffer; offline la si prende dalla libreria aperta, se è una
    // posizione utente. Restituisce "" se è partita, altrimenti il motivo.
    Q_INVOKABLE QString openPatch(int bank, int number);
    // Performance, Multi e Master: le posizioni utente dello strumento («001 Nome», dalla copia dello
    // strumento o dalla libreria aperta) e la scelta di una di queste nell'editor, senza il pannello
    Q_INVOKABLE QStringList memoryLabels() const;
    Q_INVOKABLE void openMemory(int number);
    // Ritorno all'editor di partenza: lo strumento torna nel suo modo e riceve il suo edit buffer
    Q_INVOKABLE void resumeOnInstrument();
    // PRF-11 (e multi): voci utente usate dalle parti, confrontate tra la copia dello strumento e la
    // libreria aperta: [{label, name, status}] con status "same", "missing" (non c'è nella libreria),
    // "different" (diversa da quella dello strumento), "unknown" (lo strumento non è stato letto)
    Q_INVOKABLE QVariantList userVoices() const;
    // Copia nella libreria aperta le voci mancanti o diverse, prese dalla copia dello strumento; quante
    Q_INVOKABLE int copyUserVoicesToLibrary();
    // Nome del parametro N dell'effetto scelto nel blocco ("InsA", "InsB", "Reverb", "Chorus", "MEFF"):
    // spiega le destinazioni «InsA-P3», «Reverb P2»… con il parametro vero del tipo d'effetto in uso
    Q_INVOKABLE QString effectParamTitle(const QString& block, int n) const;
    // Inserimento diretto: il testo come lo mostra l'editor («C3», «+12», «1/8», «250ms») o un numero
    Q_INVOKABLE bool setFromText(const QString& id, int index, const QString& text);
    // Salva nella libreria aperta nel Librarian, nella posizione scelta (bug 14, anche offline)
    Q_INVOKABLE void saveToLibrary(int code, int index);
    // Chiude il patch in modifica (bug 14): l'editor torna vuoto
    Q_INVOKABLE void closePatch();
    Q_INVOKABLE bool fromLibrary() const { return libSlot_ >= 0; }
    Q_INVOKABLE void requestStore() { emit storeRequested(); }

    QString instanceClip() const { return instClipLabel_; }
    QString groupClip() const { return groupClip_.label; }
    QVariantList linked() const;
    Q_INVOKABLE void toggleLinked(int index);
    Q_INVOKABLE void linkRange(int from, int to);
    Q_INVOKABLE void clearLinked();
    // Copia le istanze indicate (per i tasti anche un intervallo); l'incolla parte da "index" e va avanti
    Q_INVOKABLE void copyInstances(const QVariantList& indices);
    Q_INVOKABLE int pasteInstances(int index);
    Q_INVOKABLE bool canPasteInstances(int index) const;
    Q_INVOKABLE void swapInstances(int a, int b);
    Q_INVOKABLE void copyGroup(const QString& page, int index, const QString& title);
    Q_INVOKABLE bool canPasteGroup(const QString& page, const QString& title) const;
    // Incolla il gruppo copiato nel gruppo "title" della pagina, per le istanze indicate (una per le pagine Common)
    Q_INVOKABLE int pasteGroup(const QString& page, const QString& title, const QVariantList& indices);

    // ---- Performance e Multi ----
    // Voice Copier (PRF-10, MIX-06): voci e drum kit della libreria aperta {code, index, label, name, drum}
    Q_INVOKABLE QVariantList copierSources() const;
    // Scegli una voce (Voice e Drum Kit): modo VOICE, Bank Select e Program Change, poi lettura dell'edit buffer
    Q_INVOKABLE void pickAndRead(int bank, int number);
    // Rete di sicurezza alla riconnessione (MIDI-13): rilegge l'edit buffer e lo confronta con quanto
    // lo strumento aveva confermato. Uguale: «Ricollegato». Diverso: reconnectDiffers()
    Q_INVOKABLE void checkAfterReconnect();
    Q_INVOKABLE void keepInstrument();    // tiene la versione letta dallo strumento
    Q_INVOKABLE void restoreToInstrument();  // rimanda la versione dell'app e rilegge per verifica
    // Mette la voce nella parte con le impostazioni che la fanno suonare come in modo Voice. Opzioni:
    // nome e categoria (solo Performance), effetti di sistema (Reverb, Chorus e mandate), arpeggio
    Q_INVOKABLE QString copyVoice(int code, int index, int part, bool name, bool effects, bool arp);
    // PF Copy (MIX-12): le parti 1-4 di una performance della libreria nelle parti del multi da firstPart
    Q_INVOKABLE QVariantList performanceSources() const;
    Q_INVOKABLE QString copyPerformance(int index, int firstPart);
    // MIX-12, verso multi → performance: quattro parti consecutive di un multi della libreria nelle parti 1–4
    Q_INVOKABLE QVariantList multiSources() const;
    Q_INVOKABLE QString copyMultiParts(int index, int firstPart);
    // Reset del multi (MIX-07) e GM Reset (MIX-08): parte n sul canale n, voce GM 1, parte 10 sul kit GM
    Q_INVOKABLE void resetMulti(bool gm);
    // Interruttore della parte della Performance (Layer Switch, bit 0 del byte 1F)
    Q_INVOKABLE void setPartOn(int index, bool on);
    // Mute e Solo del mixer (solo ascolto: sullo strumento il volume va a 0, i dati non cambiano).
    // S su più parti: si ascoltano solo quelle; M zittisce una parte anche se è in solo.
    QVariantList muted() const;               // le parti con M
    QVariantList soloed() const;              // le parti con S
    QVariantList silenced() const;            // le parti che non si sentono (M, o fuori dal solo)
    Q_INVOKABLE void setMute(int index, bool on);
    Q_INVOKABLE void solo(int index);         // accende o spegne S sulla parte; più parti insieme
    Q_INVOKABLE bool isSolo(int index) const;
    // Il multi o la performance sull'edit buffer dello strumento come lo conosce l'editor (MPL-21):
    // solo con Dal vivo, in linea e non dalla libreria. silent: le istanze zittite nel mixer.
    std::optional<s90es::Patch> instrumentState(std::set<int>& silent) const;
    Q_INVOKABLE void allAudible();            // toglie tutti gli M e gli S

signals:
    void tableViewChanged();
    void voiceChanged();
    void liveChanged();
    void message(const QString& text);
    void opened();
    void focusChanged();
    void storeRequested();
    void clipChanged();
    void reconnectDiffers(bool unsaved);

private:
    void load(const s90es::Patch& p, const QString& source, bool confirmed);
    void touched();
    void refreshEffect(const s90es::params::Param* type, int instance);
    void sendParam(const s90es::params::Param& p, int instance, int value);
    std::vector<const s90es::library::BankInfo*> banks() const;
    int instanceAt(int index) const;
    enum class Text { Read, Choose, PutBack, Created };
    QString text(Text t) const;
    std::vector<QVariantMap> pageParams(const QString& page) const;  // parametri della pagina, in ordine
    QString page_ = QStringLiteral("general");
    QStringList customIds() const;
    void setCustomIds(const QStringList& ids);
    int instance_ = 0;
    QString selected_;
    void edited(const s90es::Bytes& before, const QString& key);

    Kind kind_;
    MidiController* midi_;
    LibrarianController* lib_;
    CatalogController* cat_;
    // original_: stato iniziale (apertura, ultimo Store o «Rimetti nella libreria»); reference_: termine dell'A/B
    std::optional<s90es::Patch> patch_, original_, reference_;
    std::optional<s90es::Patch> slotA_, slotB_;
    bool isNew_ = false;
    QString abSlot_ = QStringLiteral("A");
    std::vector<s90es::Bytes> undo_, redo_;
    // Patch aperta prima dell'ultima (Nuovo suono, preset, libreria, Catalogo): un Undo la riporta (EDC-19)
    struct Previous {
        s90es::Patch patch, original, reference;
        QString source;
        int libSlot = -1, libBank = 0;
        bool isNew = false, confirmed = false;
        std::vector<s90es::Bytes> undo;
    };
    std::optional<Previous> previous_;
    bool restoring_ = false;
    QString source_;
    bool confirmed_ = false, comparing_ = false, live_ = true;
    int revision_ = 0;
    int libSlot_ = -1, libBank_ = 0;
    int homeMemory_ = -1, homeNumber_ = -1;  // posizione in memoria da cui viene la patch (o ultimo Store)
    QString lastId_;
    qint64 lastTime_ = 0;
    // Appunti degli editor
    // Blocchi dell'istanza nei dati (offset, dimensione): un Element o un tasto ne ha più d'uno (41-44, 47-4A)
    std::vector<std::pair<std::size_t, std::size_t>> instanceRanges(int index) const;
    s90es::Bytes instanceBytes(int index) const;
    bool putInstanceBytes(int index, const s90es::Bytes& b);
    std::vector<s90es::Bytes> instClip_;
    QString instClipLabel_;
    struct GroupEntry {
        QString id, stage, role;
        s90es::Bytes raw;  // byte del parametro (3 per la voce di una parte)
    };
    struct GroupClip {
        QString page, title, label;
        bool envelope = false;
        std::vector<GroupEntry> entries;
    } groupClip_;
    std::set<int> linked_;
    std::set<int> muted_;
    std::optional<s90es::Patch> fromInstrument_;  // letta alla riconnessione, in attesa di una scelta
    std::set<int> soloed_;
    bool awaitInstrument_ = false;
    int awaitRound_ = 0;
    bool isSilent(int index) const { return muted_.count(index) || (!soloed_.empty() && !soloed_.count(index)); }
    std::set<int> partIndexes() const;
    void applySilence(const std::set<int>& before);  // manda il volume alle parti che hanno cambiato stato
    void applyMute(int index);  // volume 0 o il volume vero sullo strumento
    void afterBulkEdit();  // dopo una modifica di più parametri: invia tutto e aggiorna
};
