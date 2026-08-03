#ifndef OpaSourceDir
  #error OpaSourceDir must point to the complete self-contained Windows staging directory.
#endif
#ifndef OpaOutputDir
  #error OpaOutputDir must point to the release output directory.
#endif
#ifndef OpaOutputBaseFilename
  #error OpaOutputBaseFilename must come from canonical release metadata.
#endif

#include "release_metadata.generated.issinc"
#include "zh-Hans.issinc"

#define OpaAppId "{D5B5D112-539C-4BE0-9765-F4A31C950B6E}"
#define OpaUninstallKey "Software\Microsoft\Windows\CurrentVersion\Uninstall\" + OpaAppId + "_is1"

[Setup]
AppId={{#OpaAppId}
AppName={#OpaProductName}
AppVerName={#OpaProductName} {#OpaDisplayVersion}
AppVersion={#OpaSemanticVersion}
VersionInfoVersion={#OpaWindowsFileVersion}
VersionInfoProductName={#OpaProductName}
VersionInfoDescription={#OpaInstallerDescription}
DefaultDirName={localappdata}\Programs\{#OpaExecutableName}
DefaultGroupName={#OpaProductName}
UninstallDisplayName={#OpaProductName}
UninstallDisplayIcon={app}\{#OpaExecutableName}.exe
OutputDir={#OpaOutputDir}
OutputBaseFilename={#OpaOutputBaseFilename}
SetupIconFile=..\..\platform\windows\resources\AppIcon.ico
InfoBeforeFile=unsigned-notice-zh-Hans.txt
Compression=lzma2/ultra64
SolidCompression=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible and not arm64
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19045
DisableProgramGroupPage=yes
DisableDirPage=yes
DirExistsWarning=no
UsePreviousAppDir=no
UsePreviousGroup=no
CloseApplications=yes
CloseApplicationsFilter={#OpaExecutableName}.exe
RestartApplications=no
SetupLogging=yes
WizardStyle=modern
LanguageDetectionMethod=uilanguage
SignedUninstaller=no

[Languages]
Name: "zhcn"; MessagesFile: "compiler:Languages\ChineseSimplified.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:DesktopShortcut}"; GroupDescription: "{cm:ShortcutGroup}"; Flags: checkedonce

[Files]
Source: "{#OpaSourceDir}\*"; DestDir: "{app}"; Excludes: "settings.ini,last-status.txt,plaintext-risk-acknowledged,*.pdb,*.ilk,*.exp,*.lib"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#OpaProductName}"; Filename: "{app}\{#OpaExecutableName}.exe"; WorkingDir: "{app}"
Name: "{autodesktop}\{#OpaProductName}"; Filename: "{app}\{#OpaExecutableName}.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Registry]
; Remove the obsolete portable identity at install time and the current-user
; startup identity on uninstall. The application remains responsible for
; creating the new Run value only after the user enables a startup feature.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "1PasswordAutoUnlock"; Flags: deletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "VaultAutoUnlock"; Flags: uninsdeletevalue

[Run]
Filename: "{sys}\schtasks.exe"; Parameters: "/Delete /TN &quot;1Password Auto Unlock&quot; /F"; StatusMsg: "{cm:CleanLegacyStartup}"; Flags: runhidden waituntilterminated skipifdoesntexist
Filename: "{app}\{#OpaExecutableName}.exe"; Description: "{cm:OpenApplication,{#OpaProductName}}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent unchecked

[Code]
var
  RemoveKnownDataCheckBox: TNewCheckBox;
  RemoveKnownDataOnUninstall: Boolean;

function TakeVersionPart(var Version: String): Integer;
var
  DotAt: Integer;
  Part: String;
begin
  DotAt := Pos('.', Version);
  if DotAt = 0 then
  begin
    Part := Version;
    Version := '';
  end
  else
  begin
    Part := Copy(Version, 1, DotAt - 1);
    Delete(Version, 1, DotAt);
  end;
  Result := StrToIntDef(Part, 0);
end;

function CompareSemanticVersions(Left, Right: String): Integer;
var
  Index: Integer;
  LeftPart: Integer;
  RightPart: Integer;
begin
  Result := 0;
  for Index := 1 to 3 do
  begin
    LeftPart := TakeVersionPart(Left);
    RightPart := TakeVersionPart(Right);
    if LeftPart > RightPart then
    begin
      Result := 1;
      Exit;
    end;
    if LeftPart < RightPart then
    begin
      Result := -1;
      Exit;
    end;
  end;
end;

function InitializeSetup(): Boolean;
var
  Version: TWindowsVersion;
  InstalledVersion: String;
begin
  Result := False;
  GetWindowsVersionEx(Version);
  if (Version.Major < 10) or
     ((Version.Major = 10) and (Version.Build < 19045)) then
  begin
    MsgBox(FmtMessage(CustomMessage('WindowsUnsupported'), ['{#OpaProductName}']), mbError, MB_OK);
    Exit;
  end;
  if (Version.Major = 10) and (Version.Build < 26200) and not WizardSilent then
  begin
    MsgBox(CustomMessage('WindowsUntested'), mbInformation, MB_OK);
  end;

  if RegQueryStringValue(HKCU, '{#OpaUninstallKey}', 'DisplayVersion', InstalledVersion) and
     (CompareSemanticVersions(InstalledVersion, '{#OpaSemanticVersion}') > 0) then
  begin
    MsgBox(FmtMessage(CustomMessage('DowngradeBlocked'), [InstalledVersion]), mbError, MB_OK);
    Exit;
  end;
  Result := True;
end;

function InitializeUninstall(): Boolean;
var
  ChoiceForm: TSetupForm;
  Explanation: TNewStaticText;
  ContinueButton: TNewButton;
  CancelButton: TNewButton;
begin
#if Ver >= EncodeVer(6, 6, 0)
  ChoiceForm := CreateCustomForm(ScaleX(520), ScaleY(190), False, False);
#else
  ChoiceForm := CreateCustomForm();
  ChoiceForm.ClientWidth := ScaleX(520);
  ChoiceForm.ClientHeight := ScaleY(190);
#endif
  try
    ChoiceForm.Caption := FmtMessage(CustomMessage('UninstallCaption'), ['{#OpaProductName}']);
    ChoiceForm.Position := poScreenCenter;

    Explanation := TNewStaticText.Create(ChoiceForm);
    Explanation.Parent := ChoiceForm;
    Explanation.Left := ScaleX(20);
    Explanation.Top := ScaleY(20);
    Explanation.Width := ChoiceForm.ClientWidth - ScaleX(40);
    Explanation.Height := ScaleY(56);
    Explanation.AutoSize := False;
    Explanation.WordWrap := True;
    Explanation.Caption := CustomMessage('UninstallExplanation');

    RemoveKnownDataCheckBox := TNewCheckBox.Create(ChoiceForm);
    RemoveKnownDataCheckBox.Parent := ChoiceForm;
    RemoveKnownDataCheckBox.Left := ScaleX(20);
    RemoveKnownDataCheckBox.Top := ScaleY(88);
    RemoveKnownDataCheckBox.Width := ChoiceForm.ClientWidth - ScaleX(40);
    RemoveKnownDataCheckBox.Height := ScaleY(44);
    RemoveKnownDataCheckBox.Caption := CustomMessage('RemoveKnownData');
    RemoveKnownDataCheckBox.Checked := True;

    ContinueButton := TNewButton.Create(ChoiceForm);
    ContinueButton.Parent := ChoiceForm;
    ContinueButton.Caption := CustomMessage('ContinueUninstall');
    ContinueButton.ModalResult := mrOk;
    ContinueButton.Default := True;
    ContinueButton.Width := ScaleX(96);
    ContinueButton.Height := ScaleY(28);
    ContinueButton.Left := ChoiceForm.ClientWidth - ScaleX(216);
    ContinueButton.Top := ChoiceForm.ClientHeight - ScaleY(44);

    CancelButton := TNewButton.Create(ChoiceForm);
    CancelButton.Parent := ChoiceForm;
    CancelButton.Caption := CustomMessage('Cancel');
    CancelButton.ModalResult := mrCancel;
    CancelButton.Cancel := True;
    CancelButton.Width := ScaleX(88);
    CancelButton.Height := ScaleY(28);
    CancelButton.Left := ChoiceForm.ClientWidth - ScaleX(108);
    CancelButton.Top := ContinueButton.Top;

    Result := ChoiceForm.ShowModal() = mrOk;
    if Result then
    begin
      RemoveKnownDataOnUninstall := RemoveKnownDataCheckBox.Checked;
    end;
  finally
    ChoiceForm.Free();
  end;
end;

procedure DeleteKnownUserData();
begin
  DeleteFile(ExpandConstant('{app}\settings.ini'));
  DeleteFile(ExpandConstant('{app}\last-status.txt'));
  DeleteFile(ExpandConstant('{app}\plaintext-risk-acknowledged'));
end;

function ClearSavedStartupFlags(): Boolean;
var
  SettingsPath: String;
begin
  SettingsPath := ExpandConstant('{app}\settings.ini');
  if not FileExists(SettingsPath) then
  begin
    Result := True;
    Exit;
  end;

  Result := SetIniString('Startup', 'LoginUnlock', 'false', SettingsPath);
  if Result then
  begin
    Result := SetIniString('Startup', 'ResidentStartup', 'false', SettingsPath);
  end;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if (CurUninstallStep = usUninstall) then
  begin
    if RemoveKnownDataOnUninstall then
    begin
      DeleteKnownUserData();
    end
    else if not ClearSavedStartupFlags() then
    begin
      SuppressibleMsgBox(CustomMessage('StartupResetFailed'), mbError, MB_OK, IDOK);
      Abort;
    end;
  end;
end;
