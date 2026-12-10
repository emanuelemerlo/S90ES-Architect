# Contributing to S90ES Architect

Thank you for wanting to help. Bug reports, tests on real instruments (especially with PLG boards or on macOS), translations and pull requests are all welcome.

## Reporting a problem

Use **⚙ › Report a problem…** in the app: it fills in version, system and the last lines of the log for you. For problems with the instrument, switch on **Settings › Write every MIDI message in the log**, repeat the operation and attach today's log file to the issue.

## Before writing code

For anything larger than a small fix, open an issue first so we can agree on the approach. The app follows a few rules that are easy to miss:

- **Clean room.** Do not contribute code taken or derived from other editors' binaries or decompiled sources. The instrument's protocol and formats come from Yamaha's public documentation (Owner's Manual, Data List) and from observing files and MIDI traffic.
- **Never write to the instrument by surprise.** Every write to the instrument's memory needs an explicit confirmation and is read back and verified. Sending to the edit buffer is fine.
- **Mouse and touch.** Every screen must work with mouse and optional keyboard, and with touch and optional pen. Check with **Settings › Touch** on.
- **Two languages.** The interface strings are written in English in the code and translated in `app/i18n/it.py`. After adding strings run:

  ```sh
  cmake --build --preset ninja-debug --target s90es-architect_lupdate
  python3 tools/i18n_fill.py
  ```

- **Manual.** If the behaviour changes, update `manuale/<page>.md` (Italian) and `manuale/<page>.en.md` (English).
- **Unverified features** (for example PLG boards) must say so in the interface.

## Building and testing

See the [README](README.md#building-from-source). Run `ctest` before opening a pull request. Some checks use third-party sound files that cannot be published; without them those checks are skipped and synthetic ones run instead. CI runs on Windows and Linux for every pull request; macOS runs once a day.

## Style

- C++20, the existing formatting (4 spaces, 120 columns), no new dependencies in `nucleo/`.
- Comments and commit messages in Italian or English.
- Small, focused commits; describe what changed and why.

## License of contributions

By opening a pull request you agree that your contribution is licensed under the project's [PolyForm Noncommercial License 1.0.0](LICENSE) and that you have the right to contribute it.
