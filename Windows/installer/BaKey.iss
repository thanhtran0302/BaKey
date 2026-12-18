; BaKey (a fork of Vikey) for Windows installer. Per-user, no admin prompt, so the app can update itself.
;   iscc /DVersion=1.1.0 /DArch=x64 /DSrc=..\build\App BaKey.iss        (Inno Setup 6.7 or later: install-inno.ps1)
;
; Look: three screens (Welcome, Installing, Ready) drawn like BaKey's own guide window. Each page gets a background image
; from art\ (logo, step bar, cards, keycaps: everything that needs no translation, drawn by art\make_art.py) and the
; translated text goes on top as transparent labels. Positions are in design units of a 646 x 500 window, the same
; numbers as art\make_art.py: change both together. Light and dark follow Windows. Languages: French, English,
; Vietnamese, chosen from the Windows display language.
;
; Self-updates: BaKey runs this installer with /SILENT or /VERYSILENT and /RELAUNCH=1 (Windows/App/Updater.cpp). Nothing
; here asks a question in that case, existing settings, Run entry and shortcuts are left as they are, and the app comes
; back by itself.
#if Ver < EncodeVer(6, 7, 0)
  #error BaKey's installer needs Inno Setup 6.7 or later (background images). Windows/installer/install-inno.ps1 installs it.
#endif
#ifndef Version
  #define Version "0.0.0"
#endif
#ifndef Arch
  #define Arch "x64"
#endif
#ifndef Src
  #define Src "..\build\App"
#endif
#define AppIdGuid "{B4C2E9A7-3F1D-4E6B-9A85-BAKEY0000001}"

