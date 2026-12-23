#!/usr/bin/env bash
# Schermate del manuale (manuale/img): l'app in italiano, collegata al simulatore, senza finestra.
# Uso: [S90ES_LANG=en] tools/manuale/schermate.sh [cartella di build]   (predefinita build/ninja-debug)
# Con S90ES_LANG=en le schermate in inglese vanno in manuale/img/en.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
APP="$ROOT/${1:-build/ninja-debug}/app/S90ES Architect"
LANG_UI="${S90ES_LANG:-it}"
OUT="$ROOT/manuale/img"; [ "$LANG_UI" = it ] || OUT="$OUT/$LANG_UI"
EX="$ROOT/Example Files"
LIB="$EX/STAGE_90.all"
SONG="$(mktemp -d)/Brano dimostrativo.mid"; [ "$LANG_UI" = it ] || SONG="$(dirname "$SONG")/Demo song.mid"   # 4 parti con nomi: gli esempi hanno un canale solo
python3 "$ROOT/tools/manuale/brano_demo.py" "$SONG" "$LANG_UI"
mkdir -p "$OUT"

home() {  # cartella utente nuova, con il simulatore e l'italiano
    local h; h="$(mktemp -d)"
    mkdir -p "$h/c/S90ES Architect"
    printf '[midi]\nin=S90 ES Simulator\nout=S90 ES Simulator\n[ui]\nlanguage=%s\nsplash=false\n' "$LANG_UI" > "$h/c/S90ES Architect/S90ES Architect.conf"
    echo "$h"
}
run() {  # run <home> <nome> <S90ES_UI_TEST> [ritardo ms] [altre variabili...]
    local h="$1" name="$2" test="$3" delay="${4:-2500}"; shift 4 || shift $#
    env HOME="$h" XDG_DATA_HOME="$h/d" XDG_CONFIG_HOME="$h/c" QT_QPA_PLATFORM=offscreen \
        S90ES_UI_TEST="$test" S90ES_SCREENSHOT="$OUT/$name.png" S90ES_SCREENSHOT_DELAY="$delay" "$@" \
        timeout 60 "$APP" > "$h/$name.out" 2>&1 || true
    [ -f "$OUT/$name.png" ] && echo "  $name.png" || echo "  MANCA $name.png (vedi $h/$name.out)"
}
shot() { local name="$1"; shift; run "$(home)" "$name" "$@"; }

echo "Schermate in $OUT"
# Tastiera e pannello
shot pannello "page|0"
shot pannello-griglia "grid|PRE1|0"
shot pannello-griglia-categoria "gridcat|PRE1|Ap|all"
shot pannello-mute "panel-mute"
shot pannello-edit "panel-edit|$LIB"
# Collegamento, impostazioni, monitor, informazioni
shot collegamento "conn|820"
shot impostazioni "settings|||820"
shot strumento "instr|all"
shot monitor "monitor"
shot informazioni "about"
shot segnalazione "bug"
shot licenza "license"
# Librarian
shot librarian "librarian|$LIB"
shot librarian-apri "librarian|$LIB|openlist"
# Editor
shot editor-voice "editor|$LIB|0"
# Area Velocity con Tutti gli Element (la tabella si ricorda per tipo: qui accesa)
h="$(home)"; printf '[editor]\ntable\\voice=true\n' >> "$h/c/S90ES Architect/S90ES Architect.conf"
run "$h" editor-voice-amp "editor|$LIB|0|goal:dynamics|0"
shot editor-drum "drum|$LIB|0"
shot editor-drum-tasti "drum|$LIB|0|keys|0"
shot editor-performance "perf-new"
shot editor-multi "multi-new|mixer|gm"
shot editor-master "master-new"
# Catalogo: prima si importano gli esempi, poi la schermata nella stessa cartella utente
cat_home="$(home)"
env HOME="$cat_home" XDG_DATA_HOME="$cat_home/d" XDG_CONFIG_HOME="$cat_home/c" QT_QPA_PLATFORM=offscreen \
    S90ES_UI_TEST="catalog-import|$EX" timeout 40 "$APP" > "$cat_home/import.out" 2>&1 || true
run "$cat_home" catalogo "page|3" 3000
run "$cat_home" catalogo-aggiungi "coll|add|$EX/FOLKIII 30U1.all|4" 3500
# MIDI Player
shot player "player|$SONG"
shot player-scaletta "player|$SONG|chainplay|9000" 2500
echo "Fatto."
