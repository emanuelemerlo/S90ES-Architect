#include "midi_monitor.hpp"

#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QTextStream>

namespace {
QString hexOf(s90es::ByteView m, std::size_t max = 400) {
    QString s = QString::fromLatin1(QByteArray(reinterpret_cast<const char*>(m.data()), qsizetype(std::min(m.size(), max))).toHex(' ').toUpper());
    if (m.size() > max) s += QStringLiteral(" … (%1 byte)").arg(m.size());
    return s;
}
QString addr(s90es::ByteView m, std::size_t at) {
    return hexOf(s90es::ByteView(m.data() + at, std::min<std::size_t>(3, m.size() - at)));
}
}  // namespace

MidiMonitor::MidiMonitor(QObject* parent) : QAbstractListModel(parent) {
    clock_.start();
    timer_.setInterval(100);
    connect(&timer_, &QTimer::timeout, this, &MidiMonitor::flush);
    timer_.start();
}

QHash<int, QByteArray> MidiMonitor::roleNames() const {
    return {{TimeRole, "time"}, {DirRole, "dir"}, {KindRole, "kind"}, {TextRole, "text"}, {HexRole, "hex"}};
}

QVariant MidiMonitor::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= int(shown_.size())) return {};
    const Entry& e = *shown_[std::size_t(index.row())];
    switch (role) {
        case TimeRole: return QStringLiteral("%1.%2").arg(e.ms / 1000).arg(e.ms % 1000, 3, 10, QLatin1Char('0'));
        case DirRole: return e.dir;
        case KindRole: return e.kind;
        case TextRole: return e.text;
        case HexRole: return e.hex;
        default: return {};
    }
}

QString MidiMonitor::describe(s90es::ByteView m, QString* kind) {
    auto k = [&](const char* s) { if (kind) *kind = QString::fromLatin1(s); };
    if (m.empty()) { k("other"); return {}; }
    const int st = m[0] & 0xF0, ch = (m[0] & 0x0F) + 1;
    if (st == 0x90 && m.size() >= 3) {  // Note On con velocity 0 = Note Off
        k("note");
        const QString n = m[2] ? QStringLiteral("Note On %1 vel %2").arg(m[1]).arg(m[2]) : QStringLiteral("Note Off %1").arg(m[1]);
        return n + QStringLiteral(" · ch %1").arg(ch);
    }
    if (st == 0x80 && m.size() >= 3) { k("note"); return QStringLiteral("Note Off %1 · ch %2").arg(m[1]).arg(ch); }
    if (st == 0xB0 && m.size() >= 3) {
        k("cc");
        const char* names[] = {"Bank Select MSB", "Modulation", "Breath", "", "Foot", "Portamento Time", "Data Entry", "Volume", "", "", "Pan", "Expression"};
        QString n = m[1] < 12 && names[m[1]][0] ? QString::fromLatin1(names[m[1]]) : m[1] == 32 ? QStringLiteral("Bank Select LSB") : m[1] == 64 ? QStringLiteral("Sustain") : m[1] == 123 ? QStringLiteral("All Notes Off") : QString();
        return QStringLiteral("Control Change %1%2 = %3 · ch %4").arg(m[1]).arg(n.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(n)).arg(m[2]).arg(ch);
    }
    if (st == 0xC0 && m.size() >= 2) { k("pc"); return QStringLiteral("Program Change %1 · ch %2").arg(m[1] + 1).arg(ch); }
    if (st == 0xE0 && m.size() >= 3) { k("bend"); return QStringLiteral("Pitch Bend %1 · ch %2").arg(((m[2] << 7) | m[1]) - 8192).arg(ch); }
    if (st == 0xD0 && m.size() >= 2) { k("at"); return QStringLiteral("Aftertouch %1 · ch %2").arg(m[1]).arg(ch); }
    if (st == 0xA0 && m.size() >= 3) { k("at"); return QStringLiteral("Poly Aftertouch %1 = %2 · ch %3").arg(m[1]).arg(m[2]).arg(ch); }
    if (m[0] == 0xF0) {
        if (m.size() >= 6 && m[1] == 0x7E && m[3] == 0x06 && m[4] == 0x01) { k("sysex"); return QStringLiteral("Identity Request"); }
        if (m.size() >= 6 && m[1] == 0x7E && m[3] == 0x06 && m[4] == 0x02) { k("sysex"); return QStringLiteral("Identity Reply"); }
        if (m.size() >= 9 && m[1] == 0x43) {
            const int type = m[2] & 0xF0;
            if (type == 0x10 && m.size() > 9) {
                k("sysex");
                if (m[5] == 0x0A && m[6] == 0x00 && m[7] == 0x01) {
                    const int v = m[8];
                    return QStringLiteral("Mode Change → %1").arg(v == 0 ? QStringLiteral("VOICE") : v == 1 ? QStringLiteral("PERFORM") : v == 3 ? QStringLiteral("MULTI") : v == 4 ? QStringLiteral("MASTER") : QString::number(v));
                }
                return QStringLiteral("Parameter Change %1 = %2").arg(addr(m, 5), hexOf(s90es::ByteView(m.data() + 8, m.size() - 9)));
            }
            if (type == 0x20 && m.size() >= 9) { k("sysex"); return QStringLiteral("Dump Request %1").arg(addr(m, 5)); }
            if (type == 0x30 && m.size() >= 9) { k("sysex"); return QStringLiteral("Parameter Request %1").arg(addr(m, 5)); }
            if (type == 0x00 && m.size() > 9) {
                k("sysex");
                if (m[7] == 0x0E) return QStringLiteral("Bulk Header · banco %1 n. %2").arg(m[8], 2, 16, QLatin1Char('0')).arg(m[9]);
                if (m[7] == 0x0F) return QStringLiteral("Bulk Footer · banco %1 n. %2").arg(m[8], 2, 16, QLatin1Char('0')).arg(m[9]);
                return QStringLiteral("Bulk Dump %1 · %2 byte").arg(addr(m, 7)).arg(m.size());
            }
        }
        k("sysex");
        return QStringLiteral("SysEx %1 byte").arg(m.size());
    }
    k("other");
    return QStringLiteral("Messaggio di sistema");
}

