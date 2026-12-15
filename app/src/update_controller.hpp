// Aggiornamenti dell'applicazione (specifica 13): controllo delle release su GitHub, domanda all'utente,
// scaricamento verificato con SHA-256 e installazione dove si può fare sul posto
// (Windows con l'installatore, Linux con l'AppImage). Altrove si apre il pacchetto da scaricare.
#pragma once

#include <QJsonArray>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class QFile;
class QCryptographicHash;

class UpdateController : public QObject {
    Q_OBJECT
    // "idle", "checking", "uptodate", "available", "downloading", "ready", "error"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY stateChanged)
    Q_PROPERTY(QString notes READ notes NOTIFY stateChanged)            // note della release (Markdown)
    Q_PROPERTY(QString pageUrl READ pageUrl NOTIFY stateChanged)        // pagina della release
    Q_PROPERTY(QString assetName READ assetName NOTIFY stateChanged)
    Q_PROPERTY(qint64 assetSize READ assetSize NOTIFY stateChanged)
    Q_PROPERTY(bool inPlace READ inPlace NOTIFY stateChanged)           // l'app sa installarla da sé
    // Installata con pip o pipx (il lanciatore della wheel mette S90ES_INSTALLED_BY=pip): gli
    // aggiornamenti li fa pip, l'app avvisa soltanto
    Q_PROPERTY(bool viaPip READ viaPip CONSTANT)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(bool installOnExit READ installOnExit NOTIFY stateChanged)
    // "ask" (predefinito), "auto", "off"
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY settingsChanged)
    // "stable" o "preview" (anche beta e RC); chi usa una beta parte da "preview"
    Q_PROPERTY(QString channel READ channel WRITE setChannel NOTIFY settingsChanged)
    Q_PROPERTY(QString lastCheck READ lastCheck NOTIFY settingsChanged)
    // Note della versione appena installata, da mostrare una volta (UPD-12)
    Q_PROPERTY(QString whatsNew READ whatsNew NOTIFY whatsNewChanged)
    // UPD-09: la versione da cui si è aggiornato (per tornarci), "" se non c'è
    Q_PROPERTY(QString previousVersion READ previousVersion NOTIFY settingsChanged)
    Q_PROPERTY(bool rollingBack READ rollingBack NOTIFY stateChanged)

public:
    explicit UpdateController(QObject* parent = nullptr);
    ~UpdateController() override;

    QString state() const { return state_; }
    QString error() const { return error_; }
    QString currentVersion() const;
    QString latestVersion() const { return latest_; }
    QString notes() const { return notes_; }
    QString pageUrl() const { return page_; }
    QString assetName() const { return assetName_; }
    qint64 assetSize() const { return assetSize_; }
    bool inPlace() const { return inPlace_; }
    static bool viaPip() { return qEnvironmentVariable("S90ES_INSTALLED_BY") == QLatin1String("pip"); }
    double progress() const { return progress_; }
    bool installOnExit() const { return !pendingInstaller_.isEmpty() || restartAfterExit_; }
    QString mode() const;
    void setMode(const QString& m);
    QString channel() const;
    void setChannel(const QString& c);
    QString lastCheck() const;
    QString whatsNew() const { return whatsNew_; }
    QString previousVersion() const;
    bool rollingBack() const { return rollingBack_; }
    // UPD-09: avvii non arrivati in fondo di questa versione (si azzera dopo un avvio riuscito)
    static int startupAttempt();          // da chiamare all'inizio di main: conta questo avvio
    static void startupSucceeded();       // l'app è partita ed è rimasta aperta
    static int failedStarts();            // avvii precedenti non riusciti di questa versione

    // All'avvio: al più un controllo al giorno, in background (UPD-02)
    Q_INVOKABLE void checkAtStartup();
    // Controllo chiesto dall'utente: risponde anche «già aggiornata»
    Q_INVOKABLE void check();
    // Scarica e verifica; poi `now` chiude l'app e installa, altrimenti installa alla chiusura
    Q_INVOKABLE void download(bool now);
    Q_INVOKABLE void cancelDownload();
    Q_INVOKABLE void skipVersion();
    Q_INVOKABLE void openPage();
    Q_INVOKABLE void whatsNewSeen();
    // UPD-09: torna alla versione precedente. Linux: la copia «.bak» dell'AppImage, se c'è; altrimenti
    // (e su Windows) si scarica e si installa la release di quella versione, verificata come un aggiornamento
    Q_INVOKABLE void rollback();

    // Da chiamare dopo la fine del ciclo degli eventi: avvia l'installatore o riapre l'app aggiornata
    void finishOnExit();

signals:
    void stateChanged();
    void progressChanged();
    void settingsChanged();
    void whatsNewChanged();
    void updateFound(bool manual);   // c'è una versione nuova da proporre
    void quitRequested();            // chiudere l'app per installare subito

private:
    void setState(const QString& s, const QString& err = {});
    void fetchReleases(bool manual);
    void onReleases(QNetworkReply* reply, bool manual);
    void onRollbackRelease(QNetworkReply* reply);
    void pickAsset(const QJsonArray& assets);
    void fetchExpectedHash();
    // UPD-06: SHA256SUMS.txt firmato (SHA256SUMS.txt.sig, Ed25519) dà l'impronta del pacchetto.
    // Obbligatorio dalla 1.0.0; le beta precedenti, senza firma, usano l'impronta di GitHub
    void fetchSigned();
    bool signatureRequired() const;
    void startDownload();
    void downloadFinished();
    bool installNowOrLater();
    QString updatesDir() const;

    QNetworkAccessManager* net_;
    QString state_ = QStringLiteral("idle");
    QString error_;
    QString latest_, notes_, page_, assetName_, assetUrl_, sumsUrl_, sigUrl_, expectedSha_;
    qint64 assetSize_ = 0;
    bool inPlace_ = false;
    bool nowAfterDownload_ = false;
    double progress_ = 0;
    QPointer<QNetworkReply> reply_;
    QFile* file_ = nullptr;
    QCryptographicHash* hash_ = nullptr;
    QString pendingInstaller_;   // Windows: installatore da avviare alla chiusura
    bool relaunch_ = false;
    bool restartAfterExit_ = false;  // Linux: AppImage già sostituita, riaprire
    bool rollingBack_ = false;       // UPD-09: si sta tornando alla versione precedente
    QString whatsNew_;
};

// UPD-09: scelta nella finestra che si apre quando la versione non è partita più volte
class StartupChoice : public QObject {
    Q_OBJECT
    Q_PROPERTY(int failed READ failed CONSTANT)
public:
    explicit StartupChoice(int failed, QObject* parent = nullptr) : QObject(parent), failed_(failed) {}
    int failed() const { return failed_; }
    QString choice() const { return choice_; }
    Q_INVOKABLE void choose(const QString& c) { choice_ = c; emit chosen(); }
signals:
    void chosen();
private:
    int failed_;
    QString choice_;
};
