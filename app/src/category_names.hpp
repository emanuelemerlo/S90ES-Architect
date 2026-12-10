// Nomi estesi delle 16 categorie principali dell'S90 ES, come sui pulsanti dello strumento
// (Owner's Manual, Category Search). Usati dal Catalogo suoni e dagli editor accanto alla sigla.
#pragma once

#include <QCoreApplication>
#include <QString>

namespace CategoryNames {

inline QString longName(int main) {
    switch (main) {
        case 1: return QCoreApplication::translate("CatalogController", "Acoustic piano");
        case 2: return QCoreApplication::translate("CatalogController", "Keyboard");
        case 3: return QCoreApplication::translate("CatalogController", "Organ");
        case 4: return QCoreApplication::translate("CatalogController", "Guitar / plucked");
        case 5: return QCoreApplication::translate("CatalogController", "Bass");
        case 6: return QCoreApplication::translate("CatalogController", "Strings");
        case 7: return QCoreApplication::translate("CatalogController", "Brass");
        case 8: return QCoreApplication::translate("CatalogController", "Reed / pipe");
        case 9: return QCoreApplication::translate("CatalogController", "Synth lead");
        case 10: return QCoreApplication::translate("CatalogController", "Synth pad / choir");
        case 11: return QCoreApplication::translate("CatalogController", "Synth comp");
        case 12: return QCoreApplication::translate("CatalogController", "Chromatic percussion");
        case 13: return QCoreApplication::translate("CatalogController", "Drum / percussion");
        case 14: return QCoreApplication::translate("CatalogController", "Sound effects");
        case 15: return QCoreApplication::translate("CatalogController", "Musical effects");
        case 16: return QCoreApplication::translate("CatalogController", "Combination");
    }
    return QCoreApplication::translate("CatalogController", "No category");
}

}  // namespace CategoryNames
