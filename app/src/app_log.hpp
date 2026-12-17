// Log JSONL applicativo. Payload MIDI e percorsi sono inclusi quando disponibili.
#pragma once

#include "s90es/bytes.hpp"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QString>

namespace AppLog {

enum class Level { Debug, Info, Warning, Error };

struct Trace {
    QString id;
    QElapsedTimer timer;
};

void start(int keepDays, bool midiTraffic, bool verbose = false);
void setKeepDays(int days);          // 0 = non cancellare mai
void setMidiTraffic(bool on);
bool midiTraffic();
void setVerbose(bool on);   // anche i messaggi di debug
bool isVerbose();
int problemCount();          // avvisi ed errori scritti in questa sessione
QString folder();
QString currentFile();

void event(Level level, const QString& category, const QString& name, const QJsonObject& fields = {},
           const QString& traceId = {});
Trace begin(const QString& category, const QString& operation, const QJsonObject& fields = {});
void end(const Trace& trace, const QString& category, const QString& operation, bool success,
         const QString& errorCode = {}, const QJsonObject& fields = {});
void midi(const char* direction, s90es::ByteView m);

}  // namespace AppLog
