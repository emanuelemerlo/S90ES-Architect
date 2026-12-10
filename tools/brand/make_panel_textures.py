#!/usr/bin/env python3
"""Trame del pannello (app/resources/panel): grana della vernice opaca e venatura del legno delle fiancate.
Generate a caso con seme fisso, così si possono rigenerare uguali. Uso: python3 tools/brand/make_panel_textures.py"""
import pathlib, random
from PIL import Image, ImageFilter

OUT = pathlib.Path(__file__).resolve().parents[2] / 'app/resources/panel'
OUT.mkdir(parents=True, exist_ok=True)
rnd = random.Random(90)

# Grana: puntini chiari e scuri molto leggeri, ripetibile senza cuciture (256 × 256)
g = Image.new('RGBA', (256, 256), (0, 0, 0, 0))
px = g.load()
for y in range(256):
    for x in range(256):
        v = rnd.random()
        if v < 0.18:
            px[x, y] = (255, 255, 255, rnd.randint(6, 16))
        elif v > 0.80:
            px[x, y] = (0, 0, 0, rnd.randint(10, 26))
g.save(OUT / 'grain.png', optimize=True)

# Legno: venature verticali morbide su trasparente, da sovrapporre al bordeaux (64 × 512)
w = Image.new('L', (64, 512), 0)
wp = w.load()
cols = [rnd.random() for _ in range(64)]
for x in range(64):
    base = (cols[x] + cols[(x + 1) % 64] + cols[x - 1]) / 3
    for y in range(512):
        wave = 0.5 + 0.5 * __import__('math').sin(y / (18 + 40 * cols[x]) + x * 0.7)
        wp[x, y] = int(255 * min(1, base * 0.7 + wave * 0.3))
w = w.filter(ImageFilter.GaussianBlur(1.2))
wood = Image.new('RGBA', (64, 512), (0, 0, 0, 0))
wood.putalpha(w.point(lambda v: int(v * 0.22)))
wood.save(OUT / 'wood.png', optimize=True)
print('ok', OUT)
