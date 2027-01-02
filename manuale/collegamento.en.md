# Connecting the instrument

## Cables

=== "USB cable (recommended)"

    From the instrument's **USB TO HOST** socket to a USB socket of the computer. The USB cable is faster than MIDI and carries several ports on one cable; with the S90 ES it carries MIDI only, not audio.

    On the instrument: [UTILITY] → [F5] MIDI → [SF4] OTHER → **MIDI IN/OUT = USB**.

=== "MIDI interface"

    The instrument's **MIDI OUT** → the interface's input; the interface's output → the instrument's **MIDI IN**.

    On the instrument: [UTILITY] → [F5] MIDI → [SF4] OTHER → **MIDI IN/OUT = MIDI**.

Note the instrument's **Device Number**: [UTILITY] → [F5] MIDI → [SF1] CH → **DeviceNo**. The app must use the same one, otherwise the instrument ignores the system messages (SysEx) and the app can neither read nor write sounds.

!!! tip "Before connecting the USB cable"
    As Yamaha recommends: connect the cable before switching the instrument on, and wait a few seconds between switching off and on again, or between unplugging and plugging the cable back in.

## The MIDI connection window

Click the **indicator** at the top right (it says *Offline*, *Online · S90 ES*, *Simulator*…).

![MIDI connection](img/en/collegamento.png){ .schermata }

| Field or command | What it is for |
| --- | --- |
| **From the S90 ES (MIDI IN)** | The port the instrument's messages arrive from. With the USB cable it is the instrument's first port. |
| **To the S90 ES (MIDI OUT)** | The port the app sends messages to the instrument through. |
| **Device Number** | Must match the instrument's ([UTILITY] → [F5] MIDI → [SF1] CH → DeviceNo). |
| **Find the S90 ES** | Tries the ports one by one and chooses the ones an S90 ES replies from. |
| **Test connection** | Asks the instrument to introduce itself and says whether it replies. |
| **Refresh list** | Reads the system's ports again, for example after plugging in the cable. |
| **Align with the instrument** | Reads what is chosen on the instrument (mode, program) and shows it on the panel and in the editor. |
| **Keyboard and program channel** | The channel the app's keyboard plays on and program changes are sent on. In Voice and Performance the instrument listens to a single channel (BasicRcvCh), in Multi to sixteen. |
| **Auxiliary input and output** | Optional: an external keyboard or controller (see below). |
| **Reconnect when the application starts** | At the next start the app reconnects by itself to the same ports. |
| **Follow the instrument** | Programs chosen and notes played on the instrument show in the app. |
| **Interval between SysEx messages** | Pause between one block of data and the next. Increase it if the instrument loses data during transfers. |

Ports are remembered **by name**, even if the system changes their order.

### How the app recognises the instrument

```mermaid
sequenceDiagram
    actor You
    participant App as S90ES Architect
    participant S90 as S90 ES
    You->>App: Find the S90 ES (or Test connection)
    loop for each pair of ports
        App->>S90: Identity Request
        alt an S90 ES replies
            S90-->>App: Identity Reply (Yamaha, model, version)
            App-->>You: Online · S90 ES
        else no reply in time
            App-->>App: tries the next port
        end
    end
    opt no port replies
        App-->>You: Offline, with the reason
    end
```

Once connected, the app repeats the question every now and then, to notice if the instrument is switched off or unplugged.

## Connection states

| Indicator | What it means | What you can do |
| --- | --- | --- |
| **Online · S90 ES** | The instrument replies. | Everything. |
| **Online · unstable** | Some requests get no reply or incomplete data arrives. | Listening, sending to the edit buffer and receiving. Writing into memory (Store, transmitting banks) is off: it can be forced only with an explicit confirmation, for that one time. |
| **Checking…** | The app is checking the ports. | Wait a few seconds. |
| **Simulator** | The app is connected to the built-in simulator. | Try everything without the instrument. |
| **Working offline** | You chose not to send anything to the instrument. | Prepare libraries and sounds; the app still shows what arrives from the instrument. |
| **Offline** | No instrument replies. | Everything that does not need the instrument (see below). |

### Working offline

Offline the app loses nothing: changes stay in the app and are saved to file or into a library. Commands that need the instrument stay **visible but disabled**, with the reason in the tooltip.

| Function | Offline | Online |
| --- | --- | --- |
| Open, edit, save libraries and sounds | Yes | Yes |
| Sound catalogue: import, search, organise | Yes | Yes |
| Listen to a sound (send to the edit buffer) | No | Yes |
| Receive from the instrument | No | Yes |
| Store and transmitting banks | No | Yes, with confirmation |
| Panel buttons, sliders and dial | They move but do not play | Yes |
| MIDI Player to the instrument | No | Yes |

When the instrument comes back, the app **never writes into its memory by itself**. If the open editor has changes and in the meantime the instrument has another version, the app asks which one to keep: *Restore on the instrument* (sends the app's version to the edit buffer) or keep the instrument's.

## Lining up at start

Once connected, the app **lines up with the instrument**: it finds out the chosen mode (VOICE, PERFORM, MULTI, MASTER) and program, shows them on the panel and loads the sound into the editor of its type. **Align with the instrument** does the same.

The instrument does not say which mode it is in, but it replies with the data being edited (the *edit buffer*) only for the mode it is in: the app asks for the types one after the other, and the first that replies reveals the mode.

```mermaid
sequenceDiagram
    participant App as S90ES Architect
    participant S90 as S90 ES
    App->>S90: Dump Request: Master edit buffer
    alt the instrument is in MASTER
        S90-->>App: Master Bulk Dump
    else no reply
        App->>S90: Dump Request: Voice edit buffer
        alt it is in VOICE
            S90-->>App: Voice Bulk Dump
        else no reply
            App->>S90: then Drum Kit, Performance, Multi
            S90-->>App: Bulk Dump of the chosen type
        end
    end
    App->>App: compares with the copy of the instrument and finds the position
    App-->>App: panel and editor lined up
```

Then the app **follows the instrument**:

- when you choose a program on the instrument (a Program Change arrives), after a moment it reads again what is chosen;
- in **MASTER** the instrument does not transmit master changes, so the app checks again every second and a half;
- while the [MIDI Player](player.md) is playing these reads are suspended.

All these exchanges show in the [MIDI monitor](impostazioni.md#midi-monitor).

## The simulator

The list of ports includes **S90 ES Simulator**: a fake S90 ES inside the app, which replies like the real instrument (identity, edit buffer, memory, mode and program changes). It is for trying the app without the instrument; it makes no sound.

## External keyboard or controller

You can connect a second MIDI keyboard or a controller to the **auxiliary input**:

- **Play the S90 ES on its channel with the external keyboard**: notes reach the instrument on the channel chosen for the keyboard;
- **Forward everything to the auxiliary output (MIDI Thru)**: whatever arrives also goes to the auxiliary output, for example towards another module.
- **Its knobs and sliders move the parameters of the editor in view**: volume (CC 7), pan (10), reverb (91), chorus (93), cutoff (74), resonance (71), attack (73) and release (72) change the parameters of the sound open in the editor, as if you moved its sliders: in a voice and a drum kit the common ones, in a performance those of the chosen part, in a multi those of the part on the controller's channel. With **Live** on the change reaches the instrument at once. While an editor with a sound is in view these controllers do not go to the instrument as they are; elsewhere they do.
