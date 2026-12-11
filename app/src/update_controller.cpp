#include "update_controller.hpp"

#include "app_log.hpp"
#include "s90es/version.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {

// Release del repository pubblico (UPD-01). L'elenco include beta e RC; il canale decide quali contano.
constexpr auto kReleasesApi = "https://api.github.com/repos/emanuelemerlo/S90ES-Architect/releases?per_page=30";

QString key(const char* k) { return QStringLiteral("update/") + QLatin1String(k); }

QNetworkRequest request(const QUrl& url) {
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader,
                QStringLiteral("S90ES-Architect/") + QCoreApplication::applicationVersion());
    r.setRawHeader("Accept", "application/vnd.github+json");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(30000);
    return r;
}

void log(AppLog::Level level, const char* name, const QJsonObject& fields = {}) {
    AppLog::event(level, QStringLiteral("update"), QLatin1String(name), fields);
}

}  // namespace

UpdateController::UpdateController(QObject* parent) : QObject(parent), net_(new QNetworkAccessManager(this)) {
    // Prima partenza di una versione nuova installata dall'app: le sue note, una volta (UPD-12)
    QSettings s;
    if (s.value(key("notesVersion")).toString() == currentVersion()) whatsNew_ = s.value(key("notes")).toString();
}

UpdateController::~UpdateController() { cancelDownload(); }

QString UpdateController::currentVersion() const {
    // Prove: S90ES_TEST_VERSION finge una versione più vecchia, per vedere la proposta di aggiornamento
    const auto test = qEnvironmentVariable("S90ES_TEST_VERSION");
    return test.isEmpty() ? QCoreApplication::applicationVersion() : test;
}

QString UpdateController::mode() const { return QSettings().value(key("mode"), QStringLiteral("ask")).toString(); }

void UpdateController::setMode(const QString& m) {
    if (m == mode()) return;
    QSettings().setValue(key("mode"), m);
    emit settingsChanged();
}

QString UpdateController::channel() const {
    const bool beta = currentVersion().contains(QLatin1Char('-'));
    return QSettings().value(key("channel"), beta ? QStringLiteral("preview") : QStringLiteral("stable")).toString();
}

void UpdateController::setChannel(const QString& c) {
    if (c == channel()) return;
    QSettings().setValue(key("channel"), c);
    emit settingsChanged();
}

QString UpdateController::lastCheck() const {
    const auto t = QSettings().value(key("lastCheck")).toDateTime();
    return t.isValid() ? t.toString(QStringLiteral("dd/MM/yyyy HH:mm")) : QString();
}

void UpdateController::setState(const QString& s, const QString& err) {
    state_ = s;
    error_ = err;
    emit stateChanged();
}

void UpdateController::checkAtStartup() {
    if (mode() == QLatin1String("off") || !qEnvironmentVariable("S90ES_UI_TEST").isEmpty()) return;
    const auto last = QSettings().value(key("lastCheck")).toDateTime();
    if (last.isValid() && last.date() == QDate::currentDate()) return;   // al più una volta al giorno
    fetchReleases(false);
}

void UpdateController::check() { fetchReleases(true); }

void UpdateController::fetchReleases(bool manual) {
    if (state_ == QLatin1String("checking") || state_ == QLatin1String("downloading")) return;
    setState(QStringLiteral("checking"));
    log(AppLog::Level::Info, "check", {{QStringLiteral("manual"), manual}, {QStringLiteral("channel"), channel()}});
    auto* reply = net_->get(request(QUrl(QString::fromLatin1(kReleasesApi))));
    connect(reply, &QNetworkReply::finished, this, [this, reply, manual] { onReleases(reply, manual); });
}

