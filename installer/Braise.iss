; Installateur Windows de Braise (Inno Setup 6)
#define AppName "Braise"
#define AppVersion "1.0.0"

[Setup]
AppId={{6B1E2C7A-4D3F-4A9B-9C21-B7A5E3F0D812}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=Rota
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=Output
OutputBaseFilename=Braise-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#AppName} (plugin VST3)
CloseApplications=yes

[Languages]
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Files]
; Le plugin, dans le dossier VST3 standard que Reaper analyse automatiquement
Source: "..\out\Braise.vst3\*"; DestDir: "{commoncf64}\VST3\Braise.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
; Version autonome (pour tester sans Reaper)
Source: "..\out\Braise.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LISEZMOI.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\Braise (autonome)"; Filename: "{app}\Braise.exe"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Braise.vst3"

[Messages]
fr.FinishedLabel=Braise est installé.%n%nDans Reaper : relancez Reaper, puis ajoutez « Braise » avec le bouton FX de la piste.%nS'il n'apparaît pas : Options > Preferences > Plug-ins > VST > Re-scan.
