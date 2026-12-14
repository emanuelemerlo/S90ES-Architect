"""Avvio di S90ES Architect installato con pip (o pipx).

La wheel contiene l'app già compilata, la stessa delle release su GitHub:
- Windows: la cartella dell'app portatile in app/;
- Linux: il contenuto dell'AppImage (usr/) in app/;
- macOS: S90ES Architect.app in un archivio tar (i framework di Qt usano link simbolici, che le
  wheel non conservano): al primo avvio si estrae nella cache dell'utente.

L'app riceve S90ES_INSTALLED_BY=pip: non si aggiorna da sola e indica come aggiornarla con pip.
"""
import os
import pathlib
import subprocess
import sys
import tarfile

from . import __version__

HERE = pathlib.Path(__file__).resolve().parent
APP = HERE / "app"


def _mac_bundle() -> pathlib.Path:
    cache = pathlib.Path.home() / "Library" / "Caches" / "S90ES Architect" / ("pip-" + __version__)
    bundle = cache / "S90ES Architect.app"
    done = cache / ".extracted"
    if not done.exists():
        cache.mkdir(parents=True, exist_ok=True)
        with tarfile.open(APP / "S90ES Architect.app.tar") as tar:
            if hasattr(tarfile, "data_filter"):
                tar.extractall(cache, filter="data")
            else:
                tar.extractall(cache)
        done.write_text(__version__)
    return bundle


def executable() -> pathlib.Path:
    if sys.platform == "win32":
        return APP / "S90ES Architect.exe"
    if sys.platform == "darwin":
        return _mac_bundle() / "Contents" / "MacOS" / "S90ES Architect"
    return APP / "usr" / "bin" / "s90es-architect"


def main() -> int:
    exe = executable()
    if not exe.exists():
        sys.stderr.write("S90ES Architect: app not found in %s (incomplete installation?)\n" % exe)
        return 1
    env = dict(os.environ, S90ES_INSTALLED_BY="pip")
    args = [str(exe)] + sys.argv[1:]
    if sys.platform == "win32":
        # gui_scripts: nessuna finestra della console; l'app vive per conto suo
        subprocess.Popen(args, env=env, close_fds=True)
        return 0
    os.execve(str(exe), args, env)
    return 0  # non si arriva qui


if __name__ == "__main__":
    sys.exit(main())
