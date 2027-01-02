# Releasing S90ES Architect

## Workflows

| Workflow | When | What |
| --- | --- | --- |
| `ci.yml` | Every push to `main` or `develop` and every pull request | Core and tests on Windows and Linux; full app built with Qt on Windows and Linux; start-up smoke test (every tab opens without QML errors); Italian translations complete. |
| `macos.yml` | 06:00 Italian time, only if a pull request had activity in the last 24 hours; or by hand (*Actions › macOS › Run workflow*) | The same checks on macOS (GitHub's macOS runners are few and slow). |
| `manuale.yml` | Changes to the manual | Builds the manual (Italian and English) and, on `main` of the public repository, publishes it on GitHub Pages. |
| `release.yml` | A tag `vX.Y.Z` or `vX.Y.Z-beta.N`; or by hand to try the packages | Windows installer (Inno Setup) and portable `.zip`, macOS `.dmg` (universal), Linux `.AppImage`, each with the offline manual; GitHub release (pre-release for `-beta`, `-rc`…) with the notes from `CHANGELOG.md`; the same builds as wheels on PyPI (with a tag) or TestPyPI (by hand). |
| `stores.yml` | A final (non-beta) release is published; or by hand | Package managers and stores, each only if its secrets exist. |

## Branches

Day-to-day work goes to **`develop`** without pull requests: every push runs CI, and the nightly macOS run tests `develop` when it has new commits. `main` only receives `develop` through a pull request when a version is ready.

## Making a release

1. Update `CHANGELOG.md` (a `## X.Y.Z` section) and, for a new major/minor, `project(... VERSION X.Y.Z)` in `CMakeLists.txt`.
2. Open a pull request from `develop` into `main` and merge it with green CI. Run the macOS workflow by hand if the change touches platform code.
3. Tag and push: `git tag v1.0.0-beta.1 && git push origin v1.0.0-beta.1`.
4. Try the packages attached to the release, then announce it. GitHub often has no macOS runner free: the release is published anyway with Windows and Linux, and **Re-run failed jobs** on the run adds the `.dmg` later.

The version shown by the app comes from the tag (`-DS90ES_VERSION`); local builds show `X.Y.Z-beta.1` from `CMakeLists.txt`.

## PyPI

`pip install s90es-architect` installs the same builds as the release: `tools/pypi_wheel.py` puts the portable Windows folder, the content of the AppImage and the macOS `.app` (as a tar, extracted on first start) into one wheel per platform, with a small launcher (`pypi/s90es_architect`). The launcher sets `S90ES_INSTALLED_BY=pip`: the app then does not update itself and tells the user to use pip.

Publishing uses PyPI **Trusted Publishing** (no tokens). One-time setup, on the PyPI and TestPyPI websites (*Your account › Publishing › Add a new pending publisher*):

| Field | PyPI | TestPyPI |
| --- | --- | --- |
| PyPI project name | `s90es-architect` | `s90es-architect` |
| Owner | `emanuelemerlo` | `emanuelemerlo` |
| Repository name | `S90ES-Architect` | `S90ES-Architect` |
| Workflow name | `release.yml` | `release.yml` |
| Environment name | `pypi` | `testpypi` |

and on GitHub (*Settings › Environments*) the environments `pypi` and `testpypi`; for `pypi`, *Deployment branches and tags* limited to the tags `v*` is a good guard. Then:

- **Release workflow run by hand** (*Actions › Release › Run workflow*): wheels with version `X.Y.Z.devN` go to TestPyPI. Try them with `pipx install --pip-args="--pre --index-url https://test.pypi.org/simple/" s90es-architect`.
- **Tag `v…`**: the wheels go to PyPI (`1.0.0-beta.3` becomes `1.0.0b3`, installed only with `--pre`). The macOS wheel follows when the macOS job has finished (`pypi-macos`, like `publish-macos`).

A version on PyPI can never be uploaded again, even after deleting it: a failed release gets a new tag.

## Signing

**Update signature (UPD-06).** `release.yml` signs `SHA256SUMS.txt` with Ed25519 (`tools/ci/firma.sh`, OpenSSL) using the secret `FIRMA_PRIVATE_KEY` (the private key in PEM), attaches `SHA256SUMS.txt.sig` (64 bytes) and checks it against the public key built into the app (`nucleo/src/signature.cpp`): a wrong or missing key stops the release. `publish-macos` signs again after adding the dmg. The app verifies the signature before installing an update and requires it from 1.0.0. The private key is never in the repository; to replace it, create a new pair, update the secret and the public key in the app, and release: versions with the old key accept only releases signed with the old key.

Unsigned packages work but show warnings (SmartScreen on Windows, Gatekeeper on macOS); the manual explains how to open them.

- **macOS**: with an Apple Developer account (99 USD/year) add the secrets `MACOS_CERTIFICATE` (Developer ID Application certificate, `.p12` in base64), `MACOS_CERTIFICATE_PASSWORD`, `MACOS_SIGN_IDENTITY`, `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` (app-specific password). `release.yml` then signs, notarizes and staples the app.
- **Windows**: a code-signing certificate (or Azure Trusted Signing) can be added later as a step before zipping.

## Stores and package managers

All of them need a first, manual submission; afterwards the workflow can update them.

| Channel | Account and cost | First step | Automatic updates |
| --- | --- | --- | --- |
| **winget** (Windows) | None (a GitHub token) | Submit the first manifest to `microsoft/winget-pkgs` by hand (see [winget](#winget) below) | `stores.yml` with the secret `WINGET_TOKEN` (classic token, `public_repo` and `workflow`) |
| **Flathub** (Linux) | None | Pull request to `flathub/flathub` with a Flatpak manifest (KDE/Qt 6 runtime, libremidi as a module, ALSA). The AppStream file is ready in `app/resources/linux/`. | Flathub builds by itself; its bot proposes updates on new tags |
| **Snap Store** (Linux) | Free Ubuntu One account | `snapcraft register s90es-architect`, a `snap/snapcraft.yaml` with the `kde-neon-6` extension and the `alsa` plug | A job with `SNAPCRAFT_STORE_CREDENTIALS` |
| **Microsoft Store** | Partner Center (free for individuals) | Reserve the name, MSIX package (needs a packaging step and a manifest) | `microsoft/store-submission` with the Partner Center secrets |
| **Mac App Store** | Apple Developer (99 USD/year) | Sandboxed build with the USB/MIDI entitlements, App Store Connect record | `xcrun altool`/`notarytool` with App Store Connect keys |
| **App Store (iPad)**, **Google Play (Android)** | Apple Developer; Google Play (25 USD once) | Need the tablet ports first: Qt for iOS/Android builds, CoreMIDI/AMidi transport, touch layout | Fastlane or the store APIs from the workflow |

The beta is distributed only through GitHub releases.

## winget

Package identifier `EmanueleMerlo.S90ESArchitect`. winget points at the Inno Setup installer of a GitHub release
(`InstallerType: inno`, per-user by default). Pre-releases can be listed too, but the automatic job runs only on
releases that are not marked as pre-release.

First time (once, by hand):

1. Publish the release (for example `v1.0.0-rc.1`) and let `release.yml` finish. Do not re-upload the setup
   afterwards: the manifest records its SHA-256.
2. Download the `-windows-x64-setup.exe` and generate the manifests:
   `python3 tools/winget_manifest.py 1.0.0-rc.1 S90ES-Architect-1.0.0-rc.1-windows-x64-setup.exe out`
3. On Windows: `winget settings --enable LocalManifestFiles` (as administrator), then
   `winget validate --manifest out\e\EmanueleMerlo\S90ESArchitect\1.0.0-rc.1` and
   `winget install --manifest out\e\EmanueleMerlo\S90ESArchitect\1.0.0-rc.1` to try it.
4. Fork `microsoft/winget-pkgs` on your GitHub account.
5. `winget install Microsoft.WingetCreate`, then
   `wingetcreate submit --token <token> out\e\EmanueleMerlo\S90ESArchitect\1.0.0-rc.1`.
   It opens the pull request; sign the Microsoft CLA when the bot asks. Validation and review take from a few hours
   to a few days. Answer any comment on the pull request.
6. Once merged: `winget install EmanueleMerlo.S90ESArchitect` works for everyone.

Next releases: create a classic token with the `public_repo` and `workflow` scopes, save it as the repository secret
`WINGET_TOKEN`, and `stores.yml` opens the update pull request by itself on each release (or run it by hand with
the tag). The `workflow` scope is needed because the job first brings your fork of `winget-pkgs` up to date,
and upstream commits change that repository's own workflows: without it GitHub refuses the sync (error 422,
"refusing to allow a Personal Access Token to create or update workflow … without `workflow` scope").

## Tablets (iPad, Android)

The tablet versions do not exist yet. When the ports start, CI can:

- **build** for Android (Qt for Android, Linux runner) and iOS (Qt for iOS, macOS runner) on every pull request, like the desktop builds;
- **run the app** in the Android emulator (`reactivecircus/android-emulator-runner`, Linux runner with KVM) and in the iOS simulator (`xcrun simctl`, macOS runner, best kept in the daily macOS workflow), with the same start-up smoke test and screenshots;
- **not** test MIDI: emulators and simulators have no USB/Bluetooth MIDI. That needs real devices — your own, or a device cloud (Firebase Test Lab for Android, BrowserStack or AWS Device Farm for both), which costs money and still cannot plug in an S90 ES. The protocol is already covered by the core tests with the simulator, so on devices the useful checks are the layout, touch and the MIDI ports.
