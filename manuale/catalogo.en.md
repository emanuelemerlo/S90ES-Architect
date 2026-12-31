# Sound catalogue

The **Sound catalogue** puts all the sounds of your files into a single archive, even if they are spread over dozens of libraries and folders. You search it as a single list, listen to the sounds on the instrument and bring the ones you need into a library or straight into the instrument.

![The Sound catalogue](img/en/catalogo.png){ .schermata }

## Filling the catalogue

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B["Import a folder…"]
        B --> C[Choose the folder with your libraries]
        E[Check the proposal: packages, names, files to include] --> F[Import]
    end
    subgraph AP[App]
        D["Examines the files: formats, sounds, documents<br/>and proposes a package per library"]
        G["Copies the files into the archive<br/>and computes a fingerprint for each sound"]
        H[Skips identical files already imported]
    end
    C --> D --> E
    F --> G --> H --> Z([Sounds in the catalogue])
```

1. **Import a folder…** and choose the folder with your libraries (subfolders included).
2. The app proposes a **package** for each library it finds: you can rename it and leave out packages or single files.
   If the same file, identical byte for byte, is in more than one subfolder (for example the same library copied twice), a notice says so and **only one copy** of each group is selected: the one in the package with more documents, otherwise the one less deep in the folders. **Choose…** shows the groups and lets you decide which to import, at least one per group; **One of each** and **Import all** change the choice at once. In the list of files, the duplicates say "identical to N other files". A package left with no sound files is not imported, its documents neither, so no folder with only manuals appears in the catalogue.
3. **Import**. The files are copied into the catalogue's **archive**, so they stay available even if you move or delete the originals. Identical files already present are skipped.

The **documents** that come with a library (notes, lists in PDF or text) are imported with it and open from the details panel.

The archive is in the folder `Documents/S90ES Architect/Catalogo suoni`, or in the one chosen in [Settings](impostazioni.md): just for you or for every user of the computer.

## The same sound, several times

For each sound the catalogue computes a **fingerprint** of the parameters that matter for the sound, and uses it for two things:

- **Copies**: the same sound, with the same parameters, in different libraries or positions, even with different names. With **One row per sound** on, the copies appear in a single row; the **Copies** column says how many there are and a click shows where they are.
- **Versions**: sounds with the same name but different parameters. The group appears in a row that opens (**Expand versions** / **Collapse versions**); the first is the reference version and for each of the others the catalogue says how it differs.

The fingerprint ignores the bytes that do not change the sound: a voice that went through the instrument is recognised as the same as the original even if the instrument cleared unused values.

## Searching

| Tool | Use |
| --- | --- |
| **Search** | Name, comment, library, category. |
| **Libraries** (on the left) | **All sounds**, or an imported library, with the number of sounds and documents. **Find a library…** filters them by name. |
| **Categories** | Which categories and subcategories to show. |
| **View filters** (on the right) | Origin (S90 ES or **adapted** from other models), rating, **Favourites**, **Commented**. **Clear all** removes them. |
| Column headers | Sort by name, category, library, position, copies, origin. |

An **adapted** sound comes from another model of the family (for example the Motif ES) and has been converted for the S90 ES: the label says where from.

## Listening to and using a sound

The **Preview** buttons, above the list, decide what happens when you choose a sound. The sound goes to the instrument's edit buffer: nothing is stored. If the instrument is not in Voice mode, the app switches to it first, because only there the sound can be heard.

| Button | What happens |
| --- | --- |
| **Off** | Nothing: choosing a sound sends nothing to the instrument. |
| **Send only** | The sound goes to the instrument and you try it on the keyboard. |
| **Category** | The app plays the phrase suited to the category, like **Listen**. |
| **Slow** | A few legato notes with the last one held, about 3 seconds: for attack, tone and release. |
| **Fast** | One octave up and down in sixteenths, about 2 seconds: for the response on fast notes. |
| **Chords** | C, A minor, F, G and C again: for pads, strings and layers. |

With a phrase chosen you just move through the list with the arrows and listen, without touching the instrument; **▶ Play again**, **Listen** or the **space bar** play it again without sending the sound again. Tapping another button while a phrase is playing starts the new one at once. Basses play two octaves lower, with only the root in the chords; drum kits always play their rhythm. The choice is kept for next time.

If the sound has its **arpeggio on**, instead of the phrase the app holds the chords C, A minor, F and G, one bar each at the sound's arpeggio tempo, changing them on the downbeat: so the arpeggio stays in time (one note for basses and drum kits). This also applies to the panel's sound grid, where the phrase starts as soon as the app has read the sound back from the instrument, about a second after the click.  In MASTER the arpeggio is the one of the program the master recalls, if it is a USER memory in the copy of the instrument's memory; for presets the app cannot know it and plays the normal phrase.

### Trying sounds on your song

In the [MIDI Player](player.md), next to each channel there is **Try**: it opens the catalogue with the strip "Trying sounds on channel N of "song"" at the top. From there every sound you choose plays on that channel of the song, also while the song goes on, without writing anything to the instrument's memory. The instrument switches to MULTI if needed: the sound goes to the Multi part of that channel. **‹ ›** change channel. While the song plays the preview phrases are silent. Normal voices can be tried; drum kits cannot (on the instrument a part can only be assigned a kit that is already there).

- **Keep this sound…** (with the song stopped) writes it to a USER position, after confirmation: the only write. Then the part uses it. To keep it, store the Multi or save the song's setup.
- **Back to the sound before** sends the Multi back as it was before the tries.
- **Back to the player** returns to the song; **Done** closes the strip and the catalogue goes back to the usual preview.

In the details panel of the chosen sound:

| Command | What it does |
| --- | --- |
| **Listen** | Sends the sound to the edit buffer and plays the phrase chosen in Preview; with **Off**, **Send only** or **Category**, a short phrase suited to its category (a melody for piano and organ, chords for guitar, long chords for strings and pads, a bass line, a rhythm for drum kits). |
| **Write to the instrument…** | Stores it into a USER position, after confirmation. |
| **Edit** | Opens a copy in the Voice Editor or in the Drum Kit Editor; the catalogue does not change. |
| **Add to the library** | Puts it into the library open in the Librarian, at the position you choose (the first free one is proposed). |
| **Rating**, **Favourite**, **Comment** | Your notes on the sound, also used by the filters. |

### Several sounds together

Choose several sounds (++ctrl++ + click, ++shift++ + click, ++ctrl+a++) and use **Add to a library…**. The window shows the **bank grid** (USER1 or USER2, with how many free positions each has):

- the target library is in the title and in the **Into the library** box, outlined in colour; the one active in the Librarian is marked **active**;
- **free** positions are green (including those with *Init Voice*);
- the sounds go into the **free positions** from the first one on: each destination cell shows the number and name of the sound;
- **tap a cell** to start from there; with **One after another, replacing** the sounds take the positions one after the other even if they are used (in orange), and when the bank is full they go on into the next one;
- with a single sound just tap the position you want;
- replacing used positions asks for **confirmation**; Undo in the Librarian brings them back.

The origin of each sound can go into the comment. The window works the same way with mouse, keyboard, finger or pen.

![Add to a library](img/en/catalogo-aggiungi.png){ .schermata }

```mermaid
sequenceDiagram
    actor You
    participant Cat as Catalogue
    participant Lib as Librarian
    participant S90 as S90 ES
    You->>Cat: you select a sound
    Cat->>S90: Bulk Dump to the edit buffer
    You->>S90: you play the keyboard
    You->>Cat: Add to a library… (several sounds)
    Cat-->>You: preview of the positions
    You->>Cat: confirm
    Cat->>Lib: the sounds into the chosen positions
    Note over Lib: then Transmit to the instrument,<br/>whenever you like
