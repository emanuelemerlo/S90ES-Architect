#include "app_log.hpp"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>

namespace AppLog {
namespace {

std::mutex lock;
QFile file;
QString dir;
std::atomic<bool> traffic{false};
std::atomic<bool> verbose{false};
std::atomic<int> problems{0};
std::atomic<int> keep{14};
QtMessageHandler previous = nullptr;
bool installed = false;

QString levelName(Level level) {
    switch (level) {
        case Level::Debug: return QStringLiteral("debug");
        case Level::Info: return QStringLiteral("info");
        case Level::Warning: return QStringLiteral("warning");
        case Level::Error: return QStringLiteral("error");
    }
    return QStringLiteral("error");
}

// Un file per sessione (17/12/2026): s90es-AAAA-MM-GG_hh-mm-ss.log, dall'ora locale di avvio. Prima
// era uno per giorno, che con il traffico MIDI arrivava a decine di MB e restava aperto finché l'app girava.
void openSession() {
    if (file.isOpen()) return;
    const QString name = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
    file.setFileName(QDir(dir).filePath(QStringLiteral("s90es-%1.log").arg(name)));
    if (!file.open(QIODevice::Append | QIODevice::Text))
        std::fputs("S90ES Architect: cannot open the application log file.\n", stderr);
}

void writeRecord(QJsonObject record) {
    const auto now = QDateTime::currentDateTimeUtc();
    record.insert(QStringLiteral("timestamp"), now.toString(Qt::ISODateWithMs));
    const QByteArray line = QJsonDocument(record).toJson(QJsonDocument::Compact) + '\n';
    std::lock_guard<std::mutex> g(lock);
    if (dir.isEmpty()) return;
    openSession();
    if (file.isOpen() && file.write(line) != line.size())
        std::fputs("S90ES Architect: failed to write an application log record.\n", stderr);
    // Subito su disco: il file della sessione si può copiare o allegare anche con l'app aperta
    file.flush();
}

void cleanup() {
    std::lock_guard<std::mutex> g(lock);
    const int days = keep.load();
    if (days <= 0 || dir.isEmpty()) return;
    const QDate limit = QDateTime::currentDateTimeUtc().date().addDays(-days);
    const auto files = QDir(dir).entryInfoList({QStringLiteral("s90es-*.log")}, QDir::Files);
    for (const QFileInfo& f : files) {
        // s90es-AAAA-MM-GG.log (un tempo) o s90es-AAAA-MM-GG_hh-mm-ss.log: conta il giorno
        const QDate d = QDate::fromString(f.fileName().mid(6, 10), QStringLiteral("yyyy-MM-dd"));
        if (f.absoluteFilePath() == file.fileName()) continue;
        if (d.isValid() && d < limit) QFile::remove(f.absoluteFilePath());
    }
}

void handler(QtMsgType type, const QMessageLogContext& ctx, const QString& msg) {
    Level level = Level::Info;
    switch (type) {
        case QtDebugMsg: level = Level::Debug; break;
        case QtInfoMsg: level = Level::Info; break;
        case QtWarningMsg: level = Level::Warning; break;
        case QtCriticalMsg:
        case QtFatalMsg: level = Level::Error; break;
    }
    QJsonObject fields{{QStringLiteral("qt_category"), ctx.category ? QString::fromUtf8(ctx.category) : QStringLiteral("default")},
                       {QStringLiteral("message"), msg}};
    event(level, QStringLiteral("qt"), QStringLiteral("message"), fields);
    if (previous) previous(type, ctx, msg);
}

}  // namespace

void start(int keepDays, bool midiTraffic, bool verboseLog) {
    verbose = verboseLog;
    {
        std::lock_guard<std::mutex> g(lock);
        dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + QStringLiteral("/logs");
        if (!QDir().mkpath(dir)) {
            dir.clear();
            std::fputs("S90ES Architect: cannot create the application log directory.\n", stderr);
        }
        keep = std::clamp(keepDays, 0, 365);
        traffic = midiTraffic;
        if (!installed) {
            previous = qInstallMessageHandler(handler);
            installed = true;
        }
    }
    cleanup();
    event(Level::Info, QStringLiteral("app"), QStringLiteral("started"),
          {{QStringLiteral("version"), QCoreApplication::applicationVersion()},
            {QStringLiteral("log_retention_days"), keep.load()},
            {QStringLiteral("midi_payload_logging"), midiTraffic}});
}

void setKeepDays(int days) {
    keep = std::clamp(days, 0, 365);
    cleanup();
}

void setMidiTraffic(bool on) { traffic = on; }
void setVerbose(bool on) { verbose = on; }
bool isVerbose() { return verbose; }
int problemCount() { return problems; }
bool midiTraffic() { return traffic; }

QString folder() {
    std::lock_guard<std::mutex> g(lock);
    return dir;
}

QString currentFile() {
    std::lock_guard<std::mutex> g(lock);
    return file.fileName();
}

void event(Level level, const QString& category, const QString& name, const QJsonObject& fields,
           const QString& traceId) {
    // Messaggi di debug solo con il log dettagliato (il traffico MIDI ha la sua opzione, vedi midi())
    if (level == Level::Debug && !verbose) return;
    if (level == Level::Warning || level == Level::Error) ++problems;
    QJsonObject record = fields;
    record.insert(QStringLiteral("level"), levelName(level));
    record.insert(QStringLiteral("category"), category);
    record.insert(QStringLiteral("event"), name);
    if (!traceId.isEmpty()) record.insert(QStringLiteral("trace_id"), traceId);
    writeRecord(std::move(record));
}

Trace begin(const QString& category, const QString& operation, const QJsonObject& fields) {
    Trace trace;
    trace.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    trace.timer.start();
    QJsonObject data = fields;
    data.insert(QStringLiteral("operation"), operation);
    event(Level::Info, category, QStringLiteral("operation.started"), data, trace.id);
    return trace;
}

void end(const Trace& trace, const QString& category, const QString& operation, bool success,
         const QString& errorCode, const QJsonObject& fields) {
    QJsonObject data = fields;
    data.insert(QStringLiteral("operation"), operation);
    data.insert(QStringLiteral("result"), success ? QStringLiteral("success") : QStringLiteral("failure"));
    data.insert(QStringLiteral("duration_ms"), trace.timer.isValid() ? trace.timer.elapsed() : 0);
    if (!errorCode.isEmpty()) data.insert(QStringLiteral("error_code"), errorCode);
    event(success ? Level::Info : Level::Error, category,
          success ? QStringLiteral("operation.completed") : QStringLiteral("operation.failed"), data, trace.id);
}

void midi(const char* direction, s90es::ByteView m) {
    if (!traffic || m.empty()) return;
    QString hex;
    hex.reserve(int(m.size()) * 3);
    for (std::size_t i = 0; i < m.size(); ++i) {
        if (i) hex += QLatin1Char(' ');
        hex += QStringLiteral("%1").arg(m[i], 2, 16, QLatin1Char('0')).toUpper();
    }
    QJsonObject record{{QStringLiteral("direction"), QString::fromLatin1(direction)},
                       {QStringLiteral("byte_count"), qint64(m.size())},
                       {QStringLiteral("payload_preview"), hex},
                       {QStringLiteral("level"), QStringLiteral("debug")},
                       {QStringLiteral("category"), QStringLiteral("midi")},
                       {QStringLiteral("event"), QStringLiteral("message")}};
    writeRecord(std::move(record));
}

}  // namespace AppLog
