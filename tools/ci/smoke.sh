#!/usr/bin/env bash
# Prova di avvio dell'app senza finestra (CI): ogni scheda e le finestre principali si aprono,
# l'app salva una schermata ed esce; un errore QML (TypeError, tipo sconosciuto…) fa fallire la prova.
# Uso: tools/ci/smoke.sh <eseguibile> [cartella delle schermate]
set -uo pipefail
APP="$1"; OUT="${2:-$(mktemp -d)}"; mkdir -p "$OUT"
HOME_DIR="$(mktemp -d)"; mkdir -p "$HOME_DIR/c/S90ES Architect"
printf '[midi]\nin=S90 ES Simulator\nout=S90 ES Simulator\n[ui]\nlanguage=en\nsplash=false\n[app]\nlicenseNotice=true\n[editor]\ntable\\voice=true\ntable\\multi=true\ntable\\master=true\n' \
    > "$HOME_DIR/c/S90ES Architect/S90ES Architect.conf"
# Su Windows e macOS QSettings non legge quel file (registro, plist): con S90ES_TEST_SETTINGS l'app usa un
# .ini nella stessa cartella su ogni sistema (24/12/2026)
cp "$HOME_DIR/c/S90ES Architect/S90ES Architect.conf" "$HOME_DIR/c/S90ES Architect/S90ES Architect.ini"
# Limite di tempo per ogni avvio: `timeout` (Linux, Git Bash su Windows), `gtimeout` (coreutils su
# macOS) o, se mancano tutti e due come sulle macchine macOS di GitHub, perl con alarm
if command -v timeout > /dev/null; then limit() { timeout "$@"; }
elif command -v gtimeout > /dev/null; then limit() { gtimeout "$@"; }
else limit() { local s="$1"; shift; perl -e 'alarm shift; exec { $ARGV[0] } @ARGV or exit 127' "$s" "$@"; }
fi
fail=0
tests=("coverage" "page|0" "page|1" "page|1|goal:space" "page|2" "page|3" "page|4" "about" "bug" "license" "instr|all" "monitor" "conn|820" "voice-new|goal:time|0" "multi-new|goal:time|0|tableopen|1|0" "master-new|goal:zones|0" "multi-new|goal:space|0|insw")
# Ricollegamento col simulatore, su ogni sistema: prima falliva su Windows e macOS perché lì l'app non
# leggeva le impostazioni della prova e partiva senza porte scelte (ora S90ES_TEST_SETTINGS)
tests+=("conn|replug")
for t in "${tests[@]}"; do
    name="$(echo "$t" | tr '|:' '__')"
    # in una subshell: limit è una funzione, env non la vede
    ( export HOME="$HOME_DIR" XDG_CONFIG_HOME="$HOME_DIR/c" XDG_DATA_HOME="$HOME_DIR/d" QT_QPA_PLATFORM=offscreen \
             S90ES_TEST_SETTINGS="$HOME_DIR/c" \
             S90ES_UI_TEST="$t" S90ES_SCREENSHOT="$OUT/$name.png"
      # lo strumento simulato si spegne e si riaccende: serve il tempo di ricollegarsi
      # (l'attesa conta dall'avvio dell'app: sul runner Windows l'avvio da solo prende parecchi secondi)
      [ "$t" = "conn|replug" ] && export S90ES_SCREENSHOT_DELAY=35000
      limit 90 "$APP" ) > "$OUT/$name.log" 2>&1
    code=$?
    if [ $code -ne 0 ] || [ ! -f "$OUT/$name.png" ]; then
        echo "::error::$t: exit $code, screenshot missing"; cat "$OUT/$name.log"; fail=1; continue
    fi
    if grep -E "TypeError|ReferenceError|is not a type|Cannot assign|Unable to assign|failed to load component|polish\(\) loop" "$OUT/$name.log"; then
        echo "::error::$t: QML errors"; fail=1; continue
    fi
    # Insertion Part Sw: nove richieste, otto accese (il limite dello strumento)
    if [ "$t" = "multi-new|goal:space|0|insw" ] && grep -q "INSW" "$OUT/$name.log" && ! grep -q "INSW on 8" "$OUT/$name.log"; then
        echo "::error::$t: Insertion Part Sw does not stop at eight parts"; grep "INSW" "$OUT/$name.log"; fail=1; continue
    fi
    if [ "$t" = "coverage" ] && grep -q "UNCOVERED" "$OUT/$name.log"; then
        echo "::error::$t: parameter groups that no area shows"; grep "UNCOVERED" "$OUT/$name.log"; fail=1; continue
    fi
    # su Windows i console.log non arrivano qui: lì conta il codice di uscita (3 se non si ricollega)
    if [ "$t" = "conn|replug" ] && grep -q "REPLUG" "$OUT/$name.log" && ! grep -q "REPLUG back true" "$OUT/$name.log"; then
        echo "::error::$t: the app did not reconnect after the instrument came back"; fail=1; continue
    fi
    echo "ok  $t"
done
exit $fail
