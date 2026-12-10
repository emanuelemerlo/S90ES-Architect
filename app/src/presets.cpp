#include "presets.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

Presets::Presets(QObject* parent) : QObject(parent) {
    QFile f(QStringLiteral(":/qt/qml/S90ES/resources/s90es_presets.json"));
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    for (const auto& v : doc.object().value(QStringLiteral("banks")).toArray()) {
        const auto o = v.toObject();
        Bank b;
        b.name = o.value(QStringLiteral("name")).toString();
        b.msb = o.value(QStringLiteral("msb")).toInt();
        b.lsb = o.value(QStringLiteral("lsb")).toInt();
        b.drum = o.value(QStringLiteral("drum")).toBool();
        for (const auto& p : o.value(QStringLiteral("programs")).toArray()) b.programs << p.toString();
        b.size = b.programs.isEmpty() ? o.value(QStringLiteral("size")).toInt(128) : int(b.programs.size());
        banks_ << b;
    }
}

QStringList Presets::banks() const {
    QStringList l;
    for (const auto& b : banks_) l << b.name;
    return l;
}

QString Presets::name(int bank, int number) const {
    if (bank < 0 || bank >= banks_.size()) return {};
    const auto& b = banks_[bank];
    if (auto it = names_.find({bank, number}); it != names_.end()) return it.value();
    if (number >= 0 && number < b.programs.size()) return b.programs[number];
    return QStringLiteral("%1 %2").arg(b.name).arg(number + 1, 3, 10, QLatin1Char('0'));
}

int Presets::size(int bank) const { return bank >= 0 && bank < banks_.size() ? banks_[bank].size : 0; }
int Presets::msb(int bank) const { return bank >= 0 && bank < banks_.size() ? banks_[bank].msb : 0; }
int Presets::lsb(int bank) const { return bank >= 0 && bank < banks_.size() ? banks_[bank].lsb : 0; }
bool Presets::isDrum(int bank) const { return bank >= 0 && bank < banks_.size() && banks_[bank].drum; }

int Presets::bankFor(int msb, int lsb) const {
    for (int i = 0; i < banks_.size(); ++i)
        if (banks_[i].msb == msb && banks_[i].lsb == lsb) return i;
    return -1;
}

void Presets::setName(int bank, int number, const QString& name) {
    if (bank < 0 || bank >= banks_.size() || number < 0 || number >= banks_[bank].size) return;
    const QString n = name.trimmed();
    auto& cur = names_[{bank, number}];
    if (cur == n) return;
    cur = n;
    ++revision_;
    emit namesChanged();
}
