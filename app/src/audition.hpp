// Ascolto di prova dal Librarian: dopo aver messo il suono nell'edit buffer, l'app suona una breve
// frase adatta alla categoria (una melodia di pubblico dominio per pianoforte e organo, accordi
// arpeggiati per la chitarra, accordi lunghi per archi e pad, un giro di basso, un ritmo per i drum kit).
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include <map>
#include <set>
#include <vector>

class MidiController;

class Audition : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
public:
    struct Note { int at; int note; int length; int velocity; };
    explicit Audition(MidiController* midi, QObject* parent = nullptr);

    bool playing() const { return timer_.isActive(); }
    // category: sigla della categoria della voce ("Ap", "St"...), "Dr" per i drum kit, "perf" per
    // performance, multi e master, vuota se non si sa
    void play(const QString& category);
    Q_INVOKABLE void stop();
    static std::vector<Note> phrase(const QString& category);
    // Anteprima scelta dall'utente nel catalogo (18/12/2026): "slow" scala lenta, "fast" scala veloce,
    // "chords" giro di accordi; altro = la frase della categoria.
    // I drum kit suonano sempre il ritmo; i bassi scendono di due ottave.
    static std::vector<Note> preview(const QString& style, const QString& category);
    // arpTempo > 0: la patch ha l'arpeggio acceso a quel tempo, si suona arpPhrase
    void play(const QString& category, const QString& style, int arpTempo = 0);
    // Con l'arpeggio acceso (20/12/2026): accordi tenuti una battuta ciascuno al tempo dell'arpeggiatore e
    // cambiati sul battere, legati, così l'arpeggio non riparte e resta a tempo. Basso e drum kit: una nota.
    static std::vector<Note> arpPhrase(int tempo, const QString& category);

signals:
    void playingChanged();

private:
    struct Event { int at; int note; int velocity; };  // velocity 0 = Note Off
    void step();
    void start(const std::vector<Note>& notes);
    MidiController* midi_;
    QTimer timer_;
    QElapsedTimer clock_;
    std::vector<Event> events_;
    std::size_t next_ = 0;
    std::map<int, int> held_;  // nota -> Note On ancora da spegnere
};
