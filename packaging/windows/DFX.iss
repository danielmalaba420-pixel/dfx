; DFX by Danova — Windows installer (Inno Setup 6)
; Built by GitHub Actions:  ISCC /DAppVersion=1.0.0 /DArtDir=<artefacts> /DBankDir=<Banque> /DOutDir=<dist> DFX.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif

[Setup]
AppId={{B6D2F0A4-3E1C-4C7B-9A55-6D0F2B8E4D5A}
AppName=DFX
AppVersion={#AppVersion}
AppVerName=DFX {#AppVersion}
AppPublisher=Studio Danova
DefaultDirName={autopf}\Danova\DFX
DefaultGroupName=Danova
DisableProgramGroupPage=yes
DisableDirPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
OutputDir={#OutDir}
OutputBaseFilename=DFX-{#AppVersion}-Windows-Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
LicenseFile=LICENCE-DFX.txt
UninstallDisplayName=DFX by Danova
CloseApplications=yes

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "{cm:FullInstall}"
Name: "custom"; Description: "{cm:CustomInstall}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 (FL Studio, Ableton, Studio One, Cubase, Reaper...)"; Types: full custom; Flags: fixed
Name: "app"; Description: "{cm:StandaloneApp}"; Types: full

[Files]
Source: "{#ArtDir}\VST3\DFX.vst3\*"; DestDir: "{commoncf64}\VST3\DFX.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs; Components: vst3
Source: "{#ArtDir}\Standalone\DFX.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
; la banque de 136 FX (FLAC sans perte), partagée par le VST3 et l'application
Source: "{#BankDir}\*"; DestDir: "{commonappdata}\Danova\DFX\Banque"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "LICENCE-DFX.txt"; DestDir: "{app}"; DestName: "LICENCE.txt"; Flags: ignoreversion
Source: "LISEZ-MOI-Windows.txt"; DestDir: "{app}"; DestName: "LISEZ-MOI.txt"; Flags: ignoreversion isreadme

[Icons]
Name: "{autoprograms}\DFX"; Filename: "{app}\DFX.exe"; Components: app
Name: "{autodesktop}\DFX"; Filename: "{app}\DFX.exe"; Components: app; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Components: app; Flags: unchecked

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\DFX.vst3"
Type: filesandordirs; Name: "{commonappdata}\Danova\DFX\Banque"

[CustomMessages]
french.FullInstall=Installation complète
english.FullInstall=Full installation
french.CustomInstall=Installation personnalisée
english.CustomInstall=Custom installation
french.StandaloneApp=Application DFX (sans logiciel)
english.StandaloneApp=DFX standalone app