[Setup]
; BaKey's own id (Vikey's was {7E2B5C1A-…-VIKEY0000001}): installing BaKey never replaces or uninstalls an upstream Vikey
AppId={{#AppIdGuid}
AppName=BaKey
AppVersion={#Version}
AppVerName=BaKey {#Version}
AppPublisher=BaKey
AppPublisherURL=https://github.com/thanhtran0302/BaKey
AppSupportURL=https://github.com/thanhtran0302/BaKey
AppUpdatesURL=https://github.com/thanhtran0302/BaKey/releases
VersionInfoVersion={#Version}
VersionInfoDescription=BaKey Setup
DefaultDirName={localappdata}\Programs\BaKey
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableWelcomePage=no
DisableReadyPage=yes
PrivilegesRequired=lowest
OutputDir=.\out
OutputBaseFilename=BaKey-{#Version}-{#Arch}-Setup
SetupIconFile=..\App\BaKey.ico
UninstallDisplayIcon={app}\BaKey.exe
UninstallDisplayName=BaKey
Compression=lzma2/max
SolidCompression=yes
ShowLanguageDialog=no
LanguageDetectionMethod=uilanguage
CloseApplications=yes
CloseApplicationsFilter=BaKey.exe
RestartApplications=no
; look
WizardStyle=modern dynamic windows11 hidebevels
WizardSizePercent=130,139
WizardKeepAspectRatio=no
WizardBackColor=#FFFFFF
WizardBackColorDynamicDark=#202022
WizardBackImageFile=art\welcome-light-100.png,art\welcome-light-150.png,art\welcome-light-200.png
WizardBackImageFileDynamicDark=art\welcome-dark-100.png,art\welcome-dark-150.png,art\welcome-dark-200.png
WizardImageFile=
WizardSmallImageFile=art\logo-58.png,art\logo-97.png,art\logo-124.png
WizardSmallImageBackColor=none
#if Arch == "arm64"
ArchitecturesAllowed=arm64
ArchitecturesInstallIn64BitMode=arm64
#else
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
#endif

[Languages]
; English first: Windows in another language gets English
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "vi"; MessagesFile: "Languages\Vietnamese.isl"

[Messages]
fr.SetupWindowTitle=Installation de %1
en.SetupWindowTitle=%1 Setup
vi.SetupWindowTitle=Cài đặt %1
fr.ConfirmUninstall=Désinstaller BaKey de cet ordinateur ? Vos réglages restent enregistrés si vous le réinstallez.
en.ConfirmUninstall=Remove BaKey from this computer? Your settings are kept in case you install it again.
vi.ConfirmUninstall=Gỡ BaKey khỏi máy tính này? Cài đặt của bạn vẫn được giữ nếu bạn cài lại.
fr.ButtonInstall=&Installer
en.ButtonInstall=&Install
vi.ButtonInstall=&Cài đặt

[CustomMessages]
fr.StepWelcome=1   Bienvenue
en.StepWelcome=1   Welcome
vi.StepWelcome=1   Chào mừng
fr.StepInstall=2   Installation
en.StepInstall=2   Install
vi.StepInstall=2   Cài đặt
fr.StepDone=3   Prêt
en.StepDone=3   Ready
vi.StepDone=3   Hoàn tất
fr.VersionLabel=Version %1
en.VersionLabel=Version %1
vi.VersionLabel=Phiên bản %1

fr.WelcomeTitle=Installer BaKey
en.WelcomeTitle=Install BaKey
vi.WelcomeTitle=Cài đặt BaKey
fr.WelcomeText=Tapez le vietnamien en Telex et écrivez l'anglais et le français sans accents parasites : BaKey bascule pour vous.
en.WelcomeText=Type Vietnamese with Telex and write English and French without stray accents: BaKey switches for you.
vi.WelcomeText=Gõ tiếng Việt bằng Telex, viết tiếng Anh và tiếng Pháp mà không bị bỏ dấu nhầm: BaKey tự chuyển cho bạn.
fr.UpdateTitle=Mettre à jour BaKey
en.UpdateTitle=Update BaKey
vi.UpdateTitle=Cập nhật BaKey
fr.UpdateText=BaKey %1 est installé. La version %2 le remplace ; vos réglages restent tels quels.
en.UpdateText=BaKey %1 is installed. Version %2 replaces it; your settings stay as they are.
vi.UpdateText=Máy đang có BaKey %1. Phiên bản %2 sẽ thay thế, cài đặt của bạn được giữ nguyên.
fr.Row1Title=Trois langues, un seul clavier
en.Row1Title=Three languages, one keyboard
vi.Row1Title=Ba ngôn ngữ, một bàn phím
fr.Row1Text=BaKey reconnaît les mots anglais et français et n'y ajoute pas d'accents.
en.Row1Text=BaKey recognizes English and French words and adds no accents to them.
vi.Row1Text=BaKey nhận ra từ tiếng Anh, tiếng Pháp và không thêm dấu vào chúng.
fr.Row2Title=Alt+Z pour basculer
en.Row2Title=Alt+Z to switch
vi.Row2Title=Alt+Z để chuyển
fr.Row2Text=Du vietnamien à l'anglais/français et retour, dans toutes vos applications.
en.Row2Text=From Vietnamese to English/French and back, in every app.
vi.Row2Text=Từ tiếng Việt sang tiếng Anh/Pháp và ngược lại, trong mọi ứng dụng.
fr.Row3Title=Toujours à jour
en.Row3Title=Always up to date
vi.Row3Title=Luôn được cập nhật
fr.Row3Text=Chaque nouvelle version s'installe toute seule quand vous quittez BaKey.
en.Row3Text=Each new version installs itself when you quit BaKey.
vi.Row3Text=Mỗi phiên bản mới tự cài đặt khi bạn thoát BaKey.
fr.AutostartOption=Lancer BaKey à l'ouverture de session
en.AutostartOption=Start BaKey when I sign in to Windows
vi.AutostartOption=Khởi động BaKey khi đăng nhập Windows
fr.DesktopOption=Ajouter un raccourci sur le Bureau
en.DesktopOption=Add a shortcut to the desktop
vi.DesktopOption=Thêm lối tắt ra màn hình nền
fr.FooterNote=Pour votre compte uniquement, sans droits d'administrateur.
en.FooterNote=For your account only, no administrator rights needed.
vi.FooterNote=Chỉ cho tài khoản của bạn, không cần quyền quản trị.
fr.FooterKeep=Vos réglages et raccourcis sont conservés.
en.FooterKeep=Your settings and shortcuts are kept.
vi.FooterKeep=Cài đặt và lối tắt của bạn được giữ nguyên.
fr.ReinstallTitle=Réinstaller BaKey
en.ReinstallTitle=Reinstall BaKey
vi.ReinstallTitle=Cài lại BaKey
fr.ReinstallText=BaKey %1 est déjà installé. Le réinstaller remet ses fichiers en place ; vos réglages restent tels quels.
en.ReinstallText=BaKey %1 is already installed. Reinstalling puts its files back in place; your settings stay as they are.
vi.ReinstallText=BaKey %1 đã được cài. Cài lại sẽ khôi phục các tệp của ứng dụng; cài đặt của bạn được giữ nguyên.
fr.ReinstallButton=&Réinstaller
en.ReinstallButton=&Reinstall
vi.ReinstallButton=&Cài lại
fr.UpdateButton=&Mettre à jour
en.UpdateButton=&Update
vi.UpdateButton=&Cập nhật

fr.InstallingTitle=Installation de BaKey…
en.InstallingTitle=Installing BaKey…
vi.InstallingTitle=Đang cài đặt BaKey…
fr.UpdatingTitle=Mise à jour de BaKey…
en.UpdatingTitle=Updating BaKey…
vi.UpdatingTitle=Đang cập nhật BaKey…
fr.InstallingText=Cela ne prend que quelques secondes.
en.InstallingText=This only takes a few seconds.
vi.InstallingText=Chỉ mất vài giây.

fr.FinishedTitle=BaKey est prêt
en.FinishedTitle=BaKey is ready
vi.FinishedTitle=BaKey đã sẵn sàng
fr.UpdatedTitle=BaKey est à jour
en.UpdatedTitle=BaKey is up to date
vi.UpdatedTitle=BaKey đã được cập nhật
fr.FinishedText=Deux choses à savoir pour bien démarrer.
en.FinishedText=Two things to know to get started.
vi.FinishedText=Hai điều cần biết để bắt đầu.
fr.UpdatedText=BaKey %1 est installé. Petit rappel :
en.UpdatedText=BaKey %1 is installed. A quick reminder:
vi.UpdatedText=BaKey %1 đã được cài đặt. Nhắc lại nhanh:
fr.TipSwitchTitle=Alt+Z change de langue
en.TipSwitchTitle=Alt+Z switches the language
vi.TipSwitchTitle=Alt+Z để đổi ngôn ngữ
fr.TipSwitchText=Vietnamien ↔ anglais/français. Un autre raccourci se choisit dans les réglages.
en.TipSwitchText=Vietnamese ↔ English/French. You can pick another shortcut in the settings.
vi.TipSwitchText=Tiếng Việt ↔ tiếng Anh/Pháp. Bạn có thể chọn phím tắt khác trong phần cài đặt.
fr.TipTrayTitle=BaKey se trouve près de l'horloge
en.TipTrayTitle=BaKey lives next to the clock
vi.TipTrayTitle=BaKey nằm cạnh đồng hồ
fr.TipTrayText=VI : vietnamien, EN : anglais/français. Un clic ouvre les réglages ; icône cachée ? Regardez sous ^.
en.TipTrayText=VI: Vietnamese, EN: English/French. Click it for the settings; hidden? Look under ^.
vi.TipTrayText=VI: tiếng Việt, EN: tiếng Anh/Pháp. Bấm vào để mở cài đặt; không thấy? Xem trong ^.
fr.LaunchOption=Ouvrir BaKey maintenant
en.LaunchOption=Open BaKey now
vi.LaunchOption=Mở BaKey ngay
fr.GuideNote=Au premier lancement, un petit guide vous montre l'essentiel.
en.GuideNote=The first time, a short guide shows you the basics.
vi.GuideNote=Lần đầu mở, một hướng dẫn ngắn sẽ chỉ bạn những điều cơ bản.

[Files]
Source: "{#Src}\BaKey.exe"; DestDir: "{app}"; Flags: ignoreversion
; page backgrounds, extracted when Setup starts
Source: "art\*-*-*.png"; Flags: dontcopy

[Icons]
Name: "{autoprograms}\BaKey"; Filename: "{app}\BaKey.exe"
Name: "{autodesktop}\BaKey"; Filename: "{app}\BaKey.exe"; Check: WantDesktopIcon

[Registry]
; "Start BaKey when I sign in", the same Run value the app's own setting uses (Windows/App/Prefs.cpp); first install only
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "BaKey"; ValueData: """{app}\BaKey.exe"""; Check: WantAutostart
; the app's own "Open BaKey at sign-in" entry goes away with the app
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueName: "BaKey"; Flags: uninsdeletevalue dontcreatekey

[Run]
; "Open BaKey now" on the last page is started from [Code] (CurStepChanged); a self-update (BaKey runs the installer
; silently with /RELAUNCH=1) brings the app back
Filename: "{app}\BaKey.exe"; Flags: nowait; Check: ShouldRelaunch

[UninstallRun]
Filename: "{sys}\taskkill.exe"; Parameters: "/IM BaKey.exe /F"; Flags: runhidden; RunOnceId: "KillBaKey"

[Code]
const
  // design units, as in art\make_art.py
  DW = 646;
  DH = 500;
  MARGIN = 28;
  BODY_W = 590;
  FOOTER_Y = 440;
  NOTEBOOK_Y = 196;       // inner pages (Preparing, Installing) start here
  TRACK_Y = 330;          // progress track on the Installing page
  BRAND_LIGHT = $E5464F;  // TColor is $BBGGRR: #4F46E5
  BRAND_DARK = $FF878C;   // #8C87FF
  INK_LIGHT = $181311;    // #111318
  INK_DARK = $F7F5F5;
  MUTED_LIGHT = $72645B;  // #5B6472
  MUTED_DARK = $BEB4B0;

var
  Dark, Upgrade, Reinstall: Boolean;
  PrevVersion: String;
  Ink, Muted, Brand: TColor;
  AutostartCheck, DesktopCheck, LaunchCheck: TNewCheckBox;
  WelcomeTitle, WelcomeText, FooterText, InnerTitle, InnerText, FinishedTitle, FinishedText, GuideNote,
    InstallPath, InstallPercent: TNewStaticText;
  ProgressFill: TBitmapImage;
  CurrentBg: String;

// ---------- helpers ----------

function SX(V: Integer): Integer;
begin
  Result := (V * WizardForm.ClientWidth + DW div 2) div DW;
end;

function SY(V: Integer): Integer;
begin
  Result := (V * WizardForm.ClientHeight + DH div 2) div DH;
end;

function UninstallKey: String;
begin
  Result := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#AppIdGuid}_is1';
end;

// A text label at design position X, Y (relative to Parent, whose own origin is at design OX, OY), Px pixels high.
function AddText(Parent: TWinControl; OX, OY, X, Y, W, Px: Integer; Semibold: Boolean; Color: TColor;
  const Caption: String): TNewStaticText;
begin
  Result := TNewStaticText.Create(WizardForm);
  Result.Parent := Parent;
  Result.AutoSize := False;
  Result.WordWrap := True;
  Result.ShowAccelChar := False;
  // our own colors, the style keeps the transparent background
  Result.StyleElements := [seClient, seBorder];
  if Semibold then Result.Font.Name := 'Segoe UI Semibold' else Result.Font.Name := 'Segoe UI';
  Result.Font.Height := -SX(Px);
  Result.Font.Color := Color;
  Result.SetBounds(SX(X - OX), SY(Y - OY), SX(W), SY(Px * 3));
  Result.Caption := Caption;
  Result.AdjustHeight;
end;

function AddCheck(Parent: TWinControl; X, Y: Integer; const Caption: String; Checked: Boolean): TNewCheckBox;
begin
  Result := TNewCheckBox.Create(WizardForm);
  Result.Parent := Parent;
  Result.Font.Name := 'Segoe UI';
  Result.Font.Height := -SX(13);
  Result.SetBounds(SX(X), SY(Y), SX(BODY_W), SY(22));
  Result.Caption := Caption;
  Result.Checked := Checked;
end;

// Header text shared by the three pages: version on the right, the three step names under the step bar.
procedure AddHeader(Parent: TWinControl; Step: Integer);
var
  I, X: Integer;
  L: TNewStaticText;
  Names: array[0..2] of String;
begin
  L := AddText(Parent, 0, 0, 418, 30, 200, 12, False, Muted, FmtMessage(CustomMessage('VersionLabel'), ['{#Version}']));
  L.Alignment := taRightJustify;
  Names[0] := CustomMessage('StepWelcome');
  Names[1] := CustomMessage('StepInstall');
  Names[2] := CustomMessage('StepDone');
  for I := 1 to 3 do begin
    X := MARGIN + ((I - 1) * 598) div 3;   // segments of 191.3 with gaps of 8 (make_art.py)
    if I = Step then
      AddText(Parent, 0, 0, X, 97, 190, 12, True, Brand, Names[I - 1])
    else
      AddText(Parent, 0, 0, X, 97, 190, 12, False, Muted, Names[I - 1]);
  end;
end;

// Page backgrounds: art\<page>-<light|dark>-<100|150|200>.png; Setup picks the size that fits the screen's DPI.
procedure ShowBackground(const Page: String);
var
  Images: TArrayOfGraphic;
  Png: TPngImage;
  I: Integer;
  Name, Theme: String;
begin
  if Page = CurrentBg then Exit;
  if Dark then Theme := 'dark' else Theme := 'light';
  SetLength(Images, 3);
  for I := 0 to 2 do begin
    Name := Page + '-' + Theme + '-' + IntToStr(100 + I * 50) + '.png';
    if not FileExists(ExpandConstant('{tmp}\' + Name)) then ExtractTemporaryFile(Name);
    Png := TPngImage.Create;
    Png.LoadFromFile(ExpandConstant('{tmp}\' + Name));
    Images[I] := Png;
  end;
  try
    WizardSetBackImage(Images, True, False, 255);
    CurrentBg := Page;
  finally
    for I := 0 to 2 do Images[I].Free;
  end;
end;

// ---------- the three pages ----------

procedure BuildWelcome;
var
  P: TNewNotebookPage;
begin
  P := WizardForm.WelcomePage;
  AddHeader(P, 1);
  if Reinstall then begin
    WelcomeTitle := AddText(P, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, CustomMessage('ReinstallTitle'));
    WelcomeText := AddText(P, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted,
      FmtMessage(CustomMessage('ReinstallText'), ['{#Version}']));
  end else if Upgrade then begin
    WelcomeTitle := AddText(P, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, CustomMessage('UpdateTitle'));
    WelcomeText := AddText(P, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted,
      FmtMessage(CustomMessage('UpdateText'), [PrevVersion, '{#Version}']));
  end else begin
    WelcomeTitle := AddText(P, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, CustomMessage('WelcomeTitle'));
    WelcomeText := AddText(P, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted, CustomMessage('WelcomeText'));
  end;
  // the card's three rows (icons are in the background)
  AddText(P, 0, 0, 90, 220, 512, 13, True, Ink, CustomMessage('Row1Title'));
  AddText(P, 0, 0, 90, 237, 512, 12, False, Muted, CustomMessage('Row1Text'));
  AddText(P, 0, 0, 90, 262, 512, 13, True, Ink, CustomMessage('Row2Title'));
  AddText(P, 0, 0, 90, 279, 512, 12, False, Muted, CustomMessage('Row2Text'));
  AddText(P, 0, 0, 90, 304, 512, 13, True, Ink, CustomMessage('Row3Title'));
  AddText(P, 0, 0, 90, 321, 512, 12, False, Muted, CustomMessage('Row3Text'));
  if not Upgrade then begin
    AutostartCheck := AddCheck(P, MARGIN, 368, CustomMessage('AutostartOption'), True);
    DesktopCheck := AddCheck(P, MARGIN, 394, CustomMessage('DesktopOption'), False);
  end;
end;

procedure BuildInner;
var
  Fill: TBitmap;
begin
  InnerTitle := AddText(WizardForm.InnerPage, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, '');
  InnerText := AddText(WizardForm.InnerPage, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted, '');
  AddHeader(WizardForm.InnerPage, 2);
  // our own progress bar over the track drawn in the background
  Fill := TBitmap.Create;
  try
    Fill.Width := 1;
    Fill.Height := 1;
    Fill.Canvas.Pixels[0, 0] := Brand;
    ProgressFill := TBitmapImage.Create(WizardForm);
    ProgressFill.Parent := WizardForm.InstallingPage;
    ProgressFill.Stretch := True;
    ProgressFill.Bitmap := Fill;
  finally
    Fill.Free;
  end;
  ProgressFill.SetBounds(0, SY(TRACK_Y) - WizardForm.InnerNotebook.Top, 0, SY(TRACK_Y + 6) - SY(TRACK_Y));
  InstallPath := AddText(WizardForm.InstallingPage, MARGIN, NOTEBOOK_Y, MARGIN, TRACK_Y + 16, 470, 12, False, Muted, '');
  InstallPercent := AddText(WizardForm.InstallingPage, MARGIN, NOTEBOOK_Y, 518, TRACK_Y + 16, 100, 12, True, Ink, '');
  InstallPercent.Alignment := taRightJustify;
end;

procedure BuildFinished;
var
  P: TNewNotebookPage;
begin
  P := WizardForm.FinishedPage;
  AddHeader(P, 3);
  if Upgrade then begin
    FinishedTitle := AddText(P, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, CustomMessage('UpdatedTitle'));
    FinishedText := AddText(P, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted,
      FmtMessage(CustomMessage('UpdatedText'), ['{#Version}']));
  end else begin
    FinishedTitle := AddText(P, 0, 0, MARGIN, 126, BODY_W, 22, True, Ink, CustomMessage('FinishedTitle'));
    FinishedText := AddText(P, 0, 0, MARGIN, 162, BODY_W, 13, False, Muted, CustomMessage('FinishedText'));
  end;
  // two tips; their pictures (Alt + Z keys, the notification area) are in the background
  AddText(P, 0, 0, 170, 218, 432, 13, True, Ink, CustomMessage('TipSwitchTitle'));
  AddText(P, 0, 0, 170, 236, 432, 12, False, Muted, CustomMessage('TipSwitchText'));
  AddText(P, 0, 0, 170, 292, 432, 13, True, Ink, CustomMessage('TipTrayTitle'));
  AddText(P, 0, 0, 170, 310, 432, 12, False, Muted, CustomMessage('TipTrayText'));
  LaunchCheck := AddCheck(P, MARGIN, 368, CustomMessage('LaunchOption'), True);
  if not Upgrade then
    GuideNote := AddText(P, 0, 0, MARGIN + 21, 392, BODY_W - 21, 12, False, Muted, CustomMessage('GuideNote'));
end;

procedure LayoutButtons;
var
  W: TWizardForm;
begin
  W := WizardForm;
  W.BackButton.Visible := False;
  W.NextButton.SetBounds(SX(498), SY(FOOTER_Y + 14), SX(120), SY(32));
  W.CancelButton.SetBounds(SX(386), SY(FOOTER_Y + 14), SX(104), SY(32));
end;

// ---------- Setup events ----------

function InitializeSetup: Boolean;
begin
  Upgrade := RegQueryStringValue(HKCU, UninstallKey, 'DisplayVersion', PrevVersion) and (PrevVersion <> '');
  Reinstall := Upgrade and (PrevVersion = '{#Version}');
  Result := True;
end;

procedure InitializeWizard;
var
  W: TWizardForm;
begin
  W := WizardForm;
  Dark := IsDarkInstallMode;
  if Dark then begin
    Ink := INK_DARK; Muted := MUTED_DARK; Brand := BRAND_DARK;
  end else begin
    Ink := INK_LIGHT; Muted := MUTED_LIGHT; Brand := BRAND_LIGHT;
  end;

  // pages fill the window above the footer; the inner notebook (Preparing, Installing) sits under our page title
  W.OuterNotebook.SetBounds(0, 0, W.ClientWidth, SY(FOOTER_Y));
  W.MainPanel.Visible := False;
  W.Bevel1.Visible := False;
  W.Bevel.Visible := False;
  W.BeveledLabel.Visible := False;
  W.InnerNotebook.SetBounds(SX(MARGIN), SY(NOTEBOOK_Y), SX(BODY_W), SY(FOOTER_Y - 12) - SY(NOTEBOOK_Y));
  W.WizardBitmapImage.Visible := False;
  W.WelcomeLabel1.Visible := False;
  W.WelcomeLabel2.Visible := False;
  W.WizardBitmapImage2.Visible := False;
  W.FinishedHeadingLabel.Visible := False;
  W.FinishedLabel.Visible := False;
  W.RunList.Visible := False;
  W.YesRadio.Visible := False;
  W.NoRadio.Visible := False;
  W.StatusLabel.Visible := False;
  W.FilenameLabel.Visible := False;
  W.ProgressGauge.Visible := False;

  FooterText := AddText(W, 0, 0, MARGIN, FOOTER_Y + 22, 340, 12, False, Muted, '');
  BuildWelcome;
  BuildInner;
  BuildFinished;
  LayoutButtons;
end;

procedure CurPageChanged(CurPageID: Integer);
begin
  LayoutButtons;
  // focus on the main button, not on the first option (no dotted focus frame around it)
  if WizardForm.NextButton.CanFocus then WizardForm.ActiveControl := WizardForm.NextButton;
  FooterText.Visible := CurPageID = wpWelcome;
  if Upgrade then FooterText.Caption := CustomMessage('FooterKeep') else FooterText.Caption := CustomMessage('FooterNote');
  case CurPageID of
    wpWelcome:
      begin
        ShowBackground('welcome');
        // no "Ready to install" page: this button starts the installation
        if Reinstall then WizardForm.NextButton.Caption := CustomMessage('ReinstallButton')
        else if Upgrade then WizardForm.NextButton.Caption := CustomMessage('UpdateButton')
        else WizardForm.NextButton.Caption := SetupMessage(msgButtonInstall);
      end;
    wpInstalling:
      begin
        ShowBackground('installing');
        if Upgrade then InnerTitle.Caption := CustomMessage('UpdatingTitle')
        else InnerTitle.Caption := CustomMessage('InstallingTitle');
        InnerText.Caption := CustomMessage('InstallingText');
        InstallPath.Caption := ExpandConstant('{app}');
        InstallPercent.Caption := '0 %';
      end;
    wpFinished:
      ShowBackground('finished');
  else
    begin
      // Preparing (BaKey is running and has to close) or any other page Setup shows: its own heading, our layout
      ShowBackground('inner');
      InnerTitle.Caption := WizardForm.PageNameLabel.Caption;
      InnerText.Caption := WizardForm.PageDescriptionLabel.Caption;
    end;
  end;
end;

procedure CurInstallProgressChanged(CurProgress, MaxProgress: Integer);
var
  Pct: Integer;
begin
  if MaxProgress <= 0 then Exit;
  Pct := Round(100.0 * CurProgress / MaxProgress);
  ProgressFill.Width := Round(SX(BODY_W) * (CurProgress / MaxProgress));
  InstallPercent.Caption := IntToStr(Pct) + ' %';
end;

procedure CurStepChanged(CurStep: TSetupStep);
var
  Err: Integer;
begin
#ifdef Shots
  // screenshot builds only (Windows/installer/shots.ps1): hold the Installing page long enough to capture it
  if CurStep = ssPostInstall then begin
    ProgressFill.Width := SX(BODY_W) * 62 div 100;
    InstallPercent.Caption := '62 %';
    WizardForm.Repaint;
    Sleep(2500);
  end;
#endif
  if (CurStep = ssDone) and not WizardSilent and (LaunchCheck <> nil) and LaunchCheck.Checked then
    ShellExecAsOriginalUser('', ExpandConstant('{app}\BaKey.exe'), '', '', SW_SHOWNORMAL, ewNoWait, Err);
end;

// ---------- checks ----------

function WantAutostart: Boolean;
begin
  Result := not Upgrade and not WizardSilent and (AutostartCheck <> nil) and AutostartCheck.Checked;
end;

function WantDesktopIcon: Boolean;
begin
  Result := not Upgrade and not WizardSilent and (DesktopCheck <> nil) and DesktopCheck.Checked;
end;

function ShouldRelaunch: Boolean;
begin
  Result := ExpandConstant('{param:RELAUNCH|0}') = '1';
end;
