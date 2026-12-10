# Quick guide

Five typical jobs, from start to finish. Each one points to the reference page for the details.

## 1. Back up the memory

Before anything else: a library with the instrument's whole USER memory.

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B["Librarian › New…"]
        B --> C["Receive from the instrument…"]
        C --> D[Choose all the banks, Receive]
        F["Save"] --> Z([End])
    end
    subgraph AP[App]
        E[Reads the banks one by one and puts them into the library]
    end
    subgraph S["S90 ES"]
        M[(USER memory)]
    end
    D --> E
    M -. Bulk Dump .-> E
    E --> F
```

1. In the **Librarian** press **New…** and give it a name with the date, for example `Backup 2026-12-05`.
2. Press **Receive from the instrument…**, choose all the banks and press **Receive**. Nothing is written to the instrument.
3. **Save**: the library goes into the library folder as `Backup 2026-12-05.s90es`. To keep a copy on the instrument's USB stick too, use **Save as…** with the `.S7A` format.

Details: [Librarian › Receiving from the instrument](librarian.md#receiving-from-the-instrument).

## 2. Edit the sound you are playing and store it

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B[Choose the sound on the instrument]
        C["Editor › Read from the instrument"] --> D[Edit the parameters]
        D --> E{Do you like it?}
        E -- no --> D
        E -- yes --> F["Store…: choose the USER position"]
    end
    subgraph AP[App]
        G[Loads the sound into the editor]
        H["Live: every change goes to the instrument"]
        I[Writes, reads back and checks]
    end
    subgraph S["S90 ES"]
        J[Edit buffer]
        K[(USER memory)]
    end
    B --> C
    C --> G
    D --> H --> J
    F --> I --> K
    I --> Z([End])
```

1. Choose the sound on the instrument or from the app's panel. If the app [follows the instrument](collegamento.md#lining-up-at-start) it loads it by itself; otherwise, in the **Editor**, press **Read from the instrument**.
2. Edit the parameters. With **Live** on, every change is heard at once on the instrument.
3. To compare: **Snapshot A**, try other changes, **Snapshot B**, then switch between **A** and **B**.
4. **Store…**, choose the USER position and confirm: the app writes, reads back and checks.

What travels on the cable:

```mermaid
sequenceDiagram
    actor You
    participant App as Editor
    participant S90 as S90 ES
    You->>App: Read from the instrument
    App->>S90: Dump Request (edit buffer)
    S90-->>App: Bulk Dump
    loop at every change, with Live
        You->>App: you change a value
        App->>S90: Parameter Change
    end
    You->>App: Store… into USER1:005
    App->>S90: Bulk Dump to USER1:005
    App->>S90: Dump Request of USER1:005
    S90-->>App: Bulk Dump of USER1:005
    App-->>You: Stored and checked
```

Details: [Editor](editor.md).

## 3. Find a sound in your files and put it into the instrument

1. **Sound catalogue › Import a folder…**: choose the folder with your libraries. The app finds the sounds for the S90 ES and groups them by library (you do it only once).
2. Search by name, comment, library or category. With **Play the selected sound** on, every sound you select goes to the edit buffer and you hear it at once on the keyboard.
3. Once you have found the sound:
    - **Write to the instrument…** stores it into a USER position, after confirmation;
    - **Add to a library…** puts it into a library open in the Librarian, to transmit it later;
    - **Edit** opens it in the editor (the catalogue does not change).

Details: [Sound catalogue](catalogo.md).

## 4. Prepare a bank and transmit it

```mermaid
flowchart LR
    subgraph U[You]
        A([Start]) --> B[Open or receive a library]
        B --> C[Reorder, copy, rename]
        C --> D["Check the library…"]
        D --> E["Transmit to the instrument…"]
        E --> F{Confirm overwriting?}
        F -- no --> Z([End])
    end
    subgraph AP[App]
        G[Warns: missing voices, PLG boards]
        H[Writes the used positions, reads back and checks]
    end
    subgraph S["S90 ES"]
        M[(USER memory)]
    end
    D --> G
    F -- yes --> H --> M
    H --> Z
```

1. First make the [backup](#1-back-up-the-memory).
2. In the **Librarian** arrange the banks: drag, copy and paste, rename. When you copy a performance or a multi, the app can bring along the voices it uses.
3. ⋯ › **Check the library…**: reports used voices that are missing and PLG boards needed.
4. **Transmit to the instrument…**: choose the banks (or **Transmit the selection…** for a few positions), confirm. Empty positions are not sent.

Details: [Librarian › Transmitting to the instrument](librarian.md#transmitting-to-the-instrument).

## 5. Play a set list of songs

1. **MIDI Player › Add songs…** (or drag the `.mid` files onto the set list).
2. For each song choose the **Sounds of the song**: leave the instrument as it is, GM, or a USER Multi.
3. Double-click the first song and **Play** (or ++space++). With **At the end, go to the next song** the set list goes on by itself.

Details: [MIDI Player](player.md).
