; ######################################################################
;
; BeeBEEP
;
; Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
;
; Copyright (C) 2010-2026 Marco Mastroddi
; SPDX-License-Identifier: GPL-3.0-only
;
; This program is free software: you can redistribute it and/or modify
; it under the terms of the GNU General Public License version 3 as
; published by the Free Software Foundation.
;
; This program is distributed in the hope that it will be useful, but
; WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
; General Public License for more details. You should have received a
; copy of it along with this program (LICENSE); if not, see
; <https://www.gnu.org/licenses/>.
;
; Author: Marco Mastroddi <https://www.marcomastroddi.com>
;
; ######################################################################
;
; The Windows installer (Inno Setup 7), compiled by deploy_windows.ps1 -Installer
; from its installer stage, which defines:
;   AppVersion  the version (code/Version.txt)
;   StageDir    the stage: beebeep.exe and what it loads, no compiler runtime
;   RedistFile  vc_redist.x64.exe, the Build Tools' own (the compiler's version)
;   SignTool    optional: the name of the signing command given to ISCC by /S
;   BetaDumps   defined for a beta: Windows keeps a memory snapshot of a crashed BeeBEEP
;
; Per machine, 64-bit, in Program Files\BeeBEEP. What it does besides copying:
;   * the Microsoft C++ runtime: vc_redist.x64.exe, silently, only when the machine has
;     none or an older one -- the installed folder holds no runtime DLL, so that Windows
;     Update services the runtime;
;   * Windows Firewall: every rule naming {app}\beebeep.exe removed (a cancelled
;     prompt's Block pair, an older install's), then ONE inbound allow rule "BeeBEEP",
;     group "BeeBEEP", any protocol, on the profiles /FIREWALL= names; the uninstaller
;     removes what names that path again;
;   * BeeBEEP 5.x found: a page asks to uninstall it or keep both;
;   * a beta only: Windows' LocalDumps for beebeep.exe, a mini dump in each person's own
;     %LOCALAPPDATA%\BeeBEEP\CrashDumps, the newest 3; the uninstaller removes the key.
;     Written by the system from outside the process; it stays on the machine and leaves
;     only in the file Send makes, when the person ticks its box;
;   * the uninstaller closes a running BeeBEEP first (beebeep-close-running.iss);
;   * the MSI's installation (beebeep.wxs) found: the setup stops and says so -- both own
;     Program Files\BeeBEEP, so each one stops while the other is installed.
;
; Parameters for an unattended installation (/VERYSILENT /SUPPRESSMSGBOXES /NORESTART):
;   /FIREWALL=all|private|none   all (the default): every profile, Public included;
;                                private: Domain and Private only; none: no rule
;                                written or removed. An upgrade without it keeps the
;                                choice of the installation before.
;   /LEGACY5=keep|uninstall      what happens to an installed BeeBEEP 5.x. Without it: the
;                                answer "keep" given before (an upgrade does not ask
;                                again), else keep unattended and the page asks otherwise.

#ifndef AppVersion
  #error Define AppVersion (deploy_windows.ps1 -Installer does)
#endif
#ifndef StageDir
  #error Define StageDir (deploy_windows.ps1 -Installer does)
#endif
#ifndef RedistFile
  #error Define RedistFile (deploy_windows.ps1 -Installer does)
#endif

