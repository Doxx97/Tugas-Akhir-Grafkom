[Setup]
AppName=Solar System Simulator
AppVersion=1.0
DefaultDirName={pf}\SolarSystemSimulator
DefaultGroupName=Solar System Simulator
OutputDir=output
OutputBaseFilename=SolarSystemSetup
Compression=lzma
SolidCompression=yes
SetupIconFile=icon.ico

[Files]
Source: "SolarSystem.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "assimp-vc143-mt.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "libbz2-1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "zlib1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "libassimp-6.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "libminizip-1.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "src\*"; DestDir: "{app}\src"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Solar System Simulator"; Filename: "{app}\SolarSystem.exe"
Name: "{commondesktop}\Solar System Simulator"; Filename: "{app}\SolarSystem.exe"

[Run]
Filename: "{app}\SolarSystem.exe"; Description: "Run Solar System Simulator"; Flags: nowait postinstall skipifsilent