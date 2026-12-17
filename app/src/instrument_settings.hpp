// Impostazioni dello strumento (specifica 12, STR): l'area System della Data List, cioè le
// impostazioni di [UTILITY]. Si leggono con la Dump Request dei blocchi 00 00 00 (System),
// 00 20 00 (Master EQ) e 00 21 00 (Master Effect); ogni modifica è un Parameter Change dell'area
// System, che lo strumento riceve in ogni modo. Le modifiche restano fino allo spegnimento: per
// conservarle, [STORE] in modo UTILITY sullo strumento (manuale dello strumento, da verificare: STR-07).
#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>
#include <QVariantList>

#include <map>
#include <set>
#include <vector>

class MidiController;

class InstrumentSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool reading READ reading NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    Q_PROPERTY(QString undoText READ undoText NOTIFY changed)   // vuoto se non c'è niente da annullare
    Q_PROPERTY(QString redoText READ redoText NOTIFY changed)

public:
    explicit InstrumentSettings(MidiController* midi, QObject* parent = nullptr);

    bool loaded() const { return blocks_.count(0x00) > 0; }
    bool reading() const { return reading_; }
    QString status() const;
    int revision() const { return revision_; }

    // Pagine: [{key, title, rows: [{id, name, value, text, min, max, kind, options, risky, note}]}]
    // kind: "choice" (pochi valori, pulsanti), "list" (tendina), "range" (cursore)
    Q_INVOKABLE QVariantList pages() const;
    // Spiegazione di un'impostazione nella lingua dell'interfaccia ("it", "en"), per il suggerimento
    Q_INVOKABLE QString help(const QString& id, const QString& lang) const;
    Q_INVOKABLE void read();                          // rilegge tutto dallo strumento
    // Vuoto se inviato, altrimenti il motivo. history: "" modifica nuova (va nella pila di annulla),
    // "undo" / "redo" quando la modifica viene da Annulla / Ripeti.
    Q_INVOKABLE QString setValue(const QString& id, int value, const QString& history = {});
    // Annulla e Ripeti: il passo da fare, {id, value, name}; vuoto se non c'è. La finestra lo applica con
    // setValue(id, value, "undo"/"redo"), passando dalla conferma delle scelte delicate come ogni modifica.
    Q_INVOKABLE QVariantMap undoStep() const;
    Q_INVOKABLE QVariantMap redoStep() const;
    QString undoText() const;
    QString redoText() const;
    Q_INVOKABLE QString riskOf(const QString& id) const;        // avviso prima di cambiare, vuoto se nessuno

    // Dati in arrivo dallo strumento (da MidiController::other_sysex)
    void systemBlock(int mid, const QByteArray& data);
    void followChannels();  // canali dell'app da Utility › MIDI
    bool wasOnline_ = false;

signals:
    void changed();

private:
    MidiController* midi_;
    std::map<int, std::vector<unsigned char>> blocks_;  // mid -> dati del blocco
    std::set<int> receivedBlocks_;
    bool reading_ = false;
    QDateTime readAt_;
    QString error_;
    QTimer timeout_;
    int revision_ = 0;
    struct Step { QString id; int before, after; };
    std::vector<Step> undo_, redo_;
    QString nameOf(const QString& id) const;
};
