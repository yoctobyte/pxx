{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxos;
{$MODE PXX}
{ The system calls under lib/rtl/mimic_os.py. A call that fails raises the
  OSError Python has for its errno, with the path in its text. }

interface

uses pylib, platform, platform_types;

function px_path1(op: Integer; const p: AnsiString; a, b: Int64): Int64;
function px_path2(op: Integer; const p, q: AnsiString): Int64;
function px_num(op: Integer; a, b, c: Int64): Int64;
function px_readlink(const p: AnsiString): AnsiString;
{ mode ino dev nlink uid gid size, and access, modification, change in ns;
  empty if there is no such file and quiet is given }
function px_stat(kind: Integer; const p: AnsiString; fd: Int64; quiet: Boolean): TPyList;
{ name, d_type, name, d_type ... without . and .. }
function px_entries(const p: AnsiString): TPyList;
function px_utime(const p: AnsiString; aSec, aNs, mSec, mNs: Int64): Int64;
function px_urandom(n: Int64): TPyBytes;
function px_uname: TPyList;
function px_winsize(fd: Int64): TPyList;
{ a new terminal's two ends: [master, slave] }
function px_openpty: TPyList;
function px_pgrp(fd, setTo: Int64): Int64;
{ [pid, wait status] }
function px_wait(pid, options: Int64): TPyList;
function px_exec(const path: AnsiString; argv, env: TPyList): Int64;
function px_strerror(e: Int64): AnsiString;
function px_failed(r: Int64; const p: AnsiString): Int64;

implementation

procedure Failed(r: Int64; const p, q: AnsiString);
begin
  if p = '' then pyos_raise_oserror(r) else pyos_raise_ioerror(r, p, q);
end;

function px_path1(op: Integer; const p: AnsiString; a, b: Int64): Int64;
var c: PChar;
begin
  c := PChar(p);
  case op of
    0: Result := PalDelete(c);
    1: Result := PalChmod(c, a);
    2: Result := PalChdir(c);
    3: Result := PalTruncate(c, a);
    4: Result := PalChown(c, a, b);
    5: Result := PalLchown(c, a, b);
    6: Result := PalOpen(c, a, b);
    7: Result := PalMknod(c, a, b);
  else Result := -38;
  end;
  if Result < 0 then Failed(Result, p, '');
end;

function px_path2(op: Integer; const p, q: AnsiString): Int64;
begin
  case op of
    0: Result := PalSymlink(PChar(p), PChar(q));
    1: Result := PalLink(PChar(p), PChar(q));
  else Result := -38;
  end;
  if Result < 0 then Failed(Result, p, q);
end;

function px_num(op: Integer; a, b, c: Int64): Int64;
begin
  case op of
    0: Result := PalGetppid;
    1: Result := PalKill(a, b);
    2: Result := PalFsync(a);
    3: Result := PalUmask(a);
    4: Result := PalFork;
    5: Result := PalSeek(a, b, c);
    6: Result := PalDup2(a, b);
    7: Result := PalGetegid;
    8: Result := PalGetPgid(a);
    9: Result := PalSetsid;
    10: Result := PalFcntl(a, 1030, 0);      { F_DUPFD_CLOEXEC }
    11: Result := PalFtruncate(a, b);
    12: Result := PalSetPgid(a, b);
    13: Result := PalFchmod(a, b);
    14: Result := PalFdatasync(a);
    15: Result := PalSync;
    16: Result := 20 - PalGetPriority(0, 0); { the kernel gives 20 - nice }
    17: Result := PalSetPriority(0, 0, a);
    18: Result := PalFchown(a, b, c);
    19: Result := PalGetSid(a);
    20: Result := PalExit(a);
    21: Result := PalFcntl(a, 1, 0);         { F_GETFD }
    22: Result := PalFcntl(a, 2, b);         { F_SETFD }
  else Result := -38;
  end;
  if (Result < 0) and (op <> 16) then Failed(Result, '', '');
end;

function px_readlink(const p: AnsiString): AnsiString;
var r: Int64;
begin
  SetLength(Result, 4096);
  r := PalReadlink(PChar(p), @Result[1], 4096);
  if r < 0 then Failed(r, p, '');
  SetLength(Result, r);
end;

function px_stat(kind: Integer; const p: AnsiString; fd: Int64; quiet: Boolean): TPyList;
var st: TPalFileStat; r: Int64;
begin
  Result := TPyList.Create;
  case kind of
    0: r := PalStat(PChar(p), st);
    1: r := PalLstat(PChar(p), st);
  else r := PalFstat(fd, st);
  end;
  if r < 0 then
  begin
    if quiet then Exit;
    Failed(r, p, '');
  end;
  Result.append(Int64(st.Mode));
  Result.append(st.Ino);
  Result.append(st.Dev);
  Result.append(st.Nlink);
  Result.append(Int64(st.Uid));
  Result.append(Int64(st.Gid));
  Result.append(st.Size);
  Result.append(st.ATimeSec * 1000000000 + st.ATimeNsec);
  Result.append(st.MTimeSec * 1000000000 + st.MTimeNsec);
  Result.append(st.CTimeSec * 1000000000 + st.CTimeNsec);
end;

function px_entries(const p: AnsiString): TPyList;
var buf: array[0..8191] of Byte; fd, n, at, rec, i: Int64; s: AnsiString;
begin
  Result := TPyList.Create;
  fd := PalOpen(PChar(p), 524288, 0);   { O_CLOEXEC; a file fails in getdents }
  if fd < 0 then Failed(fd, p, '');
  while True do
  begin
    n := PalGetDents64(fd, @buf[0], 8192);
    if n <= 0 then Break;
    at := 0;
    while at < n do
    begin
      { d_ino 8, d_off 8, d_reclen 2, d_type 1, the name }
      rec := buf[at + 16] + buf[at + 17] * 256;
      s := '';
      i := at + 19;
      while buf[i] <> 0 do begin s := s + Chr(buf[i]); Inc(i); end;
      if (s <> '.') and (s <> '..') then
      begin
        Result.append(s);
        Result.append(Int64(buf[at + 18]));
      end;
      at := at + rec;
    end;
  end;
  PalClose(fd);
  if n < 0 then Failed(n, p, '');
end;

function px_utime(const p: AnsiString; aSec, aNs, mSec, mNs: Int64): Int64;
begin
  Result := PalUtimensat(-100, PChar(p), aSec, aNs, mSec, mNs, 0);
  if Result < 0 then Failed(Result, p, '');
end;

function px_urandom(n: Int64): TPyBytes;
var r: Int64;
begin
  if n < 0 then raise ValueError.Create('negative argument not allowed');
  Result := TPyBytes.Create(n);
  if n > 0 then
  begin
    r := PalRandomBytes(Result.FData, n);
    if r <> 0 then Failed(-5, '', '');
  end;
end;

function px_uname: TPyList;
var buf: array[0..511] of Byte; i, j: Integer; s: AnsiString; r: Int64;
begin
  Result := TPyList.Create;
  r := PalUname(@buf[0]);
  if r < 0 then Failed(r, '', '');
  for i := 0 to 4 do
  begin
    s := '';
    j := i * 65;
    while buf[j] <> 0 do begin s := s + Chr(buf[j]); Inc(j); end;
    Result.append(s);
  end;
end;

function px_winsize(fd: Int64): TPyList;
var w: array[0..3] of Word; r: Int64;
begin
  Result := TPyList.Create;
  r := PalIoctl(fd, $5413, @w[0]);
  if r < 0 then Failed(r, '', '');
  Result.append(Int64(w[1]));
  Result.append(Int64(w[0]));
end;

function px_openpty: TPyList;
var m, sl, r: Int64; n: Integer; p: AnsiString;
begin
  Result := TPyList.Create;
  p := '/dev/ptmx';
  m := PalOpen(PChar(p), $80102, 0);              { O_RDWR, O_NOCTTY, O_CLOEXEC }
  if m < 0 then Failed(m, '', '');
  n := 0;
  r := PalIoctl(m, NativeInt($40045431), @n);     { TIOCSPTLCK: unlock the slave }
  if r = 0 then r := PalIoctl(m, NativeInt($80045430), @n);       { TIOCGPTN }
  sl := r;
  if r = 0 then
  begin
    p := '/dev/pts/' + pystr_of(Int64(n));
    sl := PalOpen(PChar(p), $80102, 0);
  end;
  if sl < 0 then
  begin
    PalClose(m);
    Failed(sl, '', '');
  end;
  Result.append(m);
  Result.append(sl);
end;

function px_pgrp(fd, setTo: Int64): Int64;
var n: Integer;
begin
  n := setTo;
  if setTo < 0 then Result := PalIoctl(fd, $540F, @n)              { TIOCGPGRP }
  else Result := PalIoctl(fd, $5410, @n);
  if Result < 0 then Failed(Result, '', '');
  Result := n;
end;

function px_wait(pid, options: Int64): TPyList;
var st: Integer; r: Int64;
begin
  st := 0;
  repeat
    r := PalWait4(pid, @st, options, nil);
  until r <> -4;
  if r < 0 then Failed(r, '', '');
  Result := TPyList.Create;
  Result.append(r);
  Result.append(Int64(st));
end;

function px_exec(const path: AnsiString; argv, env: TPyList): Int64;
type
  PPtr = ^Pointer;
var a, e: array of AnsiString; pa, pe: array of Pointer; i: Integer;
begin
  SetLength(a, argv.count);
  SetLength(pa, argv.count + 1);
  for i := 0 to argv.count - 1 do
  begin
    a[i] := pystr_of(argv.at(i)) + #0;
    pa[i] := @a[i][1];
  end;
  pa[argv.count] := nil;
  SetLength(e, env.count);
  SetLength(pe, env.count + 1);
  for i := 0 to env.count - 1 do
  begin
    e[i] := pystr_of(env.at(i)) + #0;
    pe[i] := @e[i][1];
  end;
  pe[env.count] := nil;
  Result := PalExecve(PChar(path), @pa[0], @pe[0]);
end;

function px_strerror(e: Int64): AnsiString;
begin
  Result := pyos_errno_text(e);
end;

function px_failed(r: Int64; const p: AnsiString): Int64;
begin
  Result := r;
  Failed(r, p, '');
end;

end.
