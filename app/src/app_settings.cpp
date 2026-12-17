#include "app_settings.hpp"

#ifndef S90ES_REPORT_EMAIL
#define S90ES_REPORT_EMAIL ""
#endif
#include "ui_scale.hpp"

#include <QProcess>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QGuiApplication>
#include <QClipboard>

#include <QFile>
#include <QSaveFile>
#include <QSysInfo>
#include "app_log.hpp"

#include <QDesktopServices>
#include <QUrl>

#include <QCoreApplication>
#include <QStyleHints>
#include <QPalette>
#include <QLocale>
#include <QQmlEngine>
#include <QSettings>

AppSettings::AppSettings(QObject* parent) : QObject(parent) {
    language_ = QSettings().value(QStringLiteral("ui/language")).toString();
    magnifier_ = QSettings().value(QStringLiteral("ui/magnifier"), true).toBool();
    showAddresses_ = QSettings().value(QStringLiteral("ui/showAddresses"), false).toBool();
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    touchMode_ = QSettings().value(QStringLiteral("ui/touchMode"), true).toBool();
#else
    touchMode_ = QSettings().value(QStringLiteral("ui/touchMode"), false).toBool();
#endif
    magnifierZoom_ = QSettings().value(QStringLiteral("ui/magnifierZoom"), 2.5).toDouble();
    if (language_ != QStringLiteral("it") && language_ != QStringLiteral("en")) language_.clear();
    QSettings st;
#ifdef Q_OS_WIN
    const bool maxDefault = true;   // su Windows l'app parte massimizzata
#else
    const bool maxDefault = false;
#endif
    startMaximized_ = st.value(QStringLiteral("ui/startMaximized"), maxDefault).toBool();
    splash_ = st.value(QStringLiteral("ui/splash"), true).toBool();
    if (qEnvironmentVariableIsSet("S90ES_TOUCH"))   // prove automatiche e schermate
        touchMode_ = qEnvironmentVariableIntValue("S90ES_TOUCH") != 0;
    tabIcons_ = st.value(QStringLiteral("ui/tabIcons"), true).toBool();
    uiScale_ = st.value(QStringLiteral("ui/scale"), QStringLiteral("auto")).toString();
    if (qEnvironmentVariableIsSet("S90ES_TAB_ICONS"))   // prove automatiche e schermate
        tabIcons_ = qEnvironmentVariableIntValue("S90ES_TAB_ICONS") != 0;
    dialOpens_ = st.value(QStringLiteral("ui/dialOpens"), QStringLiteral("grid")).toString() == QStringLiteral("list")
                     ? QStringLiteral("list") : QStringLiteral("grid");
    logDays_ = qBound(0, st.value(QStringLiteral("log/days"), 14).toInt(), 365);
    // Traffico MIDI e log dettagliato: spenti di default, li accende la modalità sviluppatore (17/12/2026)
    logMidi_ = st.value(QStringLiteral("log/midi"), false).toBool();
    logVerbose_ = st.value(QStringLiteral("log/verbose"), false).toBool();
    developerMode_ = st.value(QStringLiteral("dev/enabled"), false).toBool();
    favorites_ = st.value(QStringLiteral("sounds/favorites")).toStringList();
    theme_ = st.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString();
    if (qEnvironmentVariableIsSet("S90ES_THEME")) theme_ = qEnvironmentVariable("S90ES_THEME");   // prove e schermate
    if (!QStringList{QStringLiteral("system"), QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("contrast")}.contains(theme_))
        theme_ = QStringLiteral("dark");
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    // «Come il sistema»: segue il passaggio tra chiaro e scuro anche ad app aperta
    connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, this, [this] {
        if (theme_ == QLatin1String("system")) emit themeChanged();
    });
#endif
}

void AppSettings::setTheme(const QString& t) {
    if (t == theme_) return;
    theme_ = t;
    QSettings().setValue(QStringLiteral("ui/theme"), t);
    emit themeChanged();
}

QString AppSettings::effectiveTheme() const {
    if (theme_ != QLatin1String("system")) return theme_;
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Light) return QStringLiteral("light");
    if (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark) return QStringLiteral("dark");
#endif
    // Qt più vecchio o schema sconosciuto: dalla tavolozza del sistema
    return QGuiApplication::palette().color(QPalette::Window).lightness() > 128 ? QStringLiteral("light") : QStringLiteral("dark");
}

void AppSettings::setUiScale(const QString& v) {
    if (v == uiScale_) return;
    uiScale_ = v;
    QSettings().setValue(QStringLiteral("ui/scale"), v);
    emit otherChanged();
}

double AppSettings::autoScale() const { return ui_scale::current().autoValue; }
double AppSettings::appliedScale() const { return ui_scale::current().applied; }
bool AppSettings::scaleFromEnvironment() const { return ui_scale::current().fromEnvironment; }

