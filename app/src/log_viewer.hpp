// Visualizzatore dei log (EDC-59): i file JSONL della cartella dei log, un giorno alla volta, e una
// sezione con avvisi ed errori di tutti i giorni conservati, senza doverli cercare.
#pragma once

#include <QObject>
#include <QStringList>
#include <QVariantList>

class LogViewer : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    // Giorni con un log, dal più recente: "2026-12-11"
    Q_INVOKABLE QStringList days() const;
    // Righe di un giorno: {time, level, category, event, text, line}; dal più recente.
    // level: "" tutte, "warning" avvisi ed errori; midi: anche il traffico MIDI; search: testo da cercare.
    // Al massimo `limit` righe (le più recenti); `truncated` nell'ultimo elemento se ne restano fuori.
    Q_INVOKABLE QVariantList entries(const QString& day, const QString& level, bool midi, const QString& search, int limit = 3000) const;
    // Avvisi ed errori di tutti i giorni, dal più recente, con il giorno: {day, time, level, ...}
    Q_INVOKABLE QVariantList problems(int limit = 1000) const;
    // Quanti avvisi ed errori ci sono oggi (per l'indicatore nel menu)
    Q_INVOKABLE int problemsToday() const;
    // Testo delle righe scelte, una per riga, per gli appunti o una segnalazione
    Q_INVOKABLE void copy(const QVariantList& rows) const;
};
