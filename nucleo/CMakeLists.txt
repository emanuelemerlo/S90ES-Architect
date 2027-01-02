cmake_minimum_required(VERSION 3.20)
project(s90es_core VERSION 0.1.0 LANGUAGES C CXX)

# Nucleo di S90ES Architect: dominio, protocollo, formati e conversioni.
# Solo libreria standard C++20, nessuna dipendenza da Qt o dal sistema operativo.
# Monocypher (C99, BSD 2-Clause o CC0) per la verifica delle firme Ed25519 degli aggiornamenti.

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  # /utf-8: i sorgenti sono in UTF-8 senza BOM (stringhe in italiano); /Zc:__cplusplus: valore corretto della macro.
  add_compile_options(/W4 /permissive- /utf-8 /Zc:__cplusplus)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(s90es_core
  src/message.cpp
  src/catalog.cpp
  src/library.cpp
  src/params.cpp
  src/smf.cpp
  src/restore.cpp
  src/midi.cpp
  src/simulator.cpp
  src/sysex.cpp
  src/sysex_file.cpp
  src/patch.cpp
  src/ysfc.cpp
  src/esall.cpp
  src/convert.cpp
  src/convert_s90.cpp
  src/detect.cpp
  src/version.cpp
  src/signature.cpp)
target_include_directories(s90es_core PUBLIC include)

add_library(monocypher STATIC third_party/monocypher/monocypher.c third_party/monocypher/monocypher-ed25519.c)
target_include_directories(monocypher PUBLIC third_party/monocypher)
set_target_properties(monocypher PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
if(MSVC)
  target_compile_options(monocypher PRIVATE /W0)
else()
  target_compile_options(monocypher PRIVATE -w)
endif()
target_link_libraries(s90es_core PRIVATE monocypher)

add_executable(s90es-tool tools/s90es_tool.cpp)
target_link_libraries(s90es-tool PRIVATE s90es_core)

option(S90ES_BUILD_TESTS "Test del nucleo" ON)
if(S90ES_BUILD_TESTS)
  enable_testing()
  add_executable(s90es_tests tests/tests.cpp)
  target_link_libraries(s90es_tests PRIVATE s90es_core)
  # I test che usano i file di esempio di terze parti girano solo nel repository interno.
  set(S90ES_EXAMPLES "${CMAKE_CURRENT_SOURCE_DIR}/../Example Files" CACHE PATH "Cartella dei file di esempio")
  add_test(NAME s90es_tests COMMAND s90es_tests "${S90ES_EXAMPLES}")
  # Servizio MIDI con il simulatore: nessun file esterno, gira anche nel repository pubblico.
  add_executable(s90es_catalog_tests tests/catalog_tests.cpp)
  target_link_libraries(s90es_catalog_tests PRIVATE s90es_core)
  add_test(NAME s90es_catalog_tests COMMAND s90es_catalog_tests "${S90ES_EXAMPLES}")
  add_executable(s90es_library_tests tests/library_tests.cpp)
  target_link_libraries(s90es_library_tests PRIVATE s90es_core)
  add_test(NAME s90es_library_tests COMMAND s90es_library_tests "${S90ES_EXAMPLES}")
  add_executable(s90es_params_tests tests/params_tests.cpp)
  target_link_libraries(s90es_params_tests PRIVATE s90es_core)
  add_test(NAME s90es_params_tests COMMAND s90es_params_tests "${S90ES_EXAMPLES}")
  add_executable(s90es_midi_tests tests/midi_tests.cpp)
  target_link_libraries(s90es_midi_tests PRIVATE s90es_core)
  add_test(NAME s90es_midi_tests COMMAND s90es_midi_tests)
  add_executable(s90es_version_tests tests/version_tests.cpp)
  target_link_libraries(s90es_version_tests PRIVATE s90es_core)
  add_test(NAME s90es_version_tests COMMAND s90es_version_tests)
  add_executable(s90es_signature_tests tests/signature_tests.cpp)
  target_link_libraries(s90es_signature_tests PRIVATE s90es_core)
  add_test(NAME s90es_signature_tests COMMAND s90es_signature_tests)
  add_executable(s90es_smf_tests tests/smf_tests.cpp)
  target_link_libraries(s90es_smf_tests PRIVATE s90es_core)
  add_test(NAME s90es_smf_tests COMMAND s90es_smf_tests "${S90ES_EXAMPLES}")
  add_executable(s90es_restore_tests tests/restore_tests.cpp)
  target_link_libraries(s90es_restore_tests PRIVATE s90es_core)
  add_test(NAME s90es_restore_tests COMMAND s90es_restore_tests)
endif()