[Setup]
; **Never change AppId**: every later version finds and upgrades the installation by it.
AppId={{C2E4FCBF-62C5-43D0-8723-BF01A4E0F8C5}
AppName=BeeBEEP
AppVersion={#AppVersion}
AppVerName=BeeBEEP {#AppVersion}
AppPublisher=Marco Mastroddi
AppPublisherURL=https://www.beebeep.net
AppSupportURL=https://www.beebeep.net
VersionInfoVersion={#AppVersion}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
PrivilegesRequired=admin
DefaultDirName={commonpf}\BeeBEEP
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE
SetupIconFile=..\assets\icons\generated\windows\beebeep.ico
UninstallDisplayIcon={app}\beebeep.exe
UninstallDisplayName=BeeBEEP
OutputBaseFilename=beebeep-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
; The Restart Manager closes a running BeeBEEP before its files are replaced; BeeBEEP
; does not register for a restart, so only the last page's "Launch BeeBEEP" starts it.
CloseApplications=yes
RestartApplications=no
#ifdef SignTool
SignTool={#SignTool}
; A timestamp server that does not answer is the usual failure: a longer pause before trying again.
SignToolRetryDelay=15000
#endif

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "arabic"; MessagesFile: "compiler:Languages\Arabic.isl"
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"
Name: "bulgarian"; MessagesFile: "compiler:Languages\Bulgarian.isl"
Name: "czech"; MessagesFile: "compiler:Languages\Czech.isl"
Name: "dutch"; MessagesFile: "compiler:Languages\Dutch.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
; Not among the languages Inno Setup ships: ours, beside this script.
Name: "greek"; MessagesFile: "installer-languages\Greek.isl"
Name: "hungarian"; MessagesFile: "compiler:Languages\Hungarian.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "japanese"; MessagesFile: "compiler:Languages\Japanese.isl"
Name: "korean"; MessagesFile: "compiler:Languages\Korean.isl"
Name: "norwegian"; MessagesFile: "compiler:Languages\Norwegian.isl"
Name: "polish"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "slovak"; MessagesFile: "compiler:Languages\Slovak.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "swedish"; MessagesFile: "compiler:Languages\Swedish.isl"
Name: "turkish"; MessagesFile: "compiler:Languages\Turkish.isl"
Name: "ukrainian"; MessagesFile: "compiler:Languages\Ukrainian.isl"

[CustomMessages]
LegacyTitle=BeeBEEP 5.x is installed
LegacyDescription=Uninstall the old version, or keep both?
LegacyCaveat=BeeBEEP 5.x was found on this computer. Your chats, settings and contacts stay where they are either way, and BeeBEEP imports them at its first start.%n%nKept side by side, both versions work, but they share the network ports, and only one of them answers some of the other computers' searches.
LegacyUninstall=Uninstall BeeBEEP 5.x
LegacyKeep=Keep both
LegacyUninstallFailed=BeeBEEP 5.x could not be uninstalled (code %1). The installation goes on; you can uninstall BeeBEEP 5.x later from Settings, Apps.
BadParameter=%1=%2 is not valid: use one of %3.
MsiInstalled=BeeBEEP is installed on this computer by its Windows Installer package (MSI). Uninstall it first (Settings, Apps): your chats, settings and contacts stay where they are.
RuntimeFailed=The Microsoft Visual C++ Redistributable could not be installed (%1). BeeBEEP needs it: the installation stops.
FirewallFailed=The Windows Firewall rule for BeeBEEP could not be written (%1). BeeBEEP still works on this computer; to be found by others, allow it in Windows Security, Firewall, Allow an app through firewall.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[InstallDelete]
; Qt's plugins and QML modules belong to one version: an upgrade leaves none of the old ones behind.
Type: filesandordirs; Name: "{app}\plugins"
Type: filesandordirs; Name: "{app}\qml"
; The shortcuts' other name (see ShortcutName).
Type: files; Name: "{autoprograms}\BeeBEEP 6.lnk"; Check: not LegacyKept
Type: files; Name: "{autodesktop}\BeeBEEP 6.lnk"; Check: not LegacyKept

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#RedistFile}"; Flags: dontcopy

[Icons]
; The Start-menu shortcut carries BeeBEEP's AppUserModelID (the same id as its macOS, iOS and
; Android bundles; never change it): without it Windows shows none of BeeBEEP's toasts, and
; BeeBEEP falls back to the tray's balloon. And it names the toast activator, the class
; Windows calls for a click in the notification center (written in [Registry] below).
Name: "{autoprograms}\{code:ShortcutName}"; Filename: "{app}\beebeep.exe"; AppUserModelID: "net.beebeep.beebeep"; AppUserModelToastActivatorCLSID: "70B9140F-CD76-48BF-B17D-8BA0BCB09884"
Name: "{autodesktop}\{code:ShortcutName}"; Filename: "{app}\beebeep.exe"; AppUserModelID: "net.beebeep.beebeep"; AppUserModelToastActivatorCLSID: "70B9140F-CD76-48BF-B17D-8BA0BCB09884"; Tasks: desktopicon

[Registry]
; "Start at login" is the app's, per user: only the entry of the user who runs the uninstall can go.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: none; ValueName: "BeeBEEP 6"; Flags: dontcreatekey uninsdeletevalue
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Explorer\StartupApproved\Run"; ValueType: none; ValueName: "BeeBEEP 6"; Flags: dontcreatekey uninsdeletevalue
; The toast activator: Windows starts beebeep.exe with -Embedding for a toast clicked while
; BeeBEEP is not running. The flag sits on the class's own key, so the uninstall removes it
; whole (on LocalServer32's it would leave the class's key behind, empty).
Root: HKLM; Subkey: "Software\Classes\CLSID\{{70B9140F-CD76-48BF-B17D-8BA0BCB09884}"; Flags: uninsdeletekey
Root: HKLM; Subkey: "Software\Classes\CLSID\{{70B9140F-CD76-48BF-B17D-8BA0BCB09884}\LocalServer32"; ValueType: string; ValueName: ""; ValueData: """{app}\beebeep.exe"""

#ifdef BetaDumps
; DumpType 1 is a mini dump. **Deliberately expandsz**: the variable is expanded for whoever crashes.
Root: HKLM64; Subkey: "SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\beebeep.exe"; Flags: uninsdeletekey
Root: HKLM64; Subkey: "SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\beebeep.exe"; ValueType: expandsz; ValueName: "DumpFolder"; ValueData: "%LOCALAPPDATA%\BeeBEEP\CrashDumps"
Root: HKLM64; Subkey: "SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\beebeep.exe"; ValueType: dword; ValueName: "DumpType"; ValueData: 1
Root: HKLM64; Subkey: "SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\beebeep.exe"; ValueType: dword; ValueName: "DumpCount"; ValueData: 3
#endif

[Run]
Filename: "{app}\beebeep.exe"; Description: "{cm:LaunchProgram,BeeBEEP}"; Flags: nowait postinstall skipifsilent

; **Deliberately no [UninstallDelete] for {app}\beebeep.rc**: the 5.x policy carried over
; (UninstallLegacy) is the administrator's beebeep.rc from then on, read translated beside the
; program, and an uninstall or an upgrade keeps it -- as it keeps one an administrator wrote there.
; The program folder, emptied, is removed (RemoveEmptyFolder); one holding the rc stays.

[Code]
const
  NET_FW_RULE_DIR_IN = 1;
  NET_FW_ACTION_ALLOW = 1;
  NET_FW_IP_PROTOCOL_ANY = 256;
  NET_FW_PROFILE2_DOMAIN = 1;
  NET_FW_PROFILE2_PRIVATE = 2;
  NET_FW_PROFILE2_ALL = $7FFFFFFF;
  FirewallRuleName = 'BeeBEEP';
  FirewallGroup = 'BeeBEEP';
  // 5.x's installer ran in 32-bit mode: its key is in the registry's 32-bit view.
  LegacyUninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{85A0D6B6-2163-425F-92E7-E0BC4CEDCE9A}_is1';
  RuntimeKey = 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64';
  // Windows' memory snapshot of a crashed beebeep.exe: a beta's alone ([Registry] under BetaDumps).
  LocalDumpsKey = 'SOFTWARE\Microsoft\Windows\Windows Error Reporting\LocalDumps\beebeep.exe';
  // beebeep.wxs's UpgradeCode: every version of the MSI shares it.
  MsiUpgradeCode = '{00AAC306-D1C0-44E3-9F5B-9606B08ACF67}';
  ERROR_SUCCESS = 0;

var
  FirewallChoice: String;
  LegacyChoice: String;
  LegacyRemembered: String;
  LegacyFound: Boolean;
  LegacyFolder: String;
  LegacyUninstaller: String;
  LegacyPage: TInputOptionWizardPage;
  RestartWanted: Boolean;

#include "beebeep-close-running.iss"

function MsiEnumRelatedProducts(UpgradeCode: String; Reserved, ProductIndex: DWORD; ProductCode: String): UINT;
  external 'MsiEnumRelatedProductsW@msi.dll stdcall';

// Any version of the MSI installed: Windows Installer knows it by its UpgradeCode.
function MsiInstalled(): Boolean;
var
  ProductCode: String;
begin
  ProductCode := StringOfChar(' ', 39); // a product code and its terminator
  Result := MsiEnumRelatedProducts(MsiUpgradeCode, 0, 0, ProductCode) = ERROR_SUCCESS;
  Log(Format('BeeBEEP MSI installed: %d', [Ord(Result)]));
end;

function IsOneOf(const Value, Allowed: String): Boolean;
begin
  Result := Pos(',' + Value + ',', ',' + Allowed + ',') > 0;
end;

function ParameterValid(const Name, Value, Allowed: String): Boolean;
begin
  Result := (Value = '') or IsOneOf(Value, Allowed);
  if not Result then
    SuppressibleMsgBox(FmtMessage(CustomMessage('BadParameter'), ['/' + Name, Value, Allowed]), mbCriticalError, MB_OK, IDOK);
end;

function InitializeSetup(): Boolean;
begin
  FirewallChoice := Lowercase(ExpandConstant('{param:FIREWALL|}'));
  LegacyChoice := Lowercase(ExpandConstant('{param:LEGACY5|}'));
  Result := ParameterValid('FIREWALL', FirewallChoice, 'all,private,none') and ParameterValid('LEGACY5', LegacyChoice, 'keep,uninstall');
  if not Result then
    exit;
  if MsiInstalled() then
  begin
    SuppressibleMsgBox(CustomMessage('MsiInstalled'), mbCriticalError, MB_OK, IDOK);
    Result := False;
    exit;
  end;
  LegacyFound := RegQueryStringValue(HKLM32, LegacyUninstallKey, 'UninstallString', LegacyUninstaller);
  if LegacyFound and not RegQueryStringValue(HKLM32, LegacyUninstallKey, 'InstallLocation', LegacyFolder) then
    RegQueryStringValue(HKLM32, LegacyUninstallKey, 'Inno Setup: App Path', LegacyFolder);
  Log(Format('BeeBEEP 5.x found: %d, folder "%s", uninstaller %s', [Ord(LegacyFound), LegacyFolder, LegacyUninstaller]));
end;

procedure InitializeWizard();
begin
  LegacyPage := CreateInputOptionPage(wpSelectDir, CustomMessage('LegacyTitle'), CustomMessage('LegacyDescription'),
    CustomMessage('LegacyCaveat'), True, False);
  LegacyPage.Add(CustomMessage('LegacyUninstall'));
  LegacyPage.Add(CustomMessage('LegacyKeep'));
  // Preselected: /LEGACY5= when given, else keep -- never a remembered "uninstall" (see LegacyAskedBefore()).
  if LegacyChoice = 'uninstall' then
    LegacyPage.SelectedValueIndex := 0
  else
    LegacyPage.SelectedValueIndex := 1;
  LegacyRemembered := GetPreviousData('Legacy5', '');
  Log(Format('BeeBEEP 5.x answer remembered: "%s", given: "%s"', [LegacyRemembered, LegacyChoice]));
end;

// **Deliberately asked once**: an upgrade or a reinstall of BeeBEEP takes the answer given to the 5.x question
// before and does not ask again -- unless /LEGACY5= says otherwise. Only a remembered "keep" is taken: a
// remembered "uninstall" with 5.x found again means someone installed 5.x since, on purpose, so it is asked
// again rather than removed in silence.
function LegacyAskedBefore(): Boolean;
begin
  Result := (LegacyChoice = '') and (LegacyRemembered = 'keep');
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = LegacyPage.ID) and (not LegacyFound or LegacyAskedBefore());
end;

function LegacyUninstallChosen(): Boolean;
begin
  Result := LegacyFound and (LegacyPage.SelectedValueIndex = 0);
end;

function LegacyKept(): Boolean;
begin
  Result := LegacyFound and not LegacyUninstallChosen();
end;

// **Deliberately another name while a kept 5.x is installed**: 5.x's shortcuts are
// {commonprograms}\BeeBEEP.lnk and {commondesktop}\BeeBEEP.lnk, the paths ours would
// have, and its uninstaller deletes them by path -- ours too, later. Once 5.x is gone,
// the next upgrade goes back to "BeeBEEP" ([InstallDelete] removes the other name).
function ShortcutName(Param: String): String;
begin
  if LegacyKept() then
    Result := 'BeeBEEP 6'
  else
    Result := 'BeeBEEP';
end;

// The runtime the machine has, as Windows Update keeps it, against the one we carry.
function RuntimeIsCurrent(Shipped: Int64): Boolean;
var
  Installed, Major, Minor, Build, Revision: Cardinal;
begin
  Result := False;
  if not RegQueryDWordValue(HKLM64, RuntimeKey, 'Installed', Installed) or (Installed <> 1) then
    exit;
  if not (RegQueryDWordValue(HKLM64, RuntimeKey, 'Major', Major) and RegQueryDWordValue(HKLM64, RuntimeKey, 'Minor', Minor)
          and RegQueryDWordValue(HKLM64, RuntimeKey, 'Bld', Build) and RegQueryDWordValue(HKLM64, RuntimeKey, 'Rbld', Revision)) then
    exit;
  Result := ComparePackedVersion(PackVersionComponents(Major, Minor, Build, Revision), Shipped) >= 0;
  Log(Format('C++ runtime installed: %d.%d.%d.%d, current: %d', [Major, Minor, Build, Revision, Ord(Result)]));
end;

// Empty when the runtime is there or was installed; else the reason, which stops the installation.
function InstallRuntime(): String;
var
  Redist: String;
  Shipped: Int64;
  Code: Integer;
begin
  Result := '';
  ExtractTemporaryFile('vc_redist.x64.exe');
  Redist := ExpandConstant('{tmp}\vc_redist.x64.exe');
  if not GetPackedVersion(Redist, Shipped) then
  begin
    Result := FmtMessage(CustomMessage('RuntimeFailed'), ['no version in ' + Redist]);
    exit;
  end;
  if RuntimeIsCurrent(Shipped) then
    exit;
  if not Exec(Redist, '/install /quiet /norestart', '', SW_HIDE, ewWaitUntilTerminated, Code) then
  begin
    Result := FmtMessage(CustomMessage('RuntimeFailed'), [SysErrorMessage(Code)]);
    exit;
  end;
  Log(Format('vc_redist.x64.exe ended with %d', [Code]));
  case Code of
    0, 1638: ; // installed; a newer one is already there
    1641, 3010: RestartWanted := True; // installed, a restart wanted: passed on, never forced
  else
    Result := FmtMessage(CustomMessage('RuntimeFailed'), ['code ' + IntToStr(Code)]);
  end;
end;

// **Deliberately netsh for the removal**: it removes every rule naming a program whatever
// its name or group; the COM collection cannot be enumerated from Pascal Script.
procedure RemoveFirewallRules(const ProgramPath: String);
var
  Code: Integer;
begin
  Exec(ExpandConstant('{sys}\netsh.exe'), 'advfirewall firewall delete rule name=all program="' + ProgramPath + '"', '',
    SW_HIDE, ewWaitUntilTerminated, Code);
  Log(Format('netsh delete rule program="%s": %d (1: there was none)', [ProgramPath, Code]));
end;

// No /FIREWALL= keeps the choice of the installation before, "all" on a first one.
function ResolvedFirewallChoice(): String;
begin
  if FirewallChoice = '' then
    FirewallChoice := GetPreviousData('Firewall', 'all');
  Result := FirewallChoice;
end;

// Keeps a copy of 5.x's beebeep.rc beside the program -- the 5.x policy, read translated beside the
// program, and the importer's (it finds a customized data folder through it); 5.x's uninstaller may
// remove the original -- **never over a beebeep.rc already there**, an administrator's. Then runs
// 5.x's uninstaller. A failure is said, never fatal.
procedure UninstallLegacy();
var
  Rc, LegacyProgram: String;
  Code: Integer;
begin
  Rc := AddBackslash(LegacyFolder) + 'beebeep.rc';
  if (LegacyFolder <> '') and FileExists(Rc) then
  begin
    ForceDirectories(ExpandConstant('{app}'));
    if FileExists(ExpandConstant('{app}\beebeep.rc')) then
      Log('Kept the beebeep.rc already beside the program; ' + Rc + ' not copied')
    else if not CopyFile(Rc, ExpandConstant('{app}\beebeep.rc'), True) then
      Log('Could not copy ' + Rc);
  end;
  if not Exec(RemoveQuotes(LegacyUninstaller), '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated, Code) or (Code <> 0) then
  begin
    SuppressibleMsgBox(FmtMessage(CustomMessage('LegacyUninstallFailed'), [IntToStr(Code)]), mbError, MB_OK, IDOK);
    exit;
  end;
  Log('BeeBEEP 5.x uninstalled');
  // **Deliberately after 5.x's own uninstaller, and only once its program is gone**: each 5.x
  // uninstaller removes the rules its own release wrote and no others, so a 5.x upgraded in place
  // from an older one keeps the older release's rules (5.8.6's "BeeBEEP" and "BeeBEEP NET" outlive
  // 5.9.1's removal by name). An uninstall that failed or was refused leaves 5.x working, its rules with it.
  LegacyProgram := AddBackslash(LegacyFolder) + 'beebeep.exe';
  if (LegacyFolder <> '') and not FileExists(LegacyProgram) and (ResolvedFirewallChoice() <> 'none') then
    RemoveFirewallRules(LegacyProgram);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := InstallRuntime();
  if (Result = '') and LegacyUninstallChosen() then
    UninstallLegacy();
end;

function NeedRestart(): Boolean;
begin
  Result := RestartWanted;
end;

// **Deliberately COM for the rule**: netsh cannot give a rule its group.
procedure AddFirewallRule(Profiles: Integer);
var
  Policy, Rule: Variant;
begin
  try
    Policy := CreateOleObject('HNetCfg.FwPolicy2');
    Rule := CreateOleObject('HNetCfg.FWRule');
    Rule.Name := FirewallRuleName;
    Rule.Description := 'BeeBEEP on the local network: discovery, chats, files. Written by its installer.';
    Rule.ApplicationName := ExpandConstant('{app}\beebeep.exe');
    Rule.Protocol := NET_FW_IP_PROTOCOL_ANY;
    Rule.Direction := NET_FW_RULE_DIR_IN;
    Rule.Action := NET_FW_ACTION_ALLOW;
    Rule.Profiles := Profiles;
    Rule.Grouping := FirewallGroup;
    Rule.Enabled := True;
    Policy.Rules.Add(Rule);
    Log(Format('Firewall rule "%s" written, profiles %d', [FirewallRuleName, Profiles]));
  except
    SuppressibleMsgBox(FmtMessage(CustomMessage('FirewallFailed'), [GetExceptionMessage()]), mbError, MB_OK, IDOK);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  // Resolved before RegisterPreviousData saves it.
  if CurStep = ssInstall then
    ResolvedFirewallChoice();
#ifndef BetaDumps
  // **A release installed over a beta stops the snapshots**: the beta's key goes only at an uninstall, and an
  // upgrade is not one. A snapshot is the keys in a plain file: nothing but a beta asks Windows for one.
  if (CurStep = ssInstall) and RegKeyExists(HKLM64, LocalDumpsKey) then
  begin
    if RegDeleteKeyIncludingSubkeys(HKLM64, LocalDumpsKey) then
      Log('LocalDumps: a beta''s key removed')
    else
      Log('LocalDumps: a beta''s key could not be removed');
  end;
#endif
  if CurStep <> ssPostInstall then
    exit;
  Log('Firewall: ' + FirewallChoice);
  if FirewallChoice = 'none' then
    exit;
  RemoveFirewallRules(ExpandConstant('{app}\beebeep.exe'));
  if FirewallChoice = 'private' then
    AddFirewallRule(NET_FW_PROFILE2_DOMAIN or NET_FW_PROFILE2_PRIVATE)
  else
    AddFirewallRule(NET_FW_PROFILE2_ALL);
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'Firewall', FirewallChoice);
  // The 5.x answer of this run when 5.x was there; otherwise the one before, so an install without 5.x
  // never erases it. In our own uninstall key: the uninstaller takes it with the key.
  if LegacyUninstallChosen() then
    SetPreviousData(PreviousDataKey, 'Legacy5', 'uninstall')
  else if LegacyFound then
    SetPreviousData(PreviousDataKey, 'Legacy5', 'keep')
  else
    SetPreviousData(PreviousDataKey, 'Legacy5', LegacyRemembered);
end;

// A BeeBEEP left running (in the tray) closed first, or the uninstall ends with nothing removed.
function InitializeUninstall(): Boolean;
begin
  Result := CloseRunningBeeBEEP(ExpandConstant('{app}\beebeep.exe'));
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    RemoveFirewallRules(ExpandConstant('{app}\beebeep.exe'));
  // A BeeBEEP closed a moment before may still hold its folder when the uninstaller removes it.
  if CurUninstallStep = usPostUninstall then
    RemoveEmptyFolder(ExpandConstant('{app}'));
end;