void MidiMonitor::add(const QString& dir, s90es::ByteView m) {
    if (m.empty() || m[0] == 0xFE || m[0] == 0xF8) return;  // Active Sensing e Clock: troppi e non utili qui
    Entry e;
    e.ms = clock_.elapsed();
    e.dir = dir;
    e.text = describe(m, &e.kind);
    e.hex = hexOf(m);
    pending_.push_back(std::move(e));
    if (pending_.size() > kMax) pending_.erase(pending_.begin(), pending_.begin() + std::ptrdiff_t(pending_.size() - kMax));
}

bool MidiMonitor::visible(const Entry& e) const {
    if (e.dir == QLatin1String("in") && !in_) return false;
    if (e.dir == QLatin1String("out") && !out_) return false;
    if (e.dir.startsWith(QLatin1String("aux")) && !aux_) return false;
    if (e.kind == QLatin1String("sysex") && !sysex_) return false;
    if (e.kind != QLatin1String("sysex") && !channel_) return false;
    return true;
}

void MidiMonitor::flush() {
    if (paused_ || pending_.empty()) return;
    const std::size_t added = pending_.size();
    for (auto& e : pending_) all_.push_back(std::move(e));
    pending_.clear();
    if (all_.size() > kMax) {  // oltre il massimo si tolgono le più vecchie e si rifà la vista
        while (all_.size() > kMax) all_.pop_front();
        refilter();
        return;
    }
    std::vector<const Entry*> add;
    for (std::size_t i = all_.size() - added; i < all_.size(); ++i)
        if (visible(all_[i])) add.push_back(&all_[i]);
    if (!add.empty()) {
        beginInsertRows({}, int(shown_.size()), int(shown_.size() + add.size()) - 1);
        shown_.insert(shown_.end(), add.begin(), add.end());
        endInsertRows();
    }
    emit changed();
}

void MidiMonitor::refilter() {
    beginResetModel();
    shown_.clear();
    for (const auto& e : all_)
        if (visible(e)) shown_.push_back(&e);
    endResetModel();
    emit changed();
}

void MidiMonitor::setPaused(bool p) {
    if (p == paused_) return;
    paused_ = p;
    emit changed();
    if (!p) flush();
}

void MidiMonitor::clear() {
    beginResetModel();
    all_.clear();
    pending_.clear();
    shown_.clear();
    endResetModel();
    emit changed();
}

QString MidiMonitor::line(const Entry& e) const {
    const QString dir = e.dir == QLatin1String("out") ? QStringLiteral("→ OUT    ") : e.dir == QLatin1String("in") ? QStringLiteral("← IN     ")
                      : e.dir == QLatin1String("aux-in") ? QStringLiteral("← AUX IN ") : QStringLiteral("→ AUX OUT");
    return QStringLiteral("%1.%2  %3  %4    [%5]").arg(e.ms / 1000, 6).arg(e.ms % 1000, 3, 10, QLatin1Char('0')).arg(dir, e.text, e.hex);
}

QString MidiMonitor::textOf(const QVariantList& rows) const {
    QStringList l;
    for (const auto& r : rows) {
        const int i = r.toInt();
        if (i >= 0 && i < int(shown_.size())) l << line(*shown_[std::size_t(i)]);
    }
    return l.join(QLatin1Char('\n'));
}

void MidiMonitor::copy(const QVariantList& rows) const {
    if (auto* c = QGuiApplication::clipboard()) c->setText(textOf(rows));
}

bool MidiMonitor::save(const QUrl& file) const {
    QFile f(file.isLocalFile() ? file.toLocalFile() : file.toString());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) return false;
    QTextStream out(&f);
    for (const auto* e : shown_) out << line(*e) << "\n";
    return true;
}
