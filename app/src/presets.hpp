// Banchi e nomi dei programmi preset dell'S90 ES (dati già distribuiti con ES Tools).
#pragma once

#include <QHash>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>

class Presets : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList banks READ banks CONSTANT)
    // Cambia quando arrivano i nomi veri delle posizioni USER (dallo strumento): i QML che
    // mostrano i nomi lo leggono per aggiornarsi
    Q_PROPERTY(int revision READ revision NOTIFY namesChanged)
public:
    explicit Presets(QObject* parent = nullptr);
    QStringList banks() const;
    Q_INVOKABLE QString name(int bank, int number) const;
    Q_INVOKABLE int size(int bank) const;
    Q_INVOKABLE int msb(int bank) const;
    Q_INVOKABLE int lsb(int bank) const;
    Q_INVOKABLE bool isDrum(int bank) const;
    // Banco dai valori di Bank Select, -1 se sconosciuto.
    Q_INVOKABLE int bankFor(int msb, int lsb) const;
    // Nome reale di una posizione (USER1/2, DR USER), letto dallo strumento
    void setName(int bank, int number, const QString& name);
    int revision() const { return revision_; }

signals:
    void namesChanged();

private:
    struct Bank {
        QString name;
        int msb = 0, lsb = 0, size = 0;
        bool drum = false;
        QStringList programs;
    };
    QList<Bank> banks_;
    QHash<QPair<int, int>, QString> names_;  // (banco, numero) -> nome ricevuto
    int revision_ = 0;
};
