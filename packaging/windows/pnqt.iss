; Inno Setup script for the Windows installer of PN-Qt.
; Made by the build workflow from the same folder as the zip:
;   ISCC /DAppVersion=0.1.0 /DSourceDir=<folder with pnqt.exe> /DOutputDir=<folder> pnqt.iss
; It installs for the current user only (no administrator rights), adds a
; Start menu entry and an uninstaller, and leaves the settings alone.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\dist\pnqt"
#endif
#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
AppId={{6B0E5C0B-7C0C-4A37-9C6E-2F7C3D5B8A41}
AppName=PN-Qt
AppVersion={#AppVersion}
AppVerName=PN-Qt {#AppVersion}
AppPublisher=Lutz Dornbusch
AppPublisherURL=https://github.com/ldornbusch/pnqt
AppSupportURL=https://github.com/ldornbusch/pnqt/issues
AppUpdatesURL=https://github.com/ldornbusch/pnqt/releases
DefaultDirName={autopf}\PN-Qt
DefaultGroupName=PN-Qt
DisableProgramGroupPage=yes
LicenseFile={#SourceDir}\LICENSE
InfoBeforeFile={#SourceDir}\THIRD-PARTY-NOTICES.txt
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=pnqt-{#AppVersion}-windows-x64-setup
SetupIconFile=..\..\data\windows\pnqt.ico
UninstallDisplayIcon={app}\pnqt.exe
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\PN-Qt"; Filename: "{app}\pnqt.exe"
Name: "{autodesktop}\PN-Qt"; Filename: "{app}\pnqt.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\pnqt.exe"; Description: "{cm:LaunchProgram,PN-Qt}"; Flags: nowait postinstall skipifsilent
