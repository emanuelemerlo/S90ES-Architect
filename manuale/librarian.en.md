# Librarian

The **Librarian** manages libraries: a complete USER memory of the instrument, that is voices, drum kits, PLG banks, performances, multis and masters, with a comment for each position.

The app's format is **`.s90es`** ("S90ES Architect library"): it has the same content as the `.all` files of ES Tools, which stay compatible for opening and saving. A library can also be opened and saved directly in the instrument's own files, to put on a USB stick:

| Format | What it holds | When to use it |
| --- | --- | --- |
| **`.s90es`** | Everything, with comments, no limit on the name | The working file, the default |
| `.all` | Same as `.s90es` | To exchange libraries with people who use ES Tools |
| **`.S7A`** (All) | Everything except comments; in addition the instrument's settings, user arpeggios and chain | On the USB stick: the instrument loads everything with FILE › LOAD, type All |
| **`.S7V`** (All Voice) | Voices only: USER1, USER2, drum kits, PLG | On the USB stick: FILE › LOAD, type All Voice (or Voice for a single one) |
| `.S7E` | Same as `.S7V`, in the format of Yamaha's Voice Editor | For Yamaha's Voice Editor, or on the USB stick |

For the instrument the file name must fit in **8 characters** (letters, digits, `-` or `_`): the app checks it when you save as `.S7A`, `.S7V` or `.S7E`.

![The Librarian](img/en/librarian.png){ .schermata }

## The window

