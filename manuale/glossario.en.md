# Glossary

**A/B**
:   Two snapshots of a sound's values in the editor, to compare two versions.

**Adapted**
:   A catalogue sound that comes from another model of the family (for example the Motif ES) and has been converted for the S90 ES.

**Bank Select**
:   MIDI message (controllers 0 and 32, MSB and LSB) that chooses the bank; the Program Change that follows chooses the program in the bank. For example USER1 is MSB 63, LSB 8.

**Bulk Dump**
:   A block of system data (SysEx) that contains a sound or part of one. The instrument sends it when it receives a *Dump Request*; the app sends it for sending to the edit buffer, Store and transmitting.

**Chain**
:   In the instrument's Sequence Play mode, the list of songs to play in order, each with its own Multi. In the app it corresponds to the [set list](player.md#the-set-list).

**Copy of the instrument**
:   The S90 ES USER memory as the app last saw it, kept in the file `strumento.all` and loaded again at every start.

**Device Number**
:   Number (1–16) that identifies the instrument in system messages. The app and the instrument must use the same one.

**Drum Kit**
:   A drum set: each key has its own wave and settings.

**Dump Request**
:   The app's request to the instrument to send a Bulk Dump (the edit buffer or a memory position).

**Edit buffer**
:   The sound being edited in the instrument at that moment, for the chosen mode. What arrives in the edit buffer is heard but does not stay: to keep it you need a Store.

**Element**
:   One of the four components of a voice: its own wave, pitch, filter, amplitude, LFO and EQ.

**Format 0, Format 1**
:   The two kinds of MIDI file: everything in one track (0) or one track per part (1). The S90 ES Sequence Play reads only Format 0.

**GM, GM System On**
:   General MIDI: a standard set of 128 sounds and rules. *GM System On* is the message that puts the instrument in GM mode, with parts 1–16 on channels 1–16.

**Identity Request, Identity Reply**
:   The question "who are you?" and the instrument's answer, with manufacturer, model and version. The app uses it to recognise the S90 ES.

**Library (.s90es, .all)**
:   A file with a complete USER memory (voices, drum kits, PLG, performances, multis, masters). `.s90es` is the app's format; `.all` is the ES Tools "Total Library", with the same content.

**.S7A, .S7V, .S7E**
:   The files the S90 ES saves to and loads from a USB stick: All (the whole memory and the settings), All Voice (the voices) and the file of Yamaha's Voice Editor.

**MIDI Clock**
:   Timing pulses (24 per quarter note) with Start, Continue and Stop, which make other instruments follow the tempo, for example the S90 ES arpeggio.

**Master**
:   A program that recalls a voice, a performance or a multi and can split the keyboard into 4 zones.

**Multi**
:   16 parts on 16 channels, to play multi-part songs.

**Parameter Change**
:   System message that changes a single parameter of the instrument. The app uses it with **Live**.

**Parameter Request**
:   Request for the value of a single parameter. The app uses it to know whether the arpeggio is on.

**Performance**
:   Up to 4 voices played together or split across the keyboard.

**PLG (Plug-in boards)**
:   Optional boards installed in the instrument that add sounds and banks.

**Program Change**
:   MIDI message that chooses a program (from 1 to 128) in the chosen bank.

**PRESET, USER**
:   The factory memories (read only) and yours (writable).

**Sequence Play**
:   The instrument's mode that plays MIDI files from a USB stick.

**Store**
:   Writing a sound into a position of the instrument's USER memory.

**SysEx (System Exclusive)**
:   A manufacturer's own MIDI messages. For the S90 ES: Bulk Dump, Dump Request, Parameter Change, mode change.

**Voice**
:   A sound, made of 1 to 4 Elements.
