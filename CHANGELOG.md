# Changelog

All notable changes to S90ES Architect. Versions follow [Semantic Versioning](https://semver.org/).

## Unreleased

- **External controller**: with the new option in MIDI connection, the knobs and sliders of the keyboard on the auxiliary input move the parameters of the editor in view (volume, pan, reverb, chorus, cutoff, resonance, attack, release; in a multi, the part on the controller's channel), like the sliders of ES Tools.
- Performance Editor: **Copy from a multi…** puts four consecutive parts of a multi of the open library into parts 1–4 of the performance, switched on (the reverse of the multi's Copy a performance).
- Librarian: **Listen on selection** sends every position you choose to the instrument's edit buffer, without a test phrase, so you can play while browsing (like the Monitor of Yamaha's Voice Editor). The setting is remembered.
- Editor, keyboard: Page Up and Page Down move the chosen parameter by a quarter of its range, Home and End set it to its minimum and maximum (as the sliders of ES Tools).
- **Librarian, category and properties**: the category of a voice, drum kit, PLG voice or performance can be changed in the details on the right; **Properties…** changes the category and/or the comment of several positions at once, in one undo step. Before, the category could be changed only in the editor.
- **S90 ES SysEx files**: a SysEx file with bulk dumps of the S90 ES (`.syx`, also the single-sound files of ES Tools: `.voi`, `.drm`, `.prf`, `.mix`, `.mst`) now gives its sounds. Before, it was recognised but no sound came out of it. The Librarian opens it as a new library with voices, drum kits, PLG voices, performances, multis and masters: those dumped from the memory go to their position, those from the edit buffer to the first free position of their kind. "Add voices from a file…" and the sound catalogue take its voices. Other MIDI data in the file are skipped; incomplete sounds are left out and counted.
- **Editor, sound files**: New sound ▾ › **From a file (SysEx)…** opens the first sound of the editor's kind in a SysEx file; Library ▾ › **Save to a file (SysEx)…** saves the sound being edited as the edit buffer dump the instrument sends, which can be sent back to the instrument or opened again.
- **Faster catalogue import**: the sound fingerprint (used to recognise the same sound in different files) no longer looks up every parameter for every voice, and files are read in one go instead of byte by byte. Importing the test catalogue (241 files, 48,640 sounds) went from 45 s to 3.5 s in a Debug build; fingerprints are unchanged (checked on 64,512 voices), so existing catalogues need no re-import.
- **Timings in the log**: folder scan and import write how long each phase took (reading, fingerprints, recognition, copying, index, versions, saving) and how long the catalogue view took to refresh.
- **S90, Motif and Motif Rack files** (Voice Editor .W4E/.W2E/.W6E, Voice .W4V/.W2V, All .W4A/.W2A): voices, drum kits and PLG voices are converted for the S90 ES with the same result, byte for byte, as Yamaha's S90 ES Voice Editor (for the Motif and the Motif Rack, its chain through the Motif ES). Checked on thousands of test records and on 27 real files (their voices, drum kits and PLG voices give the same result as Yamaha's converter): the voices and drum kits of ten libraries (nine S90, one Motif Rack) are identical to the S90 ES versions their authors distributed. Elements and drum keys that used samples (Motif user waveforms) stay off, as in Yamaha's conversion. Performances and masters of All files are not converted. The sound catalogue imports their voices as adapted; the Librarian opens the file as a new library (USER1, drum kits, the three PLG banks) and "Add voices from a file…" takes its voices.
- Motif Rack ES files: the third bank of user voices (USER 3, 128 voices) is read too; before, only the first two banks were imported. Voices converted from Motif Rack ES and Motif ES files are now identical to those converted by Yamaha's Voice Editor for S90 ES (Knob Function of Rack ES voices; the waveform number of Elements that used a user waveform, which stay off).
- Catalogue, import: a library whose sound files are not imported (all already in the catalogue, all copies of files imported with another library, or not readable) is not created, and its documents are not copied; before, a folder with only its manuals stayed in the catalogue.
- Catalogue: two libraries whose names differ only in upper and lower case (such as "VOICES" and "Voices" from two source folders) get separate folders in the catalogue; before, on Windows they ended up in the same folder and "Check the catalogue" listed the files of one of them as not in the catalogue. The check now compares paths without regard to case, so catalogues made before this change show no false entries.
- Catalogue, new version of a library: a file more with the same sounds (another format of the same library, a copy) no longer counts as changed sounds. A sound is "changed" only when the one of the previous version is gone and another with its name took its place; a new sound next to the old one is "added". Before, importing again a library with one file more reported almost every sound as changed.
- Catalogue, import: a long summary scrolls inside the window and Close stays visible; Esc closes the window once the import is done. The bar at the bottom shows only the first line of the summary instead of letting the rest run over the page.
- Instrument panel: the wooden end cheeks are drawn flat with slightly bevelled edges, as on the real S90 ES; before they looked rounded.
- MIDI: a dump with another Device Number (another instrument on the same MIDI line) is no longer taken as the reply to a read. Checked on a real S90 ES: with Device No. 1 and with "all" it replies with number 1, and with a number different from the app's it does not reply ("Device number mismatch" on its display). Replies with number 1 are always accepted, because with "all" and another number in the app it is not yet known which number the instrument uses.
- MIDI Player: MIDI Clock pulses are evenly spaced also with files of less than 24 ticks per quarter note (before, several pulses fell on the same tick and went out in bursts). When an A-B loop jumps back to A with MIDI Clock on, a sequencer that follows the clock gets the new position (Stop, Song Position Pointer, Continue), as with a manual move. (From a fourth external code review.)
- MIDI Player: turning MIDI Clock on while a song plays starts the pulses from where the song is, instead of sending at once all those of the part already played. The Song Position Pointer is exact with every file resolution. (From a third external code review.)
- Librarian: the automatic recovery copy of unsaved libraries is written as a whole new set, and the previous one is removed only when the new one is complete: an error such as a full disk no longer deletes the last good copy.
- MIDI Player: saving a song in Format 0 over an existing file leaves the old file intact if the writing fails.
- MIDI: when changes held during a transfer cannot be sent at its end (the port went away), the app says how many did not reach the instrument.
- MIDI: a reply with a wrong checksum or missing blocks is asked again, like a reply that does not arrive, before giving an error. Dumps of other positions no longer extend the wait for the reply asked. (From a second external code review.)
- MIDI: a Store to a bank of another kind of sound, or to a position the bank does not have, is refused by the core itself, whatever the caller checked.
- MIDI Player: MIDI Clock sends exactly 24 pulses per quarter note with every file resolution (with 100 ticks per quarter note it sent 25).
- MIDI Player: a MIDI file with a status byte where a data value belongs is refused as damaged, instead of playing a different note.
- Files: a write that fails at the end (disk full) is reported instead of leaving a cut file.
## 1.0.0-rc.4 — 28 December 2026

**Update recommended**: 1.0.0-rc.3 sets the Master Effect's Dry/Wet of performances and multis to almost dry when it stores or transmits them.

- MIDI: **the Master Effect's Dry/Wet is kept again.** Since 1.0.0-rc.3 a Store or a bank transfer of a performance or multi set it to 0, so the instrument kept 1 (almost dry); the copy check then reported "the data read back differ" for every performance and multi with a master effect that uses it. Found while sending a full memory back to a real S90 ES.
- Editor: after changing the type of an effect, the editor reads that effect back from the instrument and shows the values of the new type that the instrument loaded, instead of the old type's ones.
- Editor, table of all Elements (parts, zones): with the mouse a click on a slider sets the value there and drags, without opening the box; the box (− / +, typing a value) opens with the right button. Lists, touch and pen work as before.
- MIDI: **a Store or a bank transmit sends the patch as it is.** Before, the effects were "conformed" first to what the app thinks the instrument keeps, and a wrong table changed data (the Master Effect's Dry/Wet). Now the conformed version only helps to read the check: a byte that differs is accepted if it is what the instrument is expected to keep, and the copy of the instrument's memory takes the data as read back. A wrong expectation can at most show a difference, never change a sound. (From an external code review.)
- MIDI: a reply to a read must be for the position asked: a dump of another position (a late reply, a dump sent from the instrument) is skipped instead of being taken for the one asked.
- MIDI: when the end of a write (Bulk 11 00 00) does not reach the instrument, a Store or a transmit no longer says "written and verified", and the copy of the instrument's memory is not updated.
- MIDI: data with values above 127 (a damaged file) is refused instead of being sent: in a SysEx message such a byte would be a status byte.
- MIDI Player: SysEx split over several events (F0 then F7 continuations) is joined into one message; F7 "escape" packets are sent only when they carry a complete message, never as loose data bytes, and stay escape packets when the song is saved.
- Catalogue, add to a library: the target library is in the window's title and in an outlined box. With many sounds the window opens at once with "Reading the sounds…", and sounds that come from the same file are read once (256 voices of one file: a moment instead of tens of seconds).
- Catalogue: **Find a library…** above the list of libraries filters them by name. The New collection window no longer lets its box run out of the frame.
- Librarian: a transfer shows a bar at the bottom of every page, with the percentage and the time left (estimated from the time each kind of position takes, at the speed seen so far: a drum kit takes ten times a voice), and what you can do meanwhile. Live changes made during a transfer (editors, mixer, settings, sounds sent to the edit buffer) wait and are sent when it ends, in order; Play in the MIDI Player waits too, instead of stopping the transfer.
- MIDI: the Release of Wah+Distortion+Delay and Wah+Overdrive+Delay goes from 52 to 67, as the instrument keeps it; a Store changed a valid value to 15. The EQ of the PLG parts of a performance is written as the instrument keeps it, so sending performances no longer reports differences there.
- Catalogue, add to a library, "One after another, replacing": when the chosen bank is full the sounds continue in the next bank of the same kind (256 voices from USER1:001 fill USER1 and USER2); before, the rest stayed out.
- Librarian: opening a library that is already open with unsaved changes says so: what you see is the changed copy, not the file.
- Parameters checked again against the Data List: the Multi parts can now set the reception of Bank Select, Program Change and Pan (from the Data List, to be verified on the instrument), and the Receive Volume/Expression switch has its right name. In the instrument settings, Effect Bypass and Individual Output Gain are shown as choices instead of raw numbers.
- Performance and Multi, Effects: the Routing box shows which parts use the insertion effects of their voice (Insertion Part Sw, at most eight at once, as on the instrument), with a button per part, A/D input and PLG parts. Before, this setting appeared as an "Enable" switch on the A/D Input page that read a reserved byte.
- Editor, Effects: **one effect at a time.** A click on a block of the diagram opens only that effect below (the chosen block is filled); One effect / All effects switches to all of them side by side, to compare. An insertion that no Element goes through is shown as not used. **Routing**: the connection of Insertion A and B and the Chorus → Reverb send can be changed on the diagram itself; a Routing box under it, always visible, has them too, with where each Element goes (thru, InsA, InsB) and its Reverb and Chorus sends, all four Elements together. Element group, note off, key assign, alternate group and pan are in Oscillators / Layers and split.
- Editor tabs: no thin line between the chosen tab and the box below it.
- Editor, Performance and Multi: an area shows in One part the same parameters as in All parts. Envelopes no longer has Volume, Dry Level, Cutoff and Reso (they are in Parts and in Filter and EQ); All parts has a FEG depth column.
- Version: a build folder configured for an earlier version no longer shows the old version number (a build of rc.3 showed rc.2).

## 1.0.0-rc.3 — 23 December 2026

- Editor: **new organisation by areas.** On the left the parameters are grouped by what you want to do (Quick Edit, Oscillators / Layers and split, Filter and EQ, Envelopes, Velocity, Key tracking, Modulation, Controllers, Effects, Arpeggiator; Parts and Mixer for performances and multis, Zones for the master, Key for the drum kit) instead of by instrument page. Each box says which instrument page it comes from. The view by page is gone; an instrument page asked for from the panel or the search opens in the area that holds it.
- Editor: **All Elements / All parts / All zones / Keys in use**: a table with one row per Element, part, zone or key and the area's parameters in columns, with sliders you can drag, envelope and scaling thumbnails that open under the row, lists with their pictures. The first columns stay in place while the table scrolls. The choice is remembered for each editor.
- Editor: the five editors are real tabs; the command bar fits on one line at 1080p (Library menu, shorter labels, larger undo, redo and snapshot icons); the mode notice and its button stay under the commands even without a sound; Read with the instrument in another mode offers to switch mode (or to choose a kit).
- Mixer: the strips adapt to the width, so the 16 parts of a multi fit; pan and sends are knobs (drag vertically, double-click to type); PLG parts are in a separate group; the channel is shown only when it differs from the part; the category is above the voice name; the voice button uses the waveform icon everywhere.
- Log: messages in plain words with readable date and time; technical details and the Log menu entry only in developer mode.
- Librarian: Duplicates leaves out the instrument's empty positions ("Init Voice", "Init Multi"…).
- MIDI: before a Store, effect parameters are written as the instrument keeps them: values the chosen type does not use go to 0, values out of range to the nearest limit. A sound from the Catalogue with such values was stored correctly but reported as "written, but the data read back differ".
- MIDI: after a Store, the instrument is set to the position just written (when it is in that mode), as after a Store on the panel; the display had gone to PRE1 001.
- Librarian and Catalogue: the rename button is a drawn pencil instead of the ✎ character, which was hard to recognise.
- Editor: the wave list has narrower tiles, so more waves fit on screen.
- Editor: in Performance and Multi, the Amp and Filter envelope offsets of each part (Attack, Decay, Sustain, Release) have a graph you can drag. It is relative to the voice: the dashed shape is "no offset", the solid one shows what gets longer, shorter, higher or lower.
- MIDI Player: with MIDI Clock on, a song whose last notes end exactly on a clock beat no longer freezes the app at the end with those notes left on.
- MIDI: **writes to the user memory now survive switching the instrument off.** Until now a Store (from the editors, the librarian banks or the full memory) reached only the instrument's working memory and was lost at power off. Writes now go between the Yamaha bulk control messages 10 00 00 and 11 00 00, then wait about 2.4 s while the instrument saves; a bank or full-memory transfer saves once at the end. Verified with test F5 on a real S90 ES.
- Linux: the AppImage no longer fails to start on Wayland ("Failed to create RHI"). It starts on X11 through XWayland unless `QT_QPA_PLATFORM` says otherwise, and now carries the Wayland graphics plugins for those who choose Wayland.
- MIDI: notes from an external keyboard on the auxiliary input reach the instrument (and MIDI Thru) straight from the MIDI thread, no longer delayed while the app is busy re-reading the instrument.
- Editor: the mouse wheel moves a slider one step per notch (ten with Shift or Ctrl), once the pointer rests on it for a moment; while the pointer moves the wheel still scrolls the page. Touch and pen are unchanged.
- Editor: Elements (and performance parts) are switched on and off from their buttons: the light, a right click or a long press. An Element that is off has its number struck through.
- Editor: the wave list stays open after a click, like the panel's sound grid, to try waves while playing; a double click chooses and closes.
- Editor: Store proposes the position the sound was read from (instrument or library) or the last one it was stored to.
- Editor: filter parameters that the chosen type does not use are switched off, with the reason (HPF only with LPF12/LPF6, Distance only with the dual types and LPF12+BPF6, no resonance with LPF6 or thru). With BPFw the resonance is shown as Width, and the graph draws a band that widens with it. The extra HPF is now drawn on the graph with LPF12 and LPF6. "Dist" is now "Distance".
- MIDI: after the instrument is switched off and on again (USB ports disappear and come back) the app reconnects by itself, when automatic reconnection is on.
- MIDI: a send to the edit buffer that arrives while another transfer is running waits for its turn instead of failing; if several arrive, only the last one is sent.
- Instrument tests: F5 no longer stops when the instrument is switched off as it asks; it waits up to a minute for the instrument to come back online; its second phase writes even if the connection is briefly unstable after power on, says so if the write was refused, and the editors do not ask about the edit buffer while tests run.
- Editor and panel: values centred on zero (PEG/FEG levels, sensitivities, offsets, tuning, pitch bend) show a "+" when above zero, as on the instrument's display.
- Librarian: a double click opens the patch in its editor; renaming is done with the pencil next to the name (touch-friendly) or F2.
- Developer tests: F5 checks whether a stored voice is kept after switching the instrument off, as today and between the bulk control messages 10 00 00 / 11 00 00.

## 1.0.0-rc.2 — 20 December 2026

- Panel: the labels of the rear connectors (FOOT CONTROLLER, FOOT SWITCH, BREATH, MIDI, USB) along the back edge, as printed on the instrument.
- Panel: [INFORMATION] shows its text in pages that fit the display, turned with the data dial or DEC/INC; the cursor buttons move to another parameter with the information open. The range is shown only for numeric values, and the path is shortened from the start.
- Panel: long page titles in EDIT (MASTER EQ, EFFECT) no longer overlap; they get smaller to fit their place.
- MASTER mode: the panel's ARPEGGIO lamp and the in-time preview follow the arpeggio of the program the master recalls, when it is a USER voice, performance or multi in the copy of the instrument's memory.
- Preview (catalogue and sound grid): with a sound whose arpeggio is on, the app holds C, A minor, F and G for one bar each at the arpeggio's tempo, changing on the downbeat, so the arpeggio plays in time.
- Sound grid (data dial, CATEGORY SEARCH, voices of the parts): a click can also play a short phrase, with the same preview setting as the catalogue (None, Category, Slow, Fast, Chords) and ▶ Play again, so the sound can be heard when nothing is playing. Double-click still chooses and closes; while a song plays the phrase stays silent.
- Panel: in EDIT, a long value (for example the arpeggio type) no longer overlaps the parameter name on the display; it gets smaller and is shortened if needed.
- Panel: outside EDIT, in VOICE, PERFORM and MULTI, [SF1]–[SF5] choose the arpeggio type assigned to each button (ARP1–ARP5), as on the instrument. The display marks the assigned buttons with ♪ and highlights the type in use.
- Panel: in EDIT, [INFORMATION] shows on the display the explanation of the chosen parameter (range, default value, value before the changes, description); any other button goes back to the page. Outside EDIT, [F1]–[F6] and [INFORMATION] say what they are for instead of a generic message, and do not enter EDIT by themselves.
- Panel: the pitch bend and modulation wheels look like the instrument's: slightly rough, with the smooth half-moon notch that shows their position (in the middle for pitch bend, towards the player for modulation at zero) and turns with the wheel.

## 1.0.0-rc.1 — 18 December 2026

- Fixed: in VOICE and PERFORM the app's keyboard and the catalogue's preview phrases played on the TRACK SELECT channel, which the instrument does not listen to in those modes, so nothing sounded. The TRACK SELECT channel now applies in MULTI; otherwise the basic receive channel is used.

- Fixed: while the MIDI Player was playing, sounds chosen in the catalogue (and other sends to the edit buffer) were refused ("The MIDI player is playing"); now they go out between the song's events. Writes to memory still wait for Stop.
- Fixed: the first sound chosen in the catalogue right after the switch to Voice mode could be lost ("Another transfer is in progress"); it is now sent once the instrument has been read.

- Trying sounds on your song: in the MIDI Player each channel has **Try**, which opens the sound catalogue with a strip for that channel. Every sound you choose plays on that channel of the song, also while it plays, without writing to memory (the instrument switches to MULTI if needed; EDIT PART SELECT and the voice edit buffer, verified on the S90 ES with developer test F4). **Keep this sound…** writes it to a USER position and assigns it to the part; **Back to the sound before** restores the Multi. Normal voices only.
- Developer tests: F4 "Sound into a Multi part".

- Panel, TRACK SELECT: it now changes only the channel of the app's keyboard. It no longer changes the instrument's keyboard transmit channel, which made the app's and the instrument's TRACK SELECT disable each other's keyboard.

- Sound catalogue, preview: changing the preview type while a phrase plays now starts the new one at once; Listen and the space bar replay the phrase without sending the sound again. Shorter phrases (except chords and long-chord categories).
- Fixed: a note could stay on after a preview phrase (a note repeated before its end received two Note On and one Note Off).

- Sound catalogue, preview: the "Play the selected sound" option becomes a row of **Preview** buttons: off, send only, category, slow, fast, chords, plus **▶ Play again**. With a phrase chosen, moving through the list plays each sound without touching the instrument; the space bar plays it again. The instrument is switched to Voice mode first when needed. The choice is remembered and also applies to **Listen**.

- Sound catalogue, library versions: importing again a library that is already in the catalogue (same source folder or same name) is recognised. If nothing changed, nothing is imported; otherwise the proposal shows changed, new and missing files and offers **New version** (replaces the current one, which stays in the history), **Variant** (a library of its own next to the original, for example a set for live) or **Separate library**. Files no longer in the source folder are left out of the new version and listed at the end. Each version records what changed (sounds added, changed and removed) and can have a note; the history lets you show the sounds of a previous version, make it current again or delete it. Files identical between versions are stored once.

- Startup: the sound catalogue is read in the background, so the window is ready sooner with large catalogues. While it is being read (or its files are checked) the small keyboard at the top right shows a green back-and-forth wave.
- Sound catalogue: library list and totals are computed once per update instead of at every access from the interface. With tens of thousands of sounds, opening the app, searching and filtering are much faster.
- Sound catalogue: each time it opens, the app checks that the catalogue's files are in its folder (a catalogue copied from another computer). **Check the catalogue…** lists missing and changed files; they can be found in another folder by their content and put back, or taken out of the catalogue (to the bin).
- Fixed: with TRACK SELECT the app moved its MIDI channel, so program changes (for example a performance chosen from the grid) went to a channel the instrument ignores, and the name of the previous sound was copied to other positions of the instrument copy. TRACK SELECT now moves only the keyboard's notes; when the instrument does not take a program change, the app no longer records it in the copy.
- Panel: with a song open in the MIDI Player, TRACK SELECT also shows that channel's notes on the keyboard.
- The app follows the instrument's MIDI channels (Utility › MIDI): it reads them when it connects and when they change in the instrument settings; program changes go on the receive channel, the keyboard plays on the transmit channel.
- Panel: when the MIDI Player (or the editor) changes the instrument's mode, the panel follows at once. At the first Play the player waits for the instrument to be read again after the setup (within the pause it already made), so the panel and the editor show the song's Multi before the notes start.
- Panel: [TRACK SELECT] works. With it on, the number buttons choose the channel of the app's keyboard (in MULTI, the part you play).
- Log: the MIDI loop's small delays (tens of milliseconds) are no longer warnings; they go to the detailed log. A real stall (half a second) is still a warning.

## 1.0.0-beta.3 — 17 December 2026

- Fixed: every minute the app re-read the whole day's log to count the warnings; with a large log it froze for up to 30 seconds. The warnings are now counted as they are written.
- Log: one file per session instead of one a day; MIDI traffic and the new detailed log are off by default and turned on by developer mode; the session's log can be saved or copied while the app is open.
- MIDI Player: a LED on each channel shows when it is playing, as in the mixer, and each channel shows the voice of its part (from the song's Multi, or the S90 ES voice of its program change).
- Sound grid (data dial, voice of a part): a click sends the sound and keeps the grid open to try others, a double-click chooses and closes; arrows, Space and Enter from the keyboard. No categories in the drum kit banks.
- MIDI Player: two demo songs, *Spectrums* and *The Cleansing* by JayB (www.jaybmusic.net), by courtesy of the author, adapted to the S90 ES factory voices: **Add the demo songs** in the empty set list or in its ⋯ menu.
- MIDI Player: **Multi mixer** (or **Performance mixer**) opens the parts mixer in the editor straight from the player; a bar brings you back.
- MIDI Player: double-clicking a song in the set list opens and plays it (option); **Close** closes the open song; removing the open song from the set list closes it.
- MIDI Player: the first time a song is opened, a window asks how to set the instrument and recommends the choice that suits the file: **The song's own sounds (S90 ES)** (new: Multi mode and the file's S90 ES data, like the factory demos), **GM**, **A Multi of yours** or **Leave the instrument as it is**. The choice is remembered for the file; it is applied at the first Play. The window warns when a song uses user voices or writes to the user memory.
- A song's Bulk Header to an edit buffer (for example its Multi) is no longer counted as a write to user memory.
- MIDI Player: when a song opens, the A and B handles are at its start and end (they looked like a range already chosen); A's label sits left of its line and B's right, so they never overlap; each song keeps its range for the session.
- The app notices MASTER chosen on the instrument also when the instrument transmits nothing (a master that recalls the program already chosen) or answers with the recalled multi or performance.
- Importing into the sound catalogue: when the same file, identical byte for byte, is in more than one subfolder, only one copy of each is selected; **Choose…** lets you decide which.
- Sound catalogue: **Consolidate…** finds files imported more than once, identical byte for byte, and lets you choose which ones to take out; they go to the catalogue **bin** with the folders left empty, and can be put back. The bin empties itself after 60 days (Settings › Sound catalogue) or by hand.
- In MASTER mode the app reads the master from the instrument much less often: every 3 seconds, only while the app is in front, and never while you are playing. In the other modes it only asks whether the instrument is in MASTER (a short request that gets no answer). If a mode button on the instrument does not react while data is moving, press it again.
- Updates are signed: the release signs its list of checksums (Ed25519) and the app checks the signature before installing; from 1.0.0 an unsigned update is not installed.
- Faster: after a sound change the app no longer freezes for up to 3 seconds (the editor recalculated its page list on every access). Alignment waits 400 ms instead of 800 for an edit buffer that does not answer.
- Editors: when the instrument is in another mode (for example VOICE while editing a performance) a notice says the changes are not heard and offers **Switch the instrument to …**.
- Panel: the ASSIGN sliders use the control numbers set in [UTILITY] (factory 18, 19, 16, 17); EQ sliders work in VOICE mode too.
- MIDI Player: at Stop and at the end of the song the instrument goes back as it was before the song (volume, pan, effect sends, filter, voices; the whole multi if the song sent SysEx). Pause keeps everything. Option in Sounds of the song, on by default.
- **Panic** also sends All Sound Off (it cuts reverb and delay tails) and is reachable from every page: **!** at the top right, ⚙ menu, ++ctrl+period++.
- Safety copy: before the first write to the instrument the app reads its memory and saves it as a library file that does not change; it can be skipped.
- Performance and Multi: the parts' user voices are listed, with whether the open library misses them or has different ones; they can be copied from the instrument's copy, also when saving to the library.
- Editors: 🎹 next to note and velocity fields sets the value from a key played on the instrument or an external keyboard (two keys for a range).
- Updates: if a new version fails to start twice, the app offers to go back to the previous one; also from Settings.
- Accessibility: parameters, lists and symbol buttons have names and values for screen readers.
- Mixer: **S** on several parts plays only those; **M** still mutes a soloed part; **All audible** clears both.
- Performance, Multi and Master editors: **Choose a performance… / multi… / master…** opens a user position without going through the instrument panel.
- During long transfers with the instrument a small animated keyboard at the top shows that data is moving (and that the instrument may answer late until it ends).
- **PyPI**: `pipx install s90es-architect` installs the same app as the releases (Windows, Linux, macOS); installed this way it does not update itself, pip does.
- MIDI Player: the channels are in a full-height column next to the set list; clicking a row shows that channel on the keyboard.
- Developer mode (⚙ › Application settings › Developer): **Instrument tests…** is a complete session of tests with the instrument (connection, readings, selection, panel, writes with restore, settings, non-regression of the app, performance, checks in the app), automatic where possible; it puts back what was chosen and writes a report and a zip to send.
- Faster alignment after a sound change: the app asks first for the edit buffer of the mode it expects (no 1.6 s of unanswered requests), a recalled user memory is no longer read a second time, and an editor choosing a position uses the app's own reading instead of reading the edit buffer again.
- Less MIDI traffic after a sound change: the app no longer reads other memories with the same name nor the edit buffer twice; a preset is not read at all, a user memory once; the ARPEGGIO switch is checked every 2 s and not during a change.

## 1.0.0-beta.2 — 11 December 2026

- Themes: dark, light, high contrast or like the system (Settings › Theme); the instrument panel keeps its look.
- Log viewer (⚙ › Log…): warnings and errors of all the days kept, at once; a whole day with search and MIDI traffic; copy rows.
- Editors: find a parameter by name, with its path on the instrument (also in the bottom strip); Tap tempo for the arpeggio (button or space bar); copy a parameter's SysEx (⋯ menu, Ctrl+Shift+C).
- New sound menu: from scratch, from a voice of the instrument, from the Librarian, from the Sound catalogue; one Undo brings back the previous sound.
- Performance, Multi and Master: Edit opens the part's voice (or the recalled program) in its editor, and a bar brings you back.
- MIDI Player: plays on the S90 ES or on the auxiliary output (GM module, computer synthesizer) as a simple player.
- Report a problem: also **Send by e-mail** (software@emanuelemerlo.it), for those without a GitHub account.
- Fixed: a successful connection was logged as a warning; a binding loop warning in the editor.
- Windows: installer (`-setup.exe`) besides the portable `.zip`.
- Updates: the app checks GitHub once a day (final versions or also betas), shows the release notes and, with the Windows installer or the Linux AppImage, downloads, verifies (SHA-256) and installs the new version. ⚙ › Check for updates….
- Editor lists explained: each wave, arpeggio type, effect, filter, LFO shape, tuning, curve, destination and note value has a description (arpeggios with time signature, bars and sound type from the Data List; effect parameters in destinations with their real name), small pictures for filters/LFO/curves/EQ, and ▶ to listen without closing.
- LFO page reorganised by function (shape and speed, envelope, destinations, user wave; on the element: element LFO, common LFO boxes, controller sets) with plain parameter names, a picture of the LFO over time, draggable user-wave steps and a warning when the LFO moves nothing.
- [CATEGORY SEARCH] opens the sound grid filtered on the category, in every bank.

## 1.0.0-beta.1 — first public beta

First public release. Tested on Windows and Linux with a real Yamaha S90 ES; macOS packages are built automatically and have had less testing. Plug-in board (PLG) features follow Yamaha's documentation and are not verified on hardware.

- **Keyboard**: the S90 ES front panel on screen, following the instrument; sound grid with categories, search and favourites; EDIT mode drives the app's editor.
- **Editors**: Voice, Drum Kit, Performance, Multi and Master, with live Parameter Change, A/B snapshots, undo/redo, copy/paste/swap of elements, keys, parts and zones, Voice Copier, PF Copy, GM Reset, verified Store.
- **Librarian**: `.s90es` libraries (same content as ES Tools `.all`), the instrument's `.S7A` / `.S7V` / `.S7E` USB files, receive and transmit with read-back verification, dependencies, duplicates, library check, recovery copies of unsaved libraries, copy of the instrument's memory.
- **Sound catalogue**: folder import with packages, copies and versions, favourites, ratings, comments, collections; files from Motif ES, MO and Motif Rack ES adapted to the S90 ES.
- **MIDI Player**: MIDI files of type 0 and 1, loop, tempo, transpose, mute/solo, set lists like the instrument's Chain, MIDI Clock, Format 0 export.
- **Instrument settings** (UTILITY) with undo/redo; **MIDI monitor**; daily log; bug reports to GitHub from the app.
- Italian and English interface and manual; built-in simulator.
