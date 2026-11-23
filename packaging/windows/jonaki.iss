; JonakiPlayer Inno Setup 6 Script
; Clean-room packaging script for Windows x64 installer

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef StagingDir
  #define StagingDir "..\..\dist\stage-windows-x64"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif
#ifndef IconFile
  #define IconFile "..\..\resources\icons\icon.ico"
#endif
#ifndef NoticeFile
  #define NoticeFile "..\THIRD_PARTY_NOTICES.txt"
#endif

[Setup]
AppId={{C6D2B1A8-7B83-4E38-9F9B-7C0084B6F3E1}}
AppName=JonakiPlayer
AppVersion={#AppVersion}
AppVerName=JonakiPlayer {#AppVersion}
AppPublisher=JonakiPlayer Team
AppPublisherURL=https://github.com/jonakiplayer/JonakiPlayer
AppSupportURL=https://github.com/jonakiplayer/JonakiPlayer
AppUpdatesURL=https://github.com/jonakiplayer/JonakiPlayer
DefaultDirName={autopf}\JonakiPlayer
DefaultGroupName=JonakiPlayer
DisableProgramGroupPage=yes
LicenseFile={#NoticeFile}
OutputDir={#OutputDir}
OutputBaseFilename=JonakiPlayer-{#AppVersion}-windows-x64-setup
SetupIconFile={#IconFile}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
UninstallDisplayIcon={app}\JonakiPlayer.exe
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "associations"; Description: "Register file associations (opt-in)"; GroupDescription: "File Associations:"; Flags: unchecked
Name: "associations\video"; Description: "Associate standard video formats (.mp4, .mkv, .avi, .mov, .webm)"; Flags: unchecked
Name: "associations\audio"; Description: "Associate standard audio formats (.mp3, .flac, .wav, .aac, .m4a, .ogg)"; Flags: unchecked

[Files]
Source: "{#StagingDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "portable.flag"

[Icons]
Name: "{group}\JonakiPlayer"; Filename: "{app}\JonakiPlayer.exe"
Name: "{group}\{cm:UninstallProgram,JonakiPlayer}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\JonakiPlayer"; Filename: "{app}\JonakiPlayer.exe"; Tasks: desktopicon

[Registry]
; JonakiPlayer ProgID for file associations
Root: HKA; Subkey: "Software\Classes\JonakiPlayer.AssocFile"; ValueType: string; ValueName: ""; ValueData: "JonakiPlayer Media File"; Flags: uninsdeletekey; Tasks: associations
Root: HKA; Subkey: "Software\Classes\JonakiPlayer.AssocFile\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\JonakiPlayer.exe,0"; Flags: uninsdeletekey; Tasks: associations
Root: HKA; Subkey: "Software\Classes\JonakiPlayer.AssocFile\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\JonakiPlayer.exe"" ""%1"""; Flags: uninsdeletekey; Tasks: associations

; Video associations
Root: HKA; Subkey: "Software\Classes\.mp4\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\video
Root: HKA; Subkey: "Software\Classes\.mkv\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\video
Root: HKA; Subkey: "Software\Classes\.avi\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\video
Root: HKA; Subkey: "Software\Classes\.mov\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\video
Root: HKA; Subkey: "Software\Classes\.webm\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\video

; Audio associations
Root: HKA; Subkey: "Software\Classes\.mp3\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio
Root: HKA; Subkey: "Software\Classes\.flac\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio
Root: HKA; Subkey: "Software\Classes\.wav\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio
Root: HKA; Subkey: "Software\Classes\.aac\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio
Root: HKA; Subkey: "Software\Classes\.m4a\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio
Root: HKA; Subkey: "Software\Classes\.ogg\OpenWithProgids"; ValueType: string; ValueName: "JonakiPlayer.AssocFile"; Flags: uninsdeletevalue; Tasks: associations\audio

[Run]
Filename: "{app}\JonakiPlayer.exe"; Description: "{cm:LaunchProgram,JonakiPlayer}"; Flags: nowait postinstall skipifsilent
