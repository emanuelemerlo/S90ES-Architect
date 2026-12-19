#!/usr/bin/env python3
"""Manifest winget (Windows Package Manager) di S90ES Architect per un rilascio su GitHub.

Serve per la PRIMA pubblicazione in microsoft/winget-pkgs, che si fa a mano una volta; i rilasci
successivi li propone il workflow stores.yml (winget-releaser) partendo da questi.

Uso:
    python3 tools/winget_manifest.py 1.0.0 <S90ES-Architect-1.0.0-windows-x64-setup.exe> [cartella]

Scrive i tre file del formato 1.9.0 (version, installer, defaultLocale) in
<cartella>/e/EmanueleMerlo/S90ESArchitect/<versione>/, la stessa struttura di winget-pkgs.
L'impronta SHA-256 si calcola dal programma di installazione scaricato dalla release: deve essere
esattamente quello pubblicato (non va ricaricato dopo).

Su Windows, poi:
    winget validate --manifest <cartella>\\e\\EmanueleMerlo\\S90ESArchitect\\<versione>
    winget install --manifest <cartella>\\e\\EmanueleMerlo\\S90ESArchitect\\<versione>   (prova locale)
    wingetcreate submit --token <token> <cartella>\\e\\EmanueleMerlo\\S90ESArchitect\\<versione>
"""
import hashlib
import pathlib
import sys

IDENTIFIER = "EmanueleMerlo.S90ESArchitect"
REPO = "https://github.com/emanuelemerlo/S90ES-Architect"
SCHEMA = "1.9.0"
# AppId del programma di installazione Inno Setup (installer/windows/s90es-architect.iss) + "_is1"
# Tags: no "sysex", the winget content check flags it as adult content (Policy-Test-2.7).
PRODUCT_CODE = "{F6F452E2-A544-4533-8218-36C63EAD1D65}_is1"


def header(kind: str) -> str:
    return (f"# yaml-language-server: $schema=https://aka.ms/winget-manifest.{kind}.{SCHEMA}.schema.json\n"
            f"PackageIdentifier: {IDENTIFIER}\n")


def main() -> int:
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    version = sys.argv[1].lstrip("v")
    setup = pathlib.Path(sys.argv[2])
    out = pathlib.Path(sys.argv[3] if len(sys.argv) > 3 else "winget-manifests")
    sha = hashlib.sha256(setup.read_bytes()).hexdigest().upper()
    url = f"{REPO}/releases/download/v{version}/S90ES-Architect-{version}-windows-x64-setup.exe"
    if setup.name != url.rsplit("/", 1)[1]:
        print(f"Attention: the file is called {setup.name}, the release asset is {url.rsplit('/', 1)[1]}")
    d = out / "e" / "EmanueleMerlo" / "S90ESArchitect" / version
    d.mkdir(parents=True, exist_ok=True)
    base = f"{IDENTIFIER}"

    (d / f"{base}.yaml").write_text(
        header("version")
        + f"PackageVersion: {version}\n"
        + "DefaultLocale: en-US\n"
        + "ManifestType: version\n"
        + f"ManifestVersion: {SCHEMA}\n", encoding="utf-8")

    (d / f"{base}.installer.yaml").write_text(
        header("installer")
        + f"PackageVersion: {version}\n"
        + "InstallerType: inno\n"
        + "Scope: user\n"
        + "InstallModes:\n  - interactive\n  - silent\n  - silentWithProgress\n"
        + "UpgradeBehavior: install\n"
        + f"ProductCode: '{PRODUCT_CODE}'\n"
        + "MinimumOSVersion: 10.0.17763.0\n"
        + "Installers:\n"
        + "  - Architecture: x64\n"
        + f"    InstallerUrl: {url}\n"
        + f"    InstallerSha256: {sha}\n"
        + "ManifestType: installer\n"
        + f"ManifestVersion: {SCHEMA}\n", encoding="utf-8")

    (d / f"{base}.locale.en-US.yaml").write_text(
        header("defaultLocale")
        + f"PackageVersion: {version}\n"
        + "PackageLocale: en-US\n"
        + "Publisher: Emanuele Merlo\n"
        + f"PublisherUrl: {REPO}\n"
        + f"PublisherSupportUrl: {REPO}/issues\n"
        + "Author: Emanuele Merlo\n"
        + "PackageName: S90ES Architect\n"
        + f"PackageUrl: {REPO}\n"
        + "License: PolyForm Noncommercial 1.0.0\n"
        + f"LicenseUrl: {REPO}/blob/main/LICENSE\n"
        + "Copyright: Copyright (c) Emanuele Merlo\n"
        + "ShortDescription: Editor, librarian and sound catalogue for the Yamaha S90 ES synthesizer\n"
        + "Description: |-\n"
        + "  Editor and librarian for the Yamaha S90 ES: voices, drum kits, performances, multis and masters,\n"
        + "  a catalogue of sound libraries with preview, a MIDI player and the instrument's front panel.\n"
        + "  Communicates with the instrument over MIDI (USB or interface).\n"
        + "Moniker: s90es-architect\n"
        + "Tags:\n  - yamaha\n  - s90es\n  - synthesizer\n  - midi\n  - editor\n  - librarian\n"
        + f"ReleaseNotesUrl: {REPO}/releases/tag/v{version}\n"
        + "ManifestType: defaultLocale\n"
        + f"ManifestVersion: {SCHEMA}\n", encoding="utf-8")

    print(f"Manifests in {d}")
    print(f"SHA-256 {sha}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
