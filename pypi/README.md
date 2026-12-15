# S90ES Architect

**Editor and librarian for the Yamaha S90 ES synthesizer**: voices, drum kits, performances, multis and masters; libraries and the instrument's USB files; a catalogue of all your sound files; a MIDI player with set lists.

This package contains the complete app (C++ and Qt), the same as the [GitHub releases](https://github.com/emanuelemerlo/S90ES-Architect/releases). Python is only used to install and start it.

## Install

```
pipx install s90es-architect
```

or, in a virtual environment, `pip install s90es-architect`. Then start it with:

```
s90es-architect
```

Beta versions are installed with `pipx install --pip-args=--pre s90es-architect` (or `pip install --pre s90es-architect`).

Packages are available for Windows (x64), Linux (x86_64, glibc 2.35 or later, with a desktop: X11 or Wayland and OpenGL, which every desktop installation has) and macOS 12 or later (Apple silicon and Intel). On macOS the app is extracted into `~/Library/Caches/S90ES Architect` the first time it starts.

## Update

The app does not update itself when installed with pip. Update with:

```
pipx upgrade s90es-architect
```

or `pip install -U s90es-architect`.

## More

- Manual (English and Italian): <https://emanuelemerlo.github.io/S90ES-Architect/>
- Source, issues and releases: <https://github.com/emanuelemerlo/S90ES-Architect>

Licence: PolyForm Noncommercial 1.0.0 (free for non-commercial use). Third-party components and their licences are listed in `THIRD_PARTY_NOTICES.md`, included in the package.
