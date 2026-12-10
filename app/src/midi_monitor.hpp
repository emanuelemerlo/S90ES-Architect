// Monitor MIDI (specifica 01, MIDI-09): gli ultimi messaggi inviati e ricevuti, con filtro per
// direzione e tipo, pausa, copia ed esportazione. I messaggi arrivano dal trasporto e si mostrano
// a gruppi ogni 100 ms, così un flusso fitto (note, controller) non rallenta l'interfaccia.
#pragma once

#include "s90es/bytes.hpp"

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QTimer>
#include <QUrl>
#include <deque>
#include <vector>

class MidiMonitor : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY changed)
    Q_PROPERTY(bool showIn READ showIn WRITE setShowIn NOTIFY changed)
    Q_PROPERTY(bool showOut READ showOut WRITE setShowOut NOTIFY changed)
    Q_PROPERTY(bool showAux READ showAux WRITE setShowAux NOTIFY changed)
    Q_PROPERTY(bool showSysex READ showSysex WRITE setShowSysex NOTIFY changed)
    Q_PROPERTY(bool showChannel READ showChannel WRITE setShowChannel NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)

public:
    enum Roles { TimeRole = Qt::UserRole + 1, DirRole, KindRole, TextRole, HexRole };
    // dir: "out", "in", "aux-in", "aux-out"
    struct Entry {
        qint64 ms;
        QString dir, kind, text, hex;
    };

    explicit MidiMonitor(QObject* parent = nullptr);

    int rowCount(const QModelIndex& = {}) const override { return int(shown_.size()); }
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void add(const QString& dir, s90es::ByteView m);
    static QString describe(s90es::ByteView m, QString* kind = nullptr);

    bool paused() const { return paused_; }
    void setPaused(bool p);
    bool showIn() const { return in_; }
    void setShowIn(bool v) { in_ = v; refilter(); }
    bool showOut() const { return out_; }
    void setShowOut(bool v) { out_ = v; refilter(); }
    bool showAux() const { return aux_; }
    void setShowAux(bool v) { aux_ = v; refilter(); }
    bool showSysex() const { return sysex_; }
    void setShowSysex(bool v) { sysex_ = v; refilter(); }
    bool showChannel() const { return channel_; }
    void setShowChannel(bool v) { channel_ = v; refilter(); }
    int total() const { return int(all_.size()); }

    Q_INVOKABLE void clear();
    Q_INVOKABLE QString textOf(const QVariantList& rows) const;  // righe scelte, per gli appunti
    Q_INVOKABLE void copy(const QVariantList& rows) const;
    Q_INVOKABLE bool save(const QUrl& file) const;               // tutto ciò che è mostrato, in testo

signals:
    void changed();

private:
    bool visible(const Entry& e) const;
    void flush();
    void refilter();
    QString line(const Entry& e) const;

    static constexpr std::size_t kMax = 5000;
    std::deque<Entry> all_;
    std::vector<Entry> pending_;
    std::vector<const Entry*> shown_;
    QTimer timer_;
    QElapsedTimer clock_;
    bool paused_ = false, in_ = true, out_ = true, aux_ = true, sysex_ = true, channel_ = true;
};
