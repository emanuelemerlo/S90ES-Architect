"""Legge una Total Library di ES Tools (.all) e ne descrive il contenuto.

Uso:
    python3 -I esall_inspect.py <file.all> [...]

Struttura ricostruita (vedi docs/Formati/README.md):
  stringa MFC con il modello (1 byte di lunghezza + testo, es. "S90 ES")
  ripetuto per ogni banco, fino alla fine del file:
    1 byte   codice banco (come "mm" della Bulk Control: 08 USER1, 09 USER2, 28 Drum USER,
             18-1A PLG1-3, 40 Performance, 41 Multi; 7F per i Master)
    1 byte   secondo codice (3F, oppure 7F per i Master)
    4 byte   numero di posizioni, little-endian
    per ogni posizione:
      4 byte   lunghezza, little-endian (0 = posizione vuota)
      n byte   messaggi SysEx completi (F0 ... F7) dell'oggetto
      stringa MFC, vuota nei file esaminati (ipotesi: commento)
"""
import re
import struct
import sys
from collections import Counter

BANKS = {0x08: "Voice USER1", 0x09: "Voice USER2", 0x28: "Drum USER", 0x18: "PLG1 USER", 0x19: "PLG2 USER",
         0x1A: "PLG3 USER", 0x40: "Performance", 0x41: "Multi", 0x7F: "Master"}


def mfc_string(b, o):
    n = b[o]
    if n == 0xFF:  # stringhe lunghe: 0xFF + lunghezza a 16 bit
        n = struct.unpack("<H", b[o + 1:o + 3])[0]
        return b[o + 3:o + 3 + n].decode("latin-1"), o + 3 + n
    return b[o + 1:o + 1 + n].decode("latin-1"), o + 1 + n


def read_all(path):
    b = open(path, "rb").read()
    model, o = mfc_string(b, 0)
    banks = []
    while o < len(b):
        code, code2 = b[o], b[o + 1]
        count = struct.unpack("<I", b[o + 2:o + 6])[0]
        o += 6
        patches = []
        for _ in range(count):
            n = struct.unpack("<I", b[o:o + 4])[0]
            sysex = b[o + 4:o + 4 + n]
            o += 4 + n
            if n and not (sysex[:1] == b"\xf0" and sysex[-1:] == b"\xf7"):
                raise ValueError(f"record non SysEx a {o:#x}")
            comment, o = mfc_string(b, o)
            patches.append((sysex, comment))
        banks.append((code, code2, patches))
    return model, banks, o == len(b)


def voice_name(sysex):
    # primo messaggio: Bulk Dump del blocco Extra (indirizzo xx 70 00), nome nei primi 10 byte di dati
    m = re.match(rb"\xf0\x43\x00\x7f\x01..(...)(.{10})", sysex, re.S)
    return m.group(2).decode("latin-1").rstrip() if m and m.group(1)[1] == 0x70 else ""


if __name__ == "__main__":
    for p in sys.argv[1:]:
        model, banks, complete = read_all(p)
        print(f"== {p.split('/')[-1]}  modello={model}  letto per intero={complete}")
        for code, code2, patches in banks:
            used = [s for s, _ in patches if s]
            areas = Counter(s[7] for s in used)
            names = [voice_name(s) for s in used[:3]]
            comments = sum(1 for _, c in patches if c)
            print(f"   {BANKS.get(code, hex(code)):12s} {len(used):3d}/{len(patches):3d} usate, "
                  f"indirizzi {sorted(hex(a) for a in areas)}, commenti {comments}  es. {', '.join(n for n in names if n)}")