void UpdateController::onReleases(QNetworkReply* reply, bool manual) {
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        // Senza rete o con GitHub irraggiungibile: in automatico nessun messaggio, si riprova domani (UPD-02)
        log(AppLog::Level::Warning, "check.failed", {{QStringLiteral("error"), reply->errorString()}});
        setState(manual ? QStringLiteral("error") : QStringLiteral("idle"),
                 tr("Could not reach GitHub to check for updates: %1").arg(reply->errorString()));
        return;
    }
    QSettings().setValue(key("lastCheck"), QDateTime::currentDateTime());
    emit settingsChanged();

    const auto list = QJsonDocument::fromJson(reply->readAll()).array();
    std::vector<s90es::version::Release> rel;
    rel.reserve(std::size_t(list.size()));
    for (const auto& v : list) {
        const auto o = v.toObject();
        rel.push_back({o.value(QStringLiteral("tag_name")).toString().toStdString(),
                       o.value(QStringLiteral("prerelease")).toBool(), o.value(QStringLiteral("draft")).toBool()});
    }
    const auto cur = s90es::version::parse(currentVersion().toStdString());
    const auto best = cur ? s90es::version::newest(rel, *cur, channel() == QLatin1String("preview")) : std::nullopt;
    if (!best) {
        log(AppLog::Level::Info, "check.uptodate", {{QStringLiteral("version"), currentVersion()}});
        setState(manual ? QStringLiteral("uptodate") : QStringLiteral("idle"));
        return;
    }
    const auto o = list.at(qsizetype(*best)).toObject();
    latest_ = o.value(QStringLiteral("tag_name")).toString();
    if (latest_.startsWith(QLatin1Char('v'))) latest_.remove(0, 1);
    notes_ = o.value(QStringLiteral("body")).toString();
    page_ = o.value(QStringLiteral("html_url")).toString();
    pickAsset(o.value(QStringLiteral("assets")).toArray());
    log(AppLog::Level::Info, "check.found",
        {{QStringLiteral("version"), latest_}, {QStringLiteral("asset"), assetName_}, {QStringLiteral("inPlace"), inPlace_}});
    if (!manual && QSettings().value(key("skipped")).toString() == latest_) {   // «Salta questa versione»
        setState(QStringLiteral("idle"));
        return;
    }
    setState(QStringLiteral("available"));
    emit updateFound(manual);
}

void UpdateController::pickAsset(const QJsonArray& assets) {
    // Il pacchetto di questa piattaforma, e se l'app lo sa installare da sé (UPD-07)
    QString suffix;
    inPlace_ = false;
#if defined(Q_OS_WIN)
    const bool installed = QFile::exists(QCoreApplication::applicationDirPath() + QStringLiteral("/unins000.exe"));
    suffix = installed ? QStringLiteral("-windows-x64-setup.exe") : QStringLiteral("-windows-x64.zip");
    inPlace_ = installed;
#elif defined(Q_OS_MACOS)
    suffix = QStringLiteral("-macos.dmg");
#else
    suffix = QStringLiteral(".AppImage");
    inPlace_ = !qEnvironmentVariable("APPIMAGE").isEmpty();
#endif
    assetName_.clear();
    assetUrl_.clear();
    sumsUrl_.clear();
    expectedSha_.clear();
    assetSize_ = 0;
    for (const auto& v : assets) {
        const auto a = v.toObject();
        const auto name = a.value(QStringLiteral("name")).toString();
        if (name == QLatin1String("SHA256SUMS.txt")) sumsUrl_ = a.value(QStringLiteral("browser_download_url")).toString();
        if (!name.endsWith(suffix)) continue;
        assetName_ = name;
        assetUrl_ = a.value(QStringLiteral("browser_download_url")).toString();
        assetSize_ = qint64(a.value(QStringLiteral("size")).toDouble());
        // GitHub calcola l'impronta di ogni file allegato ("sha256:…")
        const auto digest = a.value(QStringLiteral("digest")).toString();
        if (digest.startsWith(QLatin1String("sha256:"))) expectedSha_ = digest.mid(7).toLower();
    }
    if (assetUrl_.isEmpty()) inPlace_ = false;   // nessun pacchetto per questa piattaforma: si apre la pagina
}

void UpdateController::skipVersion() {
    QSettings().setValue(key("skipped"), latest_);
    log(AppLog::Level::Info, "skip", {{QStringLiteral("version"), latest_}});
    setState(QStringLiteral("idle"));
}

