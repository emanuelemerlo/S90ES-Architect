# How the app is built

This page explains the ideas that recur throughout the app: the instrument's sound types, where they live, and how the app moves them between the computer and the S90 ES.

## Sound types and modes

The S90 ES has five program types. Each has a **mode** on the instrument and an **editor** in the app.

| Type | What it is | Instrument mode |
| --- | --- | --- |
| **Voice** | A sound made of 1 to 4 *Elements* (wave, filter, envelopes, LFO). | VOICE |
| **Drum Kit** | A drum set: each key has its own wave and settings. It is played from VOICE mode, with the [DRUM KITS] button. | VOICE |
| **Performance** | Up to 4 voices layered or split across the keyboard, with their effects. | PERFORM |
| **Multi** | 16 parts on 16 MIDI channels, to play songs from a sequencer or from the [MIDI Player](player.md). | MULTI |
| **Master** | A recall: it chooses a voice, a performance or a multi, and can split the keyboard into 4 zones. | MASTER |

## Where the sounds live

```mermaid
flowchart LR
    subgraph PC["Computer"]
        CAT[("Sound catalogue<br/>all your files")]
        LIB[("Library<br/>a complete memory")]
        COPY[("Copy of the instrument<br/>strumento.all")]
        ED["Editor<br/>one sound at a time"]
    end
    subgraph S90["S90 ES"]
        EB["Edit buffer<br/>the sound being edited"]
        MEM[("USER memory")]
        PRE[("PRESET memory<br/>read only")]
    end
    CAT -- "Add to a library" --> LIB
    CAT -- "Open in the editor" --> ED
    LIB -- "Edit" --> ED
    ED -- "Back to the library" --> LIB
    ED -- "Send, Live" --> EB
    EB -- "Read from the instrument" --> ED
    ED -- "Store" --> MEM
    LIB -- "Transmit" --> MEM
    MEM -- "Receive" --> LIB
    MEM -. "every read and write" .-> COPY
```

### In the instrument

- **PRESET memory**: the factory sounds, which cannot be changed. Voices in **PRE1–PRE4** (128 each) and **GM**; drum kits in **DR PRE** and **DR GM**.
- **USER memory**: your sounds. Voices in **USER1** and **USER2** (128 each), drum kits in **DR USER** (32), **128 Performances**, **64 Multis**, **128 Masters**. Plug-in boards (PLG) add their own banks.
- **Edit buffer**: the sound being edited at that moment, for the chosen mode. What the app sends to the edit buffer **is heard at once but does not stay**: to keep it you need a **Store** into a USER position.

### In the app

- **Library**: a complete USER memory in a file. The app's own format is `.s90es` and keeps comments too; it also opens and saves `.all` Total Library files and the files the instrument loads from a USB stick (`.S7A`, `.S7V`, `.S7E`). You can keep several open at once. See [Librarian](librarian.md).
- **Copy of the instrument**: the app remembers the last USER memory read from the S90 ES and loads it again at every start. That way the panel shows the real names of your memories at once, even when you change mode on the instrument. It updates itself at every read or write; to read it all again there is ⋯ › **Update the copy** in the [Librarian](librarian.md#the-copy-of-the-instrument) (about 3 minutes).
- **Sound catalogue**: an archive of all your sound files, with search and categories. It recognises the same sound even when it is in different files or has different names.

## Send, Store and transmit

Three different ways of sending a sound to the instrument, with different effects:

| Command | Where it goes | Does it stay after changing program? |
| --- | --- | --- |
| **Send** (and **Live**, while you edit) | Edit buffer | No: it is for listening |
| **Store…** from the editor | One position of the USER memory | Yes |
| **Transmit to the instrument…** from the Librarian | Whole banks or chosen positions of the USER memory | Yes |

!!! warning "Writing into the instrument's memory"
    Store and transmit **replace** what is in those positions of the instrument, and there is no going back on the instrument. Before transmitting whole banks, receive them into a library and save it: that is your backup. The app reminds you in the confirmation, and after writing it reads every position back and checks it arrived correctly.

## Online and offline

The app also works without the instrument: everything about files, libraries and the catalogue is always available. Listening, reading and writing to the instrument need the connection. See [Working offline](collegamento.md#working-offline).

## The app's tabs

| Tab | Manual page |
| --- | --- |
| **Keyboard** | [Keyboard (instrument panel)](pannello.md) |
| **Editor** | [Editor](editor.md) |
| **Librarian** | [Librarian](librarian.md) |
| **Sound catalogue** | [Sound catalogue](catalogo.md) |
| **MIDI Player** | [MIDI Player](player.md) |

At the top right there are **Work offline**, the connection indicator and ⚙ for [Settings](impostazioni.md). During a long transfer with the instrument (reading and writing banks, Store, safety copy) a small keyboard appears next to them, with keys lighting up in a wave (hover it for a short phrase and the data transferred): while it is on, the instrument may answer keys and notes with some delay, and that is normal. The same small keyboard, in green with one key moving back and forth, also appears at startup while the app reads the sound catalogue or checks its files: the app can already be used, and the catalogue follows in a moment. At the bottom, the status bar: on the left **MIDI ▸** (opens the [MIDI monitor](impostazioni.md#midi-monitor)) with the instrument's mode and program, on the right the app's messages.
