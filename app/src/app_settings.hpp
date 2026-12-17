// Impostazioni dell'applicazione (APP-01..): lingua (predefinita quella del sistema), lente,
// avvio massimizzato, cosa apre il dial, log su file, suoni preferiti.
#pragma once

#include <QObject>
#include <QVariant>
#include <QUrl>
#include <QString>
#include <QStringList>
#include <QTranslator>

class QQmlEngine;

class AppSettings : public QObject {
    Q_OBJECT
    // "" = lingua del sistema, "it", "en"
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString effectiveLanguage READ effectiveLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString qtVersion READ qtVersion CONSTANT)
    // Lente d'ingrandimento sul pannello dello strumento
    Q_PROPERTY(bool magnifier READ magnifier WRITE setMagnifier NOTIFY magnifierChanged)
    // Indirizzi SysEx dei parametri nell'editor (modalità di debug, bug 17)
    Q_PROPERTY(bool showAddresses READ showAddresses WRITE setShowAddresses NOTIFY uiChanged)
    // Comandi grandi per il tocco (linee guida UI §3.3): predefinito su tablet e telefoni
    Q_PROPERTY(bool touchMode READ touchMode WRITE setTouchMode NOTIFY uiChanged)
    // Tema (EDC-42, APP-06): "system", "dark", "light", "contrast"; effectiveTheme è quello in uso
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QString effectiveTheme READ effectiveTheme NOTIFY themeChanged)
    Q_PROPERTY(double magnifierZoom READ magnifierZoom WRITE setMagnifierZoom NOTIFY magnifierChanged)
    // Finestra massimizzata all'avvio (predefinito su Windows)
    Q_PROPERTY(bool startMaximized READ startMaximized WRITE setStartMaximized NOTIFY otherChanged)
    Q_PROPERTY(bool splash READ splash WRITE setSplash NOTIFY otherChanged)  // schermata iniziale
    Q_PROPERTY(bool tabIcons READ tabIcons WRITE setTabIcons NOTIFY otherChanged)
    // Dimensione dell'interfaccia: "auto" o un fattore; vale dal prossimo avvio
    Q_PROPERTY(QString uiScale READ uiScale WRITE setUiScale NOTIFY otherChanged)
    Q_PROPERTY(double autoScale READ autoScale CONSTANT)
    Q_PROPERTY(double appliedScale READ appliedScale CONSTANT)
    Q_PROPERTY(bool scaleFromEnvironment READ scaleFromEnvironment CONSTANT)
    // Riavvio chiesto dalle Impostazioni: la finestra si chiude come sempre (con le domande sulle
    // modifiche non salvate) e alla fine main riapre l'app
    Q_PROPERTY(bool restartPending MEMBER restartPending_ NOTIFY otherChanged)  // icone del set S90 ES (schede, editor, pulsanti)
    // Clic sul dial del pannello: "grid" (tutti i suoni del banco) o "list" (tendina)
    Q_PROPERTY(QString dialOpens READ dialOpens WRITE setDialOpens NOTIFY otherChanged)
    // Log su file: giorni di conservazione (0 = sempre) e traffico MIDI
    Q_PROPERTY(int logDays READ logDays WRITE setLogDays NOTIFY otherChanged)
    Q_PROPERTY(bool logMidi READ logMidi WRITE setLogMidi NOTIFY otherChanged)
    Q_PROPERTY(bool logVerbose READ logVerbose WRITE setLogVerbose NOTIFY otherChanged)
    // Modalità sviluppatore (EDC-58): mostra nel menu ⚙ le prove con lo strumento
    Q_PROPERTY(bool developerMode READ developerMode WRITE setDeveloperMode NOTIFY otherChanged)
    Q_PROPERTY(QString logFolder READ logFolder CONSTANT)
    // Suoni preferiti: chiavi "BANCO:numero" (per esempio "PRE1:5")
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY favoritesChanged)
    // Solo per le immagini della documentazione e le prove: S90ES_UI_TEST="azione[:argomento]"
    Q_PROPERTY(QString uiTest READ uiTest CONSTANT)
