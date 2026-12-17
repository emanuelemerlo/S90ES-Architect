#include "log_viewer.hpp"

#include "app_log.hpp"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace {

QString fileOf(const QString& day) { return QDir(AppLog::folder()).filePath(QStringLiteral("s90es-%1.log").arg(day)); }

// Una riga del file in una voce leggibile: ora locale, livello, categoria, evento e gli altri campi
QVariantMap entryOf(const QJsonObject& o, const QString& line) {
    const QDateTime ts = QDateTime::fromString(o.value(QStringLiteral("timestamp")).toString(), Qt::ISODateWithMs);
    QStringList rest;
    const QString msg = o.value(QStringLiteral("message")).toString();
    if (!msg.isEmpty()) rest << msg;
    for (auto it = o.begin(); it != o.end(); ++it) {
        const QString k = it.key();
        if (k == QLatin1String("timestamp") || k == QLatin1String("level") || k == QLatin1String("category") ||
            k == QLatin1String("event") || k == QLatin1String("message") || k == QLatin1String("trace_id") || k == QLatin1String("qt_category"))
            continue;
        const QJsonValue v = it.value();
        QString t = v.isString() ? v.toString() : v.isBool() ? (v.toBool() ? QStringLiteral("true") : QStringLiteral("false"))
                  : v.isDouble() ? QString::number(v.toDouble()) : QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
        if (t.isEmpty()) continue;
        rest << k + QLatin1Char('=') + t;
    }
    return {{QStringLiteral("time"), ts.isValid() ? ts.toLocalTime().toString(QStringLiteral("HH:mm:ss.zzz")) : QString()},
            {QStringLiteral("level"), o.value(QStringLiteral("level")).toString()},
            {QStringLiteral("category"), o.value(QStringLiteral("category")).toString()},
            {QStringLiteral("event"), o.value(QStringLiteral("event")).toString()},
            {QStringLiteral("text"), rest.join(QStringLiteral("  "))},
            {QStringLiteral("line"), line}};
}

bool isProblem(const QString& level) { return level == QLatin1String("warning") || level == QLatin1String("error"); }

}  // namespace

QStringList LogViewer::days() const {
    QStringList out;
    const auto files = QDir(AppLog::folder()).entryList({QStringLiteral("s90es-*.log")}, QDir::Files, QDir::Name | QDir::Reversed);
    // Sessioni (s90es-AAAA-MM-GG_hh-mm-ss.log) e giorni dei file di prima (s90es-AAAA-MM-GG.log)
    static const QRegularExpression re(QStringLiteral("^s90es-(\\d{4}-\\d{2}-\\d{2}(?:_\\d{2}-\\d{2}-\\d{2})?)\\.log$"));
    for (const auto& f : files)
        if (const auto m = re.match(f); m.hasMatch()) out << m.captured(1);
    return out;
}

QVariantList LogViewer::entries(const QString& day, const QString& level, bool midi, const QString& search, int limit) const {
    QFile f(fileOf(day));
    if (!f.open(QIODevice::ReadOnly)) return {};
    QVariantList all;
    while (!f.atEnd()) {
        const QByteArray raw = f.readLine().trimmed();
        if (raw.isEmpty()) continue;
        // Prima del JSON, sul testo: le righe da saltare sono la gran parte (traffico MIDI, avvisi soli)
        if (!midi && raw.contains("\"event\":\"message\"") && raw.contains("\"category\":\"midi\"")) continue;
        if (level == QLatin1String("warning") && !raw.contains("\"level\":\"warning\"") && !raw.contains("\"level\":\"error\"")) continue;
        const QJsonObject o = QJsonDocument::fromJson(raw).object();
        if (o.isEmpty()) continue;
        const QString lv = o.value(QStringLiteral("level")).toString();
        if (level == QLatin1String("warning") && !isProblem(lv)) continue;
        // Il traffico MIDI (una riga per messaggio) si mostra solo se chiesto
        if (!midi && o.value(QStringLiteral("category")).toString() == QLatin1String("midi") &&
            o.value(QStringLiteral("event")).toString() == QLatin1String("message"))
            continue;
        const QString line = QString::fromUtf8(raw);
        if (!search.isEmpty() && !line.contains(search, Qt::CaseInsensitive)) continue;
        all << entryOf(o, line);
    }
    QVariantList out;
    for (qsizetype i = all.size() - 1; i >= 0 && out.size() < limit; --i) out << all[i];
    if (all.size() > limit) {
        auto last = out.last().toMap();
        last[QStringLiteral("truncated")] = int(all.size() - limit);
        out.last() = last;
    }
    return out;
}

QVariantList LogViewer::problems(int limit) const {
    QVariantList out;
    for (const auto& d : days()) {
        for (const auto& e : entries(d, QStringLiteral("warning"), false, {}, limit)) {
            auto m = e.toMap();
            m[QStringLiteral("day")] = d;
            out << m;
            if (out.size() >= limit) return out;
        }
    }
    return out;
}

// Avvisi ed errori di questa sessione: un contatore, senza rileggere il file. Prima si rileggeva ogni
// minuto tutto il log del giorno, e con decine di MB l'app restava ferma fino a 30 s (log del 17/12/2026).
int LogViewer::problemsToday() const { return AppLog::problemCount(); }

void LogViewer::copy(const QVariantList& rows) const {
    QStringList lines;
    for (const auto& r : rows) lines << r.toMap().value(QStringLiteral("line")).toString();
    if (auto* c = QGuiApplication::clipboard()) c->setText(lines.join(QLatin1Char('\n')));
}
