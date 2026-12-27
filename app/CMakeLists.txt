# Applicazione Qt 6 (Qt Quick) di S90ES Architect.
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Svg Network LinguistTools)

# libremidi: trasporto MIDI per Windows (WinMM, multi-client con Windows MIDI Services),
# macOS (CoreMIDI) e Linux (ALSA). Scaricata da GitHub alla prima configurazione.
include(FetchContent)
set(LIBREMIDI_EXAMPLES OFF CACHE BOOL "" FORCE)
set(LIBREMIDI_TESTS OFF CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_JACK ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_PIPEWIRE ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_NETWORK ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_KEYBOARD ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_UDEV ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_BOOST ON CACHE BOOL "" FORCE)
# Su Windows basta WinMM: niente download di C++/WinRT e dell'SDK di Windows MIDI Services.
set(LIBREMIDI_NO_WINUWP ON CACHE BOOL "" FORCE)
set(LIBREMIDI_NO_WINMIDI ON CACHE BOOL "" FORCE)
set(LIBREMIDI_DOWNLOAD_CPPWINRT OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libremidi
  GIT_REPOSITORY https://github.com/celtera/libremidi.git
  GIT_TAG v5.4.3
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(libremidi)
if(MSVC)
  # Warning noti nella versione fissata di libremidi: il sorgente upstream resta invariato.
  target_compile_options(libremidi PRIVATE /wd4101 /wd4389 /wd4701 /wd4702)
endif()

# Trasporto MIDI del sistema, usato dall'applicazione e dal programma di prova.
add_library(s90es_midi_system STATIC src/libremidi_transport.cpp src/libremidi_transport.hpp)
target_compile_features(s90es_midi_system PUBLIC cxx_std_20)
target_link_libraries(s90es_midi_system PUBLIC s90es_core libremidi)
if(MSVC)
  target_compile_options(s90es_midi_system PRIVATE /utf-8)
endif()

# s90es-probe: prove guidate con lo strumento, solo lettura (docs/Test/01_Verifiche_con_lo_strumento.md).
add_executable(s90es-probe tools/probe.cpp)
target_link_libraries(s90es-probe PRIVATE s90es_midi_system)
if(MSVC)
  target_compile_options(s90es-probe PRIVATE /utf-8 /W4)
  target_compile_definitions(s90es-probe PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

qt_standard_project_setup()

qt_add_executable(s90es-architect
  src/main.cpp
  src/switch_transport.cpp src/switch_transport.hpp
  src/app_log.cpp src/app_log.hpp
  src/midi_controller.cpp src/midi_controller.hpp
  src/midi_monitor.cpp src/midi_monitor.hpp
  src/presets.cpp src/presets.hpp
  src/core_text.cpp src/core_text.hpp
  src/catalog_controller.cpp src/catalog_controller.hpp src/category_names.hpp
  src/app_settings.cpp src/app_settings.hpp
  src/update_controller.cpp src/update_controller.hpp
  src/probe_controller.cpp src/probe_controller.hpp
  src/option_help.cpp src/log_viewer.cpp src/option_help.hpp
  src/librarian_controller.cpp src/librarian_controller.hpp
  src/patch_editor_controller.cpp src/patch_editor_controller.hpp
  src/player_controller.cpp src/player_controller.hpp
  src/ui_scale.cpp src/ui_scale.hpp
  src/instrument_settings.cpp src/instrument_settings.hpp
  src/audition.cpp src/audition.hpp)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

# I file QML stanno in qml/ ma nel modulo sono alla radice, accanto al qmldir.
set(S90ES_QML Main Theme ModeIndicator ConnectionDialog FullPanel Keyboard Wheel DataDial Check CatalogPage ImportDialog StoreDialog LibrarianPage TransferDialog PatchEditorPage Magnifier Envelope SettingsDialog SoundGrid ListPicker EffectChain CategoryFilter SlotPicker CategorySearch PartMixer RangeKeyboard DrumKeyList ResponseCurve MidiMonitor AddToLibraryDialog Splash PlayerPage IconText PencilIcon BrandWord LazyPage NumSpin InstrumentSettingsDialog BugReportDialog LicenseDialog DialogFrame AboutDialog UpdateDialog OptionIcon LfoGraph LogDialog BackupGate TransferBadge TransferBar ProbeDialog RollbackPrompt ConsolidateDialog TrashDialog ImportDuplicatesDialog SongSetupDialog IntegrityDialog VersionsDialog WheelStep ElementTable)
foreach(f IN LISTS S90ES_QML)
  set_source_files_properties(qml/${f}.qml PROPERTIES QT_RESOURCE_ALIAS ${f}.qml)
endforeach()

qt_add_qml_module(s90es-architect
  URI S90ES
  VERSION 1.0
  RESOURCE_PREFIX /qt/qml
  QML_FILES
    qml/Main.qml
    qml/Theme.qml
    qml/ModeIndicator.qml
    qml/ConnectionDialog.qml
    qml/FullPanel.qml
    qml/Keyboard.qml
    qml/Wheel.qml
    qml/DataDial.qml
    qml/Check.qml
    qml/CatalogPage.qml
    qml/ImportDialog.qml
    qml/StoreDialog.qml
    qml/LibrarianPage.qml
    qml/TransferDialog.qml
    qml/PatchEditorPage.qml
    qml/Magnifier.qml
    qml/Envelope.qml
    qml/SettingsDialog.qml
    qml/SoundGrid.qml
    qml/ListPicker.qml
    qml/EffectChain.qml
    qml/CategoryFilter.qml
    qml/SlotPicker.qml
    qml/AddToLibraryDialog.qml
    qml/CategorySearch.qml
    qml/PartMixer.qml
    qml/RangeKeyboard.qml
    qml/DrumKeyList.qml
    qml/ResponseCurve.qml
    qml/MidiMonitor.qml
    qml/Splash.qml
    qml/PlayerPage.qml
    qml/IconText.qml
    qml/PencilIcon.qml
    qml/BrandWord.qml
    qml/LazyPage.qml
    qml/NumSpin.qml
    qml/WheelStep.qml
    qml/ElementTable.qml
    qml/InstrumentSettingsDialog.qml
    qml/BugReportDialog.qml
    qml/LicenseDialog.qml
    qml/DialogFrame.qml
    qml/AboutDialog.qml
    qml/UpdateDialog.qml
    qml/OptionIcon.qml qml/LfoGraph.qml qml/LogDialog.qml qml/BackupGate.qml qml/TransferBadge.qml qml/TransferBar.qml qml/ProbeDialog.qml qml/RollbackPrompt.qml qml/ConsolidateDialog.qml qml/TrashDialog.qml qml/ImportDuplicatesDialog.qml qml/SongSetupDialog.qml qml/IntegrityDialog.qml qml/VersionsDialog.qml
  RESOURCES
    resources/s90es_logo.svg
    resources/s90es_presets.json
    resources/release_notes.md
    resources/features_it.md
    resources/features_en.md
    resources/LICENSE.md
    resources/param_help.json
    resources/option_help.json
    resources/arp_types.json
    resources/effect_names.json
    resources/demo/jayb_spectrums.mid
    resources/demo/jayb_the_cleansing.mid
    resources/fonts/RobotoCondensed-Bold.ttf
    resources/fonts/VT323-Regular.ttf
    resources/fonts/MrDafoe-Regular.ttf
    resources/fonts/Montserrat-Medium.ttf
    resources/brand/icon_16.png
    resources/brand/icon_24.png
    resources/brand/icon_32.png
    resources/brand/icon_48.png
    resources/brand/icon_64.png
    resources/brand/icon_128.png
    resources/brand/icon_256.png
    resources/brand/symbol_glow.png
    resources/brand/splash_bg.jpg
    resources/icons/strumento.svg
    resources/icons/slider.svg
    resources/icons/librarian.svg
    resources/icons/catalogo.svg
    resources/icons/player.svg
    resources/icons/voice.svg
    resources/icons/drum.svg
    resources/icons/performance.svg
    resources/icons/master.svg
    resources/icons/multi.svg
    resources/icons/ricevi.svg
    resources/icons/invia.svg
    resources/icons/dial.svg
    resources/icons/confronta.svg
    resources/icons/scaletta.svg
    resources/icons/formato0.svg
    resources/icons/midi.svg
    resources/icons/simulatore.svg
    resources/icons/usb.svg
    resources/icons/onda.svg
    resources/icons/matita.svg
    resources/icons/scuro/store.svg
    resources/icons/scuro/strumento.svg
    resources/icons/scuro/slider.svg
    resources/icons/scuro/librarian.svg
    resources/icons/scuro/catalogo.svg
    resources/icons/scuro/player.svg
    resources/icons/scuro/voice.svg
    resources/icons/scuro/drum.svg
    resources/icons/scuro/performance.svg
    resources/icons/scuro/master.svg
    resources/icons/scuro/multi.svg
    resources/icons/scuro/ricevi.svg
    resources/icons/scuro/invia.svg
    resources/icons/scuro/dial.svg
    resources/icons/scuro/confronta.svg
    resources/icons/scuro/scaletta.svg
    resources/icons/scuro/formato0.svg
    resources/icons/scuro/midi.svg
    resources/icons/scuro/simulatore.svg
    resources/icons/scuro/usb.svg
    resources/icons/scuro/onda.svg
    resources/icons/scuro/matita.svg
    resources/icons/store.svg
    resources/panel/grain.png
    resources/panel/wood.png
    resources/shaders/lens.frag.qsb)


qt_add_translations(s90es-architect
  IMMEDIATE_CALL
  TS_FILES i18n/s90es_it.ts
  RESOURCE_PREFIX /i18n)

target_compile_features(s90es-architect PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(s90es-architect PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /wd4702)
  target_compile_definitions(s90es-architect PRIVATE NOMINMAX)
endif()
# Indirizzo per le segnalazioni senza account GitHub (vuoto: solo GitHub, Copia e cartella dei log)
set(S90ES_REPORT_EMAIL "software@emanuelemerlo.it" CACHE STRING "E-mail address for bug reports from users without a GitHub account")
target_compile_definitions(s90es-architect PRIVATE S90ES_REPORT_EMAIL="${S90ES_REPORT_EMAIL}" S90ES_VERSION="${S90ES_VERSION}")
target_link_libraries(s90es-architect PRIVATE
  s90es_midi_system Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::Network)

# Icona dell'eseguibile: Windows (risorsa .rc) e macOS (.icns nel pacchetto)
if(WIN32)
  target_sources(s90es-architect PRIVATE resources/brand/s90es_architect.rc)
  target_link_libraries(s90es-architect PRIVATE winmm user32 advapi32)  # timeBeginPeriod (MIDI Player); finestra in primo piano e misure dello schermo
elseif(APPLE)
  set(_icns "${CMAKE_CURRENT_SOURCE_DIR}/resources/brand/s90es_architect.icns")
  target_sources(s90es-architect PRIVATE "${_icns}")
  set_source_files_properties("${_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(s90es-architect PROPERTIES MACOSX_BUNDLE_ICON_FILE s90es_architect.icns)
endif()

set_target_properties(s90es-architect PROPERTIES
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
  MACOSX_BUNDLE_BUNDLE_NAME "S90ES Architect"
  MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.emanuelemerlo.s90es-architect"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
  MACOSX_BUNDLE_BUNDLE_VERSION "${S90ES_VERSION}"
  MACOSX_BUNDLE_COPYRIGHT "Emanuele Merlo, PolyForm Noncommercial 1.0.0"
  OUTPUT_NAME "S90ES Architect")

# Su Windows copia accanto all'eseguibile le librerie Qt necessarie (windeployqt),
# così si può avviare da Visual Studio, da VS Code o con un doppio clic.
if(WIN32)
  get_target_property(_qmake Qt6::qmake IMPORTED_LOCATION)
  get_filename_component(_qtbin "${_qmake}" DIRECTORY)
  add_custom_command(TARGET s90es-architect POST_BUILD
    COMMAND "${_qtbin}/windeployqt.exe" --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml" --no-translations
            --verbose 0 "$<TARGET_FILE:s90es-architect>"
    COMMENT "windeployqt")
endif()
