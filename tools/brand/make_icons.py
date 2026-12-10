"""Set di icone S90ES Architect: SVG 24x24, tratto currentColor, accento lime."""
import sys
from pathlib import Path
out = Path(sys.argv[1])
A = "#C6F432"  # lime del marchio
HEAD = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="24" height="24" fill="none" stroke="currentColor" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">'
def key_row(x0, x1, y0, y1, step):
    # tasti bianchi come trattini verticali
    s = ""
    x = x0
    while x <= x1 + 1e-6:
        s += f'<path d="M{x:.2f} {y0}V{y1}" stroke-width="1"/>'
        x += step
    return s
I = {}
I["strumento"] = ("S90 ES", f'''
<rect x="1.5" y="7" width="21" height="10.5" rx="1.6"/>
<path d="M1.5 12.2H22.5"/>
{key_row(4.5, 19.5, 12.2, 17.5, 1.5)}
<rect x="9" y="8.6" width="6" height="2" rx=".4" fill="{A}" stroke="none"/>
<path d="M3.6 8.8V10.4M5.2 8.8V10.4M6.8 8.8V10.4" stroke-width="1.2"/>
<circle cx="18.3" cy="9.6" r="1.2" stroke-width="1.2"/>''')
I["voice"] = ("Voice", f'''
<path d="M2.5 12C4.5 5 7.5 5 9.5 12S14.5 19 16.5 12 19.5 7 21.5 9"/>
<circle cx="21.5" cy="9" r=".9" fill="{A}" stroke="none"/>''')
I["element"] = ("Element (1–4)", f'''
<rect x="3" y="3" width="8" height="8" rx="1.8" fill="{A}" stroke="{A}"/>
<rect x="13" y="3" width="8" height="8" rx="1.8"/>
<rect x="3" y="13" width="8" height="8" rx="1.8"/>
<rect x="13" y="13" width="8" height="8" rx="1.8"/>''')
I["performance"] = ("Performance", f'''
<path d="M3 7.5C5 4.5 7 4.5 9 7.5S13 10.5 15 7.5 19 4.5 21 7.5"/>
<path d="M3 12C5 9 7 9 9 12S13 15 15 12 19 9 21 12" stroke="{A}"/>
<path d="M3 16.5C5 13.5 7 13.5 9 16.5S13 19.5 15 16.5 19 13.5 21 16.5" opacity=".55"/>
<path d="M3 20.5H21" opacity=".35"/>''')
cells = ""
for r in range(4):
    for c in range(4):
        fill = A if (r, c) in ((0, 0), (1, 2), (2, 1), (3, 3)) else "none"
        st = A if fill != "none" else "currentColor"
        cells += f'<rect x="{3 + c * 4.7:.1f}" y="{3 + r * 4.7:.1f}" width="3.3" height="3.3" rx=".8" fill="{fill}" stroke="{st}" stroke-width="1.2"/>'
