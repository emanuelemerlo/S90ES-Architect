#include "option_help.hpp"

#include "app_settings.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>

namespace {

QJsonObject load(const char* name) {
    QFile f(QStringLiteral(":/qt/qml/S90ES/resources/") + QLatin1String(name));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

QString lastPart(const QString& label) { return label.section(QLatin1Char('|'), -1); }

// Nome senza la categoria davanti: "Seq:UpOct1" -> "UpOct1", "Ap GrndStSw1" -> "GrndStSw1"
QString stripPrefix(const QString& name, const QString& sep) {
    const int i = name.indexOf(sep);
    return i > 0 ? name.mid(i + sep.size()) : name;
}

}  // namespace

OptionHelp::OptionHelp(AppSettings* settings, QObject* parent)
    : QObject(parent),
      settings_(settings),
      data_(load("option_help.json")),
      arps_(load("arp_types.json")),
      fxNames_(load("effect_names.json")) {}

QString OptionHelp::lang() const { return settings_ && settings_->effectiveLanguage() == QLatin1String("it") ? QStringLiteral("it") : QStringLiteral("en"); }

QString OptionHelp::tr2(const QJsonObject& o, const char* it, const char* en) const {
    return o.value(QLatin1String(lang() == QLatin1String("it") ? it : en)).toString();
}

QString OptionHelp::key(const QString& table, const QString& param) const {
    if (table == QLatin1String("DrumWaveList")) return QStringLiteral("WaveList");
    if (table.endsWith(QLatin1String("FX_TYPES")) || table == QLatin1String("REVERB_TYPES") || table == QLatin1String("CHORUS_TYPES"))
        return table;
    if (table == QLatin1String("inline:44xx40")) return QStringLiteral("LFO Wave");   // LFO dell'Element: saw, tri, squ
    if (data_.contains(table)) return table;
    if (data_.contains(param)) return param;
    if (param.endsWith(QLatin1String("Time Dest"))) return QStringLiteral("Time Dest");
    if (param == QLatin1String("Knob Function")) return QStringLiteral("CS Function");
    return {};
}

QString OptionHelp::intro(const QString& key) const { return tr2(data_.value(key).toObject().value(QStringLiteral("intro")).toObject()); }

QVariantMap OptionHelp::group(const QString& key, const QString& code) const {
    QJsonObject g = data_.value(key).toObject().value(QStringLiteral("groups")).toObject().value(code).toObject();
    if (g.isEmpty() && (key.endsWith(QLatin1String("_TYPES")))) g = data_.value(QStringLiteral("_effects")).toObject().value(code).toObject();
    if (g.isEmpty()) return {};
    return {{QStringLiteral("name"), tr2(g)}, {QStringLiteral("text"), tr2(g, "dit", "den")}};
}

QString OptionHelp::itemGroup(const QString& key, const QString& label) const {
    return data_.value(key).toObject().value(QStringLiteral("items")).toObject().value(lastPart(label)).toObject()
        .value(QStringLiteral("group")).toString();
}

QVariantMap OptionHelp::label(const QString& id) const {
    const auto o = data_.value(QStringLiteral("_labels")).toObject().value(id).toObject();
    if (o.isEmpty()) return {};
    return {{QStringLiteral("text"), tr2(o)}, {QStringLiteral("refs"), o.value(QStringLiteral("refs")).toArray().toVariantList()}};
}

QStringList OptionHelp::groupOrder(const QString& key) const {
    return data_.value(key).toObject().value(QStringLiteral("groups")).toObject().keys();
}

QVariantMap OptionHelp::item(const QString& key, const QString& label) const {
    if (key.isEmpty()) return {};
    if (key == QLatin1String("ARPType")) return arpeggio(lastPart(label));
    if (key == QLatin1String("WaveList")) return wave(lastPart(label));
    if (key == QLatin1String("TABLE_14")) return noteValue(label);
    if (key == QLatin1String("OUTPUT")) return output(label);
    if (key.endsWith(QLatin1String("_TYPES"))) return effect(key, label);
    const auto o = data_.value(key).toObject().value(QStringLiteral("items")).toObject().value(lastPart(label)).toObject();
    if (o.isEmpty()) return {};
    return {{QStringLiteral("text"), tr2(o)}, {QStringLiteral("icon"), o.value(QStringLiteral("icon")).toString()}};
}

// Arpeggi: dati della Data List (tempo musicale, misure, tempo originale, suoni adatti) e, per i tipi
// regolari delle sequenze, il movimento ricavato dal nome
QVariantMap OptionHelp::arpeggio(const QString& label) const {
    const bool it = lang() == QLatin1String("it");
    if (label == QLatin1String("none")) return {{QStringLiteral("text"), it ? QStringLiteral("Nessun arpeggio.") : QStringLiteral("No arpeggio.")}};
    if (label.startsWith(QLatin1String("User"))) return {{QStringLiteral("text"), it ? QStringLiteral("Arpeggio utente.") : QStringLiteral("User arpeggio.")}};
    QVariantMap out;
    QString keyName = label.toLower();
    keyName.remove(QRegularExpression(QStringLiteral(R"([\s*])")));
    const auto a = arps_.value(keyName).toArray();
    if (a.size() == 4) {
        const int bars = a[1].toInt();
        const QString barTxt = it ? (bars == 1 ? QStringLiteral("1 misura") : QStringLiteral("%1 misure").arg(bars))
                                  : (bars == 1 ? QStringLiteral("1 bar") : QStringLiteral("%1 bars").arg(bars));
        out[QStringLiteral("sub")] = QStringLiteral("%1 · %2 · %3 BPM · %4").arg(a[0].toString(), barTxt).arg(a[2].toInt()).arg(a[3].toString());
    }
    const QString n = stripPrefix(label, QStringLiteral(":"));
    static const QRegularExpression oct(QStringLiteral(R"(^(Up|Down|U/DA|U/DB|Rndm|Up&Down|Up&Rndm|Up&Alt|ChdAltB|ChdRndm)(?:Oct)?(\d)$)"));
    if (const auto m = oct.match(n); m.hasMatch()) {
        const QString w = m.captured(1);
        const int o = m.captured(2).toInt();
        QString move;
        if (w == QLatin1String("Up")) move = it ? QStringLiteral("sale") : QStringLiteral("goes up");
        else if (w == QLatin1String("Down")) move = it ? QStringLiteral("scende") : QStringLiteral("goes down");
        else if (w == QLatin1String("U/DA") || w == QLatin1String("Up&Down")) move = it ? QStringLiteral("sale e scende") : QStringLiteral("goes up and down");
        else if (w == QLatin1String("U/DB")) move = it ? QStringLiteral("sale e scende, seconda variante") : QStringLiteral("goes up and down, second variant");
        else if (w == QLatin1String("Rndm") || w == QLatin1String("ChdRndm")) move = it ? QStringLiteral("in ordine casuale") : QStringLiteral("in random order");
        else if (w == QLatin1String("Up&Rndm")) move = it ? QStringLiteral("sale con note casuali") : QStringLiteral("goes up with random notes");
        else if (w == QLatin1String("Up&Alt")) move = it ? QStringLiteral("sale alternando le note") : QStringLiteral("goes up, alternating notes");
        else move = it ? QStringLiteral("accordi alternati") : QStringLiteral("alternating chords");
        out[QStringLiteral("text")] = it ? QStringLiteral("Le note tenute, %1, su %2 %3.").arg(move).arg(o).arg(o == 1 ? QStringLiteral("ottava") : QStringLiteral("ottave"))
                                         : QStringLiteral("The held notes, %1, over %2 %3.").arg(move).arg(o).arg(o == 1 ? QStringLiteral("octave") : QStringLiteral("octaves"));
    }
    return out;
}

// Wave: sigle del nome decifrate dove si riconoscono (non documentate da Yamaha: «da verificare»)
QVariantMap OptionHelp::wave(const QString& label) const {
    const bool it = lang() == QLatin1String("it");
    const QString n = stripPrefix(label, QStringLiteral(" "));
    QStringList tags;
    auto has = [&](const char* rx) { return QRegularExpression(QLatin1String(rx)).match(n).hasMatch(); };
    if (has(R"(St(?![a-z]))")) tags << (it ? QStringLiteral("stereo") : QStringLiteral("stereo"));
    if (has(R"(Mn(?![a-z]))")) tags << (it ? QStringLiteral("mono") : QStringLiteral("mono"));
    if (has(R"((pp|mf|ff|\d| )L[+-]?$)")) tags << (it ? QStringLiteral("canale sinistro") : QStringLiteral("left channel"));
    if (has(R"((pp|mf|ff|\d| )R[+-]?$)")) tags << (it ? QStringLiteral("canale destro") : QStringLiteral("right channel"));
    if (has(R"(Sw\d?(?![a-z]))")) tags << (it ? QStringLiteral("cambia con la velocity") : QStringLiteral("velocity switched"));
    if (has(R"(pp)")) tags << QStringLiteral("pp");
    if (has(R"(mf)")) tags << QStringLiteral("mf");
    if (has(R"(ff)")) tags << QStringLiteral("ff");
    if (has(R"((St|Mn)S[+-]?$)")) tags << (it ? QStringLiteral("tocco leggero") : QStringLiteral("soft touch"));
    if (has(R"((St|Mn)M[+-]?$)")) tags << (it ? QStringLiteral("tocco medio") : QStringLiteral("medium touch"));
    if (has(R"((St|Mn)H[+-]?$)")) tags << (it ? QStringLiteral("tocco forte") : QStringLiteral("hard touch"));
    if (n.endsWith(QLatin1Char('+')) || n.endsWith(QLatin1Char('-')))
        tags << (it ? QStringLiteral("variante %1").arg(n.right(1) == QLatin1String("+") ? QStringLiteral("+") : QStringLiteral("−"))
                    : QStringLiteral("variant %1").arg(n.right(1) == QLatin1String("+") ? QStringLiteral("+") : QStringLiteral("−")));
    if (tags.isEmpty()) return {};
    return {{QStringLiteral("sub"), tags.join(QStringLiteral(" · "))}, {QStringLiteral("uncertain"), true}};
}

// Valori ritmici: "16th/3" terzina, "8th." puntato, "4thx4" quattro quarti
QVariantMap OptionHelp::noteValue(const QString& label) const {
    const bool it = lang() == QLatin1String("it");
    static const QRegularExpression rx(QStringLiteral(R"(^(64th|32nd|16th|8th|4th|2nd|Whole)(/3|\.|x(\d))?$)"));
    const auto m = rx.match(label);
    if (!m.hasMatch()) return {};
    static const QMap<QString, QPair<QString, QString>> names{
        {QStringLiteral("64th"), {QStringLiteral("sessantaquattresimo"), QStringLiteral("64th note")}},
        {QStringLiteral("32nd"), {QStringLiteral("trentaduesimo"), QStringLiteral("32nd note")}},
        {QStringLiteral("16th"), {QStringLiteral("sedicesimo"), QStringLiteral("16th note")}},
        {QStringLiteral("8th"), {QStringLiteral("ottavo"), QStringLiteral("8th note")}},
        {QStringLiteral("4th"), {QStringLiteral("quarto"), QStringLiteral("quarter note")}},
        {QStringLiteral("2nd"), {QStringLiteral("minima"), QStringLiteral("half note")}},
        {QStringLiteral("Whole"), {QStringLiteral("semibreve"), QStringLiteral("whole note")}}};
    const auto nm = names.value(m.captured(1));
    const QString base = it ? nm.first : nm.second;
    const QString mod = m.captured(2);
    QString text;
    if (mod == QLatin1String("/3")) text = it ? QStringLiteral("Terzina di %1").arg(base) : QStringLiteral("%1 triplet").arg(base);
    else if (mod == QLatin1String(".")) text = it ? (base == QLatin1String("minima") || base == QLatin1String("semibreve") || base == QLatin1String("metà") ? QStringLiteral("%1 puntata") : QStringLiteral("%1 puntato")).arg(base) : QStringLiteral("Dotted %1").arg(base);
    else if (mod.startsWith(QLatin1Char('x'))) text = it ? QStringLiteral("%1 quarti").arg(m.captured(3)) : QStringLiteral("%1 quarter notes").arg(m.captured(3));
    else text = base;
    text = text.left(1).toUpper() + text.mid(1);
    QString icon = QStringLiteral("note:") + m.captured(1).toLower().remove(QRegularExpression(QStringLiteral("[a-z]+$")));
    if (mod == QLatin1String("/3")) icon += QStringLiteral(":3");
    if (mod == QLatin1String(".")) icon += QStringLiteral(":.");
    return {{QStringLiteral("text"), text}, {QStringLiteral("icon"), mod.startsWith(QLatin1Char('x')) ? QString() : icon}};
}

QVariantMap OptionHelp::output(const QString& label) const {
    const bool it = lang() == QLatin1String("it");
    QString text;
    static const QRegularExpression pair(QStringLiteral(R"(^asn(\d+)&(\d+)$)")), single(QStringLiteral(R"(^asn(\d+|L|R)$)"));
    if (label == QLatin1String("L&R")) text = it ? QStringLiteral("Uscite principali L e R (stereo).") : QStringLiteral("Main L and R outputs (stereo).");
    else if (label == QLatin1String("asnL&R")) text = it ? QStringLiteral("Uscite assegnabili L e R (stereo).") : QStringLiteral("Assignable outputs L and R (stereo).");
    else if (label == QLatin1String("Drums")) text = it ? QStringLiteral("Come impostato per ogni tasto del drum kit.") : QStringLiteral("As set for each key of the drum kit.");
    else if (const auto m = pair.match(label); m.hasMatch())
        text = it ? QStringLiteral("Uscite assegnabili %1 e %2 (coppia stereo).").arg(m.captured(1), m.captured(2))
                  : QStringLiteral("Assignable outputs %1 and %2 (stereo pair).").arg(m.captured(1), m.captured(2));
    else if (const auto s = single.match(label); s.hasMatch())
        text = it ? QStringLiteral("Uscita assegnabile %1 (mono).").arg(s.captured(1)) : QStringLiteral("Assignable output %1 (mono).").arg(s.captured(1));
    if (text.isEmpty()) return {};
    return {{QStringLiteral("text"), text}};
}

// Effetti: nome esteso della Data List e il tipo di effetto
QVariantMap OptionHelp::effect(const QString& key, const QString& label) const {
    const int c = label.indexOf(QStringLiteral(": "));
    const QString cat = c > 0 ? label.left(c) : QString();
    const QString name = c > 0 ? label.mid(c + 2) : label;
    QVariantMap out;
    const QString full = fxNames_.value(name).toString();
    if (!full.isEmpty() && QString(full).remove(QLatin1Char(' ')).compare(QString(name).remove(QLatin1Char(' ')), Qt::CaseInsensitive) != 0) {
        // "COMP+DISTORTION+DELAY" -> "Comp + Distortion + Delay"
        QString t = full.toLower();
        t.replace(QLatin1Char('+'), QStringLiteral(" + "));
        bool up = true;
        for (auto& ch : t) {
            if (up && ch.isLetter()) { ch = ch.toUpper(); up = false; }
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('-')) up = true;
        }
        out[QStringLiteral("sub")] = t.simplified();
    }
    const QString group = !cat.isEmpty() ? cat : key == QLatin1String("REVERB_TYPES") ? QStringLiteral("Reverb") : QString();
    const auto g = data_.value(QStringLiteral("_effects")).toObject().value(group).toObject();
    if (!g.isEmpty() && name != QLatin1String("Off") && name != QLatin1String("Thru")) {
        out[QStringLiteral("text")] = tr2(g, "dit", "den");
        out[QStringLiteral("grouped")] = true;   // la stessa frase per tutta la categoria: non si ripete nelle caselle
    }
    if (name == QLatin1String("Off") || name == QLatin1String("Thru"))
        out[QStringLiteral("text")] = lang() == QLatin1String("it") ? QStringLiteral("Nessun effetto.") : QStringLiteral("No effect.");
    return out;
}
