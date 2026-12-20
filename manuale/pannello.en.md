# Keyboard (instrument panel)

The **Keyboard** tab reproduces the S90 ES front panel: same groups, same names, same lights. What you do here reaches the instrument as if you pressed its buttons, and what you do on the instrument shows here, within the limits of what the instrument transmits.

![The panel](img/en/pannello.png){ .schermata }

!!! note "Proportions"
    The writing on the real panel is tiny compared with the keyboard. In the app the control area is a little larger, to read and touch it comfortably; the order and the groups stay those of the instrument. To look at a detail there is the **magnifying glass** (below the panel and in Settings).

## What each control does

The instrument transmits little: when you change something on the instrument, the app often has to **read it again**. The table says what happens in each direction.

| Control | From the app to the instrument | From the instrument to the app |
| --- | --- | --- |
| Keyboard, pitch bend, modulation | Notes, Pitch Bend, Modulation | The keys and wheels move |
| [VOICE] [PERFORM] [MULTI] [MASTER] | Mode change, then the app reads again what is chosen | The instrument does not transmit the mode change: the app notices it from the program that arrives and reads again |
| Banks, Group [A]–[H], Number [1]–[16], data dial, [INC/YES] [DEC/NO], [DRUM KITS] | Program choice: Bank Select and Program Change (in MASTER the master number) | The display shows name and position |
| PAN/SEND, TONE, ASSIGN sliders | The instrument's own controllers | The slider follows the instrument's |
| ARP FX, EQ, VOLUME and Tempo sliders | The patch parameter in the mode in use | The slider shows the patch's value and follows the instrument |
| [ARPEGGIO] | Switches the arpeggio of the voice, kit, performance or multi on and off | The instrument does not transmit it: the app checks it again every second and a half |
| [MUTE] and number buttons | In PERFORM and MULTI they mute and unmute the parts | A mute made on the instrument does not show |
| [TRACK SELECT] and number buttons | They choose the app keyboard's channel; in MULTI the part you play | The instrument keeps its own TRACK SELECT; a change made on the instrument does not show |
| MEF, [EFFECT BYPASS], [MASTER VOLUME] | They have no MIDI message: they are used on the instrument | — |
| [EDIT] [JOB] [STORE] [COMPARE], [F1]–[F6], [SF1]–[SF5], cursor, [EXIT] [ENTER] | They drive the **app's editor** (see [EDIT mode](#edit-mode)) | — |
| [FILE], [REMOTE], [TRACK SELECT], playback buttons | Informative only: on the instrument they serve functions that in the app are elsewhere | — |

## Choosing a program

As on the instrument: **bank**, then **Group** (A–H) and **Number** (1–16). The display shows the position and the name, for example `PRE1:001(A01)`.

The **data dial** can be used in several ways:

| Gesture | Effect |
| --- | --- |
| Mouse wheel over the dial | One program per step |
| Vertical drag (up = forward) | Scrolls the programs; the change is sent when you stop |
| Click on the dial | Opens the **grid** with all the sounds of the bank |

![The sound grid](img/en/pannello-griglia.png){ .schermata }

The grid is laid out as on the instrument: columns A–H, rows 1–16. You can change bank at the top, search by name, mark **favourites** with the star and see **Favourites only** from every bank. A click (or tap) chooses the sound and sends it to the instrument, and the grid stays open to try others; a **double-click** chooses and closes. From the keyboard: arrows and Space to try, Enter to choose and close. At the bottom, **Phrase** makes the app play a short phrase after each sound you try, useful when nothing is playing: Category, Slow, Fast or Chords, or None if you play the instrument yourself. It is the same setting as the catalogue preview; ▶ Play again repeats the phrase. While a song plays the phrase stays silent. In the drum kit banks the categories are not shown: they are for instrument voices. The same applies when you choose the voice of a part in the editors.

Below the banks there is the row of **categories** (Ap, Kb, Or…; hovering shows the full name) and the choice of **where to search**:

- **This bank**: sounds that do not match the category or the search are dimmed but stay in place, so the grid stays the instrument's;
- **All banks**: only the sounds found are shown, from every bank, with the bank in front of the code (for example all the acoustic pianos, from PRE1 to GM); with **All** categories and no search every sound is shown. The number of sounds is at the top; if they do not all fit in the window, **More below: scroll** appears at the bottom.

Category and search also apply to **Favourites only**. When reopened, the grid starts again without filters.

