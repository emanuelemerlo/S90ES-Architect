# Settings, monitor and log

## Application settings

They open with **⚙ › Application settings…** (++ctrl+comma++) at the top right. The ⚙ menu has commands only: Manual, Application settings, Instrument settings, MIDI connection, Check for updates, Report a problem, Log, the project on GitHub and About.

![Settings](img/en/impostazioni.png){ .schermata }

| Group | Setting | Effect |
| --- | --- | --- |
| **Interface** | **Language** | System, Italian or English. It changes at once. |
| | **Window**: **Start maximized**, **Show the logo at start** | How the app opens. |
| | **Size**: **Automatic**, from 100% to 250% | How large text and controls are. **Automatic** chooses according to the screen: on a 4K monitor with Windows scaling at 100% it becomes 150%; where the system already enlarges (for example Windows at 150%, or macOS) it stays 100%. A different size takes effect at the next start: **Restart now** closes the app (asking first about unsaved changes) and opens it again. |
| | **Icons**: **Show icons** | The S90 ES icon set next to the names of the tabs, editors and main commands (Read, Send, Store, Receive, Transmit…) and in the connection indicator. On by default. In touch mode the tab icons sit above the name, larger. |
| | **Click on the data dial**: **All the sounds of the bank** or **Drop-down list** | What a click on the panel's data dial opens. The other view stays available with a right-click or a long press on the dial. |
| | **Magnifier**: **On** and magnification | A circle that follows the mouse and enlarges the panel's buttons and writing. |
| | **Theme**: **Like the system**, **Dark**, **Light**, **High contrast** | The app's colours. *Like the system* follows the computer's light or dark setting; *High contrast* has white text on black and sharp borders. The instrument panel keeps its look. |
| | **Touch**: **Large controls for fingers (tablet)** | Larger buttons and fields. |
| **Editors** | **Show the SysEx address of the parameters (debug)** | For those who work with the Data List: the strip at the bottom shows each parameter's address. |
| **Sound catalogue** | **Who can use it**: **Only me**, **All users**, **Other folder…** | Where the catalogue's archive is (see below). |
| **Log file** | **Keep log files for** | From 7 days to always. |
| | **MIDI traffic**: **Write every MIDI message in the log** | Useful to report a communication problem. |
| | **Copy this session's log**, **Save this session's log…** | To attach it to a report. |
| **Updates** | **New versions**: **Ask**, **Automatic**, **Don't check** | What the app does when a new version comes out (see [Updates](#updates)). |
| | **Channel**: **Final versions**, **Also betas** | Which versions to offer. If you use a beta you start from "Also betas". |
| | **Check now** | Looks for a new version at once. |

