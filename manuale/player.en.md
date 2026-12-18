# MIDI Player

The **MIDI Player** plays MIDI files (type 0 and type 1) on the S90 ES. It is meant for rehearsing, studying and playing live: loop, tempo, mute and solo, the right sounds for each song and a set list for the gig.

The S90 ES has its own **Sequence Play** mode, which plays Format 0 MIDI files from a USB stick in a *Chain* of songs, each with its own Multi. The MIDI Player brings the same idea into the app, with more control and without the Format 0 limit.

![The MIDI Player](img/en/player.png){ .schermata }

## Opening and playing a song

- **Open…**, or **drag** a `.mid` file onto the page.
- Under the title: format, tracks, length, tempo and number of notes.

| Command | Effect |
| --- | --- |
| To the start, previous bar, **Play/Pause** (++space++), **Stop**, next bar | The transport. Stop goes back to the start, or to the start of the loop if it is on. |
| **Panic** | Silences everything: All Sound Off (it also cuts reverb and delay tails), All Notes Off and Reset All Controllers on the 16 channels. When stopped it also puts back what the song changed. It is also at the top right (**!**), in the ⚙ menu and on ++ctrl+period++, from every page. |
| Position | Bar and beat (large, in green), elapsed and total time, BPM. |

Starting from any point, the player first sends the state of the channels at that point (bank, program, controllers), so the song plays as if it had started from the beginning. Stop and Pause switch off every note and release the pedals: no note is left hanging.

### At Stop the instrument goes back as it was

A song changes volume, pan, reverb and chorus sends, filter and the parts' voices, and the instrument keeps them after the end. With **At Stop, put the instrument back as before the song** (in **Sounds of the song**, on by default), at Stop and at the end of the song the app puts back only what the song changed, with the values of the multi from before: usually a few dozen messages, which go unnoticed. If the song sent SysEx it sends the whole multi back (about a second; the small keyboard appears at the top). Parts muted in the mixer stay muted. **Pause** keeps everything, so the song resumes exactly as it was.

The reference values are those of the multi read from the instrument, or of the Multi editor if it is open on the instrument with **Live** on: changes made there while listening stay. If the multi has not been read yet, the app only resets the controllers and says so. The restore works in MULTI mode, the one the player uses with **Sounds of the song**.

## The ruler and the loop

![The ruler with the loop](img/en/player-scaletta.png){ .schermata }

The ruler shows the **bars**, the **time signature changes** (for example `3/4`, in green) and the **loop section**.

| To | Do this |
| --- | --- |
| Move through the song | Tap or click the ruler, or drag. |
| Set the loop | Drag the **A** and **B** handles: they snap to the nearest bar and the loop switches on. Or **A here** and **B here** at the current bar, or **4 bars from here**. |
| Switch the loop on and off | **Loop**. Next to it, the bars it covers. |

The handles are large on purpose, for touch on a tablet. When a song opens, **A** is at the start and **B** at the end: the range is the whole song. A's label sits left of its line and B's to the right, so they do not cover each other. Going back to a song already opened in the session brings back its range; the loop starts off.

When the loop goes round, the player does not send bank and program again if they have not changed, so the instrument does not reload the voice at every repeat.

## Tempo, transpose and MIDI Clock

- **Tempo**: from 25 to 200 %; double-click the value to go back to 100 %.
- **Transpose**: ±24 semitones. The drums (channel 10) are not transposed.
- **Send MIDI Clock**: the player sends the clock too, with position, Start, Continue and Stop. That way the instrument's **arpeggio** follows the song's tempo, if on the instrument [UTILITY] → MIDI → **MIDI Sync** is set to **MIDI**.