![The acoustic pianos of every bank](img/en/pannello-griglia-categoria.png){ .schermata } In PERFORM, MULTI and MASTER the grid shows the memories of the mode with their names, taken from the [copy of the instrument](concetti.md#in-the-app).

[CATEGORY SEARCH] opens the same grid, already filtered on the category of the chosen sound and on **All banks**.

```mermaid
sequenceDiagram
    actor You
    participant App as Panel
    participant S90 as S90 ES
    You->>App: choose USER1, A, 5
    App->>S90: Bank Select (MSB 63, LSB 8)
    App->>S90: Program Change 4
    App-->>You: display USER1:005(A05) and name
    Note over App,S90: after a moment the app reads again what is chosen<br/>and loads the sound into the editor
```

## The modes

When you change mode from the app, only the mode change reaches the instrument: the instrument goes back to the program it had chosen last time in that mode. That is why the app's display says **Reading from the instrument…** until it has read it, then shows the real program. Offline it shows the last program the app remembers for that mode.

- **VOICE**: voices and drum kits. The display shows bank, position and name.
- **PERFORM**: the name has the category in front, as on the instrument (`Co:PianoMarvl`), and the position `USER:001(A01)`.
- **MULTI**: the 64 multis of the memory.
- **MASTER**: besides MASTER, the LED of the mode the master recalls (VOICE or PERFORM) lights up too, and the display shows what it recalls, for example `Voice:PRE1:001(A01)`, with the master number.

When you change master on the instrument, the instrument transmits nothing: as long as the instrument is in MASTER, the app checks the master again every second and a half.

## The sliders (Control sliders)

The four sliders change function with the buttons on their left, as printed on the panel: **PAN/SEND**, **TONE**, **ASSIGN**, **ARP FX**, **MEF**, **EQ**, **VOLUME**.

- **ASSIGN** and **MEF** are chosen on the instrument by pressing two buttons together; a line with arrows joins them. In the app click the **label** or the **line**.
- **Double-click** (or double tap) on a slider: back to the middle.
- Where the instrument has no message (MEF, EQ in VOICE) the slider moves but the app warns that it sends nothing.
- The instrument's sliders are not motorised: the app shows the **sound's value**, which may differ from the slider's physical position until you move it. A slider with a **grey centre line** has a value the app does not know yet: it learns it when it reads the sound or when you move the slider (on the instrument or in the app). **MASTER VOLUME** acts only on the instrument's audio and transmits nothing: its position in the app is only indicative.

## TRACK SELECT

With [TRACK SELECT] on, the number buttons 1–16 choose the **app keyboard's channel**. The instrument does not change: its own TRACK SELECT stays independent, so the two keyboards do not get in each other's way. The chosen channel applies in **MULTI**: in VOICE and PERFORM the instrument listens only to its basic receive channel, and the app's keyboard (with the catalogue's preview phrases) stays there. In **MULTI** it is the part you play, and the mixer highlights it; if that part receives on another channel, the part that receives on that channel plays, and the message under the panel says so. With a song open in the [MIDI Player](player.md) the keyboard also shows the notes the song plays on that channel. The lit LED shows the chosen channel. [TRACK SELECT] and [MUTE] exclude each other, as on the instrument. When it connects, the app reads the instrument's channels (Utility › MIDI): the basic receive channel for program changes, the keyboard transmit channel for notes; TCH on the display is the notes' channel.

## MUTE

In **PERFORM** and **MULTI**, with [MUTE] on, the number buttons mute and unmute the parts: LED lit = the part plays.

[UTILITY] opens the [instrument settings](impostazioni.md#instrument-settings), as on the instrument; the display shows "Instrument settings". Choose another mode to go back to playing.

The LEDs have the instrument's two colours: **green** for the modes (VOICE, PERFORM, MULTI), the banks, groups A–H and the control slider functions; **orange** for all the others (MASTER, UTILITY, FILE, EDIT, JOB, STORE, REMOTE, EFFECT BYPASS, ARPEGGIO, CATEGORY SEARCH, TRACK SELECT, MUTE/SOLO and buttons 1–16).

![MUTE in PERFORM](img/en/pannello-mute.png){ .schermata }

The app uses the mute of the performance or multi editor: it sends the part's volume to 0 and then puts it back, without changing the saved data. It needs the editor with **Live** on; if it is empty, the app first reads the patch from the instrument.

## EDIT mode

The panel also drives the app's editor: what you choose here shows in the **Editor** tab, and the other way round.

When you press [EDIT] the display at once shows the first parameter of the page, with its value: the cursor buttons choose the parameter, the data dial and [DEC/NO] [INC/YES] change its value, [F1]–[F6] change page. [EDIT] again, with the sound changed, lets you hear the original ([COMPARE]).

![The panel in EDIT mode](img/en/pannello-edit.png){ .schermata }

| Button | Effect |
| --- | --- |
| [EDIT] | Enters and leaves EDIT mode. If the editor is empty and the instrument is connected, it reads the sound from the instrument. With the sound changed, it works as [COMPARE] as on the instrument. |
| [EXIT] | Turns COMPARE off, then leaves EDIT. |
| [F1]–[F6] | Pages (Common, or Element, key or part): the titles are in the bottom row of the display. |
| [SF1]–[SF5] | First parameter of group 1–5 of the page. |
| [INFORMATION] | The display explains the chosen parameter, in pages: the first with name, value, value before the changes and, for numeric values, range and default; the others with the description. The data dial and DEC/INC turn the page ("1/3" at the top), the cursor buttons move to another parameter with the information still open; any other button goes back to the page. |
| Cursor | Previous or next parameter. |
| Data dial, [INC/YES] [DEC/NO] | Change the chosen parameter. |
| [COMMON] and Number 9–12 | Common or Element level, part, zone 1–4. |
| [STORE] | Opens the editor's Store. |

Outside EDIT mode [F1]–[F6] and [INFORMATION] do not enter EDIT by themselves: the app's bottom line says what they are for. In VOICE, PERFORM and MULTI [SF1]–[SF5] choose the arpeggio type, as on the instrument: each recalls the type assigned to that button in the Voice, Performance or Multi (ARP1–ARP5). On the display the ♪ marks the buttons with a type assigned and the one in use is highlighted. The type goes into the instrument's edit buffer and does not count as a change: to keep it, store it with STORE. Types are assigned to the buttons in the editor, Arpeggio page.

Outside EDIT mode, choosing a program from the panel makes the editor read the sound again from the instrument, if the one open has no changes.

## Offline

Offline, buttons, sliders and dial move and light up but **do not play**, and a label says so. The panel is still useful to explore and to drive the editor.
