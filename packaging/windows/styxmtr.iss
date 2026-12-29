; StyXmtr for Windows: the installer, modelled on LogRunner's logrunner.iss.
;
; Why an installer and not a ZIP: Windows attaches the "Mark of the Web" to
; every downloaded file, and Explorer passes it on to every file in the
; archive when extracting. Files written by an installer never get it.
;
; AppId is fixed: a later version uses it to recognize the older one and
; replaces it instead of installing next to it.
;
; The installer does not touch data: configuration, voice keyer recordings and
; the registration state live next to the configuration (~\LogRunner\plutotrx
; or ~\.plutotrx), GUI settings in ~\StyXmtr\StyXmtr.ini.
; None of this is in the program folder, so uninstalling removes none of it.
;
; It is built by tools\build_release.py; the defaults below only apply
; when someone opens this file in the Inno GUI.

#ifndef AppVersion
  #define AppVersion "0.0.0-handbetrieb"
#endif
#ifndef BundleDir
  #define BundleDir "..\..\dist\StyXmtr"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

#define AppName "StyXmtr"
#define AppPublisher "Robert Breuer, DL1EGL"
#define AppUrl "https://logrunner.dl1egl.de/styxmtr"
#define AppExe "styxmtr.exe"

[Setup]
AppId={{9E804A1C-ACC3-409E-B359-581233B69C9B}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}
AppUpdatesURL={#AppUrl}
VersionInfoTextVersion={#AppVersion}

DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
; No admin rights by default ({autopf} is then %LocalAppData%\Programs);
; "for all users" in the first dialog installs to C:\Program Files.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
; The language is deliberately written to the INI of the user who installs,
; also "for all users"; the compiler warning about this is switched off on purpose.
UsedUserAreasWarning=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible

InfoAfterFile=..\LIESMICH.txt
; The logo as the installer's icon; the .exe carries it itself.
SetupIconFile=styxmtr.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName} {#AppVersion}

OutputDir={#OutputDir}
OutputBaseFilename=StyXmtr-{#AppVersion}-win64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

; A running StyXmtr holds its files open; Inno then asks the user.
CloseApplications=yes
CloseApplicationsFilter=*.exe,*.dll

[Languages]
; The same six languages the program itself speaks.
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "it"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "pt"; MessagesFile: "compiler:Languages\Portuguese.isl"

[Dirs]
; The settings live in ~\StyXmtr\StyXmtr.ini. The folder stays on uninstall,
; like the settings.
Name: "{%USERPROFILE}\StyXmtr"; Flags: uninsneveruninstall

[INI]
; The language chosen in the installer becomes the GUI language, written
; directly to ~\StyXmtr\StyXmtr.ini, key ui/language. StyXmtr does not use the
; registry (and neither does the installer). The names in [Languages] are the
; same codes the program knows.
; First entry: if no language is stored yet, the installer's language applies.
; Second entry: if someone picks a different language in the installer than at
; the previous installation, it overrides a stored one as well. If the choice
; stays the same, an update keeps the language someone set later in StyXmtr.
; The settings stay on uninstall.
Filename: "{%USERPROFILE}\StyXmtr\StyXmtr.ini"; Section: "ui"; Key: "language"; String: "{language}"; Flags: createkeyifdoesntexist
Filename: "{%USERPROFILE}\StyXmtr\StyXmtr.ini"; Section: "ui"; Key: "language"; String: "{language}"; Check: InstallerLanguageChanged

[CustomMessages]
de.RtlIcon=Desktop-Symbol „StyXmtr RTL“ (zweites Fenster für einen RTL-SDR-Stick)
en.RtlIcon=Desktop icon "StyXmtr RTL" (second window for an RTL-SDR stick)
es.RtlIcon=Icono de escritorio «StyXmtr RTL» (segunda ventana para un receptor RTL-SDR)
fr.RtlIcon=Icône de bureau « StyXmtr RTL » (deuxième fenêtre pour une clé RTL-SDR)
it.RtlIcon=Icona sul desktop "StyXmtr RTL" (seconda finestra per una chiavetta RTL-SDR)
pt.RtlIcon=Ícone na área de trabalho "StyXmtr RTL" (segunda janela para um recetor RTL-SDR)
de.DiagnoseName=StyXmtr Fehlerbericht
en.DiagnoseName=StyXmtr Problem report
es.DiagnoseName=StyXmtr Informe de errores
fr.DiagnoseName=StyXmtr Rapport d'erreur
it.DiagnoseName=StyXmtr Segnalazione errori
pt.DiagnoseName=StyXmtr Relatório de erros

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "desktopiconrtl"; Description: "{cm:RtlIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#BundleDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
; The second window for an RTL-SDR stick, next to the one with the Pluto.
Name: "{group}\{#AppName} RTL"; Filename: "{app}\{#AppExe}"; Parameters: "--rtl"
; The problem report without GUI, for the case that StyXmtr does not start.
Name: "{group}\{cm:DiagnoseName}"; Filename: "{app}\{#AppExe}"; Parameters: "--diagnose"; IconFilename: "{app}\{#AppExe}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon
Name: "{autodesktop}\{#AppName} RTL"; Filename: "{app}\{#AppExe}"; Parameters: "--rtl"; Tasks: desktopiconrtl

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent

[Code]
// Language of the previous installation, read before Setup rewrites the
// entry. Empty means: first installation.
var
  PreviousLanguage: String;

function InitializeSetup(): Boolean;
var
  Key: String;
begin
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#StringChange(SetupSetting("AppId"), "{{", "{")}_is1';
  PreviousLanguage := '';
  if not RegQueryStringValue(HKLM64, Key, 'Inno Setup: Language', PreviousLanguage) then
    if not RegQueryStringValue(HKLM32, Key, 'Inno Setup: Language', PreviousLanguage) then
      if not RegQueryStringValue(HKCU, Key, 'Inno Setup: Language', PreviousLanguage) then
        PreviousLanguage := '';
  Result := True;
end;

function InstallerLanguageChanged(): Boolean;
begin
  Result := (PreviousLanguage <> '') and (PreviousLanguage <> ActiveLanguage);
end;