- **Tabs** at the top: one for each open library, with an **orange dot** if it has unsaved changes (also next to the library's name) and **×** to close it. **+** opens or creates another library.
- **The library's name** at the top of the left column: a click (or a tap) **renames** it. A library already saved renames its file too.
- **On the left**: the file commands and the list of **banks**, with how many positions are used (for example *Voice · 128/128*). PLG banks say *needs the board*.
- **In the middle**: the positions of the chosen bank, with name, category and comment.
- **On the right**: the details of the chosen position: the **comment** (you type it there), the **category** (for voices, drum kits, PLG voices and performances), the voices it **uses** and who **uses** it.

| Command | What it does |
| --- | --- |
| **New…** | Asks for the name and opens an empty library in a new tab. |
| **Open…** | Shows the libraries in the **library folder** (*Documents/S90ES Architect/Libraries*), most recent first; **Browse…** opens any other file: `.s90es`, `.all`, `.S7A`, `.S7V`, `.S7E`. An instrument file you open stays tied to itself: **Save** writes it again in the same format. You can also open **S90** and **Motif** files, Voice Editor (`.W4E`, `.W2E`), Voice (`.W4V`, `.W2V`) and All (`.W4A`, `.W2A`, voices, drum kits and PLG voices only), and **Motif Rack** Voice Editor files (`.W6E`, 256 voices in USER1 and USER2): voices, drum kits and PLG voices are converted for the S90 ES with the same result as Yamaha's S90 ES Voice Editor, into a new library ("… (from S90)", "… (from Motif)", "… (from Motif Rack)") that you save where you like. Elements and keys that used samples (user waveforms) stay off, as in Yamaha's conversion. An S90 ES **SysEx** file opens too (`.syx`, and the single-sound files of ES Tools: `.voi`, `.drm`, `.prf`, `.mix`, `.mst`): it becomes a new library ("… (SysEx)") with voices, drum kits, PLG voices, performances, multis and masters; sounds dumped from the memory go to their position, those from the edit buffer to the first free position of their kind. Opening a file that is already open takes you to its tab. |
| **Save** | A new library goes into the library folder with its name, as `.s90es`. If the file's format cannot hold everything (for example an `.S7V` with performances), the app says so and opens **Save as…**. |
| **Save as…** | Name, folder and format (see the table above). Saving is safe: temporary file, `.bak` copy, automatic restore if something goes wrong. |
| **Add voices from a file…** | Adds to **this** library the voices of another file (S90 ES, S90, Motif, Motif Rack, Motif ES, MO, Rack ES, SysEx), adapting them to the S90 ES, from the chosen USER position on. To open a file as a library of its own use **Open…**. |

![Open a library](img/en/librarian-apri.png){ .schermata }

### Unsaved changes and recovery

- When you close a tab with changes, the app asks whether to save it.
- When you close the app, it asks **for each library** with changes whether to save it; otherwise the changes are lost.
- Every minute the app keeps a **recovery copy** of the changed libraries. If the app closes badly (a freeze, a power cut), at the next start it offers to **reopen** them: they come back with the changes still to be saved, tied to their file. The copies are deleted when the app closes normally.

## Organising sounds

| To | Do this |
| --- | --- |
| Rename | The **pencil ✎** next to the name (it shows on the selected row or under the pointer; always in touch mode), or ++f2++. |
| Change category or comment | In the details on the right, for the chosen position; for several positions at once **Properties…**: tick what to change (category, comment), the rest stays as it is. One undo step. |
| Open in the editor | **Double-click** the row, or **Open in the editor**. |
| Listen | ++enter++ on the chosen row, or **Listen**: the sound goes to the edit buffer (nothing into memory) and the app plays a short phrase suited to the category; **Stop** ends it. If the instrument is in another mode, the first program of the right type is chosen first (for example PRE1 001 for a voice). |
| Listen while browsing | **Listen on selection**: every position you choose (and stay on for a moment) goes to the instrument's edit buffer, without a test phrase: you play it. Like the Monitor of Yamaha's Voice Editor. |
| Search | The field at the top (++ctrl+f++): name, category or comment, in **every bank of every open library**. ++enter++ or a double click takes you to the position. |
| Choose several positions | ++ctrl++ + click, ++shift++ + click, **Select all** (++ctrl+a++), **Invert**; **Deselect all** (++esc++) keeps only the current position. |
| Move | **▲ ▼**, or **drag** the chosen rows within the list. On a tablet: long press, then drag. |
| Copy into another library | Drag the rows onto the other library's **tab**: they go into the first free stretch of the same bank. |
| Copy and paste | **Copy**, choose where, **Paste**: the pasted positions replace the chosen ones. |
| Empty | **Empty**. |
| Swap two positions | **Swap…**, also between different banks of the same type. |
| Really reorder | **Sort selection ▾**: by name (A → Z, Z → A), by category, by comment. |
| Just look in another order | Click a column header: the view is sorted, the memory is not. **Position** goes back to the instrument's order. |
| Undo | **Undo** / **Redo**: every operation is one step. |

### Dependencies

A performance uses up to 4 voices, a multi up to 16, and a master recalls a voice, a performance or a multi. The Librarian knows this:

- rows have the labels **uses** and **used**, besides the colour;
- when you move or swap a voice, the performances and multis that use it **point to the new position**;
- when you copy a performance or a multi, the app can bring along the voices it uses. In the **⋯** menu choose whether to do it **always**, **never** or **asking** each time. Voices already present elsewhere are reused, the others go into the first free positions.

### Duplicates

**Duplicates…** finds positions with the same type and the same data. The comment does not count; the name does, unless you tick **The name does not count**. The instrument's empty positions (named «Init…», such as «Init Voice» or «Init Multi») are left out. For each group you tick the copies to empty; the first unticked one stays, and the parts that used the others point to it. It can be undone.

### Checking before transmitting

⋯ › **Check the library…** reports the used voices that are missing and the PLG boards needed. The same warnings appear before transmitting.

## Listening and editing

| Command | What it does |
| --- | --- |
| **Listen** | Sends the chosen sound to the instrument's edit buffer. Nothing is stored. |
| **Select on the instrument** | Sends the Program Change: the instrument recalls what it has **in its own memory** at that position, not the library's version. |
| **Open in the editor** | Opens the sound in its [editor](editor.md). When you are done, **Back to the library** brings it back here. |
| **From edit buffer** | Replaces the chosen position with the sound currently in the instrument's edit buffer. |

## Receiving from the instrument

**Receive from the instrument…** reads the chosen banks from the instrument's memory and replaces the same banks in the library (it can be undone). **Nothing is written to the instrument.** For a few positions there is **Receive the selection**.

```mermaid
sequenceDiagram
    actor You
    participant App as Librarian
    participant S90 as S90 ES
    You->>App: Receive from the instrument… (chosen banks)
    loop for each position of the chosen banks
        App->>S90: Dump Request (position)
        S90-->>App: Bulk Dump
        App->>App: puts the sound into the library
    end
    App-->>You: summary, the library is changed
    Note over App: the copy of the instrument is updated too
```

!!! note "PLG voices"
    The voices of PLG boards do not answer the data request: they cannot be received.

## Transmitting to the instrument

**Transmit to the instrument…** writes the chosen banks into the instrument's memory. Each used position replaces the instrument's, then it is **read back and checked**; empty positions are not sent. **Transmit the selection…** writes only the chosen positions (with the voices they use, if you ask: those go first).

During a transfer a bar at the bottom of the window, on every page, shows how far it is, the percentage and the time left; **Stop** ends it after the position being transferred. Meanwhile you can browse the catalogue, organise libraries and edit in the editors: changes for the instrument wait and are sent when it ends, in order. Songs in the MIDI Player play after it.

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B["Transmit to the instrument…"]
        B --> C[Choose the banks]
        C --> D{"Write to the instrument?"}
        D -- no --> Z([End])
    end
    subgraph AP[App]
        E[Warnings: missing voices, PLG boards]
        F{Unstable communication?}
        G[Writes one position]
        H[Reads it back and compares]
        I[Summary]
    end
    subgraph S["S90 ES"]
        M[(USER memory)]
    end
    C --> E --> D
    D -- yes --> F
    F -- "no" --> G
    F -- "yes: only if you force it, this once" --> G
    G --> M
    M -.-> H
    H --> G
    H --> I --> Z
```

!!! warning "Overwriting"
    What is in those positions of the instrument is lost. If you have not saved it, first receive the banks into a library and save it.

## Saving for the instrument (USB stick)

In **Save as…** choose the instrument's format:

- **`.S7V`** (or `.S7E`): the library's voices. Empty positions get an initial voice (*Init Voice*, *Init Kit*).
- **`.S7A`**: the whole library. An All file also holds the instrument's settings, user arpeggios and chain, which a library does not have: the app takes them **unchanged** from an All file saved by your S90 ES (for example the backup made with FILE › SAVE, type All). If the library was opened from an `.S7A`, it uses that one; otherwise it asks you for it. Next to the `.S7A` the app creates an empty `.S8A` file with the same name, as the instrument does: copy both onto the stick.

!!! warning "Before loading"
    Loading replaces the instrument's user memory (with All also the settings, unless you tick *without System*). First save it on the stick with **FILE › SAVE**, type **All**. The files the app writes rebuild identical to Yamaha's originals, but loading them on the instrument is still to be tested.

## The copy of the instrument

The app remembers the instrument's USER memory as it last saw it, and loads it again at every start: it is what gives names to the panel and to the data dial grid. It updates itself at every read or write and when you choose a memory on the instrument.

| In the ⋯ menu | What it does |
| --- | --- |
| **Update the copy: read the whole memory (about 3 minutes)** | Reads the whole USER memory again. Useful if you changed many things on the instrument without the app. |
| **Open the copy of the instrument as a library** | Opens it in a tab, to look at it or save it with a name. |

### The safety copy

Before the first write to the instrument (Store from an editor or the Catalogue, transmitting banks or a selection) the app opens **Before writing to the instrument**: it reads the whole memory (about 3 minutes) and saves it as a **safety copy**, a library file in the library folder (`S90 ES copy` with date and time) that does not change afterwards. It opens from the Librarian like any library. **Continue without a copy** writes anyway; **I keep my own copies: do not ask again** turns the question off. After the first saved copy the question does not come back.

By default the Librarian **starts from the copy of the instrument**: the tab is called **Instrument (last read)** and the date of the reading is on the left. The instrument may have changed since then (changes made without the app): **Check with the instrument** reads the memory again (about 3 minutes) and updates in the copy **only the positions that changed**, saying how many. Until you change it, the copy does not ask to be saved.

## Other commands of the ⋯ menu

| Command | What it does |
| --- | --- |
| **Export the names (.txt)…** | A text list of the positions and names. |
| **Export a Cakewalk/SONAR instrument definition (.ins)…** | The names of the user voices for Cakewalk and SONAR. |
| **At start-up**: **The instrument as last read** (default), **New empty library**, **Reopen the last library** | What the Librarian does when the app starts. |