bool AppSettings::openManual(const QString& page) const {
    // Installato: «manuale» accanto all'eseguibile (Windows, AppImage), in share (Linux) o in Resources (macOS)
    // Il manuale è in italiano (radice) e in inglese (sottocartella «en»): ogni altra lingua usa l'inglese
    const QString dir = QCoreApplication::applicationDirPath();
    const QString lang = effectiveLanguage() == QStringLiteral("it") ? QString() : QStringLiteral("en/");
    // La copia nei pacchetti ha le pagine come file .html (mkdocs-offline.yml), quella in rete come cartelle
    const QString sub = lang + (page.isEmpty() ? QStringLiteral("index.html") : page + QStringLiteral(".html"));
    for (const QString& base : {dir + QStringLiteral("/manuale"), dir + QStringLiteral("/../share/s90es-architect/manuale"),
                                dir + QStringLiteral("/../Resources/manuale")}) {
        const QFileInfo f(QDir(base).filePath(sub));
        if (f.exists()) return QDesktopServices::openUrl(QUrl::fromLocalFile(f.absoluteFilePath()));
    }
    // Online: il manuale pubblicato con il repository pubblico
    return QDesktopServices::openUrl(QUrl(QStringLiteral("https://emanuelemerlo.github.io/S90ES-Architect/") + lang + (page.isEmpty() ? QString() : page + QLatin1Char('/'))));
}

void AppSettings::launchNewInstance() const {
    // Il fattore che abbiamo impostato noi non deve passare alla nuova copia: deciderà lei
    if (ui_scale::current().setByUs) qunsetenv("QT_SCALE_FACTOR");
    QSettings().sync();
    QProcess::startDetached(QCoreApplication::applicationFilePath(), QCoreApplication::arguments().mid(1));
}

void AppSettings::setTabIcons(bool on) {
    if (on == tabIcons_) return;
    tabIcons_ = on;
    QSettings().setValue(QStringLiteral("ui/tabIcons"), on);
    emit otherChanged();
}

void AppSettings::setSplash(bool on) {
    if (on == splash_) return;
    splash_ = on;
    QSettings().setValue(QStringLiteral("ui/splash"), on);
    emit otherChanged();
}

void AppSettings::setStartMaximized(bool on) {
    if (on == startMaximized_) return;
    startMaximized_ = on;
    QSettings().setValue(QStringLiteral("ui/startMaximized"), on);
    emit otherChanged();
}

void AppSettings::setDialOpens(const QString& v) {
    const QString n = v == QStringLiteral("list") ? v : QStringLiteral("grid");
    if (n == dialOpens_) return;
    dialOpens_ = n;
    QSettings().setValue(QStringLiteral("ui/dialOpens"), n);
    emit otherChanged();
}

void AppSettings::setLogDays(int d) {
    d = qBound(0, d, 365);
    if (d == logDays_) return;
    logDays_ = d;
    QSettings().setValue(QStringLiteral("log/days"), d);
    AppLog::setKeepDays(d);
    emit otherChanged();
}

void AppSettings::setLogMidi(bool on) {
    if (on == logMidi_) return;
    logMidi_ = on;
    QSettings().setValue(QStringLiteral("log/midi"), on);
    AppLog::setMidiTraffic(on);
    emit otherChanged();
}

void AppSettings::setLogVerbose(bool on) {
    if (on == logVerbose_) return;
    logVerbose_ = on;
    QSettings().setValue(QStringLiteral("log/verbose"), on);
    AppLog::setVerbose(on);
    emit otherChanged();
}

// La modalità sviluppatore porta con sé il log completo: traffico MIDI e messaggi di debug (17/12/2026)
void AppSettings::setDeveloperMode(bool on) {
    if (on == developerMode_) return;
    developerMode_ = on;
    QSettings().setValue(QStringLiteral("dev/enabled"), on);
    setLogMidi(on);
    setLogVerbose(on);
    emit otherChanged();
}

QString AppSettings::logFolder() const { return AppLog::folder(); }

void AppSettings::openLogFolder() const { QDesktopServices::openUrl(QUrl::fromLocalFile(AppLog::folder())); }

bool AppSettings::copyTodayLog() const {  // il log di questa sessione
    QFile f(AppLog::currentFile());
    if (!f.open(QIODevice::ReadOnly)) return false;
    // Gli appunti reggono testi lunghi, ma una segnalazione no: gli ultimi 2 MB bastano
    const qint64 max = 2 * 1024 * 1024;
    if (f.size() > max) f.seek(f.size() - max);
    if (auto* c = QGuiApplication::clipboard()) c->setText(QString::fromUtf8(f.readAll()));
    return true;
}

bool AppSettings::saveTodayLog(const QUrl& to) const {
    const QString target = to.isLocalFile() ? to.toLocalFile() : to.toString();
    // Copia letta con un QFile (lettura condivisa): QFile::copy usa la copia di sistema, che su Windows
    // può rifiutare un file aperto in scrittura, e il log della sessione resta aperto finché l'app gira
    QFile in(AppLog::currentFile());
    if (!in.open(QIODevice::ReadOnly)) return false;
    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly)) return false;
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(1 << 20);
        if (out.write(chunk) != chunk.size()) return false;
    }
    return out.commit();
}

