; Inno Setup Script for Viking Chess
; Compiler download: https://jrsoftware.org/isdl.php

#define MyAppName "Viking Chess"
#define MyAppVersion "1.0"
#define MyAppPublisher "Joseph Fuchaka"
#define MyAppExeName "viking_chess.exe"

[Setup]
AppId={{5E5F2A90-5DE8-4C8D-98F1-4F4D5F8F75FA}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={autopf}\{#MyAppName}
DisableProgramGroupPage=yes
; Installer icon
SetupIconFile=data\assets\images\viking_chess_logo_nobg.ico
OutputDir=installer
OutputBaseFilename=viking_chess_setup
Compression=lzma
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
ArchitecturesInstallIn64BitMode=x64

[Dirs]
Name: "{app}\data"; Permissions: users-modify

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "bin\viking_chess.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\avcodec-63.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\avfilter-12.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\avformat-63.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\avutil-61.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\libopenh264-7.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\swresample-7.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "bin\swscale-10.dll"; DestDir: "{app}"; Flags: ignoreversion
; Include the data folder recursively
Source: "bin\data\*"; DestDir: "{app}\data"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\data\assets\images\viking_chess_logo_nobg.ico"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; IconFilename: "{app}\data\assets\images\viking_chess_logo_nobg.ico"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "{cm:LaunchProgram,{#StringChange(MyAppName, '&', '&&')}}"; Flags: nowait postinstall skipifsilent
