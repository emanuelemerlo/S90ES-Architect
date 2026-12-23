// Prove con lo strumento dentro l'app (EDC-58, modalità sviluppatore).
//
// La sessione completa che faceva il programma s90es-probe (docs/Test/01_Verifiche_con_lo_strumento.md),
// dentro l'app e il più possibile automatica, più le prove di non regressione dell'app e di prestazioni:
//   A Collegamento        preparazione, porte, identità e tempi, Device Number
//   B Lettura             edit buffer, Model ID 7F 00, una posizione per banco, copia di sicurezza, ARPEGGIO
//   C Voce corrente       l'edit buffer (e l'app) seguono la scelta sullo strumento, Program Change nei modi
//   D Dati di fabbrica    intervalli del catalogo, AEG Sustain Time
//   E Pannello            che cosa trasmette lo strumento, Bulk Dump avviato dallo strumento
//   F Scritture           Parameter Change, Invia, Store su una posizione di prova, sempre con ripristino
//   H Impostazioni        area System (UTILITY): lettura, una modifica con ripristino
//   N Non regressione     l'app si allinea dopo le scelte (pannello, editor, modi) con una sola lettura
//   P Prestazioni         risposte per modo, tempi di risposta, velocità di lettura e reattività
//   G Applicazione        prove da fare nell'app, con l'esito registrato
// Le prove guidate chiedono un'azione sullo strumento o nell'app (prompt nella finestra). Le scritture
// si fanno solo se consentite all'avvio, e ognuna chiede conferma. All'inizio si legge che cosa è scelto
// e alla fine lo si rimette, edit buffer compreso.
//
// Risultati in <cartella dei log>/tests-<data>-<ora>/ e nello zip accanto:
//   report.md (tutto, prova per prova), summary.md, results.json, traffic.log (ogni byte con il tempo),
//   data/*.syx (i dati letti), log_app/ (log dell'app degli ultimi 3 giorni). Ogni esito va anche nel
//   log del giorno (eventi «probe.*»).
#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "s90es/bytes.hpp"
#include "s90es/patch.hpp"

class MidiController;
class PatchEditorController;
class LibrarianController;

class ProbeController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)          // prova in corso
    Q_PROPERTY(QVariantList plan READ plan CONSTANT)                 // [{phase, name, tests: [{id, title, why, minutes, writes, guided}]}]
    Q_PROPERTY(QVariantList results READ results NOTIFY changed)     // [{id, title, outcome, summary}]
    Q_PROPERTY(QVariantList conclusions READ conclusions NOTIFY changed)
    Q_PROPERTY(QVariantMap prompt READ prompt NOTIFY promptChanged)   // {kind: ask|listen, text, choices, input, placeholder, heard, compact}
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    Q_PROPERTY(QString zipPath READ zipPath NOTIFY changed)
public:
    ProbeController(MidiController* midi, QObject* parent = nullptr);
    void setEditors(PatchEditorController* voice, LibrarianController* lib) { voice_ = voice; lib_ = lib; }

    bool running() const { return running_; }
    double progress() const { return total_ ? double(done_) / total_ : 0.0; }
    QString status() const { return status_; }
    QString current() const { return current_; }
    QVariantList plan() const;
    QVariantList results() const { return results_; }
    QVariantList conclusions() const { return conclusions_; }
    QVariantMap prompt() const { return prompt_; }
    QString folder() const { return folder_; }
    QString zipPath() const { return zip_; }

    // ids: le prove scelte (vuoto: tutte quelle senza scritture); writes: scritture consentite
    Q_INVOKABLE QString start(const QStringList& ids, bool writes);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void answer(int choice, const QString& text = {});   // risposta al prompt «ask»
    Q_INVOKABLE void listenDone();
    Q_INVOKABLE void listenRestart();
    Q_INVOKABLE void openFolder() const;
    Q_INVOKABLE bool copyReport() const;

signals:
    void changed();
    void promptChanged();

