#!/usr/bin/env python3
"""Logo e icone di S90ES Architect (concetto M: due semicerchi e un'onda che li attraversa; nero, lime e oro).

Genera in app/resources/brand/:
  icon.svg, symbol.svg      simbolo vettoriale (senza alone): taglio dell'icona e della firma
  icon_<n>.png             icona dell'app, da 16 a 1024 pixel
  s90es_architect.ico      Windows (PNG dentro l'ICO)
  s90es_architect.icns     macOS
  symbol_glow.png          simbolo con l'alone, sfondo trasparente (splash, Informazioni)
  splash_bg.jpg            fondo dello splash: nero con l'alone lime della brochure

Serve Chrome con Playwright (python3 -m pip install playwright). Avvio: python3 tools/brand/make_brand.py
"""
import io, math, pathlib, struct, sys
from playwright.sync_api import sync_playwright
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / 'app/resources/brand'
CHROME = '/usr/bin/google-chrome'


def path_d(pts):
    return 'M' + ' L'.join(f'{x:.1f} {y:.1f}' for x, y in pts)


def wave(x0, x1, y=200, amp=88, cycles=2.25, start=0.22, span=0.56, n=240):
    """Onda simmetrica: piatta ai lati, cresce e cala al centro."""
    pts = []
    for i in range(n):
        t = i / (n - 1)
        x = x0 + (x1 - x0) * t
        u = (t - start) / span
        yy = y
        if 0 < u < 1:
            yy = y - amp * (math.sin(math.pi * u) ** 1.3) * math.sin(2 * math.pi * cycles * u)
        pts.append((x, yy))
    return pts


def symbol_svg(size, stroke=14, wv=12, glow=0, uid='s', reach=0, gap=18, fade=True):
    """Concetto M: due semicerchi (oro e lime) con un'onda che li attraversa nel mezzo.
    reach: quanto le code escono oltre l'anello (0 = icona, 40 = firma); le code sfumano nel nero.
    size è l'altezza; con reach la larghezza cresce in proporzione."""
    cx = cy = 200
    r = 150

    def pt(a):
        a = math.radians(a)
        return cx + r * math.cos(a), cy + r * math.sin(a)
    ax, ay = pt(180 + gap)
    bx, by = pt(360 - gap)
    top = f'M{ax:.1f} {ay:.1f} A{r} {r} 0 0 1 {bx:.1f} {by:.1f}'
    c1x, c1y = pt(gap)
    c2x, c2y = pt(180 - gap)
    bot = f'M{c1x:.1f} {c1y:.1f} A{r} {r} 0 0 1 {c2x:.1f} {c2y:.1f}'
    x0, x1 = 50 - reach, 350 + reach
    w = 400 + 2 * reach
    # l'inviluppo dell'onda resta dentro l'anello, qualunque sia reach
    start = 0.22 + reach / w * 0.5
    span = 0.56 * 300 / (300 + 2 * reach)
    o = '0' if fade else '1'
    flt = (f'<filter id="gl{uid}" x="-30%" y="-30%" width="160%" height="160%"><feGaussianBlur stdDeviation="{glow}" result="b"/>'
           f'<feMerge><feMergeNode in="b"/><feMergeNode in="SourceGraphic"/></feMerge></filter>') if glow else ''
    g = f' filter="url(#gl{uid})"' if glow else ''
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size * w / 400:.0f}" height="{size}" viewBox="{-reach} 0 {w} 400">
<defs>
<linearGradient id="tg{uid}" gradientUnits="userSpaceOnUse" x1="50" y1="0" x2="350" y2="0"><stop offset="0" stop-color="#E9B949"/><stop offset="0.5" stop-color="#C6F432"/><stop offset="1" stop-color="#EFFF9A"/></linearGradient>
<linearGradient id="bg{uid}" gradientUnits="userSpaceOnUse" x1="50" y1="0" x2="350" y2="0"><stop offset="0" stop-color="#EFFF9A"/><stop offset="0.5" stop-color="#C6F432"/><stop offset="1" stop-color="#E9B949"/></linearGradient>
<linearGradient id="wg{uid}" gradientUnits="userSpaceOnUse" x1="{x0}" y1="0" x2="{x1}" y2="0"><stop offset="0" stop-color="#FF8A1E" stop-opacity="{o}"/><stop offset="0.14" stop-color="#F2C14E"/><stop offset="0.5" stop-color="#B8F02A"/><stop offset="0.86" stop-color="#F2C14E"/><stop offset="1" stop-color="#FF8A1E" stop-opacity="{o}"/></linearGradient>
{flt}</defs>
<g{g}>
<path d="{top}" fill="none" stroke="url(#tg{uid})" stroke-width="{stroke}" stroke-linecap="round"/>
<path d="{bot}" fill="none" stroke="url(#bg{uid})" stroke-width="{stroke}" stroke-linecap="round"/>
<path d="{path_d(wave(x0, x1, start=start, span=span))}" fill="none" stroke="url(#wg{uid})" stroke-width="{wv}" stroke-linecap="round" stroke-linejoin="round"/>
</g>
</svg>'''


def tile_html(s):
    # Sotto i 64 pixel tratti più spessi e niente alone, perché resti leggibile
    small = s <= 48
    stroke, wv = (26, 24) if small else (18, 15) if s <= 64 else (16, 13)
    glow = 0 if small else 6
    # Icona: il taglio compatto (l'onda resta nell'anello); sotto i 64 pixel le code non sfumano
    inner = symbol_svg(int(s * 0.82), stroke, wv, glow, fade=not small)
    return f'''<!doctype html><html><body style="margin:0;background:transparent">
