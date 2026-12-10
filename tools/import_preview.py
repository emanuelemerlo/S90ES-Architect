"""Prototipo dell'anteprima di importazione per pacchetti (spec 03, ARC-70...79).

Scansiona ricorsivamente una cartella, raggruppa i file in "pacchetti" (una libreria
con le sue varianti per modello e i documenti allegati) e propone, per ogni pacchetto,
quale file importare in base alla priorita: nativo S90ES > adattabile > non compatibile.

Uso: python3 -I tools/import_preview.py <cartella>
Legge solo i file, non scrive nulla.
"""
import hashlib
import os
import re
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scan_collection as sc  # noqa: E402

# Nomi di cartella che indicano una variante per modello o un formato, non una libreria.
# Sotto il primo livello, una cartella che nomina un modello o un formato e' una variante
# della libreria (es. "MO6_MO8_Mystic", "VoiceEditor MOTIF ES", "AllFile"), non un pacchetto.
VERSION_TOKEN = re.compile(
    r"(s90[ _]?es|motif[ _-]?(rack[ _-]?)?es|rack[ _-]?es|mo6|mo8|(^|[ _])mo($|[ _])|"
    r"all ?files?|voice ?ed|card|editor)", re.I)
DOC_EXT = {".PDF", ".TXT", ".DOC", ".RTF", ".JPG", ".JPEG", ".PNG", ".HTM", ".HTML"}
OPTIONAL_EXT = {".MID", ".WAV"}


def package_root(rel_dir):
    """Risale le cartelle finche il nome non e piu una variante per modello."""
    parts = [p for p in rel_dir.split(os.sep) if p]
    while len(parts) > 1 and VERSION_TOKEN.search(parts[-1]):
        parts.pop()
    # "Pop Xpanded/Pop Xpanded" -> "Pop Xpanded"
    out = []
    for p in parts:
        if not out or out[-1].lower() != p.lower():
            out.append(p)
    return os.sep.join(out)


def base_name(name):
    stem = os.path.splitext(name)[0]
    return re.sub(r"[\s_\-]*(s90 ?es|motif ?es|mo|rack ?es|v?\d+(\.\d+)*)$", "", stem, flags=re.I).strip() or stem


def main(root):
    packages = defaultdict(lambda: {"libs": [], "docs": {}, "optional": [], "other": []})
    for d, _, names in os.walk(root):
        rel = os.path.relpath(d, root)
        rel = "" if rel == "." else rel
        for n in sorted(names):
            p = os.path.join(d, n)
            ext = os.path.splitext(n)[1].upper()
            key = package_root(rel) or base_name(n)  # file sciolti in radice: per nome base
            pk = packages[key]
            b = open(p, "rb").read()
            if ext in DOC_EXT:
                pk["docs"].setdefault(hashlib.sha1(b).hexdigest(), os.path.join(rel, n))
                continue
            if ext in OPTIONAL_EXT:
                pk["optional"].append(os.path.join(rel, n))
                continue
            cls, desc, model, voices = sc.classify(p, b)
            keys = [sc.sound_key(v) for _, v in voices]
            # Le librerie PLG lasciano le voci normali di fabbrica: contano anche PLG e drum kit.
            # I drum kit hanno formati diversi tra modelli, quindi entrano solo i nomi PLG+dati PLG.
            keys += [hashlib.sha1(r).hexdigest() for r in sc.other_records(b)
                     if len(r) == 349 and not r[:10].startswith(b"----------")]
            vset = hashlib.sha1("".join(sorted(keys)).encode()).hexdigest() if voices else None
            if desc and "campion" in desc.lower():
                model = "campioni"
            entry = (cls, -len(b), model or desc, len(voices), os.path.join(rel, n), vset)
            (pk["libs"] if cls in (sc.NATIVE_S90ES, sc.ADAPTABLE) else pk["other"]).append(entry)

    stats = defaultdict(int)
    for key in sorted(packages, key=str.lower):
        pk = packages[key]
        if not pk["libs"]:
            stats["senza librerie importabili"] += 1
            continue
        pk["libs"].sort()
        best = pk["libs"][0][0]
        stats["importabili"] += 1
        if pk["docs"]:
            stats["con documenti"] += 1
        print(f"\n[{key}]")
        taken = set()
        for cls, _, model, nv, rel, vset in pk["libs"]:
            if vset in taken:
                mark = "doppione"  # stessi suoni di un file gia proposto (tiene il piu completo)
            elif cls == best:
                mark = "IMPORTA "
            else:
                mark = "variante"
            taken.add(vset)
            print(f"  {mark} {sc.CLASS_NAMES[cls]:22} {model:14} {nv:5} voci  {rel}")
        for rel in pk["docs"].values():
            print(f"  allega   documento                              {rel}")
        for rel in pk["optional"]:
            print(f"  opzion.  {'MIDI/audio':37}  {rel}")
        for cls, _, model, nv, rel, _v in pk["other"]:
            print(f"  escludi  {sc.CLASS_NAMES[cls]:22} {model:14}        {rel}")
    print("\n== Riepilogo pacchetti:", dict(stats))


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")