```

## Collections

A **collection** is your own choice of sounds from different libraries, with no limit and in the order you like, for example "Live 2027" or "Pads". You create it with **New collection…** and fill it with **Put in a collection ▾** or by dragging sounds onto the collection. The order of the collection is the order they will have in the banks when you put it into a library. Deleting a collection does not delete the sounds.

## Consolidating the catalogue

The same file imported from more than one folder (for example a package copied twice) multiplies the copies of its sounds without adding anything. **Consolidate…**, under the list of libraries, shows the files **identical byte for byte** that are present more than once, in groups; the same command appears in the **Where … is** window when some copies of the sound come from such files.

- Of each group one is proposed to stay (the package with more documents, then the one imported first) and the others to be taken out; change the choice with the boxes, but at least one file of each group stays. **Proposed choice** and **Keep all** reset the choice.
- Each row says which folder the file was imported from; hover it to see where it is in the catalogue.
- Files that only share some sounds are never touched: only identical files.
- **Move to the bin** takes them out of the catalogue. If a package is left without files, its documents identical to ones that stay elsewhere follow it, and the package leaves the list; folders left empty go to the bin with the files.
- Favourites, ratings, comments and collections are not lost: the sounds are the same as in the copy that stays.

### The bin

**Bin…** lists every consolidation with its date, how many files and sounds it took out and when it will be deleted. **Put back** brings back files, folders and packages as they were; **Empty the bin** deletes everything at once, after confirmation. Left alone, the bin empties itself after **60 days**: the time is chosen in **Settings › Sound catalogue › Bin** (30, 60, 90 or 180 days).

## Checking the catalogue

Each time it opens the catalogue, the app checks in the background that its files are in its folder. If the catalogue was copied from another computer or folder and the copy is incomplete, a notice appears at the top of the page. **Check the catalogue…** (also from the button under Consolidate and Bin) shows the **missing** files, those that **changed size**, and those in the folder that the catalogue does not know.

- **Look in a folder…**: point to where the originals are, for example the catalogue's copy on the other computer or a backup disk. Files are recognised by their content, also with other names, and put back in place.
- **Take out of the catalogue…**: takes out the entries of the missing files, with their sounds. They go to the catalogue's bin and can be put back.
- Files the catalogue does not know stay where they are; to add them, import them.

## Updating a library: versions and variants

If you import again a folder that is already in the catalogue (same source folder, or a library with the same name), the app recognises it. If nothing has changed it says so and imports nothing. If something has changed, the proposal shows how many files have changed, how many are new and which are **no longer** in the folder, and lets you choose:

- **New version** (usually proposed): replaces the version in the catalogue. Only the latest appears among the sounds; the previous one stays in the library's history.
- **Variant**: a library of its own next to the original, with a name you choose (for example a set for live). Both appear.
- **Separate library**: no link; only the files that are not in the catalogue yet are imported.

Files that have disappeared from the source folder are not part of the new version: the app lists them at the end of the import, and they stay in the previous version. Files identical between versions are stored once.

A library with several versions shows the **N versions** badge under its name; a variant shows **variant of "…"**. A click opens the history, newest first: for each version the date, where it comes from, what changed from the previous one (sounds added, changed and removed, with the names on request; a file more with the same sounds, such as the same library in another format, does not count as a change) and a **note** of yours, to remember what it is for. From here you can **show the sounds** of a previous version, **make it current** again or **delete it**.

## Removing a library

The **Remove the library from the catalogue** button, on the library's row on the left, removes it with its sounds and documents from the archive, together with its previous versions; its variants stay. Your original files are not touched.
