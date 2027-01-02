# Editor

The **Editor** tab has an editor for each program type: **Voice**, **Drum Kit**, **Performance**, **Master** and **Multi**. They all work the same way; the differences are at the bottom of the page.

![The Voice Editor](img/en/editor-voice.png){ .schermata }

## Opening a sound

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B{From where?}
        B -- instrument --> C[Read from the instrument]
        B -- "instrument program" --> D["Choose a voice… / Choose a kit…"]
        B -- library --> E["Librarian › Open in the editor<br/>or From the library"]
        B -- catalogue --> F["Catalogue › Edit"]
        B -- from scratch --> G[New voice]
    end
    subgraph AP[App]
        H[Loads the sound into the editor]
        I["Remembers where it comes from<br/>(instrument, library position, catalogue)"]
    end
    subgraph S["S90 ES"]
        J[Edit buffer]
    end
    C --> J -. Bulk Dump .-> H
    D --> J
    E --> H
    F --> H
    G --> H
    H --> I --> Z([Ready to edit])
```

| Command | What it does |
| --- | --- |
| **Read** | Reads the sound in the instrument's edit buffer, that is the one chosen at that moment. If the instrument is in another mode (for example PERFORM while you are in the Voice Editor) the app says so and offers to switch mode and read; for a drum kit it offers to choose one. |
| **Choose…** (voice or kit) | Puts the instrument in VOICE mode on the chosen program and reads it into the editor. |
| **Choose…** (performance, multi, master) | Shows the 128 user positions with their names (from the instrument's copy or from the open library). With the instrument connected it puts it in the right mode on the chosen position and reads it into the editor; offline it opens the position from the library open in the Librarian. No need to go through the panel. |
| **Library ▾** › **From the library** | Opens the sound selected in the Librarian. |
| **New voice ▾** (New drum kit, New performance…) | The *New sound* menu: **From scratch (Init)**, **From a voice of the instrument…**, **From the position chosen in the Librarian**, **From the Sound catalogue…**, **From a file (SysEx)…** (a `.syx` or a single-sound file of ES Tools: `.voi`, `.drm`, `.prf`, `.mix`, `.mst`; the first sound of the editor's kind opens). One **Undo** brings back the sound you had before, with its changes. |

The [Sound catalogue](catalogo.md) also opens a copy of a sound with **Edit**.

Next to the name the editor says **where the sound comes from** (for example *Library USER1:001 (A01)*) and **where the values are**:

| State | Meaning |
| --- | --- |
| *Values confirmed by the instrument* | What you see is what is in the edit buffer. |
| *Changes sent live to the instrument* | You are editing with **Live** on. |
| *Values of the application: not yet in the instrument* | The instrument has another version: **Send** to hear it. |
| *Offline: values of the application* | The instrument is not connected. |

## Moving between parameters

At the top are the **tabs** of the five editors: the chosen one joins the box below, the others are dimmed.

On the left are the **areas**: parameters grouped by what you want to do, rather than by instrument page. For a voice: **Quick Edit**, **Oscillators / Layers and split**, **Filter and EQ**, **Envelopes**, **Velocity**, **Key tracking**, **Modulation (LFO)**, **Controllers**, **Effects** and **Arpeggiator**. Performances and multis have **Parts** instead of the oscillators, and the **Mixer**; the master has **Program**, **Zones** and **Zone controllers**; the drum kit **Kit**, **Key** and the **Key list**. Under the name of the chosen area a line says what it holds. Every parameter is in at least one area.

Each box says **which page it comes from** (for example *Element 1 · Filter* or *Common · Effects*): the page of the instrument and of the Yamaha manual where you find it. An instrument page asked for from elsewhere (the panel, the search) opens in the area that holds it.

Under the commands, **One Element** / **All Elements** (for parts **One part** / **All parts**, the same for zones and keys) changes the view:

- **One Element**: the boxes with sliders and graphs for the Element chosen on the left (buttons **1–4**).
- **All Elements**: a **table** with one row per Element (or part, zone, key in use) and one column per parameter, grouped by section. The wave or voice name stays on the left while the table scrolls. Each cell has the value and its slider: with the mouse a click moves the value there and you drag; the **right button** opens a box with **−** / **+**, the slider and a field to type it. With a finger or a pen you drag the handle, and a tap opens the box. Lists show a picture and the name. **Envelopes** and **scalings** are thumbnails in proportion: a click opens them under the row, with the large graph and the values of each stage. The editor remembers the chosen view for each type.

![The Velocity area with All Elements](img/en/editor-voice-amp.png){ .schermata }

| To | Do this |
| --- | --- |
| Change a value | Drag the slider, or use the keyboard arrows (++shift++ for bigger steps); ++page-up++ and ++page-down++ move by a quarter of the range, ++home++ and ++end++ go to the minimum and the maximum. With the mouse resting a moment on the slider, the **wheel** moves it one step per notch (++shift++ or ++ctrl++: ten steps); while the pointer moves, the wheel scrolls the page. |
| Type an exact value | **Double-click** the value, type, ++enter++. |
| Go back to the default, the starting value or the centre | The **⋯** button next to the parameter. |
| Find out what a parameter does | Select it: the **strip at the bottom** shows description, range and default value. |
| Switch an Element (or a performance part) on or off | The **light** on its button, a **right click** on the button or a **long press** (touch, pen). A struck-through number means off. |
| Edit several Elements (keys, parts, zones) together | ++ctrl++ + click or ++shift++ + click on the numbers: numeric values change by the same amount, lists and switches take the same value. |

Envelopes, filters and EQ have a **graph** with points to drag. For key and velocity ranges (Elements, parts, zones) there is a **keyboard with bands**, whose ends you drag; double-click for the whole range.

**Finding a parameter**: the **Find a parameter…** field above the areas finds a parameter by name (the instrument's too), page or group; a click, or ++enter++, opens the area that holds it and chooses it. Each result, and the strip at the bottom, says **where it is on the instrument**, for example `VOICE ▸ EDIT ▸ ELEMENT 2 ▸ [F3] FILTER ▸ FEG`.

**Notes and velocity from the keyboard**: next to note and velocity fields (key ranges, velocity ranges, scaling points) there is **🎹**: press it and play a key on the instrument or on the external keyboard, and the note (or its velocity) becomes the value. A range takes two keys, one per end. Pressing 🎹 again, or ++esc++, cancels.

**Arpeggio tempo**: next to **Tempo** there is **Tap**: tap the beats (at least two taps; it starts again after a two-second pause). With the parameter chosen, the space bar works too.

**A parameter's SysEx**: the **⋯** button has **Copy the SysEx (Parameter Change)**, the message the editor sends for that value; ++ctrl+shift+c++ copies the one of the chosen parameter. With *Show the SysEx address of the parameters* on, the message is also in the strip at the bottom.

A **"?"** next to a parameter means that only one source describes it or the sources disagree: the value is right, the description is to be checked on the instrument.

### Choosing from a list

Waves, arpeggio types, effects, filters, LFO shapes, tunings and the other lists open in a **grid** with a line under each name explaining it: for an arpeggio the time signature, bars and the kind of sound it is made for (from the Data List); for an effect its full name; for a wave what its code tells (stereo, mono, touch level, variant), marked *to check*. Filters, LFOs, velocity curves and EQs also have a small **picture**. At the top is what the parameter is for, at the bottom the explanation of the item under the pointer; search also finds words in the descriptions.

In controller destinations (ASSIGN, Control Set) effect parameters show their **real name** for the effect type chosen now ("Reverb P1 · Reverb Time") or *not used*.

**Waves** are chosen like the sounds in the panel grid: a click chooses and the screen **stays open**, so you can try more while playing; a double click chooses and closes; ++esc++, **Close** or a click outside close keeping the last choice.

For the other lists, with the instrument connected and **Live** on, **▶** plays a choice without closing: a note, the drum key or, for an arpeggio, a chord with the arpeggio on. Closing without choosing goes back to the previous value.

In performance and multi parts, **Attack**, **Decay**, **Sustain** and **Release** of Amp and Filter are **offsets** from the voice's envelope. The graph shows them that way: the **dashed** shape is *no offset*, the solid one shows what gets longer, shorter, higher or lower. It is not the voice's envelope, which depends on its Elements.

The **Effects** area has the **diagram** of the chain at the top: Insertion A and B (in series or in parallel), Chorus and Reverb with their returns, and for performances and multis the Master Effect. A click on a block opens **only that effect** below, with all the parameters of its type; the chosen block is filled. **One effect** / **All effects**, at the top right, switches to all the effects side by side, to compare them. A block is *off* when its type is Thru or No Effect; an insertion is *not used* when no Element goes through it (InsFX Send on thru or on the other insertion for all of them). The **connections** can be changed on the diagram too: the pill under the insertions goes from parallel to A → B to B → A, the one on the arrow between Chorus and Reverb opens the send's slider. Under the diagram there is always the **Routing** box, with the same connections and, for all four Elements together, where each goes (thru, InsA, InsB) and how much it sends to Reverb and Chorus. Group, Rcv Note Off, Key Assign, Alternate Group and pan of the Element are in **Oscillators / Layers and split**. In performances and multis the **Routing** box says which parts use the insertion effects of their voice: a button per part (plus the audio input and the PLG parts), **at most eight on at once**, as on the instrument (INS SW).

The **Modulation (LFO)** area has a **picture** at the top of each box: for the element LFO its course from the key press (delay, fade in, shape, speed); for the common LFO its shape, its envelope (delay, fade in, hold, fade out) and the steps of the **user wave**, which you can drag. The picture is indicative: proportions follow the values, not seconds. If the LFO moves nothing (vibrato, wah and tremolo at zero, or no amount in the destinations) the picture says so. Parameter names are plain ("Vibrato", "Restart on each key"); the instrument's name is in the tooltip.

## Listening and comparing

| Command | What it does |
| --- | --- |
| **Live** | Every change goes to the instrument at once (Parameter Change). Off, changes stay in the app until you press **Send**. |
| **Send** | Sends the whole sound to the edit buffer. Nothing is stored. |
| **Switch the instrument to …** | When the instrument is in another mode than the open sound's (for example VOICE while you edit a performance), a notice under the commands has this button: it changes mode and sends the editor's sound again, so the changes can be heard (changing mode reloads from the memory). |
| **A** / **B**, **Snapshot** | Two snapshots of the sound. **Snapshot A** saves the current values in A; then you edit, **Snapshot B**; switching between A and B you hear the difference. The app asks for confirmation before replacing values that are in neither of the two. |
| **Reset** | Back to the starting values, as opened or at the last Store. **Undo** brings the changes back. |
| **Undo** / **Redo** | Every change can be undone. |

## Copy and paste

| What | How |
| --- | --- |
| An Element, a key, a part, a zone | **Copy**, choose the destination, **Paste**. **Swap…** exchanges them. |
| A group of parameters (an envelope, an effect, the EQ) | The group's **⋯** menu › **Copy**, then **Paste here** or **Paste into all Elements** (keys, parts, zones). Envelopes can also be pasted between different types. |

## Keeping your work

```mermaid
flowchart LR
    subgraph U[You]
        A([Edited sound]) --> B{Where do you want it?}
        B -- "in the instrument" --> C["Store…: choose the USER position"]
        B -- "in the library" --> D["Back to the library<br/>or Save in the library…"]
        C --> E{Confirm?}
        E -- no --> Z([End])
    end
    subgraph AP[App]
        F[Writes, reads back, compares]
        G[Updates the open library]
        H[Updates the copy of the instrument]
    end
    subgraph S["S90 ES"]
        M[(USER memory)]
    end
    E -- yes --> F --> M
    F --> H
    D --> G
    G --> Z
    H --> Z
