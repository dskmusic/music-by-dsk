; Music by DSK - Inno Setup installer. Build: iscc /DAppVersion=1.1.0 /DArtDir=<artefacts\Release> installer\music.iss
#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef ArtDir
  #define ArtDir "..\build\Music_artefacts\Release"
#endif

[Setup]
AppId={{14F682CD-043A-4158-93D5-4AC566523717}
AppName=Music by DSK
AppVersion={#AppVersion}
AppPublisher=DSK Music
AppPublisherURL=https://dskmusic.com
DefaultDirName={autopf}\DSK Music\Music
DefaultGroupName=DSK Music
OutputBaseFilename=Music-by-DSK-win-x64-setup
OutputDir=..\dist
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
Compression=lzma2
SolidCompression=yes
LicenseFile=..\LICENSE
DisableProgramGroupPage=yes
SetupIconFile=..\branding\music.ico
UninstallDisplayIcon={app}\Music by DSK.exe

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full compact custom; Flags: fixed
Name: "standalone"; Description: "Standalone application"; Types: full

[Files]
Source: "{#ArtDir}\VST3\Music by DSK.vst3\*"; DestDir: "{commoncf64}\VST3\Music by DSK.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#ArtDir}\Standalone\Music by DSK.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; Components: standalone; Flags: unchecked

[Icons]
Name: "{autodesktop}\Music by DSK"; Filename: "{app}\Music by DSK.exe"; Components: standalone; Tasks: desktopicon; IconFilename: "{app}\Music by DSK.exe"
Name: "{group}\Music by DSK"; Filename: "{app}\Music by DSK.exe"; Components: standalone
