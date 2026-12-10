// Dimensione dell'interfaccia: scelta prima di creare l'applicazione (QT_SCALE_FACTOR).
#pragma once

#include <QString>

namespace ui_scale {

struct State {
    QString setting = QStringLiteral("auto");  // "auto" oppure un fattore ("1.5")
    double autoValue = 1.0;                    // quello che sceglierebbe «Automatica» su questo schermo
    double applied = 1.0;                      // quello in uso (oltre al ridimensionamento del sistema)
    bool fromEnvironment = false;              // QT_SCALE_FACTOR impostato fuori dall'app: comanda lui
    bool setByUs = false;                      // l'abbiamo impostato noi (da togliere prima di riavviare)
    int screenWidth = 0;                       // pixel dello schermo principale (dove si sa)
    double systemScale = 1.0;                  // ridimensionamento del sistema (Windows: 100% = 1)
};

// Da chiamare prima di QGuiApplication: legge l'impostazione e imposta QT_SCALE_FACTOR
const State& prepare();
const State& current();

}  // namespace ui_scale
