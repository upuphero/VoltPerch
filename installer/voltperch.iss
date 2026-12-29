#define Version "0.1.0"
[Setup]
AppId={{CBADAFB1-A97C-46CF-BFC1-C1234F7F0422}
AppName=VoltPerch
AppVersion={#Version}
AppPublisher=VoltPerch contributors
VersionInfoVersion={#Version}.0
DefaultDirName={localappdata}\Programs\VoltPerch
DefaultGroupName=VoltPerch
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
SetupIconFile=..\assets\voltperch.ico
UninstallDisplayIcon={app}\VoltPerch.exe
OutputDir=..\dist
OutputBaseFilename=VoltPerch-Setup-v{#Version}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
LicenseFile=..\LICENSE
RestartApplications=no

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked

[Files]
Source: "..\build\VoltPerch.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\build\voltperch-cli.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"
Source: "..\NOTICE"; DestDir: "{app}"
Source: "..\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"

[Icons]
Name: "{group}\VoltPerch"; Filename: "{app}\VoltPerch.exe"
Name: "{group}\{cm:UninstallProgram,VoltPerch}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\VoltPerch"; Filename: "{app}\VoltPerch.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\VoltPerch.exe"; Description: "{cm:LaunchProgram,VoltPerch}"; Flags: nowait postinstall skipifsilent unchecked

[UninstallRun]
Filename: "{app}\VoltPerch.exe"; Parameters: "--startup-disable"; Flags: runhidden waituntilterminated; RunOnceId: "DisableVoltPerchStartup"
