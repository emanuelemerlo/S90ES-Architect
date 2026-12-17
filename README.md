# S90ES Architect

**Editor and librarian for the Yamaha S90 ES synthesizer** — voices, drum kits, performances, multis and masters; libraries and the instrument's USB files; a catalogue of all your sound files; a MIDI player with set lists.

*Editor e librarian per il sintetizzatore Yamaha S90 ES. [Manuale in italiano](https://emanuelemerlo.github.io/S90ES-Architect/).*

> **Beta.** The app is tested on Windows and Linux with a real S90 ES. macOS builds are produced automatically but have had less testing. Plug-in board (PLG) features follow Yamaha's documentation and have not been verified on an instrument with boards. Back up your instrument's memory before writing to it.

## Features

- **Keyboard**: the S90 ES front panel on screen, following the instrument (modes, banks, sliders, arpeggio, EDIT mode).
- **Editors** for Voice, Drum Kit, Performance, Multi and Master: every parameter, live editing with Parameter Change, A/B snapshots, undo/redo, verified Store.
- **Librarian**: `.s90es` libraries (compatible with ES Tools `.all` Total Libraries), the instrument's `.S7A` / `.S7V` / `.S7E` USB files, receive and transmit with read-back verification, dependencies between performances, multis and voices, duplicates, recovery of unsaved work.
- **Sound catalogue**: imports whole folders of sound libraries (S90 ES, and adapted from Motif ES, MO, Motif Rack ES), with search, categories, favourites, versions and copies.
- **MIDI Player**: type 0/1 MIDI files on the S90 ES, loop, tempo, transpose, mute/solo, set lists, MIDI Clock.
- Built-in **simulator** to try everything without the instrument; Italian and English interface; mouse, keyboard, touch and pen.

## Download

Packages for Windows, macOS and Linux are on the [Releases](https://github.com/emanuelemerlo/S90ES-Architect/releases) page. The [manual](https://emanuelemerlo.github.io/S90ES-Architect/en/) explains installation and every function.

## Building from source

Requirements: CMake ≥ 3.25, a C++20 compiler (MSVC 2022, GCC 12, Clang 15 or newer), Qt 6.4 or newer, 6.8 LTS recommended (Core, Gui, Qml, Quick, QuickControls2, Svg, LinguistTools) and, on Linux, the ALSA development package (`libasound2-dev`). libremidi is downloaded by CMake on the first configure.

```sh
# QTDIR = the Qt installation, e.g. ~/Qt/6.8.3/gcc_64 or C:\Qt\6.8.3\msvc2022_64
cmake --preset ninja-release
cmake --build --preset ninja-release
ctest --preset ninja-release
```

On Windows run the commands from the *Developer PowerShell for VS 2022*, or open the folder in Visual Studio and choose the *Windows · Visual Studio 2022 (x64)* preset. `nucleo/` (the instrument's formats and protocol, no dependencies) can be built and tested alone with the `nucleo-solo` preset.

The manual is built with MkDocs: `pip install mkdocs mkdocs-material mkdocs-static-i18n`, then `mkdocs serve`.

## Repository layout

| Folder | Content |
| --- | --- |
| `nucleo/` | Core library in plain C++20: SysEx and Bulk Dump, parameter tables, file formats (YSFC, `.all`, SMF), MIDI service, simulator, catalogue. |
| `app/` | Qt Quick application, translations (`app/i18n`), resources. |
| `manuale/` | User manual (Italian `*.md`, English `*.en.md`). |
| `tools/` | Helper scripts (translations, manual screenshots, file inspectors). |

## Contributing and reporting problems

Bug reports and suggestions are welcome: use **⚙ › Report a problem…** in the app, or open an [issue](https://github.com/emanuelemerlo/S90ES-Architect/issues). Without a GitHub account, write to [software@emanuelemerlo.it](mailto:software@emanuelemerlo.it). See [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

## License

S90ES Architect is free for non-commercial use under the [PolyForm Noncommercial License 1.0.0](LICENSE). Third-party components and their licenses are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

The MIDI Player comes with two demo songs, *Spectrums* and *The Cleansing* by [JayB](https://www.jaybmusic.net), included by courtesy of the author and adapted to play with the S90 ES factory voices (his own versions use custom voices). They are not covered by the license of S90ES Architect.

"Yamaha" and "S90 ES" are trademarks of Yamaha Corporation. S90ES Architect is an independent application, neither made nor endorsed by Yamaha.