private:
    using Next = std::function<void()>;
    using Step = std::function<void(Next)>;
    struct Test {
        QString id;
        QChar phase;
        QString title, why;
        int minutes = 1;
        bool writes = false, guided = false;
        std::function<void(Next)> run;
    };
    struct Dump {                       // una Dump Request e il Bulk che arriva
        std::optional<s90es::Patch> patch;
        qint64 header = -1, total = -1;  // ms dalla richiesta
        int bytes = 0;
        QString error;
        bool answered() const { return header >= 0; }
    };
    struct Heard { qint64 t; s90es::Bytes m; };

    void buildPlan();
    void runNext();
    void finish(bool cancelled, const QString& why = {});
    void seq(std::vector<Step> steps, Next done);

    // Primitive asincrone
    void dump(s90es::PatchKind k, std::uint8_t bank, std::uint8_t number, int timeoutMs, std::function<void(const Dump&)> done);
    void exchange(const s90es::Bytes& req, std::function<bool(s90es::ByteView)> match, int timeoutMs,
                  std::function<void(std::optional<s90es::Bytes>, qint64)> done);
    void ask(const QString& text, const QStringList& choices, std::function<void(int, QString)> done,
             const QString& placeholder = {}, bool input = false);
    void listen(const QString& text, std::function<void(std::vector<Heard>)> done);
    void wait(int ms, Next next);
    void send(const s90es::Bytes& m);
    void modeChange(int code);
    void programChange(int msb, int lsb, int n);
    void onTap(bool out, s90es::ByteView m, qint64 t);
    std::uint8_t device() const;

    // Registro
    void out(const QString& line);
    void mark(const QString& what);
    void record(const QString& id, const QString& title, const QString& outcome, const QString& summary);
    void saveSyx(const QString& name, const s90es::Bytes& data);
    void writeResults();
    QString describe(s90es::ByteView m) const;
    static QString hex(s90es::ByteView b, std::size_t max = 48);

    // Prove
    void a1(Next); void a2(Next); void a3(Next); void a4(Next);
    void b1(Next); void b2(Next); void b3(Next); void b4(Next); void b5(Next);
    void cFollow(const QString& id, const QString& title, s90es::PatchKind k, const QString& where, Next);
    void c3(Next); void c4(Next); void c5(Next);
    void d1(Next);
    void e1(Next); void e2(Next);
    void f1(Next); void f2(Next); void f3(Next); void f4(Next); void f5(Next);
    void h1(Next); void h2(Next);
    void n1(Next); void n2(Next); void n3(Next); void n4(Next); void n5(Next);
    void p1(Next); void p2(Next); void p3(Next);
    void g(const QString& id, const QString& title, const QString& todo, Next);
    void appSelection(const QString& id, std::function<void()> act, std::function<void(Next, const QString&, int)> check, Next done);

    MidiController* midi_;
    PatchEditorController* voice_ = nullptr;
    LibrarianController* lib_ = nullptr;
    std::vector<Test> all_;
    std::deque<const Test*> queue_;
    bool running_ = false, cancelled_ = false, writes_ = false;
    bool powerOff_ = false;   // F5: spegnimento chiesto, la disconnessione è attesa
    int total_ = 0, done_ = 0;
    QString status_, current_, folder_, zip_;
    QVariantList results_, conclusions_;
    QVariantMap prompt_;
    std::function<void(int, QString)> askDone_;
    std::function<void(std::vector<Heard>)> listenDone_;
    std::vector<Heard> heard_;
    bool listening_ = false;
    // Richiesta in corso
    struct Pending {
        std::function<bool(s90es::ByteView)> match;    // exchange
        std::function<void(std::optional<s90es::Bytes>, qint64)> exDone;
        std::optional<s90es::PatchKind> kind;           // dump
        Dump d;
        s90es::Bytes blocks;
        qint64 sent = 0;
        std::function<void(const Dump&)> dumpDone;
    };
    std::optional<Pending> pending_;
    QTimer timeout_;
    QElapsedTimer clock_;
    std::unique_ptr<QFile> traffic_, report_;
    // Stato iniziale da rimettere
    std::optional<s90es::Patch> original_;
    QString originalMode_;
    int originalBank_ = -1, originalNumber_ = -1;
    // Misure per le conclusioni
    struct Answer { QString mode, kind; bool answered; qint64 header, total; int bytes; };
    struct Timing { QString mode, when; qint64 header, total; };
    std::vector<Answer> answers_;
    std::vector<Timing> timings_;
    std::optional<s90es::Patch> voiceEdit_;   // B1, per C3
    QString started_;
};
