"""Legge i file nativi Yamaha della famiglia Motif ES / S90 ES (contenitore YSFC) e ne descrive il contenuto.

Uso:
    python3 -I ysfc_inspect.py <file> [<file> ...]

Struttura ricostruita (vedi docs/Formati/README.md):
  0x000  16 byte  identificativo modello + tipo file, ASCII (es. "A0745 ALL", " 8E24 VCE EDITOR")
  0x010  16 byte  versione ASCII ("Ver 01.00")
  0x030   4 byte  "YSFC"
  0x080  directory: coppie (tag 4 byte, offset 4 byte big-endian), fino a 0x200
  ogni blocco: tag (4), lunghezza totale (4, BE, intestazione inclusa), 24 byte 0xFF, contenuto
  blocchi E*** = indici (32 byte per voce: nome, banco, numero, dimensione dati, offset del record)
  blocchi D*** = dati: tabella di record da 32 byte (id, offset dei dati), poi i dati
  i dati di ogni oggetto sono i payload dei Bulk Dump concatenati nell'ordine della Data List.
"""
import struct
import sys

MODELS = {
    "A0745": "Motif ES", " 8E24": "S90 ES", " 8E57": "Motif ES (variante)", "A0793": "Motif Rack ES",
    "A0682": "S90", "A0636": "Motif", "A0728": "Motif Rack",
}

# Dimensioni attese (byte) dei dati di un oggetto, sommando i blocchi della Data List.
# Voce normale: parte comune 312 byte + 4 Element; l'Element occupa 159 byte nei file Motif ES
# e 161 nei file S90 ES: Half Damper Switch (41 xx 1D) e AEG Sustain Time (41 xx 3E).
# Drum kit: parte comune 265 byte + 96 posizioni tasto da 50 byte (l'S90ES ne usa 73, C0-C6).
EXPECTED = {
    "DNVC": {312 + 4 * 159, 312 + 4 * 161},   # 948 Motif ES, 956 S90 ES
    "DDVC": {265 + 96 * 50},                  # 5065
    "DPVC": {82 + 13 + 36 + 37 + 34 + 34 + 10 + 35 + 68},  # 349
    "DPFM": {365 + 4 * 58 + 3 * 58 + 5 * 8},  # 811
    "DMST": {19 + 4 * 16},                    # 83
}


def read_chunks(b):
    chunks, o = [], 0x80
    while o < 0x200:
        tag = b[o:o + 4]
        if tag in (b"\x00" * 4, b"\xff" * 4) or not tag.strip(b"\x00"):
            break
        off = struct.unpack(">I", b[o + 4:o + 8])[0]
        length = struct.unpack(">I", b[off + 4:off + 8])[0] if off + 8 <= len(b) else 0
        chunks.append((tag.decode("latin-1"), off, length))
        o += 8
    return chunks


def entries(b, off, length):
    """Voci di un blocco indice E***: 32 byte ciascuna dopo l'intestazione."""
    out = []
    for p in range(off + 32, off + length, 32):
        e = b[p:p + 32]
        if e[:4] == b"\xff\xff\xff\xff":
            continue
        name = e[:16].split(b"\x00")[0].decode("latin-1").rstrip()
        bank, number = e[17], e[19]
        size, rec = struct.unpack(">II", e[20:28])
        out.append({"name": name, "bank": bank, "number": number, "size": size, "record": rec})
    return out


def inspect(path):
    b = open(path, "rb").read()
    ident, kind = b[:5].decode("latin-1"), b[5:16].decode("latin-1").strip()
    print(f"== {path.split('/')[-1]}  {len(b)} byte  modello={MODELS.get(ident, ident)}  tipo={kind}")
    if b[0x30:0x34] != b"YSFC":
        print("   non è un contenitore YSFC")
        return
    chunks = {t: (o, n) for t, o, n in read_chunks(b)}
    for tag, (off, length) in chunks.items():
        if not tag.startswith("E") or tag in ("EROT",):
            continue
        es = entries(b, off, length)
        if not es:
            continue
        data = "D" + tag[1:]
        sizes = sorted({e["size"] for e in es})
        check = ""
        if data in EXPECTED:
            check = "OK" if set(sizes) <= EXPECTED[data] else f"atteso {sorted(EXPECTED[data])}"
        banks = sorted({e["bank"] for e in es})
        sample = ", ".join(e["name"] for e in es[:3])
        print(f"   {tag}: {len(es):3d} oggetti, banchi {banks}, dimensione dati {sizes} {check}  es. {sample}")
        if data in chunks:
            doff = chunks[data][0]
            e0 = es[0]
            rec = b[doff + e0["record"]:doff + e0["record"] + 32]
            dpos = struct.unpack(">I", rec[8:12])[0]
            head = b[doff + dpos:doff + dpos + 10].decode("latin-1")
            if head.strip() and head.rstrip() != e0["name"][:10].rstrip():
                print(f"      attenzione: il nome nei dati ({head!r}) non coincide con l'indice")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        inspect(p)
