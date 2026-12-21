# Installation and first start

## Systems

S90ES Architect is designed for **Windows, macOS and Linux**, and later for **iPad** and **Android tablets**. The beta is tested on Windows and Linux; macOS builds are made automatically but have had less testing. The tablet versions do not exist yet.

| What you need | Notes |
| --- | --- |
| Yamaha S90 ES | Connected with the USB cable (USB TO HOST socket) or through a MIDI interface. Without the instrument the app works anyway, with the [simulator](collegamento.md#the-simulator) or offline. |
| Screen | 1280 × 720 or more is recommended. The app adapts to the window; dialogs never exceed the height of the screen. |
| Driver | For the USB cable, Yamaha's USB-MIDI driver for the instrument. With a MIDI interface, its own driver. |

## Installing the beta

The packages are on the **Releases** page of the [GitHub repository](https://github.com/emanuelemerlo/S90ES-Architect/releases).

=== "Windows"

    Download `S90ES-Architect-<version>-windows-x64-setup.exe` and run it. You can install the app just for you (no administrator rights needed) or for every user of the computer; the icon goes into the Start menu, and on the desktop if you like. To remove it: **Settings › Apps › Installed apps › S90ES Architect › Uninstall**; libraries, catalogue and settings are kept.

    There is also a **portable** version, `S90ES-Architect-<version>-windows-x64.zip`: extract it to a folder of your choice and double-click **S90ES Architect.exe**; nothing is installed in the system.

    Windows SmartScreen may warn that the publisher is unknown, because the beta is not signed: **More info › Run anyway**.

=== "macOS"

    Download `S90ES-Architect-<version>-macos.dmg`, open it and drag **S90ES Architect** into **Applications**. The beta is not notarised by Apple: the first time, right-click the app › **Open** › **Open**, or allow it in **System Settings › Privacy & Security**.

=== "Linux"

    Download `S90ES-Architect-<version>-x86_64.AppImage`, make it executable (`chmod +x`, or **Properties › Allow executing**) and start it. To reach the MIDI ports your user must be able to use ALSA (on most distributions it already can). On a Wayland desktop (Plasma, GNOME) the app starts on X11 through XWayland, which works everywhere; to use Wayland directly, start it with `QT_QPA_PLATFORM=wayland`.

=== "With pip (every system)"

    If you have Python 3, the app can also be installed from [PyPI](https://pypi.org/project/s90es-architect/): the same program as the releases, in a package for pip:

    ```
    pipx install s90es-architect
    ```

    (or `pip install s90es-architect` in a virtual environment; for a beta add `--pip-args=--pre` to pipx or `--pre` to pip). Then start it with the command `s90es-architect`. It works on Windows x64, on Linux x86_64 with glibc 2.35 or later and on macOS 12 or later; on macOS the app is extracted into `~/Library/Caches/S90ES Architect` the first time it starts.

    Installed this way, the app does not update itself: when a new version comes out it only says so, and you update with `pipx upgrade s90es-architect` (or `pip install -U s90es-architect`).

!!! note "From the source code"
    The app can also be built from the repository: the instructions are in `README.md`.

## First start

1. The logo screen appears; a click or a key closes it. You can turn it off in [Settings](impostazioni.md) (**Show the logo at start**).
2. The first time, a notice summarises the [license](problemi.md#license): free for non-commercial use.
3. The **Keyboard** tab opens with the instrument panel.
4. At the top right the **connection indicator** says *Offline*: click it and choose the instrument's ports (see [Connecting the instrument](collegamento.md)).
5. Once connected, the app **lines up with the instrument**: it reads the chosen mode and program and shows them on the panel and in the editor.

```mermaid
flowchart LR
    subgraph U[You]
        A([App start]) --> B[Click the Offline indicator]
        B --> C[Choose the ports or Find the S90 ES]
    end
    subgraph AP[App]
        D[Identity Request] --> E{Does an S90 ES reply?}
        E -- yes --> F[Online: line up panel and editor]
        E -- no --> G[Stays offline and says why]
    end
    subgraph S["S90 ES"]
        H[Replies with model and version]
    end
    C --> D
    D -.-> H
    H -.-> E
    F --> Z([Ready])
```

From the second start the app reconnects by itself to the same ports (option **Reconnect when the application starts**) and reopens the last library, if you chose so in the Librarian.

## Where the app keeps your data

| Data | Where |
| --- | --- |
| Libraries | `Documents/S90ES Architect/Libraries`, or wherever you save them with **Save as…**. Recovery copies of unsaved libraries are in the app's data folder, subfolder `recovery`. |
| Sound catalogue | `Documents/S90ES Architect/Catalogo suoni`, or the folder chosen in [Settings](impostazioni.md) (only for you or for every user of the computer). |
| Copy of the instrument (`strumento.all`) | In the app's data folder. It is the memory last read from the S90 ES (see [How the app is built](concetti.md#in-the-app)). |
| MIDI Player set list | In the app's data folder, or in the `.s90chain` file you save. |
| Log | In the app's data folder, subfolder `logs`. From [Settings](impostazioni.md) you can copy or save the session's log. |
| Preferences | In the system settings (the registry on Windows). |

Saving libraries and the catalogue is safe: the app first writes a temporary file, keeps a `.bak` copy and, if something goes wrong, restores the previous version by itself.