```

| Command | Where the sound goes |
| --- | --- |
| **Store…** | Into a USER position of the instrument. It proposes the position the sound was read from (from the instrument or the library) or that of the last Store, marked *where it comes from*. The window shows what is already in that position: what was there is lost. After writing, the app reads back and checks. |
| **Library ▾** › **Back to the library** | Into the same library position it was opened from. |
| **Library ▾** › **Save in the library…** | Into a position of your choice of the library open in the Librarian, with free and used positions. It works offline too. |
| **Library ▾** › **Save to a file (SysEx)…** | Into a `.syx` file: the edit buffer dump as the instrument sends it. It opens again with **From a file (SysEx)…** or from the Librarian, and any SysEx program can send it to the instrument. |
| **Close** | Closes the sound; if there are changes, the app asks whether to save them first. |

!!! warning "Store"
    Store replaces the instrument's position and it cannot be recovered from the instrument. At the first Store, if there is no safety copy yet, the app offers to make one (see [The safety copy](librarian.md#the-safety-copy)). With unstable communication Store is off, unless you confirm explicitly.

## If the connection drops

If the connection drops while you edit and in the meantime the instrument's edit buffer changes, when it comes back the app asks: **Restore on the instrument** (sends the app's version again) or **Keep the instrument's**. The app never writes into the instrument's memory by itself.

## The individual editors

### Voice

Common and four Elements. For each Element: wave (chosen by category or by search), pitch, filter, amplitude, LFO, EQ. The EQ shows only the values the chosen type uses: with P.EQ resonance, frequency and gain; with Boost and thru none. In the filter, the parameters the chosen type does not use stay visible but switched off, with the reason in the tooltip: the high pass (HPF) only with LPF12 and LPF6, **Distance** only with the dual filters and LPF12+BPF6, no resonance with LPF6, none with thru. With **BPFw** the resonance becomes the **Width** of the band, and the graph shows it that way.

### Drum Kit

![The Drum Kit Editor](img/en/editor-drum.png){ .schermata }

A Common level and a level for each key of the kit. The key being edited is chosen with the **Previous key** and **Next key** arrows, or with **Follow played notes**: the key you play on the instrument or on the panel becomes the one being edited.

**KEY LIST** shows all the keys in a table: wave, level, pan, tuning, alternate group, sends and output.

![The key list](img/en/editor-drum-tasti.png){ .schermata }

!!! note "Drum kits and the instrument"
    The instrument sends the edit buffer of a drum kit only when a kit is chosen. If the reading does not arrive, choose a kit on the instrument ([DRUM KITS] button) or use **Choose a kit…**.

### Performance

Four parts, each with its own voice, plus the common effects and arpeggio.

![The Performance Editor](img/en/editor-performance.png){ .schermata }

- **MIXER**: all the parts in a row with voice, channel, volume, pan and sends (pan and sends with knobs: drag them vertically, double-click to type the value); **Mute** and **Solo** (with **S** on one or more parts only those play, without muting the others one by one; **M** mutes a part even when it is soloed; **All audible** removes every M and S. For listening only: on the instrument the part goes to volume 0, but the real volume stays in the performance, even if you read it again from the instrument). The LED next to the part name lights up when the part receives notes on its channel: from the MIDI Player, from the app's keyboard, from an external controller or by playing the instrument.
- **Changing a part's voice**: **Voice…** under the part name in the MIXER, or **Choose…** in the **Parts** area. The sound grid opens, with categories, search and favourites; with **Live** the part changes on the instrument too, at once.
- **Copy from a multi…**: four consecutive parts of a multi of the open library become parts 1–4 of the performance (voice, volume, pan, sends, EQ and the other part settings) and are switched on; effects and common settings stay. It is the reverse of the multi's **Copy a performance**.
- **Voice Copier**: copies a user voice or a drum kit of the open library into a part. The options bring along with the voice its name and category, the effects (Reverb and Chorus, with the sends) and the arpeggio, so that the part sounds like the voice in VOICE mode.
- **Edit** next to the part's voice opens it in the Voice Editor (or the Drum Kit Editor). With the instrument connected it is chosen and read from the instrument; offline it is taken from the open library, if it is a user voice. A bar at the top reminds you where you came from: **Back to Performance** puts the instrument back in the performance's mode and sends it its edit buffer again. To keep the changes to the voice, store it (Store) before going back.
- The part's switch (Layer Switch) takes it out of the sound without losing its settings.
- **User voices**: if the parts use USER voices, a line below the commands lists them and says whether they are missing in the open library or differ from the instrument's. The performance does not contain the voices: elsewhere it would sound different. **Copy the voices into the library** takes them from the copy of the instrument; when you save the performance in the library the app asks whether to copy them too. The same holds for the multi.

### Multi

Sixteen parts on sixteen channels, to play songs from a sequencer or from the [MIDI Player](player.md).

![The Multi Editor, MIXER view](img/en/editor-multi.png){ .schermata }

- **MIXER** as in the performance: the strips narrow so that all 16 parts fit, and the PLG parts are in a separate group that opens on request. The part number shows the channel only when it differs; the voice category is above the name. **Voice…** under the name of each part changes its voice; the LED shows which parts are receiving notes (for example from a MIDI Player song).
- **Voice Copier**, **Copy a performance** (PF Copy), **Reset** and **GM Reset**.
- **Edit** next to a part's voice opens it in its editor, as in the performance; **Back to Multi** brings you back here.
- A new multi starts with part *n* on channel *n*.

!!! note "Part voices"
    On the instrument, in Multi mode only the Normal Voices of the parts can be edited (not Drum Kits nor Plug-in voices), and they are stored as User Voices.

### Master

A master recalls a voice, a performance or a multi and can split the keyboard into **4 zones**.

![The Master Editor](img/en/editor-master.png){ .schermata }

- **Mode**: Voice, Performance or Multi, with the recalled program. **Edit** opens the recalled program in its editor; **Back to Master** brings you back here.
- **Zones 1–4**: with **Enable Zones** on, each zone has its own channel, its own key range and what it transmits (to the internal tone generator, to the MIDI output).

### PLG parts and boards

The parts and parameters of the Plug-in boards (PLG) are handled according to Yamaha's documentation. It was not possible to try them on an instrument with the boards: the editor points this out.
