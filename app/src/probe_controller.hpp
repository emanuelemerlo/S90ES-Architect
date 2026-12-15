// Prove con lo strumento dentro l'app (EDC-58, modalità sviluppatore).
//
// Prove automatiche, senza azioni dell'utente sullo strumento, che non scrivono nella memoria:
//   R1 Risposte per modo: in ogni modo (VOICE con una voce, VOICE con un kit, PERFORM, MULTI, MASTER)
//      quali edit buffer rispondono alla Dump Request. Serve all'ordine delle richieste della
//      rilettura (read_current): si può chiedere per primo il tipo atteso?
//   R2 Tempi di risposta: quanto tarda l'intestazione del Bulk (e il Bulk intero) a strumento fermo e
//      subito dopo un cambio di programma. Serve all'attesa delle richieste senza risposta (0,8 s).
// Cambiano solo la selezione (Mode Change, Program Change); all'inizio si legge che cosa è scelto e
// alla fine si rimette, edit buffer compreso (anche con modifiche non memorizzate).
// Durante le prove l'app non fa letture automatiche (MidiController::setProbing). Rapporto in
// markdown nella cartella dei log, eventi «probe.*» nel log del giorno.
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <deque>
#include <functional>
#include <optional>
#include <vector>

#include "s90es/patch.hpp"

class MidiController;

class ProbeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)       // [{code, title, outcome, summary}]
    Q_PROPERTY(QVariantList conclusions READ conclusions NOTIFY changed)  // frasi con quello che ne segue
    Q_PROPERTY(QString reportPath READ reportPath NOTIFY changed)
public:
    explicit ProbeController(MidiController* midi, QObject* parent = nullptr);

    bool running() const { return running_; }
    double progress() const { return total_ ? double(done_) / total_ : 0.0; }
    QString status() const { return status_; }
    QVariantList results() const { return results_; }
    QVariantList conclusions() const { return conclusions_; }
    QString reportPath() const { return reportPath_; }

    Q_INVOKABLE QString start();   // vuoto se partite, altrimenti il motivo
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void openReport() const;
    Q_INVOKABLE bool copyReport() const;

signals:
    void changed();

private:
    using Next = std::function<void()>;
    using Step = std::function<void(Next)>;

    struct Mode {
        QString name;          // VOICE, PERFORM, MULTI/SEQPLAY, MASTER
        QString label;         // per il rapporto
        s90es::PatchKind own;  // il tipo che dovrebbe rispondere
        int bank = -1;         // banco del pannello per VOICE (voce o kit), -1 negli altri modi
    };
    struct Measure {           // una Dump Request
        s90es::PatchKind kind{};
        qint64 sent = 0, header = -1, footer = -1;
        int blocks = 0, bytes = 0;
        bool answered() const { return header >= 0; }
    };
    struct Answer { QString mode, kind; bool answered; qint64 header, total; int bytes; };
    struct Timing { QString mode, when; qint64 header, total; };

    void add(Step s) { steps_.push_back(std::move(s)); }
    void run();
    void finish(bool cancelled, const QString& why = {});
    void select(const Mode& m, int number);
    void request(s90es::PatchKind k, int timeoutMs, std::function<void(const Measure&)> done);
    void onTap(bool out, const std::uint8_t* m, std::size_t n, qint64 t);
    void record(const QString& code, const QString& title, const QString& outcome, const QString& summary);
    void conclude();
    QString writeReport();
    static QString kindName(s90es::PatchKind k);

    MidiController* midi_;
    std::deque<Step> steps_;
    bool running_ = false, cancelled_ = false;
    int total_ = 0, done_ = 0;
    QString status_, reportPath_;
    QVariantList results_, conclusions_;
    std::vector<Mode> modes_;
    std::vector<Answer> answers_;
    std::vector<Timing> timings_;
    std::optional<Measure> pending_;
    std::function<void(const Measure&)> pendingDone_;
    QTimer timeout_;
    // Stato iniziale da rimettere
    std::optional<s90es::Patch> original_;
    QString originalMode_;
    int originalBank_ = -1, originalNumber_ = -1;
    QString started_;
};