void UpdateController::openPage() {
    QDesktopServices::openUrl(QUrl(assetUrl_.isEmpty() || inPlace_ ? page_ : assetUrl_));
}

QString UpdateController::updatesDir() const {
    const QString d = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath(QStringLiteral("updates"));
    QDir().mkpath(d);
    return d;
}

void UpdateController::download(bool now) {
    if (!inPlace_) {   // macOS, Windows portabile, Linux senza AppImage: si scarica dal browser
        openPage();
        return;
    }
    if (state_ == QLatin1String("downloading")) return;
    if (state_ == QLatin1String("ready")) {   // già scaricata: «Aggiorna ora» chiude e installa
        if (now) {
            relaunch_ = true;
            emit quitRequested();
        }
        return;
    }
    nowAfterDownload_ = now;
    progress_ = 0;
    emit progressChanged();
    setState(QStringLiteral("downloading"));
    if (expectedSha_.isEmpty()) fetchExpectedHash();
    else startDownload();
}

void UpdateController::fetchExpectedHash() {
    // Release senza l'impronta di GitHub: si usa SHA256SUMS.txt; senza nemmeno quello non si installa (UPD-06)
    if (sumsUrl_.isEmpty()) {
        log(AppLog::Level::Warning, "verify.nohash", {{QStringLiteral("asset"), assetName_}});
        setState(QStringLiteral("error"), tr("The release has no checksum for %1: download it from the release page.").arg(assetName_));
        return;
    }
    auto* reply = net_->get(request(QUrl(sumsUrl_)));
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (state_ != QLatin1String("downloading")) return;
        for (const auto& line : QString::fromUtf8(reply->readAll()).split(QLatin1Char('\n'))) {
            const auto parts = line.simplified().split(QLatin1Char(' '));
            if (parts.size() == 2 && QString(parts[1]).remove(QLatin1Char('*')) == assetName_) expectedSha_ = parts[0].toLower();
        }
        if (expectedSha_.isEmpty()) {
            log(AppLog::Level::Warning, "verify.nohash", {{QStringLiteral("asset"), assetName_}});
            setState(QStringLiteral("error"), tr("The release has no checksum for %1: download it from the release page.").arg(assetName_));
            return;
        }
        startDownload();
    });
}

void UpdateController::startDownload() {
    // AppImage: si scarica accanto a quella in uso, per sostituirla con un semplice rinomina
#if defined(Q_OS_LINUX)
    const QString dir = QFileInfo(qEnvironmentVariable("APPIMAGE")).absolutePath();
#else
    const QString dir = updatesDir();
#endif
    file_ = new QFile(QDir(dir).filePath(assetName_ + QStringLiteral(".part")), this);
    if (!file_->open(QIODevice::WriteOnly)) {
        const auto err = file_->errorString();
        delete file_;
        file_ = nullptr;
        setState(QStringLiteral("error"), tr("Cannot write the update to %1: %2").arg(dir, err));
        return;
    }
    hash_ = new QCryptographicHash(QCryptographicHash::Sha256);
    log(AppLog::Level::Info, "download", {{QStringLiteral("asset"), assetName_}, {QStringLiteral("size"), double(assetSize_)}});
    reply_ = net_->get(request(QUrl(assetUrl_)));
    reply_->setReadBufferSize(1 << 20);
    connect(reply_, &QNetworkReply::readyRead, this, [this] {
        const auto data = reply_->readAll();
        hash_->addData(data);
        file_->write(data);
    });
    connect(reply_, &QNetworkReply::downloadProgress, this, [this](qint64 got, qint64 total) {
        progress_ = total > 0 ? double(got) / double(total) : 0;
        emit progressChanged();
    });
    connect(reply_, &QNetworkReply::finished, this, &UpdateController::downloadFinished);
}

