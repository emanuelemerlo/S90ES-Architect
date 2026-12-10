# S90ES Architect

**S90ES Architect** is an editor and librarian for the **Yamaha S90 ES** synthesizer. With it you edit the instrument's sounds from your computer, organise its memory into libraries, find a sound among thousands of files and play MIDI songs on the S90 ES.

![The instrument panel in the app](img/en/pannello.png){ .schermata }

## What you can do

| Section | What it is for |
| --- | --- |
| [**Keyboard**](pannello.md) | The S90 ES front panel on screen: modes, banks, programs, sliders, arpeggio. It follows what you do on the instrument. |
| [**Editor**](editor.md) | Every parameter of Voices, Drum Kits, Performances, Multis and Masters, with live listening and Store into memory. |
| [**Librarian**](librarian.md) | Libraries (`.s90es` files, or `.all` and the files for the USB stick): receive, sort, copy and transmit the memory banks. |
| [**Sound catalogue**](catalogo.md) | All your sound files in a single archive, with search, categories, favourites, versions and duplicates. |
| [**MIDI Player**](player.md) | MIDI songs on the S90 ES, with loop, tempo, mute and solo, and a set list for the gig. |

## How the manual is organised

The manual follows the layout of the instrument's own manual:

1. **Getting started**: [installation](installazione.md), [connection](collegamento.md), [how the app is built](concetti.md) and a [quick guide](guida-rapida.md) to the most common jobs.
2. **Reference**: one page for each section of the app, with every command.
3. **Help**: [common problems](problemi.md), [glossary](glossario.md) and the [diagram legend](diagrammi.md).

Each procedure has a **swimlane flow** that shows who does what (you, the app, the instrument). Where it matters what travels on the MIDI cable there is also a **sequence diagram**.

```mermaid
flowchart LR
    T[Keyboard] <--> S[(S90 ES)]
    E[Editor] <--> S
    L[Librarian] <--> S
    C[Sound catalogue] --> E
    C --> L
    L --> E
    P[MIDI Player] --> S
```

!!! note "The instrument's manual"
    This manual explains the app. For the meaning of the S90 ES parameters (what a filter does, how a Master works) refer to the Yamaha *Owner's Manual*. In the app every parameter also has a short description in the strip at the bottom.

## Conventions

- App commands are in bold: **Read from the instrument**.
- The instrument's buttons are in square brackets, as in the Yamaha manual: [UTILITY], [F5].
- Keyboard shortcuts: ++ctrl+f++.
- A *Note* box adds a detail; a *Warning* box marks an operation that changes the instrument's memory.

!!! info "Trademarks"
    "Yamaha" and "S90 ES" are trademarks of Yamaha Corporation. S90ES Architect is an independent application, neither made nor endorsed by Yamaha.

!!! tip "The manual from the app"
    In the app, **F1** (or ⚙ › **Manual**) opens the page of this manual about the tab in use.

## Shortcuts

| Key | What it does |
| --- | --- |
| ++f1++ | The manual, at the page of the tab in use |
| ++ctrl+1++ … ++ctrl+5++ | The tabs: Keyboard, Editor, Librarian, Sound catalogue, MIDI Player |
| ++ctrl+comma++ | Application settings |
| ++ctrl+u++ | Instrument settings (UTILITY) |
| ++ctrl+shift+m++ | MIDI connection |
| ++ctrl+z++, ++ctrl+y++ | Undo and redo (editors, Librarian, instrument settings) |
| ++ctrl+f++ | Search in the Librarian |
| ++ctrl+a++, ++esc++ | Select all and deselect in the Librarian |

On macOS, ++cmd++ instead of ++ctrl++. The keys are also shown in the ⚙ menu.
