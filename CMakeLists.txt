cmake_minimum_required(VERSION 3.21)
project(s90es_architect VERSION 1.0.0 LANGUAGES CXX)
# Versione mostrata dall'app e nei nomi dei pacchetti: il numero del progetto più l'eventuale
# suffisso di pre-rilascio. I workflow di rilascio la ricavano dal tag (v1.0.0-beta.1 → 1.0.0-beta.1).
set(S90ES_VERSION "${PROJECT_VERSION}-beta.1" CACHE STRING "Version shown by the application")

# S90ES Architect: nucleo (C++20 senza dipendenze) e applicazione Qt 6.
# L'applicazione si può escludere per compilare solo il nucleo e i suoi test.
option(S90ES_BUILD_APP "Compila l'applicazione Qt" ON)

enable_testing()
add_subdirectory(nucleo)
if(S90ES_BUILD_APP)
  add_subdirectory(app)
endif()