void UpdateController::cancelDownload() {
    if (reply_) {
        reply_->disconnect(this);
        reply_->abort();
        reply_->deleteLater();
    }
    if (file_) {
        file_->remove();
        delete file_;
        file_ = nullptr;
    }
    delete hash_;
    hash_ = nullptr;
    if (state_ == QLatin1String("downloading")) setState(QStringLiteral("available"));
}

void UpdateController::downloadFinished() {
    auto* reply = reply_.data();
    reply_ = nullptr;
    reply->deleteLater();
    const auto rest = reply->readAll();
    hash_->addData(rest);
    file_->write(rest);
    file_->close();
    const QString part = file_->fileName();
    const QString sha = QString::fromLatin1(hash_->result().toHex());
    delete file_;
    file_ = nullptr;
    delete hash_;
    hash_ = nullptr;
    if (reply->error() != QNetworkReply::NoError) {
        QFile::remove(part);
        log(AppLog::Level::Warning, "download.failed", {{QStringLiteral("error"), reply->errorString()}});
        setState(QStringLiteral("error"), tr("The download did not finish: %1").arg(reply->errorString()));
        return;
    }
    if (sha != expectedSha_) {   // UPD-06: un pacchetto che non corrisponde si cancella
        QFile::remove(part);
        log(AppLog::Level::Error, "verify.failed", {{QStringLiteral("expected"), expectedSha_}, {QStringLiteral("got"), sha}});
        setState(QStringLiteral("error"), tr("The downloaded file does not match the release checksum and was deleted."));
        return;
    }
    log(AppLog::Level::Info, "verify.ok", {{QStringLiteral("sha256"), sha}});
    const QString done = part.chopped(5);   // senza ".part"
    QFile::remove(done);
    if (!QFile::rename(part, done)) {
        setState(QStringLiteral("error"), tr("Cannot prepare the update file %1.").arg(done));
        return;
    }
    // Note da mostrare al primo avvio della versione nuova (UPD-12)
    QSettings s;
    s.setValue(key("notesVersion"), latest_);
    s.setValue(key("notes"), notes_);
#if defined(Q_OS_LINUX)
    // UPD-07: l'AppImage in uso diventa la copia di sicurezza «.bak», la nuova prende il suo posto
    const QString target = qEnvironmentVariable("APPIMAGE");
    const QString bak = target + QStringLiteral(".bak");
    QFile::remove(bak);
    if (!QFile::rename(target, bak) || !QFile::rename(done, target)) {
        if (!QFile::exists(target)) QFile::rename(bak, target);
        setState(QStringLiteral("error"), tr("Cannot replace %1: check that the folder is writable.").arg(target));
        return;
    }
    QFile(target).setPermissions(QFile(bak).permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    restartAfterExit_ = nowAfterDownload_;
    log(AppLog::Level::Info, "install", {{QStringLiteral("target"), target}, {QStringLiteral("backup"), bak}});
#else
    pendingInstaller_ = done;
    relaunch_ = nowAfterDownload_;
#endif
    setState(QStringLiteral("ready"));
    if (nowAfterDownload_) emit quitRequested();
}

void UpdateController::whatsNewSeen() {
    QSettings s;
    s.remove(key("notesVersion"));
    s.remove(key("notes"));
    whatsNew_.clear();
    emit whatsNewChanged();
}

void UpdateController::finishOnExit() {
#if defined(Q_OS_WIN)
    if (!pendingInstaller_.isEmpty()) {
        // Installazione silenziosa sul posto; «relaunch=1» fa riaprire l'app alla fine (installer/windows)
        QStringList args{QStringLiteral("/SILENT"), QStringLiteral("/SP-"), QStringLiteral("/NOCANCEL"),
                         QStringLiteral("/SUPPRESSMSGBOXES")};
        if (relaunch_) args << QStringLiteral("/relaunch=1");
        log(AppLog::Level::Info, "install", {{QStringLiteral("installer"), pendingInstaller_}, {QStringLiteral("relaunch"), relaunch_}});
        QProcess::startDetached(pendingInstaller_, args);
    }
#else
    if (restartAfterExit_) QProcess::startDetached(qEnvironmentVariable("APPIMAGE"), {});
#endif
}
