#!/usr/bin/env python3
"""Wheel per PyPI dalle build delle release (nessuna nuova compilazione).

    tools/pypi_wheel.py --platform windows --source S90ES-Architect-<v>-windows-x64.zip --version <v> --out dist
    tools/pypi_wheel.py --platform linux   --source S90ES-Architect-<v>-x86_64.AppImage  --version <v> --out dist
    tools/pypi_wheel.py --platform macos   --source "S90ES Architect.app"                --version <v> --out dist

--source per Linux può essere anche la cartella già estratta (squashfs-root). La wheel contiene il
lanciatore di pypi/s90es_architect e l'app in s90es_architect/app/ (vedi __main__.py). Solo libreria
standard: il formato wheel è un zip con METADATA, WHEEL, entry_points.txt e RECORD.
"""
import argparse
import base64
import hashlib
import io
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
NAME = "s90es_architect"
DIST = "s90es-architect"

# Piattaforme: tag della wheel. Linux: le release si compilano su Ubuntu 22.04 (glibc 2.35);
# macOS: universale, dalla 12.0 (CMAKE_OSX_DEPLOYMENT_TARGET del workflow di release).
TAGS = {
    "windows": "py3-none-win_amd64",
    "linux": "py3-none-manylinux_2_35_x86_64",
    "macos": "py3-none-macosx_12_0_universal2",
}


def pep440(v: str) -> str:
    """1.0.0-beta.2 -> 1.0.0b2, 1.0.0-rc.1 -> 1.0.0rc1, 1.0.0-alpha.3 -> 1.0.0a3, 1.0.0-dev.7 -> 1.0.0.dev7"""
    m = re.fullmatch(r"(\d+(?:\.\d+)*)(?:-(alpha|beta|rc|dev)\.?(\d+))?", v)
    if not m:
        raise SystemExit("version not understood: %s" % v)
    base, pre, n = m.groups()
    if not pre:
        return base
    return base + {"alpha": "a", "beta": "b", "rc": "rc", "dev": ".dev"}[pre] + n


def digest(data: bytes) -> str:
    return "sha256=" + base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode()


