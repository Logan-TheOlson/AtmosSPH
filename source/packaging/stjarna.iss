; Inno Setup script for the Windows installer. Built by CI: iscc /DAppVersion=1.0.0 packaging\stjarna.iss
; Expects dist\win\ to contain Stjarna.exe (and optionally ffmpeg.exe + FFMPEG-LICENSE-GPLv3.txt).
#ifndef AppVersion
  #define AppVersion "dev"
#endif
[Setup]
AppName=Stjarna
AppVersion={#AppVersion}
DefaultDirName={autopf}\Stjarna
DefaultGroupName=Stjarna
OutputDir=..\dist
OutputBaseFilename=Stjarna-{#AppVersion}-windows-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
[Files]
Source: "..\dist\win\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs
[Icons]
Name: "{group}\Stjarna"; Filename: "{app}\Stjarna.exe"
Name: "{autodesktop}\Stjarna"; Filename: "{app}\Stjarna.exe"; Tasks: desktopicon
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"
[Run]
Filename: "{app}\Stjarna.exe"; Description: "Launch Stjarna"; Flags: nowait postinstall skipifsilent
