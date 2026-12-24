// S90ES Architect: avvio dell'applicazione.
#include "app_log.hpp"
#include "app_settings.hpp"
#include "probe_controller.hpp"
#include "update_controller.hpp"
#include "option_help.hpp"
#include "log_viewer.hpp"
#include "catalog_controller.hpp"
#include "librarian_controller.hpp"
#include "s90es/library.hpp"
#include "patch_editor_controller.hpp"
#include "player_controller.hpp"
#include "midi_controller.hpp"
#include "presets.hpp"
#include "ui_scale.hpp"
#include "instrument_settings.hpp"

#include <QFontDatabase>
#include <QIcon>
#include <QGuiApplication>
#include <QPalette>
#include <QLocale>
#include <QEventLoop>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QMouseEvent>
#include <QTimer>
#include <QSettings>
#include <QUrl>
#include <QElapsedTimer>
#include <memory>
#include <QScreen>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
// La finestra in primo piano anche quando l'app parte da un altro programma (VS Code, il debugger):
// Windows altrimenti la apre dietro e fa solo lampeggiare l'icona nella barra.
void bringToFront(QWindow* w) {
    w->raise();
    w->requestActivate();
#ifdef Q_OS_WIN
    const auto h = reinterpret_cast<HWND>(w->winId());
    const UINT f = SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW;
    SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, f);     // sopra tutte, un attimo...
    SetWindowPos(h, HWND_NOTOPMOST, 0, 0, 0, 0, f);   // ...poi di nuovo normale, ma davanti
    SetForegroundWindow(h);
#endif
}
}  // namespace

int main(int argc, char* argv[]) {
    QElapsedTimer startup;
    startup.start();
    QCoreApplication::setOrganizationName(QStringLiteral("S90ES Architect"));
    QCoreApplication::setApplicationName(QStringLiteral("S90ES Architect"));
    // Prove automatiche: impostazioni in un file .ini di una cartella data, su ogni sistema. Su Windows
    // (registro) e macOS (plist) QSettings ignorava il file della prova, l'app partiva senza porte
    // e la prova di ricollegamento col simulatore falliva (24/12/2026).
    if (const QByteArray dir = qgetenv("S90ES_TEST_SETTINGS"); !dir.isEmpty()) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QString::fromLocal8Bit(dir));
    }
    // Dimensione dell'interfaccia (Impostazioni › Dimensione): va decisa prima di creare l'applicazione
    const auto& scale = ui_scale::prepare();
