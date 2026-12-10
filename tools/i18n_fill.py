"""Completa il catalogo italiano app/i18n/s90es_it.ts.

1. aggiunge il contesto "core" con i modelli inglesi dei messaggi del nucleo (nucleo/src/message.cpp);
2. inserisce le traduzioni di app/i18n/it.py;
3. segnala i testi ancora senza traduzione.

Uso, dalla radice del repository, dopo il target <app>_lupdate:  python tools/i18n_fill.py
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "app" / "i18n"))
from it import IT  # noqa: E402

ts_path = root / "app" / "i18n" / "s90es_it.ts"
core = re.findall(r'\{"[a-z0-9_.]+", "((?:[^"\\]|\\.)*)"\}', (root / "nucleo" / "src" / "message.cpp").read_text(encoding="utf-8"))

tree = ET.parse(ts_path)
ts = tree.getroot()
ts.set("language", "it_IT")
ctx = next((c for c in ts.findall("context") if c.findtext("name") == "core"), None)
if ctx is None:
    ctx = ET.SubElement(ts, "context")
    ET.SubElement(ctx, "name").text = "core"
have = {m.findtext("source") for m in ctx.findall("message")}
for src in core:
    if src not in have:
        m = ET.SubElement(ctx, "message")
        ET.SubElement(m, "source").text = src
        ET.SubElement(m, "translation", {"type": "unfinished"})

missing = []
for m in ts.iter("message"):
    src = m.findtext("source")
    tr = m.find("translation")
    forms = tr.findall("numerusform")
    if src in IT:
        value = IT[src]
        if forms:  # plurali (%n): in it.py una coppia (singolare, plurale)
            pair = value if isinstance(value, (tuple, list)) else (value, value)
            for f, text in zip(forms, pair):
                f.text = text
        else:
            tr.text = value
        tr.attrib.pop("type", None)
    elif tr.get("type") not in ("vanished", "obsolete") and (
            tr.get("type") == "unfinished" or (not tr.text and not any(f.text for f in forms))):
        missing.append(src)  # anche le proposte di lupdate («unfinished» con testo) vanno messe in it.py

ET.indent(tree)
body = ET.tostring(ts, encoding="unicode")
ts_path.write_text('<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n' + body + "\n", encoding="utf-8")
print(f"{ts_path.name}: {len(core)} messaggi del nucleo; senza traduzione: {len(missing)}")
for s in missing:
    print("  -", s)
sys.exit(1 if missing else 0)
