// Spiegazioni delle voci delle liste dell'editor (forme dell'LFO, filtri, microtuning, arpeggi, wave,
// effetti, uscite, valori ritmici…): testo breve, disegno e nome esteso delle categorie.
// Dati in resources/option_help.json (italiano e inglese), arp_types.json (dalla Data List) e
// effect_names.json; alcune spiegazioni si ricavano dal nome della voce (arpeggi, wave, valori ritmici).
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QVariantMap>

class AppSettings;

class OptionHelp : public QObject {
    Q_OBJECT
public:
    explicit OptionHelp(AppSettings* settings, QObject* parent = nullptr);

    // Chiave della tabella o del parametro con spiegazioni, "" se non ce ne sono
    Q_INVOKABLE QString key(const QString& table, const QString& param) const;
    // Frase introduttiva della lista
    Q_INVOKABLE QString intro(const QString& key) const;
    // Voce: {text, sub, icon, uncertain}; vuota se non c'è niente da dire
    Q_INVOKABLE QVariantMap item(const QString& key, const QString& label) const;
    // Categoria (sigla dei chip): {name, text}
    Q_INVOKABLE QVariantMap group(const QString& key, const QString& code) const;
    // Gruppo di una voce senza categorie nel nome (filtri): sigla del gruppo, "" se nessuno
    Q_INVOKABLE QString itemGroup(const QString& key, const QString& label) const;
    Q_INVOKABLE QStringList groupOrder(const QString& key) const;
    // Nome comprensibile di un parametro, per id: {text, refs}; text vuoto se non c'è.
    // Nel testo %1, %2… sono i valori dei parametri in refs (li mette la pagina)
    Q_INVOKABLE QVariantMap label(const QString& id) const;

private:
    QString lang() const;
    QString tr2(const QJsonObject& o, const char* it = "it", const char* en = "en") const;
    QVariantMap arpeggio(const QString& name) const;
    QVariantMap wave(const QString& name) const;
    QVariantMap noteValue(const QString& label) const;
    QVariantMap output(const QString& label) const;
    QVariantMap effect(const QString& key, const QString& label) const;

    AppSettings* settings_;
    QJsonObject data_, arps_, fxNames_;
};
