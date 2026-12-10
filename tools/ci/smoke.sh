#!/usr/bin/env bash
# Prova di avvio dell'app senza finestra (CI): ogni scheda e le finestre principali si aprono,
# l'app salva una schermata ed esce; un errore QML (TypeError, tipo sconosciuto…) fa fallire la prova.
# Uso: tools/ci/smoke.sh <eseguibile> [cartella delle schermate]
set -uo pipefail
APP="$1"; OUT="${2:-$(mktemp -d)}"; mkdir -p "$OUT"
HOME_DIR="$(mktemp -d)"; mkdir -p "$HOME_DIR/c/S90ES Architect"
printf '[midi]\nin=S90 ES Simulator\nout=S90 ES Simulator\n[ui]\nlanguage=en\nsplash=false\n[app]\nlicenseNotice=true\n' \
    > "$HOME_DIR/c/S90ES Architect/S90ES Architect.conf"
fail=0
for t in "page|0" "page|1" "page|2" "page|3" "page|4" "about" "bug" "license" "instr|all" "monitor" "conn|820"; do
    name="$(echo "$t" | tr '|' '_')"
    env HOME="$HOME_DIR" XDG_CONFIG_HOME="$HOME_DIR/c" XDG_DATA_HOME="$HOME_DIR/d" QT_QPA_PLATFORM=offscreen \
        S90ES_UI_TEST="$t" S90ES_SCREENSHOT="$OUT/$name.png" timeout 90 "$APP" > "$OUT/$name.log" 2>&1
    code=$?
    if [ $code -ne 0 ] || [ ! -f "$OUT/$name.png" ]; then
        echo "::error::$t: exit $code, screenshot missing"; cat "$OUT/$name.log"; fail=1; continue
    fi
    if grep -E "TypeError|ReferenceError|is not a type|Cannot assign|Unable to assign|failed to load component" "$OUT/$name.log"; then
        echo "::error::$t: QML errors"; fail=1; continue
    fi
    echo "ok  $t"
done
exit $fail
