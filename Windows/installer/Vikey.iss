; BaKey (Vikey fork) for Windows installer (Inno Setup 6). Per-user, no admin prompt, so the app can update itself.
;   iscc /DVersion=1.0.14 /DArch=x64 /DSrc=..\build\App Vikey.iss
#ifndef Version
  #define Version "0.0.0"
#endif
#ifndef Arch
  #define Arch "x64"
#endif
#ifndef Src
  #define Src "..\build\App"
#endif

[Setup]
AppId={{7E2B5C1A-9D3F-4C7B-8E61-VIKEY0000001}
AppName=BaKey
AppVersion={#Version}
AppVerName=BaKey {#Version}
AppPublisher=BaKey
AppPublisherURL=https://github.com/thanhtran0302/BaKey
AppSupportURL=https://github.com/thanhtran0302/BaKey
AppUpdatesURL=https://github.com/thanhtran0302/BaKey/releases
VersionInfoVersion={#Version}
DefaultDirName={localappdata}\Programs\Vikey
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputDir=.\out
OutputBaseFilename=BaKey-{#Version}-{#Arch}-Setup
SetupIconFile=..\App\Vikey.ico
UninstallDisplayIcon={app}\Vikey.exe
UninstallDisplayName=BaKey
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ShowLanguageDialog=no
CloseApplications=yes
CloseApplicationsFilter=Vikey.exe
RestartApplications=no
#if Arch == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"

[Messages]
; the few screens people see (the language follows Windows: French, otherwise English)
en.WelcomeLabel1=Install BaKey
en.WelcomeLabel2=BaKey {#Version} will be installed for your account, no administrator rights needed.%n%nClick Next to continue.
en.FinishedHeadingLabel=BaKey is installed
en.FinishedLabel=BaKey sits in the system tray (bottom right). Press Alt+Z to switch between Vietnamese and English/French.
en.ConfirmUninstall=Remove BaKey from this computer?
fr.WelcomeLabel1=Installer BaKey
fr.WelcomeLabel2=BaKey {#Version} va être installé pour votre compte, sans droits d'administrateur.%n%nCliquez sur Suivant pour continuer.
fr.FinishedHeadingLabel=BaKey est installé
fr.FinishedLabel=BaKey se trouve dans la zone de notification (en bas à droite). Appuyez sur Alt+Z pour passer du vietnamien à l'anglais/français.
fr.ConfirmUninstall=Désinstaller BaKey de cet ordinateur ?

[Files]
Source: "{#Src}\Vikey.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\BaKey"; Filename: "{app}\Vikey.exe"

[Registry]
; the app's own "Mở Vikey khi đăng nhập" entry goes away with the app
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "Vikey"; Flags: uninsdeletevalue dontcreatekey

[Run]
Filename: "{app}\Vikey.exe"; Description: "{cm:LaunchProgram,BaKey}"; Flags: nowait postinstall skipifsilent
; a self-update (Vikey runs the installer silently with /RELAUNCH=1) brings the app back
Filename: "{app}\Vikey.exe"; Flags: nowait; Check: ShouldRelaunch

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/IM Vikey.exe /F"; Flags: runhidden; RunOnceId: "KillVikey"

[Code]
function ShouldRelaunch: Boolean;
begin
  Result := ExpandConstant('{param:RELAUNCH|0}') = '1';
end;