- **Plays on**: **S90 ES** or **Other port**, that is the auxiliary output chosen in [MIDI connection](collegamento.md) (a GM module, the computer's synthesizer). On the other port the player is a simple player: the file's notes and controllers yes, SysEx and the S90 ES's sounds no, and *The song's sounds* are off; a note says so. It works offline too.

## The song's sounds

Each song can set up the instrument before playing. It is the equivalent of the Multi of each step of the instrument's Chain. Without the right sounds a song plays with unrelated voices, so **the first time a song is opened** a window asks how to set the instrument and proposes the choice that suits the file (**Recommended**).

| Choice | What it sends | Recommended when |
| --- | --- | --- |
| **The song's own sounds (S90 ES)** | Multi mode, then the file's S90 ES data (for example its Multi) and its program changes. Never the memory of your Multis. | The file carries S90 ES data or chooses voices of its banks, like the demo songs |
| **GM** | Multi mode and GM System On: parts 1–16 on channels 1–16 with the GM sounds. | The file is GM or XG, or chooses its sounds with GM numbers |
| **A Multi of the instrument** | Multi mode and the chosen **USER Multi**. | The file chooses no sound |
| **Leave the instrument as it is** | Nothing: the song plays with what is chosen. | — |

With **Remember for this song** (on by default) the window does not come back: the choice stays with the file, also if you move it. If a song uses **user voices** the window says so: it sounds as its author made it only if your instrument holds the author's voices in those positions. If the file writes to the user memory, it is shown in red.

**Multi mixer** (or **Performance mixer**, if the instrument is in PERFORM), next to Panic, opens the parts mixer in the editor: volumes, pan, sends and voices can be changed also while the song plays. A bar at the top brings you back to the player.

At the first Play the song starts after the app has read the instrument again (within the same pause of about a second and a half that the setup needs): the panel and the editor already show the song's Multi.

The setup is sent at the song's **first Play**, or at once **when the song is opened** (option on by default) or with **Set the instrument**; not at every Play. To change the sound of a part, edit the multi in the [Editor](editor.md#multi).

| Option | Effect |
| --- | --- |
| **Ignore the file's program changes** | The file's Bank Select and Program Change are not sent: the parts keep the Multi's voices. It switches on by itself when you choose a USER Multi. |
| **Ignore the file's volume, pan and effect sends** | Volume, pan, effect sends and tone controls (CC 7, 10, 71–74, 91, 93, 94) are not sent: the Multi's mix stays. |

```mermaid
sequenceDiagram
    actor You
    participant P as MIDI Player
    participant S90 as S90 ES
    You->>P: open the song (Sounds of the song: USER Multi 005)
    P->>S90: Mode Change: MULTI
    P->>S90: Bank Select 63/65 and Program Change 4
    You->>P: Play
    P->>S90: channel state (without programs, if ignored)
    loop until the end of the song
        P->>S90: notes and controllers, at the right time
    end
    P->>S90: notes off, pedals released
```

### SysEx in the file

Some files contain system messages (SysEx). The player sums them up above the transport:

- the **universal** ones (GM System On, Master Volume) are always sent;
- those **for the S90 ES** change the instrument's settings or memory: they are sent with **The song's own sounds**, or if you choose **Send**;
- those **for other instruments** are never sent.

## Channels, mute and solo

Each channel shows the voice it plays: with **The song's own sounds** the voice of the part in the file's Multi (for example «PRE4 051 Pd:Dark Light»), otherwise the one chosen by the file's program changes. The green LED lights up when the channel plays.

The **Channels** column, next to the set list, shows, for each channel used, the track name, the sound the file asks for and the number of notes. **Try** opens the sound catalogue to try sounds on that channel while the song plays, without writing to memory: see [Trying sounds on your song](catalogo.md#trying-sounds-on-your-song). **M** mutes the channel, **S** solos it (with at least one solo on, only the soloed channels play); **Clear solo** switches them all off. The notes of a muted channel stop at once. Clicking a row shows that channel on the keyboard.

**Show on the keyboard** chooses a channel: its notes light up on the keyboard under the list (and on the instrument panel), in a different colour from the ones you play. Useful for learning a part.

## The set list

With the set list empty, **Add the demo songs** (also from the ⋯ menu) adds *Spectrums* and *The Cleansing* by [JayB](https://www.jaybmusic.net), by courtesy of the author. They are adapted to play with the S90 ES factory voices; JayB's versions play with his custom voices.

Double-clicking (or double-tapping) a song opens and plays it; with **Double-click starts the song** off it only opens it. Removing the open song from the set list closes it in the player. **Close**, next to **Open…**, closes the open song without changing the set list.

On the left, the **set list**: the songs to play in order, each with its own sounds.

| To | Do this |
| --- | --- |
| Add songs | **Add songs…**, or drag the files onto the set list. |
| Open a song | Double-click. |
| Change the order, remove | **▲ ▼ ✕** on the row. |
| Set a song's sounds | Open it and choose the **Sounds of the song**: the set list remembers them, with the filter options. |
| Go on by itself | **At the end, go to the next song**: when a song ends, the player opens the next one, sets its sounds and starts after a little more than a second. |
| Play in random order | **Random order**: the next song is chosen at random among those not played yet. |

At the top: the number of songs and the total length, then which song you are at, the elapsed time of the gig and a progress bar. The set list saves itself; with the **⋯** menu you save it to a `.s90chain` file, open another one or start a new one. A `.s90chain` file can also be opened by dragging it onto the page.

```mermaid
flowchart LR
    subgraph U[You]
        A([Start of the gig]) --> B[Double-click the first song]
        B --> C[Play]
    end
    subgraph P[MIDI Player]
        D[Sets the song's sounds] --> E[Plays]
        E --> F{Song over}
        F --> G{"Go to the next one<br/>and is there another?"}
        G -- yes --> H[Opens the next song] --> D
        G -- no --> Z([End])
    end
    subgraph S["S90 ES"]
        M[Multi mode, the song's Multi]
    end
    B --> D
    C --> E
    D --> M
```

## Save for the instrument

**Save for the instrument…** writes the song in **Format 0**, the only format the S90 ES Sequence Play reads from a USB stick. Copy the file onto the stick and play it straight from the instrument. SysEx for other instruments are removed.

## During playback

- The instrument's periodic reads (master, arpeggio) are suspended, so as not to disturb the timing.
- Everything the player sends shows in the [MIDI monitor](impostazioni.md#midi-monitor).
- Librarian receives and transmits do not start: the app asks you to stop the player first.
- If the instrument is not connected, playback goes on but nothing is heard, and the app says so.