I["multi"] = ("Multi (16 parti)", cells)
I["master"] = ("Master (4 zone)", f'''
<rect x="2" y="13" width="20" height="8" rx="1.4"/>
{key_row(4.5, 19.5, 13, 21, 2.5)}
<path d="M2.5 5H8.5M10 7.5H15M15.5 5H21.5M6 10H18" stroke-width="2.2"/>
<path d="M10 7.5H15" stroke="{A}" stroke-width="2.2"/>''')
I["drum"] = ("Drum Kit", f'''
<ellipse cx="11" cy="11" rx="7.5" ry="2.6"/>
<path d="M3.5 11V17C3.5 18.5 7 19.6 11 19.6S18.5 18.5 18.5 17V11"/>
<path d="M6 13.4V18.6M11 13.6V19.6M16 13.4V18.6" stroke-width="1" opacity=".6"/>
<path d="M14 7.5L20.5 3" stroke="{A}"/><path d="M8.5 7.3L4 3.2"/>''')
I["arpeggio"] = ("Arpeggio", f'''
<path d="M3.5 19H7.5V15H11.5V11H15.5V7H20.5" opacity=".5"/>
<circle cx="5.5" cy="19" r="1.6" fill="currentColor" stroke="none"/>
<circle cx="9.5" cy="15" r="1.6" fill="currentColor" stroke="none"/>
<circle cx="13.5" cy="11" r="1.6" fill="currentColor" stroke="none"/>
<circle cx="18" cy="7" r="1.9" fill="{A}" stroke="none"/>''')
I["effetti"] = ("Effetti (Reverb, Chorus)", f'''
<circle cx="5" cy="12" r="1.7" fill="{A}" stroke="none"/>
<path d="M9 8.5A5 5 0 0 1 9 15.5"/>
<path d="M12.5 6A8.5 8.5 0 0 1 12.5 18" opacity=".7"/>
<path d="M16 3.5A12 12 0 0 1 16 20.5" opacity=".45"/>''')
I["onda"] = ("Waveform", f'''
<path d="M2.5 12H4.5M19.5 12H21.5"/>
<path d="M6 12V9M8 12V5.5M10 12V8M12 12V3.5M14 12V7M16 12V9.5M18 12V10.5" />
<path d="M6 12V15M8 12V18.5M10 12V16M12 12V20.5M14 12V17M16 12V14.5M18 12V13.5" stroke="{A}"/>''')
I["librarian"] = ("Librarian", f'''
<rect x="3" y="4" width="4" height="16" rx=".8"/>
<rect x="8.5" y="4" width="4" height="16" rx=".8"/>
<path d="M14.3 5.2L18.1 4.1L22 18.6L18.2 19.7Z"/>
<path d="M3 8H7M8.5 8H12.5" stroke="{A}"/>''')
I["catalogo"] = ("Catalogo suoni", f'''
<circle cx="10" cy="10" r="6.5"/>
<path d="M15 15L21 21" stroke-width="2"/>
<path d="M6.3 10C7.3 7.5 8.3 7.5 9.3 10S11.7 12.5 12.7 10 13.6 8.5 14 9" stroke="{A}"/>''')
I["banco"] = ("Banco USER", f'''
<rect x="3" y="3" width="18" height="18" rx="2"/>
<path d="M3 9H21M3 15H21M9 3V21M15 3V21" stroke-width="1" opacity=".55"/>
<rect x="10.2" y="10.2" width="3.6" height="3.6" rx=".6" fill="{A}" stroke="none"/>''')
I["player"] = ("MIDI Player", f'''
<circle cx="12" cy="12" r="9"/>
<path d="M10 8.2L16 12L10 15.8Z" fill="{A}" stroke="{A}"/>''')
I["scaletta"] = ("Scaletta", f'''
<path d="M9 6H21M9 12H21M9 18H21"/>
<path d="M3.5 5L4.8 4V8" stroke-width="1.3"/>
<path d="M3.5 10.6C3.5 9.4 6 9.4 6 10.6C6 11.6 3.5 12.6 3.5 14H6" stroke-width="1.3"/>
<path d="M3.5 16H6L4.6 17.4C6.3 17.4 6.3 20 4.6 20C4.1 20 3.7 19.8 3.5 19.5" stroke-width="1.3"/>
<circle cx="21" cy="12" r="1.3" fill="{A}" stroke="none"/>''')
I["formato0"] = ("Salva per lo strumento (Format 0)", f'''
<path d="M6 2.5H14L19 7.5V21.5H6Z"/>
<path d="M14 2.5V7.5H19"/>
<path d="M9.5 18V12.5L14.5 11.5V17" stroke="{A}"/>
<circle cx="8.5" cy="18" r="1.3" fill="{A}" stroke="none"/><circle cx="13.5" cy="17" r="1.3" fill="{A}" stroke="none"/>''')
I["midi"] = ("Porta MIDI", f'''
<circle cx="12" cy="12" r="9"/>
<path d="M10.5 3.3H13.5V5H10.5Z" fill="currentColor"/>
<circle cx="7" cy="12" r="1.1" fill="currentColor" stroke="none"/>
<circle cx="17" cy="12" r="1.1" fill="currentColor" stroke="none"/>
<circle cx="8.5" cy="15.5" r="1.1" fill="currentColor" stroke="none"/>
<circle cx="15.5" cy="15.5" r="1.1" fill="currentColor" stroke="none"/>
<circle cx="12" cy="17" r="1.1" fill="{A}" stroke="none"/>''')
I["usb"] = ("USB TO HOST", f'''
<path d="M12 21V4"/>
<path d="M9.5 6L12 2.8L14.5 6Z" fill="currentColor"/>
<path d="M12 15L7 11.5V9" /><rect x="5.6" y="6.6" width="2.8" height="2.8" rx=".4" fill="currentColor" stroke="none"/>
<path d="M12 12.5L17 9.5V7.5"/><circle cx="17" cy="6.5" r="1.5" fill="{A}" stroke="none"/>
<circle cx="12" cy="21" r="1.6" fill="currentColor" stroke="none"/>''')
I["invia"] = ("Invia allo strumento", f'''
<rect x="2" y="14" width="20" height="7" rx="1.4"/>
{key_row(5, 19, 17, 21, 2)}
<path d="M12 2.5V11M8.5 7.5L12 11L15.5 7.5" stroke="{A}" stroke-width="1.9"/>''')
I["ricevi"] = ("Ricevi dallo strumento", f'''
<rect x="2" y="14" width="20" height="7" rx="1.4"/>
{key_row(5, 19, 17, 21, 2)}
<path d="M12 11V2.5M8.5 6L12 2.5L15.5 6" stroke="{A}" stroke-width="1.9"/>''')
I["dial"] = ("Data dial", f'''
<circle cx="12" cy="12" r="8.5"/>
<circle cx="12" cy="12" r="5.5" opacity=".5"/>
<circle cx="15.2" cy="8.8" r="1.3" fill="{A}" stroke="none"/>
<path d="M12 1.5V2.8M22.5 12H21.2M12 22.5V21.2M1.5 12H2.8" stroke-width="1.2" opacity=".6"/>''')
I["slider"] = ("Slider", f'''
<path d="M6 3V21M12 3V21M18 3V21" opacity=".45"/>
<rect x="3.8" y="13" width="4.4" height="3" rx=".8" fill="currentColor" stroke="none"/>
<rect x="9.8" y="6" width="4.4" height="3" rx=".8" fill="{A}" stroke="none"/>
<rect x="15.8" y="10.5" width="4.4" height="3" rx=".8" fill="currentColor" stroke="none"/>''')
I["display"] = ("Display LCD", f'''
<rect x="2" y="5" width="20" height="14" rx="2"/>
<rect x="4.5" y="7.5" width="15" height="9" rx="1" fill="{A}" stroke="none" opacity=".9"/>
<path d="M6.5 10.5H13M6.5 13.5H16.5" stroke="#13260a" stroke-width="1.4"/>''')
I["simulatore"] = ("Simulatore", f'''
<rect x="1.5" y="7" width="21" height="10.5" rx="1.6" stroke-dasharray="2.2 2"/>
<path d="M1.5 12.2H22.5" opacity=".5"/>
<rect x="9" y="8.6" width="6" height="2" rx=".4" fill="{A}" stroke="none" opacity=".7"/>''')
I["plg"] = ("Scheda PLG", f'''
<rect x="3" y="4" width="18" height="12" rx="1.2"/>
<rect x="7" y="7" width="6" height="6" rx=".6" fill="{A}" stroke="none"/>
<path d="M15.5 8H18M15.5 11H18" stroke-width="1.2"/>
<path d="M5 16V20M8 16V20M11 16V20M14 16V20M17 16V20M19.5 16V20" stroke-width="1.2"/>''')
I["store"] = ("Store (memoria)", f'''
<path d="M4 4H17L20 7V20H4Z"/>
<rect x="7.5" y="4" width="8" height="5" rx=".5"/>
<rect x="7" y="13" width="10" height="7" rx=".8" fill="{A}" stroke="{A}"/>''')
I["confronta"] = ("Compare (A/B)", f'''
<rect x="2.5" y="5" width="8.5" height="14" rx="1.6"/>
<rect x="13" y="5" width="8.5" height="14" rx="1.6" stroke="{A}"/>
<path d="M5.2 14.5L6.75 9.5L8.3 14.5M5.8 12.8H7.7" stroke-width="1.2"/>
<path d="M15.7 9.5V14.5H17.6C19.1 14.5 19.1 12 17.6 12H15.7M15.7 12H17.3C18.6 12 18.6 9.5 17.3 9.5H15.7" stroke="{A}" stroke-width="1.2"/>''')
for k, (title, body) in I.items():
    (out / f"{k}.svg").write_text(f"{HEAD}<title>{title}</title>{body}</svg>\n", encoding="utf-8")
import json
(out / "icone.json").write_text(json.dumps({k: v[0] for k, v in I.items()}, ensure_ascii=False, indent=1), encoding="utf-8")
# Variante per fondi chiari: accento oliva più scuro
light = out / "chiaro"
light.mkdir(exist_ok=True)
for f in out.glob("*.svg"):
    (light / f.name).write_text(f.read_text(encoding="utf-8").replace(A, "#5E8A00"), encoding="utf-8")
# Variante per l'app (tema scuro): il tratto prende il colore del testo, perché Qt non risolve
# currentColor; l'app ne cambia solo l'opacità (scheda attiva o no)
if len(sys.argv) > 2:
    app = Path(sys.argv[2])
    app.mkdir(parents=True, exist_ok=True)
    for f in out.glob("*.svg"):
        (app / f.name).write_text(f.read_text(encoding="utf-8").replace("currentColor", "#E8EAED"), encoding="utf-8")
    # tratto scuro per i pulsanti principali (fondo azzurro)
    (app / "scuro").mkdir(exist_ok=True)
    for f in out.glob("*.svg"):
        (app / "scuro" / f.name).write_text(f.read_text(encoding="utf-8").replace("currentColor", "#0D1A22"), encoding="utf-8")
print(len(I))