public:
    explicit AppSettings(QObject* parent = nullptr);
    void attach(QQmlEngine* engine) { engine_ = engine; }
    QString language() const { return language_; }
    void setLanguage(const QString& lang);
    QString effectiveLanguage() const;
    QString version() const;
    QString qtVersion() const { return QString::fromLatin1(qVersion()); }
    // Note di rilascio incluse nell'app (finestra Informazioni), senza il titolo
    Q_INVOKABLE QString releaseNotes() const;
    // Primo rilascio: riassunto delle funzioni (Informazioni), licenza, repository e segnalazioni
    Q_PROPERTY(QString repositoryUrl READ repositoryUrl CONSTANT)
    Q_PROPERTY(QString licenseName READ licenseName CONSTANT)
    Q_PROPERTY(QString reportEmail READ reportEmail CONSTANT)          // vuoto: niente invio per email
    Q_PROPERTY(bool licenseNoticeSeen READ licenseNoticeSeen NOTIFY otherChanged)
    QString repositoryUrl() const { return QStringLiteral("https://github.com/emanuelemerlo/S90ES-Architect"); }
    QString licenseName() const { return QStringLiteral("PolyForm Noncommercial 1.0.0"); }
    QString reportEmail() const;
    bool licenseNoticeSeen() const;
    Q_INVOKABLE void markLicenseNoticeSeen();
    Q_INVOKABLE QString features() const;      // nella lingua dell'interfaccia
    Q_INVOKABLE QString licenseText() const;   // testo legale (inglese)
    Q_INVOKABLE QString systemReport() const;  // versione, sistema, lingua, scala: per le segnalazioni
    Q_INVOKABLE QString logTail(int lines) const;
    bool magnifier() const { return magnifier_; }
    void setMagnifier(bool on);
    bool showAddresses() const { return showAddresses_; }
    void setShowAddresses(bool on);
    bool touchMode() const { return touchMode_; }
    QString theme() const { return theme_; }
    void setTheme(const QString& t);
    QString effectiveTheme() const;
    void setTouchMode(bool on);
    double magnifierZoom() const { return magnifierZoom_; }
    void setMagnifierZoom(double z);
    QString uiTest() const { return qEnvironmentVariable("S90ES_UI_TEST"); }
    bool startMaximized() const { return startMaximized_; }
    bool splash() const { return splash_; }
    void setSplash(bool on);
    bool tabIcons() const { return tabIcons_; }
    void setTabIcons(bool on);
    QString uiScale() const { return uiScale_; }
    void setUiScale(const QString& v);
    double autoScale() const;
    double appliedScale() const;
    bool scaleFromEnvironment() const;
    bool restartPending() const { return restartPending_; }
    // Manuale (MkDocs): la copia installata accanto all'app se c'è, altrimenti il sito su GitHub Pages.
    // page: nome della pagina senza estensione ("pannello", "editor"…), vuoto per l'inizio
    Q_INVOKABLE bool openManual(const QString& page = QString()) const;
    // Fa partire una nuova copia dell'app (a fine main, se restartPending)
    void launchNewInstance() const;
    void setStartMaximized(bool on);
    QString dialOpens() const { return dialOpens_; }
    void setDialOpens(const QString& v);
    int logDays() const { return logDays_; }
    void setLogDays(int d);
    bool logMidi() const { return logMidi_; }
    void setLogMidi(bool on);
    bool logVerbose() const { return logVerbose_; }
    void setLogVerbose(bool on);
    bool developerMode() const { return developerMode_; }
    void setDeveloperMode(bool on);
    QString logFolder() const;
    Q_INVOKABLE void openLogFolder() const;
    // LOG-07: il log di oggi negli appunti (per incollarlo in una segnalazione) o in un file
    Q_INVOKABLE bool copyTodayLog() const;
    Q_INVOKABLE void copyText(const QString& text) const;
    // Valori semplici per le pagine (per esempio «backup/dontAsk»)
    Q_INVOKABLE QVariant value(const QString& key, const QVariant& fallback = {}) const;
    Q_INVOKABLE void setValue(const QString& key, const QVariant& v);
    Q_INVOKABLE bool saveTodayLog(const QUrl& to) const;
    QStringList favorites() const { return favorites_; }
    Q_INVOKABLE bool isFavorite(const QString& key) const { return favorites_.contains(key); }
    Q_INVOKABLE void toggleFavorite(const QString& key);
    void apply();  // installa la traduzione della lingua scelta

signals:
    void languageChanged();
    void magnifierChanged();
    void uiChanged();
    void themeChanged();
    void otherChanged();
    void favoritesChanged();

private:
    QString language_;
    bool magnifier_ = true;
    bool showAddresses_ = false, touchMode_ = false;
    QString theme_ = QStringLiteral("dark");
    double magnifierZoom_ = 2.5;
    bool startMaximized_ = true;
    bool splash_ = true;
    bool tabIcons_ = true;
    QString uiScale_ = QStringLiteral("auto");
    bool restartPending_ = false;
    QString dialOpens_ = QStringLiteral("grid");
    int logDays_ = 14;
    bool logMidi_ = false, logVerbose_ = false;
    bool developerMode_ = false;
    QStringList favorites_;
    QTranslator translator_;
    bool installed_ = false;
    QQmlEngine* engine_ = nullptr;
};