<div style="width:{s}px;height:{s}px;border-radius:{s * 0.225:.2f}px;background:radial-gradient(circle at 30% 85%, #2E3A08 0%, #0A0C04 55%, #000 80%);
display:flex;align-items:center;justify-content:center;box-shadow:inset 0 0 0 {max(1, s // 128)}px rgba(198,244,50,0.18)">{inner}</div></body></html>'''


def aura_html(w, h):
    return f'''<!doctype html><html><body style="margin:0;background:#000">
<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}">
<defs>
<linearGradient id="au" x1="0" y1="1" x2="1" y2="0"><stop offset="0" stop-color="#C6F432" stop-opacity="0"/><stop offset="0.35" stop-color="#C6F432" stop-opacity="0.55"/><stop offset="0.7" stop-color="#F2E36B" stop-opacity="0.35"/><stop offset="1" stop-color="#F2C14E" stop-opacity="0"/></linearGradient>
<filter id="af" x="-20%" y="-50%" width="140%" height="200%"><feGaussianBlur stdDeviation="{w * 0.04:.0f}"/></filter>
<filter id="af2" x="-20%" y="-50%" width="140%" height="200%"><feGaussianBlur stdDeviation="{w * 0.006:.0f}"/></filter>
</defs>
<path d="M-60 {h * 0.95:.0f} C {w * 0.25:.0f} {h * 0.62:.0f}, {w * 0.55:.0f} {h * 0.78:.0f}, {w + 60} {h * 0.18:.0f}" stroke="url(#au)" stroke-width="{w * 0.12:.0f}" fill="none" filter="url(#af)"/>
<path d="M-60 {h * 0.98:.0f} C {w * 0.25:.0f} {h * 0.66:.0f}, {w * 0.55:.0f} {h * 0.82:.0f}, {w + 60} {h * 0.22:.0f}" stroke="#EFFF9A" stroke-opacity="0.55" stroke-width="{w * 0.003:.1f}" fill="none" filter="url(#af2)"/>
</svg></body></html>'''


def write_ico(pngs, path):
    sizes = sorted(pngs)
    head = struct.pack('<HHH', 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries, data = b'', b''
    for s in sizes:
        b = pngs[s]
        entries += struct.pack('<BBBBHHII', s % 256, s % 256, 0, 0, 1, 32, len(b), offset + len(data))
        data += b
    path.write_bytes(head + entries + data)


def write_icns(pngs, path):
    kinds = [('icp4', 16), ('icp5', 32), ('icp6', 64), ('ic07', 128), ('ic08', 256), ('ic09', 512), ('ic10', 1024),
             ('ic11', 32), ('ic12', 64), ('ic13', 256), ('ic14', 512)]
    body = b''.join(k.encode() + struct.pack('>I', 8 + len(pngs[s])) + pngs[s] for k, s in kinds)
    path.write_bytes(b'icns' + struct.pack('>I', 8 + len(body)) + body)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'icon.svg').write_text(symbol_svg(512))
    (OUT / 'symbol.svg').write_text(symbol_svg(512, reach=40))
    sizes = [16, 24, 32, 48, 64, 128, 256, 512, 1024]
    pngs = {}
    with sync_playwright() as p:
        b = p.chromium.launch(executable_path=CHROME)
        for s in sizes:
            pg = b.new_page(viewport={'width': s, 'height': s})
            pg.set_content(tile_html(s))
            raw = pg.screenshot(omit_background=True)
            img = Image.open(io.BytesIO(raw)).convert('RGBA')
            buf = io.BytesIO()
            img.save(buf, 'PNG', optimize=True)
            pngs[s] = buf.getvalue()
            (OUT / f'icon_{s}.png').write_bytes(pngs[s])
            pg.close()
        # Simbolo con l'alone, trasparente
        # Simbolo della firma (code che escono ai lati), con l'alone, trasparente: 614 × 512
        pg = b.new_page(viewport={'width': 614, 'height': 512})
        pg.set_content('<!doctype html><html><body style="margin:0;background:transparent">' + symbol_svg(512, 14, 12, 7, reach=40) + '</body></html>')
        Image.open(io.BytesIO(pg.screenshot(omit_background=True))).save(OUT / 'symbol_glow.png', optimize=True)
        pg.close()
        # Fondo dello splash
        pg = b.new_page(viewport={'width': 1600, 'height': 1000})
        pg.set_content(aura_html(1600, 1000))
        Image.open(io.BytesIO(pg.screenshot())).convert('RGB').save(OUT / 'splash_bg.jpg', quality=88, optimize=True, progressive=True)
        b.close()
    write_ico({s: pngs[s] for s in (16, 24, 32, 48, 64, 128, 256)}, OUT / 's90es_architect.ico')
    write_icns(pngs, OUT / 's90es_architect.icns')
    print('ok', OUT)


if __name__ == '__main__':
    sys.exit(main())
