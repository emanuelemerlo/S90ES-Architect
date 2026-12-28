cmake_minimum_required(VERSION 3.21)
project(s90es_architect VERSION 1.0.0 LANGUAGES CXX)
# Versione mostrata dall'app e nei nomi dei pacchetti: il numero del progetto più l'eventuale
# suffisso di pre-rilascio. I workflow di rilascio la ricavano dal tag (v1.0.0-beta.1 → 1.0.0-beta.1).
set(_s90es_default_version "${PROJECT_VERSION}-rc.4")
# Una cartella di build già configurata tiene il valore in cache: si aggiorna quando era il predefinito di
# prima (28/12/2026: una build di rc.3 si presentava come rc.2). Un valore scelto con -D resta.
if(NOT DEFINED CACHE{S90ES_VERSION} OR "$CACHE{S90ES_VERSION}" STREQUAL "$CACHE{S90ES_VERSION_DEFAULT}"
   OR (EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt" AND NOT DEFINED CACHE{S90ES_VERSION_DEFAULT}))
    set(S90ES_VERSION "${_s90es_default_version}" CACHE STRING "Version shown by the application" FORCE)
endif()
set(S90ES_VERSION_DEFAULT "${_s90es_default_version}" CACHE INTERNAL "")

# S90ES Architect: nucleo (C++20 senza dipendenze) e applicazione Qt 6.
# L'applicazione si può escludere per compilare solo il nucleo e i suoi test.
option(S90ES_BUILD_APP "Compila l'applicazione Qt" ON)

enable_testing()
add_subdirectory(nucleo)
if(S90ES_BUILD_APP)
  add_subdirectory(app)
endif()
