"""Brano dimostrativo per le schermate del manuale: 8 misure originali, 4 parti con nomi e
programmi GM (piano, basso, pad, batteria sul canale 10). Uso: brano_demo.py <file .mid>"""
import struct
import sys


def var(n):
    b = [n & 0x7F]
    while n > 0x7F:
        n >>= 7
        b.insert(0, (n & 0x7F) | 0x80)
    return bytes(b)


def track(name, events):
    events = sorted(events, key=lambda e: e[0])
    data, last = bytearray(), 0
    data += var(0) + b"\xff\x03" + var(len(name)) + name.encode()
    for t, msg in events:
        data += var(t - last) + bytes(msg)
        last = t
    data += var(0) + b"\xff\x2f\x00"
    return b"MTrk" + struct.pack(">I", len(data)) + data


Q = 480
chords = [[57, 60, 64], [53, 57, 60], [48, 52, 55], [55, 59, 62]] * 2  # la-, fa, do, sol
cond = [(0, [0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20]), (0, [0xFF, 0x58, 0x04, 4, 2, 24, 8])]
piano, bass, pad, drums = [], [], [], []
for ch, prog, lst in ((0, 0, piano), (1, 33, bass), (2, 89, pad)):
    lst += [(0, [0xB0 | ch, 0, 0]), (0, [0xC0 | ch, prog]), (0, [0xB0 | ch, 7, 100])]
for bar, ch in enumerate(chords):
    t0 = bar * 4 * Q
    for beat in range(4):
        for n in ch:
            piano += [(t0 + beat * Q, [0x90, n + 12, 80]), (t0 + beat * Q + Q - 40, [0x80, n + 12, 0])]
    bass += [(t0, [0x91, ch[0] - 12, 100]), (t0 + 2 * Q - 20, [0x81, ch[0] - 12, 0]),
             (t0 + 2 * Q, [0x91, ch[0] - 5, 90]), (t0 + 4 * Q - 20, [0x81, ch[0] - 5, 0])]
    for n in ch:
        pad += [(t0, [0x92, n, 60]), (t0 + 4 * Q - 10, [0x82, n, 0])]
    for beat in range(4):
        tb = t0 + beat * Q
        drums += [(tb, [0x99, 42, 70]), (tb + 60, [0x89, 42, 0])]
        drums += [(tb, [0x99, 36 if beat % 2 == 0 else 38, 100]), (tb + 60, [0x89, 36 if beat % 2 == 0 else 38, 0])]
f = b"MThd" + struct.pack(">IHHH", 6, 1, 5, Q)
EN = len(sys.argv) > 2 and sys.argv[2] == "en"
n = ("Conductor", "Piano", "Bass", "Pad", "Drums") if EN else ("Conduttore", "Piano", "Basso", "Pad", "Batteria")
f += track(n[0], cond) + track(n[1], piano) + track(n[2], bass) + track(n[3], pad) + track(n[4], drums)
open(sys.argv[1], "wb").write(f)
