{ SPDX-License-Identifier: Zlib }
unit unix;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Minimal FPC-compatible Unix shim (feature-synapse-compile-check).

  Synapse's synautil reads `Tzseconds` (local timezone offset, in seconds east
  of UTC) via `Result := TZSeconds div 60`. FPC's Unix unit fills this at unit
  init from the system zone file; we have no libc/tzset and reading the TZif
  database is out of scope here, so we expose it as 0 (UTC). That is correct for
  a UTC host and conservative elsewhere — HTTP date headers use GMT regardless,
  so the HTTP-client path is unaffected. Grow to a real /etc/localtime parse if a
  consumer needs true local offset.

  NOT a port of FPC's Unix unit. }

interface

uses SysUtils, BaseUnix;

var
  { Seconds east of UTC for the local zone. 0 = UTC (see unit note). }
  Tzseconds: LongInt;

{ Kernel hostname (FPC Unix.GetHostName). Read from procfs — no libc, no
  uname syscall wiring needed; empty string when procfs is absent. }
function GetHostName: string;

{ A pipe: its reading and its writing end. }
function AssignPipe(var pipe_in, pipe_out: cint): cint;

{ Replace this process. The L forms take the arguments behind the program's own
  name; V takes them as execve does. P looks the program up in PATH, E hands on
  another environment. They come back only when they failed, with -1. }
function FpExecL(const PathName: RawByteString; const S: array of RawByteString): cint;
function FpExecLE(const PathName: RawByteString; const S: array of RawByteString; MyEnv: PPChar): cint;
function FpExecLP(const PathName: RawByteString; const S: array of RawByteString): cint;
function FpExecLPE(const PathName: RawByteString; const S: array of RawByteString; env: PPChar): cint;
function FpExecV(const PathName: RawByteString; args: PPChar): cint;
function FpExecVP(const PathName: RawByteString; args: PPChar): cint;
function FpExecVPE(const PathName: RawByteString; args, env: PPChar): cint;

{ Command run by /bin/sh; the status as waitpid gives it. }
function fpSystem(const Command: RawByteString): cint;
{ Waits for Pid: its exit code, or minus the raw status when a signal ended it. }
function WaitProcess(Pid: cint): cint;

function WIFSTOPPED(Status: Integer): Boolean;
function W_EXITCODE(ReturnCode, Signal: Integer): Integer;
function W_STOPCODE(Signal: Integer): Integer;

{ The first directory of dirlist (separated by ':') that has a file path; the
  current directory comes first unless the strategy says otherwise. }
type
  TFSearchOption = (NoCurrentDirectory, CurrentDirectoryFirst, CurrentDirectoryLast);
function FSearch(const path: RawByteString; dirlist: RawByteString; CurrentDirStrategy: TFSearchOption): RawByteString; overload;
function FSearch(const path: RawByteString; dirlist: RawByteString): RawByteString; overload;

implementation

function AssignPipe(var pipe_in, pipe_out: cint): cint;
begin
  Result := fpPipe(pipe_in, pipe_out);
end;

function FSearch(const path: RawByteString; dirlist: RawByteString; CurrentDirStrategy: TFSearchOption): RawByteString;
var p: Integer; d: RawByteString; info: stat;
begin
  Result := '';
  if (Pos('?', path) > 0) or (Pos('*', path) > 0) then Exit;
  if CurrentDirStrategy = CurrentDirectoryFirst then dirlist := '.:' + dirlist
  else if CurrentDirStrategy = CurrentDirectoryLast then dirlist := dirlist + ':.';
  while dirlist <> '' do
  begin
    p := Pos(':', dirlist);
    if p = 0 then p := Length(dirlist) + 1;
    d := Copy(dirlist, 1, p - 1);
    dirlist := Copy(dirlist, p + 1, Length(dirlist));
    if d = '' then continue;
    if d[Length(d)] <> '/' then d := d + '/';
    d := d + path;
    if (fpStat(d, info) = 0) and not fpS_ISDIR(info.st_mode) then
    begin
      if Copy(d, 1, 2) = './' then d := Copy(d, 3, Length(d));
      Result := d;
      Exit;
    end;
  end;
end;

function FSearch(const path: RawByteString; dirlist: RawByteString): RawByteString;
begin
  Result := FSearch(path, dirlist, CurrentDirectoryFirst);
end;

function InPath(const nm: RawByteString): RawByteString;
var dirs: RawByteString;
begin
  Result := nm;
  if Pos('/', nm) > 0 then Exit;
  dirs := GetEnvironmentVariable('PATH');
  if dirs = '' then dirs := '/bin:/usr/bin';
  dirs := FSearch(nm, dirs, NoCurrentDirectory);
  if dirs <> '' then Result := dirs;
