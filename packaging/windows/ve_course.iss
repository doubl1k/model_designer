; Inno Setup 6.x. Версию передаёт build-installer.ps1: ISCC /DAppVersion=1.0.0
#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#define AppName      "3D Constructor"
#define AppExe       "ve_course.exe"
#define AppPublisher "VE"

[Setup]
; AppId — постоянный идентификатор: по нему новая версия обновляет старую, а не ставится рядом
AppId={{2CB2AE97-C983-438F-A054-3CB1858BBE46}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
VersionInfoVersion={#AppVersion}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#AppExe}
OutputDir=..\..\dist\installer
OutputBaseFilename=3DConstructor-Setup-{#AppVersion}
; без прав администратора -> %LOCALAPPDATA%\Programs; в диалоге можно выбрать «для всех» (Program Files)
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; всё, что собрали cmake --install + windeployqt: exe, Qt DLL, плагины, QML-модули, config\
Source: "..\..\dist\ve_course\*"; DestDir: "{app}"; Excludes: "vc_redist*.exe"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
Filename: "{app}\{#AppExe}"; Flags: nowait; Check: WizardSilent

[Code]
// Пользовательские настройки лежат вне папки программы (Qt AppConfigLocation).
// При удалении спрашиваем, убирать ли их.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Dir: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    Dir := ExpandConstant('{localappdata}\{#AppPublisher}\{#AppName}');
    if DirExists(Dir) then
      if MsgBox('Удалить также пользовательские настройки?' + #13#10 + Dir,
                mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
        DelTree(Dir, True, True, True);
  end;
end;