The connection settings (ports, Device Number, channel) are in the [MIDI connection](collegamento.md#the-midi-connection-window) window.

### Moving the catalogue

The catalogue copies the imported libraries into its folder, with favourites, ratings and comments; the original files are not touched.

- **Only me**: in your Documents; only your user account sees it (default).
- **All users**: in the computer's shared folder; every user works on the same catalogue. An administrator has to create the folder once and give write permission.
- **Other folder…**: a folder you choose.

When you choose a new folder the app asks what to do:

```mermaid
flowchart LR
    subgraph U[You]
        A([Choose the folder]) --> B{What does it contain?}
        B -- empty --> C{"Move the catalogue here<br/>or Start an empty catalogue?"}
        B -- "another catalogue" --> D[Use this catalogue]
    end
    subgraph AP[App]
        E["Copies the catalogue; removes the old one<br/>only if the copy is complete"]
        F[Starts from an empty catalogue]
        G["Uses the one found; the previous one<br/>stays where it was"]
    end
    C -- move --> E
    C -- empty --> F
    D --> G
```

## MIDI monitor

Click **MIDI ▸** at the bottom left. The monitor shows the messages sent and received, with Yamaha SysEx explained in plain words (for example *Bulk Dump 40 00 20 · 42 bytes*, *Parameter Change*).

![The MIDI monitor](img/en/monitor.png){ .schermata }

| Command | Effect |
| --- | --- |
| **Sent**, **Received**, **Auxiliary ports** | Which directions to show. |
| **SysEx**, **Notes, controllers, programs** | Which kinds of message to show. |
| **Pause** / **Resume** | Stops the list so you can read it. |
| **Follow the last one** | The list scrolls with the new messages. |
| **Copy**, **Save…**, **Clear** | Click a row to choose it (++ctrl++ + click or ++shift++ + click for more rows), then Copy. |

Active Sensing and MIDI Clock are not shown.

It is the right tool to understand what is going on: whether the instrument replies, whether a message really goes out, how long a reply takes.

## Log

The app writes **one log file per session** (from start to close) in its data folder (subfolder `logs`); those older than the chosen period are deleted at start. The log records operations and errors; the **MIDI traffic** (long SysEx shortened to their first bytes) and the **detailed log** (debug messages too) are off by default, because they make the file much larger, and developer mode turns them on.

**⚙ › Log…** (or **Settings › Show the log…**) opens the viewer. It opens on **Warnings and errors**: those of all the files kept, newest first, without having to look for them; the ⚙ menu says how many there are in this session. **Whole session** shows a whole session, with search and, on request, the MIDI traffic. Rows can be chosen (++ctrl++ or ++shift++ + click for more) and copied.

To report a problem: **Settings › Copy this session's log** (and paste it into the report) or **Save this session's log…**, better with **Write every MIDI message in the log** on while you repeat the operation. See also [Reporting a problem](problemi.md#reporting-a-problem).

## Instrument tests (developer mode)

In **⚙ › Application settings › Developer** you can turn on **developer mode**: **Instrument tests…** appears in the ⚙ menu, a complete session of tests to send to the developer.

Choose the tests (all, the automatic ones only, or one by one) and press **Start the tests**:

| Group | What it tests |
| --- | --- |
| A Connection | preparation (how it is connected, DeviceNo and channel on the instrument), ports, identity and times, Device Number |
| B Reading | edit buffer of each type, Model ID 7F 00, one position per bank, safety copy of the user memory, ARPEGGIO switch |
| C Current program | the edit buffer and the app follow the voice or kit chosen on the instrument (with the app's time), Program Change from the computer in the four modes |
| D Factory data | 176 preset programs compared with the catalogue ranges |
| E Panel | what the instrument transmits from its keys, sliders and modes; Bulk Dump started on the instrument |
| F Writes | Parameter Change, Send and Store on a test position, always put back |
| H Settings | reading the UTILITY settings and one change put back |
| N Non-regression | choices made in the app (panel, editor, modes) align the app with a single reading, in the expected time |
| P Performance | which edit buffers answer in each mode, response times, reading speed and app responsiveness |
| G Checks in the app | fifteen checks to do in the app (editors, mixer, Librarian, indicator…): the window gets small and you record the result |

Guided tests (✋) ask you to do something on the instrument or in the app; listening ones (👂) record what the instrument transmits until you press **Done**. Writes (✎) happen only with **Allow the writes**, and each one asks again before it starts. At the start what is chosen on the instrument is read, and at the end it is put back, including the edit buffer with any unsaved changes. **Stop** ends the current test and puts back the initial state.

At the end the window shows the results and **what follows** for the app. Everything goes into a `tests-<date>-<time>` folder in the log folder and into a **zip to send**: full report, summary, results in JSON, MIDI traffic with the time of each byte, the data read and the app logs of the last three days. **Copy the summary** puts it on the clipboard.

## Updates

Once a day, shortly after starting, the app looks on GitHub for a new version. It only reads the list of releases: it sends nothing about you, your computer or how you use the app. Without a network it says nothing and tries again the next day. To check at once: **⚙ › Check for updates…**, or **Check now** in Settings or in **About**.

When there is a new version a window opens with what is new:

| Command | What it does |
| --- | --- |
| **Update now** | Downloads the new version, checks its fingerprint (SHA-256) and installs it. On Windows the installation starts when the app closes (it first asks about unsaved libraries) and then the app opens again; on Linux the new AppImage takes the place of the one in use, which stays next to it as a `.bak` copy. |
| **Download** | Where the app cannot install by itself (macOS, portable Windows version, Linux without AppImage): opens the download in the browser. |
| **Later** | Asks you again at the next check. |
| **Skip this version** | Does not offer it again; later versions yes. |
| **From now on, update automatically** | The next versions download by themselves and install when you close the app. It can be changed in Settings. |

**Going back**: if after an update the new version fails to open twice in a row, at the next start a window offers to **go back to the previous version**. In Settings, under Updates, **Go back to …** does the same whenever you want. On Linux the `.bak` copy of the AppImage is put back; otherwise the app downloads and installs the previous version, checked like an update. The version you left is not proposed again until a newer one comes out.

**Update now** is disabled while a transfer with the instrument is running or the MIDI Player is playing. A downloaded file that does not match the release fingerprint is deleted. From 1.0.0 the list of fingerprints is **signed** by the author: the app checks the signature with the key built into it, and a version without a signature, or with one that does not match, is not installed. Libraries, catalogue, copy of the instrument, set list and settings are not touched. At the first start of the new version the app shows what is new.

## About

The ⚙ menu also opens **About S90ES Architect**: version, credits, font licenses and the **release notes**, with what is new in each version.

![About](img/en/informazioni.png){ .schermata }

## Instrument settings (UTILITY)

The general settings of the S90 ES, those that on the instrument are under [UTILITY]. They open with the panel's [UTILITY] button, with **⚙ › Instrument settings (UTILITY)…** or with ++ctrl+u++. When it opens, the app reads them from the instrument; every change is sent at once.

The window takes up almost the whole screen and shows **all the sections together**, in columns: on a 1080p screen everything is visible without scrolling. A long section continues in the next column ("continued"). The buttons at the top (**All**, **General**, **MIDI**, **Controllers**, **Master EQ and effect**) show a single section. The value sits next to its control. Hovering the name of a setting tells you what it does.

**↶ Undo** and **↷ Redo** (also ++ctrl+z++ and ++ctrl+y++) take back or redo the changes made in the window, one at a time, and send them to the instrument at once; the choices marked with ⚠ ask for confirmation here too.

![Instrument settings](img/en/strumento.png){ .schermata }

| Section | What is in it |
| --- | --- |
| **General** | Volume, Master Tune, Note Shift, transpose and octave, velocity curve and fixed velocity, Local Control, gain of the A/D input and of the outputs, Power On Mode, AutoLoad, mLAN Monitor. |
| **MIDI** | Receive and transmit channel, MIDI IN/OUT (MIDI sockets, USB or mLAN), Thru, MIDI Control Mode, receiving and transmitting Bank Select and Program Change, GM/XG On for the Multi, Effect Bypass. |
| **Controllers** | Control numbers of Assign A/B and 1/2, BC, FC1/FC2, RB, Foot Switch, BC curve, sustain, arpeggio controls and its MIDI output. |
| **Master EQ and effect** | The five bands of the Master EQ and switching the Master Effect on (the type is chosen on the instrument). |

The choices marked with ⚠ ask for confirmation, because they can cut the connection or silence the keyboard: Local Control, the channels, MIDI IN/OUT, the MIDI Control Mode, Bank Select and Program Change.

!!! note "To keep the changes"
    Changes last until the instrument is switched off. To keep them, press [STORE] in UTILITY mode on the instrument. The Plug-in board settings and the Master Effect slider destinations are not here.
