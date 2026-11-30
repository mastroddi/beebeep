// beebeep-close-running.iss: [Code] of the uninstaller -- a running BeeBEEP closed before its files go.
//
// Included by beebeep.iss inside its [Code] section. The uninstaller does not use the
// Restart Manager by itself (CloseApplications is the installation's only), so a BeeBEEP
// left in the tray kept running and kept its files in the program folder. Here the
// Restart Manager closes it the way an installation over it does (ENDSESSION_CLOSEAPP:
// BeeBEEP stops cleanly); when anything of it still runs, the person is asked with Inno's
// own UninstallAppRunningError -- OK tries again, Cancel ends the uninstall with nothing
// removed. A silent uninstall that cannot close it ends the same way: never half a folder.
//
// The relay is its own product, never in this folder: only beebeep.exe is looked for.

const
  RM_SESSION_KEY_LENGTH = 32;
  RunningWaitMsecs = 5000;

function RmStartSession(out SessionHandle: DWORD; SessionFlags: DWORD; SessionKey: String): DWORD;
  external 'RmStartSession@rstrtmgr.dll stdcall delayload';
function RmRegisterResources(SessionHandle: DWORD; FileCount: UINT; FileNames: TArrayOfString; ApplicationCount: UINT;
  Applications: Integer; ServiceCount: UINT; ServiceNames: Integer): DWORD;
  external 'RmRegisterResources@rstrtmgr.dll stdcall delayload';
function RmShutdown(SessionHandle: DWORD; ActionFlags: DWORD; StatusCallback: Integer): DWORD;
  external 'RmShutdown@rstrtmgr.dll stdcall delayload';
function RmEndSession(SessionHandle: DWORD): DWORD;
  external 'RmEndSession@rstrtmgr.dll stdcall delayload';

// How many processes run ExecutablePath: WMI's Win32_Process, any user's (the uninstaller is elevated).
function RunningCount(const ExecutablePath: String): Integer;
var
  Locator, Service, Processes: Variant;
  Escaped: String;
begin
  Result := 0;
  Escaped := ExecutablePath;
  StringChangeEx(Escaped, '\', '\\', True);
  try
    Locator := CreateOleObject('WbemScripting.SWbemLocator');
    Service := Locator.ConnectServer('.', 'root\CIMV2');
    Processes := Service.ExecQuery('SELECT ProcessId FROM Win32_Process WHERE ExecutablePath = "' + Escaped + '"');
    Result := Processes.Count;
  except
    Log('Running processes not read: ' + GetExceptionMessage());
  end;
end;

// Waits up to RunningWaitMsecs for ExecutablePath to stop running; True when nothing runs it.
function StoppedWithin(const ExecutablePath: String): Boolean;
var
  Waited: Integer;
begin
  Waited := 0;
  Result := RunningCount(ExecutablePath) = 0;
  while (not Result) and (Waited < RunningWaitMsecs) do
  begin
    Sleep(250);
    Waited := Waited + 250;
    Result := RunningCount(ExecutablePath) = 0;
  end;
end;

// The Restart Manager asks every process using ExecutablePath to close (no force).
procedure CloseThroughRestartManager(const ExecutablePath: String);
var
  Session: DWORD;
  Files: TArrayOfString;
  Code: DWORD;
begin
  Code := RmStartSession(Session, 0, StringOfChar(' ', RM_SESSION_KEY_LENGTH + 1));
  if Code <> ERROR_SUCCESS then
  begin
    Log(Format('RmStartSession: %d', [Code]));
    Exit;
  end;
  try
    SetArrayLength(Files, 1);
    Files[0] := ExecutablePath;
    Code := RmRegisterResources(Session, 1, Files, 0, 0, 0, 0);
    if Code = ERROR_SUCCESS then
    begin
      Code := RmShutdown(Session, 0, 0);
      Log(Format('RmShutdown "%s": %d', [ExecutablePath, Code]));
    end
    else
      Log(Format('RmRegisterResources "%s": %d', [ExecutablePath, Code]));
  finally
    RmEndSession(Session);
  end;
end;

// The program folder, once empty, removed with a few tries: a process closed a moment before can still hold it.
procedure RemoveEmptyFolder(const Folder: String);
var
  Tries: Integer;
begin
  Tries := 0;
  while DirExists(Folder) and (Tries < 10) do
  begin
    if RemoveDir(Folder) then
      Break;
    Sleep(300);
    Tries := Tries + 1;
  end;
  Log(Format('Program folder "%s" left: %d', [Folder, Ord(DirExists(Folder))]));
end;

// True once nothing runs ExecutablePath; False when the person cancels, or a silent run cannot close it.
function CloseRunningBeeBEEP(const ExecutablePath: String): Boolean;
var
  Running: Integer;
begin
  Result := True;
  Running := RunningCount(ExecutablePath);
  Log(Format('BeeBEEP processes running "%s": %d', [ExecutablePath, Running]));
  if Running = 0 then
    Exit;
  Log(Format('%d BeeBEEP process(es) running "%s": closing through the Restart Manager', [Running, ExecutablePath]));
  CloseThroughRestartManager(ExecutablePath);
  while not StoppedWithin(ExecutablePath) do
  begin
    Log(Format('BeeBEEP still running "%s": asking', [ExecutablePath]));
    if SuppressibleMsgBox(FmtMessage(SetupMessage(msgUninstallAppRunningError), ['BeeBEEP']), mbError, MB_OKCANCEL, IDCANCEL) <> IDOK then
    begin
      Log('BeeBEEP still running: the uninstall ends, nothing removed');
      Result := False;
      Exit;
    end;
    CloseThroughRestartManager(ExecutablePath);
  end;
  Log('BeeBEEP closed');
end;
