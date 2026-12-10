#include "ui_scale.hpp"

#include <QSettings>
#include <QtGlobal>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace ui_scale {
namespace {

State g;

// Automatica: lo spazio di lavoro «logico» (pixel diviso il ridimensionamento del sistema) intorno a
// 2560 punti resta 1; su un 4K al 100% (3840) diventa 1,5. Passi di 0,25, da 1 a 2,5.
double autoFor(int pixels, double system) {
    if (pixels <= 0 || system <= 0) return 1.0;
    const double logical = pixels / system;
    const double f = std::round(logical / 2560.0 * 4.0) / 4.0;
    return std::clamp(f, 1.0, 2.5);
}

void measure() {
#ifdef Q_OS_WIN
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm)) g.screenWidth = int(dm.dmPelsWidth);
    DWORD dpi = 0, size = sizeof(dpi);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop\\WindowMetrics", L"AppliedDPI", RRF_RT_REG_DWORD,
                     nullptr, &dpi, &size) == ERROR_SUCCESS && dpi >= 48)
        g.systemScale = dpi / 96.0;
#endif
    // Linux e macOS: il sistema (o le variabili di Qt) pensano già alla densità; Automatica resta 1
}

}  // namespace

const State& prepare() {
    QSettings st;  // nome dell'organizzazione e dell'app già impostati dal chiamante
    g.setting = st.value(QStringLiteral("ui/scale"), QStringLiteral("auto")).toString();
    measure();
    g.autoValue = autoFor(g.screenWidth, g.systemScale);
    if (qEnvironmentVariableIsSet("QT_SCALE_FACTOR")) {
        g.fromEnvironment = true;
        g.applied = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble();
        if (g.applied <= 0) g.applied = 1.0;
        return g;
    }
    bool ok = false;
    const double manual = g.setting.toDouble(&ok);
    g.applied = ok && manual >= 0.5 && manual <= 4.0 ? manual : g.autoValue;
    if (std::abs(g.applied - 1.0) > 0.01) {
        qputenv("QT_SCALE_FACTOR", QByteArray::number(g.applied, 'g', 4));
        g.setByUs = true;
    }
    return g;
}

const State& current() { return g; }

}  // namespace ui_scale
