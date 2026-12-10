#include "core_text.hpp"

#include <QCoreApplication>

QString coreText(const s90es::Message& m) {
    if (m.empty()) return {};
    // Il contesto "core" del catalogo di traduzione ha come testo sorgente il modello inglese.
    QString t = QCoreApplication::translate("core", s90es::english_template(m.key));
    for (std::size_t i = 0; i < m.args.size(); ++i)
        t.replace(QStringLiteral("{%1}").arg(i), QString::fromStdString(m.args[i]));
    if (m.cause) t += QStringLiteral(": ") + coreText(*m.cause);
    return t;
}
