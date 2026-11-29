; Inno Setup script for the Windows installer. Built by CI: iscc /DAppVersion=1.0.0 packaging\nebularis.iss
; Expects dist\win\ to contain Nebularis.exe (and optionally ffmpeg.exe + FFMPEG-LICENSE-GPLv3.txt).
#ifndef AppVersion
  #define AppVersion "dev"
#endif
[Setup]
AppName=Nebularis
AppVersion={#AppVersion}
DefaultDirName={autopf}\Nebularis
DefaultGroupName=Nebularis
OutputDir=..\dist
OutputBaseFilename=Nebularis-{#AppVersion}-windows-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequiredOverridesAllowed=dialog
[Files]
Source: "..\dist\win\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs
[Icons]
Name: "{group}\Nebularis"; Filename: "{app}\Nebularis.exe"
Name: "{autodesktop}\Nebularis"; Filename: "{app}\Nebularis.exe"; Tasks: desktopicon
[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"
[Run]
Filename: "{app}\Nebularis.exe"; Description: "Launch Nebularis"; Flags: nowait postinstall skipifsilent