class Wheel:
    def __init__(self, path: pathlib.Path):
        self.zip = zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9)
        self.record = []

    def add(self, arc: str, data: bytes, mode: int = 0o644):
        info = zipfile.ZipInfo(arc, date_time=(2020, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = ((0o100000 | mode) & 0xFFFF) << 16   # pip conserva il bit eseguibile
        self.zip.writestr(info, data)
        self.record.append("%s,%s,%d" % (arc, digest(data), len(data)))

    def add_tree(self, src: pathlib.Path, arc: str):
        for p in sorted(src.rglob("*")):
            if p.is_symlink():
                raise SystemExit("symbolic link not allowed in a wheel: %s" % p)
            if p.is_file():
                mode = 0o755 if os.access(p, os.X_OK) else 0o644
                self.add(arc + "/" + p.relative_to(src).as_posix(), p.read_bytes(), mode)

    def close(self, distinfo: str):
        self.record.append(distinfo + "/RECORD,,")
        data = ("\n".join(self.record) + "\n").encode()
        info = zipfile.ZipInfo(distinfo + "/RECORD", date_time=(2020, 1, 1, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        info.external_attr = (0o100644 & 0xFFFF) << 16
        self.zip.writestr(info, data)
        self.zip.close()


def payload(platform: str, source: pathlib.Path, tmp: pathlib.Path) -> pathlib.Path:
    """La cartella da mettere in s90es_architect/app/"""
    out = tmp / "app"
    out.mkdir()
    if platform == "windows":
        with zipfile.ZipFile(source) as z:
            z.extractall(tmp / "zip")
        tops = [p for p in (tmp / "zip").iterdir() if p.is_dir()]
        if len(tops) != 1 or not (tops[0] / "S90ES Architect.exe").exists():
            raise SystemExit("the zip does not contain the portable app folder")
        shutil.rmtree(out)
        shutil.move(str(tops[0]), out)
    elif platform == "linux":
        root = source
        if source.is_file():
            subprocess.run([str(source.resolve()), "--appimage-extract"], cwd=tmp, check=True,
                           stdout=subprocess.DEVNULL, env=dict(os.environ, APPIMAGE_EXTRACT_AND_RUN="0"))
            root = tmp / "squashfs-root"
        if not (root / "usr" / "bin" / "s90es-architect").exists():
            raise SystemExit("usr/bin/s90es-architect not found in the AppImage")
        # AppRun e l'icona in cima sono solo link simbolici: il lanciatore usa usr/bin direttamente
        shutil.copytree(root / "usr", out / "usr", symlinks=True)
    elif platform == "macos":
        if not (source / "Contents" / "MacOS" / "S90ES Architect").exists():
            raise SystemExit("not an S90ES Architect.app bundle: %s" % source)
        with tarfile.open(out / "S90ES Architect.app.tar", "w") as tar:
            tar.add(source, arcname="S90ES Architect.app")   # i link simbolici dei framework restano
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--platform", choices=TAGS, required=True)
    ap.add_argument("--source", type=pathlib.Path, required=True)
    ap.add_argument("--version", required=True)
    ap.add_argument("--out", type=pathlib.Path, default=pathlib.Path("dist"))
    a = ap.parse_args()

    ver = pep440(a.version)
    tag = TAGS[a.platform]
    distinfo = "%s-%s.dist-info" % (NAME, ver)
    a.out.mkdir(parents=True, exist_ok=True)
    path = a.out / ("%s-%s-%s.whl" % (NAME, ver, tag))
    readme = (ROOT / "pypi" / "README.md").read_text(encoding="utf-8")

    with tempfile.TemporaryDirectory() as t:
        app = payload(a.platform, a.source, pathlib.Path(t))
        w = Wheel(path)
        pkg = ROOT / "pypi" / NAME
        w.add(NAME + "/__init__.py", (pkg / "__init__.py").read_text(encoding="utf-8").replace("@VERSION@", ver).encode())
        w.add(NAME + "/__main__.py", (pkg / "__main__.py").read_bytes())
        w.add_tree(app, NAME + "/app")
        meta = "\n".join([
            "Metadata-Version: 2.4",
            "Name: " + DIST,
            "Version: " + ver,
            "Summary: Editor and librarian for the Yamaha S90 ES synthesizer",
            "Author: Emanuele Merlo",
            "Author-email: software@emanuelemerlo.it",
            "License-Expression: LicenseRef-PolyForm-Noncommercial-1.0.0",
            "License-File: LICENSE",
            "License-File: THIRD_PARTY_NOTICES.md",
            "Project-URL: Homepage, https://github.com/emanuelemerlo/S90ES-Architect",
            "Project-URL: Documentation, https://emanuelemerlo.github.io/S90ES-Architect/",
            "Project-URL: Issues, https://github.com/emanuelemerlo/S90ES-Architect/issues",
            "Keywords: yamaha,s90es,synthesizer,midi,sysex,librarian,editor",
            "Classifier: Development Status :: 4 - Beta" if ver != a.version.split("-")[0] else "Classifier: Development Status :: 5 - Production/Stable",
            "Classifier: Environment :: X11 Applications :: Qt",
            "Classifier: Intended Audience :: End Users/Desktop",
            "Classifier: Topic :: Multimedia :: Sound/Audio :: MIDI",
            "Classifier: Operating System :: Microsoft :: Windows",
            "Classifier: Operating System :: POSIX :: Linux",
            "Classifier: Operating System :: MacOS",
            "Requires-Python: >=3.8",
            "Description-Content-Type: text/markdown",
            "",
            readme,
        ])
        w.add(distinfo + "/METADATA", meta.encode())
        w.add(distinfo + "/WHEEL", ("Wheel-Version: 1.0\nGenerator: s90es-architect tools/pypi_wheel.py\nRoot-Is-Purelib: false\nTag: %s\n" % tag).encode())
        w.add(distinfo + "/entry_points.txt", ("[gui_scripts]\n%s = %s.__main__:main\n" % (DIST, NAME)).encode())
        w.add(distinfo + "/licenses/LICENSE", (ROOT / "LICENSE").read_bytes())
        w.add(distinfo + "/licenses/THIRD_PARTY_NOTICES.md", (ROOT / "THIRD_PARTY_NOTICES.md").read_bytes())
        w.close(distinfo)
    print("%s (%.1f MB)" % (path, path.stat().st_size / 1048576))


if __name__ == "__main__":
    main()