#if defined(Q_OS_LINUX)
    // AppImage su Wayland (21/12/2026, Plasma 6): senza scelta dell'utente si parte su X11 (XWayland), che
    // funziona ovunque; con QT_QPA_PLATFORM=wayland si usa Wayland, con i plugin che l'AppImage ora contiene
    if (qEnvironmentVariableIsSet("APPIMAGE") && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")
        && qEnvironmentVariableIsSet("WAYLAND_DISPLAY") && qEnvironmentVariableIsSet("DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "xcb");
#endif
    QGuiApplication app(argc, argv);
    {   // Collegamenti nei testi Markdown (note di rilascio, licenza): il colore d'accento, leggibile sullo scuro
        QPalette pal = QGuiApplication::palette();
        pal.setColor(QPalette::Link, QColor(0x5c, 0xc8, 0xff));
        QGuiApplication::setPalette(pal);
    }
    QGuiApplication::setApplicationVersion(QStringLiteral(S90ES_VERSION));  // da CMake (S90ES_VERSION)
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // Lingua: preferenza salvata, altrimenti quella del sistema; italiano e inglese (UX-01).
    AppSettings settings;
    settings.apply();
    // Log su file: da qui in poi ogni messaggio dell'app e (se attivo) il traffico MIDI
    AppLog::start(settings.logDays(), settings.logMidi(), settings.logVerbose());
    if (const QScreen* s = QGuiApplication::primaryScreen())
        qInfo("ui.scale setting=%s auto=%.2f applied=%.2f env=%d screen=%dx%d logical=%dx%d dpr=%.2f system=%.2f",
              qPrintable(scale.setting), scale.autoValue, scale.applied, int(scale.fromEnvironment),
              int(s->size().width() * s->devicePixelRatio()), int(s->size().height() * s->devicePixelRatio()),
              s->size().width(), s->size().height(), s->devicePixelRatio(), scale.systemScale);
    qInfo("startup.phase settings %lld ms", startup.elapsed());
    // UPD-09: si conta l'avvio; un avvio riuscito azzera il conteggio (più sotto)
    const int startAttempt = UpdateController::startupAttempt();

    // Caratteri del pannello: stretto come le scritte dello strumento, e quello del display.
    // Mr Dafoe e Montserrat: il logo (schermata iniziale e Informazioni)
    for (const char* f : {"RobotoCondensed-Bold.ttf", "VT323-Regular.ttf", "MrDafoe-Regular.ttf", "Montserrat-Medium.ttf"})
        QFontDatabase::addApplicationFont(QStringLiteral(":/qt/qml/S90ES/resources/fonts/") + QLatin1String(f));

    // Icona dell'app: anello e onda (Windows e macOS la prendono anche dall'eseguibile)
    QIcon icon;
    for (int s : {16, 24, 32, 48, 64, 128, 256}) icon.addFile(QStringLiteral(":/qt/qml/S90ES/resources/brand/icon_%1.png").arg(s), QSize(s, s));
    QGuiApplication::setWindowIcon(icon);

    Presets presets;
    qInfo("startup.phase presets %lld ms", startup.elapsed());
    MidiController midi(&presets);
    qInfo("startup.phase midi %lld ms", startup.elapsed());
    CatalogController catalog(&midi);
    qInfo("startup.phase catalog %lld ms", startup.elapsed());
    LibrarianController librarian(&midi, &catalog);
    qInfo("startup.phase librarian-controller %lld ms", startup.elapsed());
    // Posizioni di performance, multi e master con quel nome: dalla copia dello strumento, poi dalla libreria aperta
    midi.setSlotFinder([&librarian](int code, const QString& name) { return librarian.instrumentSlotsNamed(code, name); });
    PatchEditorController voiceEditor(PatchEditorController::Kind::Voice, &midi, &librarian, &catalog);
    PatchEditorController drumEditor(PatchEditorController::Kind::Drum, &midi, &librarian, &catalog);
    PatchEditorController perfEditor(PatchEditorController::Kind::Performance, &midi, &librarian, &catalog);
    PatchEditorController masterEditor(PatchEditorController::Kind::Master, &midi, &librarian, &catalog);
    PatchEditorController multiEditor(PatchEditorController::Kind::Multi, &midi, &librarian, &catalog);
    PlayerController player(&midi);
    player.setPresets(&presets);
    // Multi com'era prima del brano (MPL-21): l'editor Multi se lavora sull'edit buffer dello strumento
    // ed è lo stesso multi che lo strumento ha scelto; altrimenti l'ultimo letto dallo strumento
    player.setRestoreReference([&midi, &multiEditor](std::set<int>& silent, QString& source) -> std::optional<s90es::Patch> {
        const auto& cur = midi.currentPatch();
        const bool curMulti = cur && cur->kind() == s90es::PatchKind::Multi;
        std::set<int> mutedHere;
        if (auto p = multiEditor.instrumentState(mutedHere); p && p->kind() == s90es::PatchKind::Multi &&
                                                         (!curMulti || p->name() == cur->name())) {
            silent = std::move(mutedHere);
            source = QStringLiteral("editor");
            return p;
        }
        if (curMulti) {
            source = QStringLiteral("instrument");
            return cur;
        }
        return std::nullopt;
    });
    InstrumentSettings instrumentSettings(&midi);
    QObject::connect(&midi, &MidiController::systemBlock, &instrumentSettings, &InstrumentSettings::systemBlock);
    qInfo("startup.phase controllers %lld ms", startup.elapsed());

    UpdateController updater;   // aggiornamenti (specifica 13); prima del motore QML, che lo usa
    ProbeController probe(&midi);   // prove con lo strumento (EDC-58, modalità sviluppatore); prima del motore QML
    probe.setEditors(&voiceEditor, &librarian);
    OptionHelp optionHelp(&settings);   // spiegazioni delle voci delle liste dell'editor
    LogViewer logViewer;           // visualizzatore dei log (EDC-59)
    QQmlApplicationEngine engine;
    settings.attach(&engine);
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &settings);
    engine.rootContext()->setContextProperty(QStringLiteral("updater"), &updater);
    engine.rootContext()->setContextProperty(QStringLiteral("logViewer"), &logViewer);
    engine.rootContext()->setContextProperty(QStringLiteral("optionHelp"), &optionHelp);
    engine.rootContext()->setContextProperty(QStringLiteral("catalog"), &catalog);
    engine.rootContext()->setContextProperty(QStringLiteral("librarian"), &librarian);
    engine.rootContext()->setContextProperty(QStringLiteral("voiceEditor"), &voiceEditor);
    engine.rootContext()->setContextProperty(QStringLiteral("drumEditor"), &drumEditor);
    engine.rootContext()->setContextProperty(QStringLiteral("perfEditor"), &perfEditor);
    engine.rootContext()->setContextProperty(QStringLiteral("masterEditor"), &masterEditor);
    engine.rootContext()->setContextProperty(QStringLiteral("multiEditor"), &multiEditor);
    engine.rootContext()->setContextProperty(QStringLiteral("presets"), &presets);
    engine.rootContext()->setContextProperty(QStringLiteral("midi"), &midi);
    engine.rootContext()->setContextProperty(QStringLiteral("probe"), &probe);
    engine.rootContext()->setContextProperty(QStringLiteral("instrumentSettings"), &instrumentSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("player"), &player);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);
    engine.addImportPath(QStringLiteral("qrc:/qt/qml"));
    // UPD-09: questa versione (arrivata con un aggiornamento) non è partita le ultime due volte:
    // prima di tutto, una finestra a sé propone di tornare alla precedente
    if ((startAttempt >= 3 && !updater.previousVersion().isEmpty() && !UpdateController::viaPip() && qEnvironmentVariable("S90ES_UI_TEST").isEmpty())
        || qEnvironmentVariable("S90ES_UI_TEST") == QLatin1String("rollback")) {
        StartupChoice choice(std::max(2, startAttempt - 1));
        QQmlApplicationEngine prompt;
        prompt.rootContext()->setContextProperty(QStringLiteral("updater"), &updater);
        prompt.rootContext()->setContextProperty(QStringLiteral("startupChoice"), &choice);
        prompt.addImportPath(QStringLiteral("qrc:/qt/qml"));
        QEventLoop wait;
        QObject::connect(&choice, &StartupChoice::chosen, &wait, [&] {
            if (choice.choice() == QLatin1String("continue")) wait.quit();
            else updater.rollback();   // scarica (o rimette la copia), poi chiede di chiudere
        });
        QObject::connect(&updater, &UpdateController::quitRequested, &wait, [&] { wait.exit(1); });
        prompt.load(QUrl(QStringLiteral("qrc:/qt/qml/S90ES/RollbackPrompt.qml")));
        if (prompt.rootObjects().isEmpty()) qWarning("rollback prompt: not loaded");
        if (const auto shot = qEnvironmentVariable("S90ES_SCREENSHOT"); !shot.isEmpty())
            QTimer::singleShot(1500, &wait, [&prompt, &wait, shot] {
                if (auto* w = qobject_cast<QQuickWindow*>(prompt.rootObjects().value(0))) qInfo("rollback prompt shot %d", int(w->grabWindow().save(shot)));
                wait.exit(2);
            });
        const int r = wait.exec();
        if (r == 2) return 0;
        if (r == 1) {   // si torna alla versione precedente: niente interfaccia, si installa e si riapre
            updater.finishOnExit();
            return 0;
        }
        UpdateController::startupSucceeded();   // «Prova di nuovo»: si ricomincia a contare
    }
    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/S90ES/Main.qml")));  // loadFromModule richiede Qt 6.5
    qInfo("startup.phase qml %lld ms", startup.elapsed());
    librarian.start();  // opzioni di avvio del Librarian (LIB-07)
    qInfo("startup.phase librarian %lld ms", startup.elapsed());
    // Prove: S90ES_WINDOW=LxA imposta la misura della finestra (es. 1536x790, un 1080p al 125%)
    if (const auto ws = qEnvironmentVariable("S90ES_WINDOW").split(u'x'); ws.size() == 2)
        if (auto* w = qobject_cast<QWindow*>(engine.rootObjects().value(0))) w->resize(ws[0].toInt(), ws[1].toInt());
    // Primo fotogramma: tempo totale di avvio nel log, e finestra in primo piano
    if (auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0))) {
        auto once = std::make_shared<QMetaObject::Connection>();
        *once = QObject::connect(w, &QQuickWindow::frameSwapped, w, [w, once, t = startup] {
            QObject::disconnect(*once);
            qInfo("startup.phase first-frame %lld ms", t.elapsed());
            // UPD-09: l'avvio è riuscito se l'app resta aperta qualche secondo dopo il primo fotogramma
            QTimer::singleShot(5000, w, [] { UpdateController::startupSucceeded(); });
            if (qEnvironmentVariable("S90ES_UI_TEST").isEmpty()) bringToFront(w);
        });
    }
    // Cattura dello schermo per la documentazione e le prove automatiche:
    // S90ES_SCREENSHOT=file.png salva la finestra dopo un attimo ed esce.
    // Prove: S90ES_TEST_DRAG="x1,y1,x2,y2" trascina il mouse nella finestra prima della cattura
    if (const auto drag = qEnvironmentVariable("S90ES_TEST_DRAG"); !drag.isEmpty()) {
        QTimer::singleShot(qEnvironmentVariableIntValue("S90ES_SCREENSHOT_DELAY") + 1000, &app, [&engine, drag] {
            auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
            const auto v = drag.split(QLatin1Char(','));
            if (!w || v.size() != 4) return;
            const QPointF a(v[0].toDouble(), v[1].toDouble()), b(v[2].toDouble(), v[3].toDouble());
            auto send = [w](QEvent::Type t, QPointF p, Qt::MouseButtons bs) {
                QMouseEvent e(t, p, w->mapToGlobal(p), t == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, bs, Qt::NoModifier);
                QCoreApplication::sendEvent(w, &e);
                if (qEnvironmentVariableIsSet("S90ES_TEST_VERBOSE")) qInfo("drag %d %.0f,%.0f accepted=%d", int(t), p.x(), p.y(), int(e.isAccepted()));
            };
            send(QEvent::MouseButtonPress, a, Qt::LeftButton);
            for (int i = 1; i <= 10; ++i) send(QEvent::MouseMove, a + (b - a) * (i / 10.0), Qt::LeftButton);
            // S90ES_TEST_DRAG_HOLD: senza rilasciare, per vedere il trascinamento in corso
            if (!qEnvironmentVariableIsSet("S90ES_TEST_DRAG_HOLD")) send(QEvent::MouseButtonRelease, b, Qt::NoButton);
        });
    }
    if (const auto shot = qEnvironmentVariable("S90ES_SCREENSHOT"); !shot.isEmpty()) {
        QTimer::singleShot(qEnvironmentVariableIntValue("S90ES_SCREENSHOT_DELAY") + 1500, &app, [&engine, shot] {
            if (auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0))) w->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }
    const int rc = QGuiApplication::exec();
    UpdateController::startupSucceeded();   // uscita regolare: anche chi chiude subito non è un avvio fallito
    updater.finishOnExit();   // installatore o AppImage aggiornata (UPD-05, UPD-07)
    if (settings.restartPending()) settings.launchNewInstance();
    return rc;
}
