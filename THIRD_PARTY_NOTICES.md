# Third-party notices

S90ES Architect uses the following components. Their license texts are included in the packages (folder `licenses/`) and, for the fonts, in `app/resources/fonts/`.

| Component | Use | License |
| --- | --- | --- |
| [Qt 6](https://www.qt.io/) | Application framework (Core, Gui, Qml, Quick, Quick Controls, Svg) | GNU LGPL v3. Qt is linked dynamically: the Qt libraries in the packages can be replaced with compatible builds. The Qt source code is available at <https://download.qt.io/official_releases/qt/>. |
| [libremidi](https://github.com/celtera/libremidi) | MIDI input and output | BSD 2-Clause (parts derived from RtMidi, MIT, and ModernMidi, BSD 2-Clause) |
| [Monocypher](https://monocypher.org/) 4.0.2 | Checking the Ed25519 signature of updates | BSD 2-Clause (dual-licensed with CC0 1.0) |
| [Roboto Condensed](https://fonts.google.com/specimen/Roboto+Condensed) | Interface font | Apache License 2.0 |
| [VT323](https://fonts.google.com/specimen/VT323) | Display font | SIL Open Font License 1.1 |
| [Montserrat](https://fonts.google.com/specimen/Montserrat) | Brand font | SIL Open Font License 1.1 |
| [Mr Dafoe](https://fonts.google.com/specimen/Mr+Dafoe) | Logo font | SIL Open Font License 1.1 |

The user manual is built with [MkDocs](https://www.mkdocs.org/) (BSD 2-Clause), [Material for MkDocs](https://squidfunk.github.io/mkdocs-material/) (MIT) and [mkdocs-static-i18n](https://github.com/ultrabug/mkdocs-static-i18n) (MIT).

## Demo songs

*Spectrums* and *The Cleansing* by **JayB** (<https://www.jaybmusic.net>) are included by courtesy of the author (`app/resources/demo/`). They have been adapted to play with the factory voices of the S90 ES; JayB's original versions play with his custom voices. The songs are not covered by the license of S90ES Architect: all rights remain with the author.

## Data

Parameter names, ranges and addresses come from Yamaha's public *S90 ES Data List* and *Owner's Manual*. The value tables and default values are those distributed with ES Tools, an earlier free editor for the S90 ES; the ES Tools Total Library format (`.all`) is supported for compatibility.

"Yamaha", "S90 ES", "Motif ES", "MO" and "Motif Rack ES" are trademarks of Yamaha Corporation. S90ES Architect is an independent application, neither made nor endorsed by Yamaha.