void AppSettings::toggleFavorite(const QString& key) {
    if (favorites_.contains(key)) favorites_.removeAll(key);
    else favorites_ << key;
    QSettings().setValue(QStringLiteral("sounds/favorites"), favorites_);
    emit favoritesChanged();
}

QString AppSettings::effectiveLanguage() const {
    if (!language_.isEmpty()) return language_;
    return QLocale::system().name().left(2) == QStringLiteral("it") ? QStringLiteral("it") : QStringLiteral("en");
}

QString AppSettings::version() const { return QCoreApplication::applicationVersion(); }

void AppSettings::apply() {
    if (installed_) {
        QCoreApplication::removeTranslator(&translator_);
        installed_ = false;
    }
    if (effectiveLanguage() == QStringLiteral("it") && translator_.load(QStringLiteral(":/i18n/s90es_it.qm"))) {
        QCoreApplication::installTranslator(&translator_);
        installed_ = true;
    }
    if (engine_) engine_->retranslate();
}

void AppSettings::setLanguage(const QString& lang) {
    QString l = (lang == QStringLiteral("it") || lang == QStringLiteral("en")) ? lang : QString();
    if (l == language_) return;
    language_ = l;
    QSettings().setValue(QStringLiteral("ui/language"), language_);
    apply();
    emit languageChanged();
}

void AppSettings::setMagnifier(bool on) {
    if (on == magnifier_) return;
    magnifier_ = on;
    QSettings().setValue(QStringLiteral("ui/magnifier"), on);
    emit magnifierChanged();
}

void AppSettings::setShowAddresses(bool on) {
    if (on == showAddresses_) return;
    showAddresses_ = on;
    QSettings().setValue(QStringLiteral("ui/showAddresses"), on);
    emit uiChanged();
}

void AppSettings::setTouchMode(bool on) {
    if (on == touchMode_) return;
    touchMode_ = on;
    QSettings().setValue(QStringLiteral("ui/touchMode"), on);
    emit uiChanged();
}

void AppSettings::setMagnifierZoom(double z) {
    z = qBound(1.5, z, 4.0);
    if (qFuzzyCompare(z, magnifierZoom_)) return;
    magnifierZoom_ = z;
    QSettings().setValue(QStringLiteral("ui/magnifierZoom"), z);
    emit magnifierChanged();
}

QString AppSettings::features() const {
    QFile f(effectiveLanguage() == QLatin1String("it") ? QStringLiteral(":/qt/qml/S90ES/resources/features_it.md")
                                                       : QStringLiteral(":/qt/qml/S90ES/resources/features_en.md"));
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

QString AppSettings::licenseText() const {
    QFile f(QStringLiteral(":/qt/qml/S90ES/resources/LICENSE.md"));
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// Indirizzo per le segnalazioni senza account GitHub: si sceglie al momento del rilascio
// (vuoto: il modulo offre GitHub, Copia e la cartella dei log)
QString AppSettings::reportEmail() const { return QString::fromUtf8(S90ES_REPORT_EMAIL); }

// La licenza si mostra una volta al primo avvio (e di nuovo se cambia)
bool AppSettings::licenseNoticeSeen() const {
    return QSettings().value(QStringLiteral("app/licenseNotice")).toString() == licenseName();
}

void AppSettings::markLicenseNoticeSeen() {
    QSettings().setValue(QStringLiteral("app/licenseNotice"), licenseName());
    emit otherChanged();
}

QString AppSettings::systemReport() const {
    return QStringLiteral("S90ES Architect %1 · Qt %2\n%3 (%4)\n%5: %6 · UI %7×")
        .arg(version(), qtVersion(), QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(),
             tr("Language"), effectiveLanguage(), QString::number(appliedScale(), 'g', 3));
}

QString AppSettings::logTail(int lines) const {
    QFile f(AppLog::currentFile());
    if (!f.open(QIODevice::ReadOnly)) return {};
    const qint64 max = 64 * 1024;
    if (f.size() > max) f.seek(f.size() - max);
    QStringList all = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (all.size() > lines) all = all.mid(all.size() - lines);
    return all.join(QLatin1Char('\n'));
}

QString AppSettings::releaseNotes() const {
    QFile f(QStringLiteral(":/qt/qml/S90ES/resources/release_notes.md"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    QString t = QString::fromUtf8(f.readAll());
    if (t.startsWith(QLatin1String("# "))) t = t.section(QLatin1Char('\n'), 1);
    return t;
}

void AppSettings::copyText(const QString& text) const {
    if (auto* c = QGuiApplication::clipboard()) c->setText(text);
}

QVariant AppSettings::value(const QString& key, const QVariant& fallback) const { return QSettings().value(key, fallback); }
void AppSettings::setValue(const QString& key, const QVariant& v) { QSettings().setValue(key, v); }
