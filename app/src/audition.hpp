// Ascolto di prova dal Librarian: dopo aver messo il suono nell'edit buffer, l'app suona una breve
// frase adatta alla categoria (una melodia di pubblico dominio per pianoforte e organo, accordi
// arpeggiati per la chitarra, accordi lunghi per archi e pad, un giro di basso, un ritmo per i drum kit).
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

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

signals:
    void playingChanged();

private:
    struct Event { int at; int note; int velocity; };  // velocity 0 = Note Off
    void step();
    MidiController* midi_;
    QTimer timer_;
    QElapsedTimer clock_;
    std::vector<Event> events_;
    std::size_t next_ = 0;
    std::set<int> held_;
};
