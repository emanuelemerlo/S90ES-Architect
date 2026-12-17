# Troubleshooting

For almost every communication problem the first step is the [MIDI monitor](impostazioni.md#midi-monitor): it tells you whether messages go out and whether the instrument replies.

## The app does not find the instrument

```mermaid
flowchart TD
    A([Offline]) --> B{Is the instrument on<br/>and the cable connected?}
    B -- no --> B1[Connect the cable, switch the instrument on,<br/>then Refresh list]
    B -- yes --> C{"Are the instrument's ports<br/>in the list?"}
    C -- no --> C1["Check the USB-MIDI driver<br/>or the MIDI interface"]
    C -- yes --> D{"Does MIDI IN/OUT on the instrument<br/>match the cable?"}
    D -- no --> D1["UTILITY › F5 MIDI › SF4 OTHER<br/>MIDI IN/OUT = USB or MIDI"]
    D -- yes --> E{"Same Device Number<br/>in the app and the instrument?"}
    E -- no --> E1["UTILITY › F5 MIDI › SF1 CH › DeviceNo<br/>and the same in the app"]
    E -- yes --> F[Test connection and look at the MIDI monitor]
```

| Symptom | Likely cause | What to do |
| --- | --- | --- |
| The list of ports is empty | Missing driver or unplugged cable | Install Yamaha's USB-MIDI driver, plug in again, **Refresh list**. |
| The ports are there but **Test connection** gets no reply | Ports swapped, the instrument's MIDI IN/OUT on the other socket, different Device Number | Use **Find the S90 ES**; check the instrument's settings. |
| Another application uses the ports | On Windows a MIDI port can usually be opened by one program at a time | Close the other application (sequencers, other editors). |

## The instrument replies, but a read does not arrive

| Symptom | Cause | What to do |
| --- | --- | --- |
| **Read from the instrument** reads nothing | The instrument sends the edit buffer only **for the mode it is in** | Put the instrument in the sound's mode (or use **… mode** in the editor), then read again. |
| The drum kit does not arrive | The instrument sends it only when **a kit is chosen** | Press [DRUM KITS] on the instrument and choose a kit, or use **Choose a kit…**. |
| PLG voices are not received | PLG boards do not answer the data request | It is a limit of the instrument. |
| Long transfers stop or lose data | The instrument cannot process the blocks in time | Increase **Interval between SysEx messages** in [MIDI connection](collegamento.md#the-midi-connection-window). |
| A receive or transmit does not start | The MIDI Player is playing | Stop the player, then try again. |

## The indicator says "Online · unstable"

Some requests got no reply or incomplete data arrived. The app turns off writing into the instrument's memory until communication is stable again; listening, sending to the edit buffer and receiving remain.

- Check the cable and try another USB socket (preferably without a hub).
- Increase the **Interval between SysEx messages**.
- If you really need to write, the confirmation of Store or of the transmission lets you force it **for that one time only**: after writing, the app reads back and tells you whether it went well.

## The app does not follow what I do on the instrument

| Symptom | Explanation |
| --- | --- |
| I change mode on the instrument and the app does not change at once | The instrument does not transmit the mode change. The app notices it from the program that arrives and reads again after a moment. |
| In MASTER I change master and the app is slow | The instrument transmits nothing: the app checks again every 3 seconds, only while it is in front and not while you are playing. |
| I press MASTER and the app does not change at once | If the master recalls the program already chosen the instrument transmits nothing: the app notices it at the next check, within 3 seconds. |
| I press a mode button and the instrument does not react | It happens if the instrument is sending data to the app at that moment: press the button again. |
| The panel shows old names | The copy of the instrument does not know about changes made without the app: in the Librarian, ⋯ › **Update the copy**. |
| MUTE, EFFECT BYPASS, MEF made on the instrument do not show | The instrument does not transmit them. |
| Nothing follows the instrument | Check **Follow the instrument** in MIDI connection. While the MIDI Player is playing, reads are suspended. |

## The MIDI Player

| Symptom | What to do |
| --- | --- |
| Nothing is heard | Is the instrument connected? Is the mode right for the song? Try the **Sounds of the song** on **GM**. |
| The parts have the wrong sounds with my Multi | Switch on **Ignore the file's program changes**. |
| A note is left hanging | **Panic**. |
| The arpeggio is not in time | Switch on **Send MIDI Clock** and set MIDI Sync = MIDI on the instrument. |

## Text too small (4K screens)

Open **⚙ › Application settings… › Size** and choose a larger size (125%–250%), then **Restart now**. By default the size is **Automatic**: on a 4K screen without system scaling the app already starts at 150%. If the `QT_SCALE_FACTOR` environment variable is set, it takes over and the choice is disabled.

## Unsaved libraries after a crash

If the app closed badly, at the next start it offers to **reopen** the libraries that had unsaved changes (see [Librarian](librarian.md#unsaved-changes-and-recovery)). **Discard** deletes the recovery copies.

## Reporting a problem

From the ⚙ menu (or from **About**) choose **Report a problem…**:

![Report a problem](img/en/segnalazione.png){ .schermata }

1. Write **what happened**, and if you can **how to make it happen again** and **what you expected**.
2. The app's version, the system and the last lines of the session's log are added for you (you can remove them).
3. **Open on GitHub** opens in the browser the report page of the [project](https://github.com/emanuelemerlo/S90ES-Architect/issues), already filled in: check it and press *Submit new issue*. You need a (free) GitHub account; without one, **Send by e-mail** opens your mail program with the report already written, addressed to [software@emanuelemerlo.it](mailto:software@emanuelemerlo.it). There is also **Copy the report**, to send it as you prefer.

For a problem with the instrument the whole of the session's log is needed too:

1. In [Settings](impostazioni.md#log) switch on **Write every MIDI message in the log**.
2. Repeat the operation that goes wrong.
3. **Open the log folder** and drag the session's file into the GitHub page (for the session still running, use **Save this session's log…**).

## License

S90ES Architect is free for non-commercial use, under the [PolyForm Noncommercial 1.0.0](https://github.com/emanuelemerlo/S90ES-Architect/blob/main/LICENSE) license: you can use it, copy it and change it for personal, study, hobby and non-profit purposes. The full text is in **About › License**.

![License](img/en/licenza.png){ .schermata }
