; Inno Setup 6 installer script for «Ольха» (OlkhaBooking)
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\release_dist"
#endif
#ifndef OutputDir
  #define OutputDir "..\release_artifacts"
#endif
#ifndef OutputBaseName
  #define OutputBaseName "OlkhaBooking-v1.0.0-Windows-x64-Setup"
#endif

[Setup]
AppId={{9B4E7C1A-6F32-4E8B-A1D5-7E2F0A8C3D41}
AppName=Ольха — Система бронирования
AppVersion={#AppVersion}
AppVerName=Ольха {#AppVersion}
AppPublisher=Ресторан «Ольха» (Минск)
AppPublisherURL=https://github.com/Peshkaaa/system_of_booking
DefaultDirName={autopf}\OlkhaBooking
DefaultGroupName=Ольха — Система бронирования
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
SetupIconFile=..\resources\olkha.ico
UninstallDisplayIcon={app}\OlkhaBooking.exe
UninstallDisplayName=Ольха — Система бронирования ({#AppVersion})
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBaseName}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; Устанавливаем приложение без папки data\, чтобы пользовательская БД хранилась в %APPDATA%\OlkhaMinsk\OlkhaBooking\olkha.db
Source: "{#SourceDir}\*"; DestDir: "{app}"; Excludes: "data\*"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Ольха — Бронирование и зал"; Filename: "{app}\OlkhaBooking.exe"; IconFilename: "{app}\OlkhaBooking.exe"
Name: "{group}\Удалить «Ольха»"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Ольха"; Filename: "{app}\OlkhaBooking.exe"; IconFilename: "{app}\OlkhaBooking.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\OlkhaBooking.exe"; Description: "{cm:LaunchProgram,Ольха}"; Flags: nowait postinstall skipifsilent