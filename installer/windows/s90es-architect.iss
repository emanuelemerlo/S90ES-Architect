; Programma di installazione per Windows (Inno Setup 6), usato dal workflow Release.
; Compilazione: iscc /DAppVersion=1.0.0-beta.1 /DNumVersion=1.0.0 /DSourceDir=<cartella pronta> /DOutputDir=<uscita> s90es-architect.iss
; La cartella pronta è quella del pacchetto portabile (eseguibile, librerie Qt di windeployqt, manuale, licenze).

#ifndef AppVersion
  #define AppVersion "0.0.0-dev"
#endif
#ifndef NumVersion
  #define NumVersion "0.0.0"
#endif

[Setup]
AppId={{F6F452E2-A544-4533-8218-36C63EAD1D65}
AppName=S90ES Architect
AppVersion={#AppVersion}
AppVerName=S90ES Architect {#AppVersion}
VersionInfoVersion={#NumVersion}
AppPublisher=Emanuele Merlo
AppPublisherURL=https://github.com/emanuelemerlo/S90ES-Architect
AppSupportURL=https://github.com/emanuelemerlo/S90ES-Architect/issues
AppUpdatesURL=https://github.com/emanuelemerlo/S90ES-Architect/releases
DefaultDirName={autopf}\S90ES Architect
DefaultGroupName=S90ES Architect
DisableProgramGroupPage=yes
; Installazione per tutti (serve l'amministratore) o solo per l'utente: lo sceglie chi installa
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile={#SourceDir}\LICENSE
SetupIconFile={#SourcePath}\..\..\app\resources\brand\s90es_architect.ico
UninstallDisplayIcon={app}\S90ES Architect.exe
OutputDir={#OutputDir}
OutputBaseFilename=S90ES-Architect-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\S90ES Architect"; Filename: "{app}\S90ES Architect.exe"
Name: "{autodesktop}\S90ES Architect"; Filename: "{app}\S90ES Architect.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\S90ES Architect.exe"; Description: "{cm:LaunchProgram,S90ES Architect}"; Flags: nowait postinstall skipifsilent
; Aggiornamento dall'app («Aggiorna ora»): installazione silenziosa con /relaunch=1, poi l'app si riapre
Filename: "{app}\S90ES Architect.exe"; Flags: nowait skipifnotsilent; Check: ShouldRelaunch

[Code]
function ShouldRelaunch: Boolean;
begin
  Result := ExpandConstant('{param:relaunch|0}') = '1';
end;