end;

{ this process's environment, as execve wants it }
function OwnEnv(var hold: array of RawByteString; var tab: array of PChar): PPChar;
var i, n: Integer;
begin
  n := GetEnvironmentVariableCount;
  if n > High(hold) + 1 then n := High(hold) + 1;
  for i := 0 to n - 1 do
  begin
    hold[i] := GetEnvironmentString(i + 1);
    tab[i] := PChar(hold[i]);
  end;
  tab[n] := nil;
  Result := Pointer(@tab[0]);   { no PPChar cast: the pinned compiler has none }
end;

function ExecTab(const PathName: RawByteString; args, env: PPChar): cint;
var hold: array of RawByteString; tab: array of PChar; n: Integer;
begin
  if env = nil then
  begin
    n := GetEnvironmentVariableCount;
    SetLength(hold, n + 1);
    SetLength(tab, n + 2);
    env := OwnEnv(hold, tab);
  end;
  Result := fpExecve(PathName, args, env);
end;

function ExecList(const PathName, Prog: RawByteString; const S: array of RawByteString; env: PPChar): cint;
var tab: array of PChar; i: Integer;
begin
  SetLength(tab, High(S) + 3);
  tab[0] := PChar(PathName);
  for i := 0 to High(S) do tab[i + 1] := PChar(S[i]);
  tab[High(S) + 2] := nil;
  Result := ExecTab(Prog, Pointer(@tab[0]), env);
end;

function FpExecL(const PathName: RawByteString; const S: array of RawByteString): cint;
begin
  Result := ExecList(PathName, PathName, S, nil);
end;

function FpExecLE(const PathName: RawByteString; const S: array of RawByteString; MyEnv: PPChar): cint;
begin
  Result := ExecList(PathName, PathName, S, MyEnv);
end;

function FpExecLP(const PathName: RawByteString; const S: array of RawByteString): cint;
begin
  Result := ExecList(PathName, InPath(PathName), S, nil);
end;

function FpExecLPE(const PathName: RawByteString; const S: array of RawByteString; env: PPChar): cint;
begin
  Result := ExecList(PathName, InPath(PathName), S, env);
end;

function FpExecV(const PathName: RawByteString; args: PPChar): cint;
begin
  Result := ExecTab(PathName, args, nil);
end;

function FpExecVP(const PathName: RawByteString; args: PPChar): cint;
begin
  Result := ExecTab(InPath(PathName), args, nil);
end;

function FpExecVPE(const PathName: RawByteString; args, env: PPChar): cint;
begin
  Result := ExecTab(InPath(PathName), args, env);
end;

function fpSystem(const Command: RawByteString): cint;
var pid: TPid; st: cint;
begin
  if Command = '' then begin Result := 1; Exit; end;
  pid := fpFork;
  if pid = 0 then
  begin
    FpExecL('/bin/sh', ['-c', Command]);
    fpExit(127);
  end;
  if pid < 0 then begin Result := -1; Exit; end;
  st := 0;
  while fpWaitpid(pid, @st, 0) < 0 do
    if fpgeterrno <> ESysEINTR then begin Result := -1; Exit; end;
  Result := st;
end;

function WaitProcess(Pid: cint): cint;
var st: cint; r: TPid;
begin
  st := 0;
  repeat
    r := fpWaitpid(Pid, @st, 0);
  until (r <> -1) or (fpgeterrno <> ESysEINTR);
  if (r = -1) or (r = 0) then Result := -1
  else if wIfExited(st) then Result := wExitStatus(st)
  else if st > 0 then Result := -st
  else Result := st;
end;

function WIFSTOPPED(Status: Integer): Boolean;
begin
  Result := (Status and $FF) = $7F;
end;

function W_EXITCODE(ReturnCode, Signal: Integer): Integer;
begin
  Result := (ReturnCode shl 8) or Signal;
end;

function W_STOPCODE(Signal: Integer): Integer;
begin
  Result := (Signal shl 8) or $7F;
end;

function GetHostName: string;
var
  f: TextFile;
  s: string;
begin
  Result := '';
  Assign(f, '/proc/sys/kernel/hostname');
  {$I-}
  Reset(f);
  {$I+}
  if IOResult <> 0 then Exit;
  ReadLn(f, s);
  Close(f);
  Result := s;
end;

initialization
  Tzseconds := 0;
end.
