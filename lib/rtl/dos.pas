{ SPDX-License-Identifier: Zlib }
unit dos;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The Turbo Pascal Dos unit over SysUtils, with the types and the DosError
  values of fpc's unix version: 0, 2 nothing found or no such file, 3 no such
  path, 18 no more files. Times are UTC, as everywhere here. The interrupt and
  vector routines do nothing. }

interface

const
  FileNameLen = 255;

  ReadOnly  = $01;
  Hidden    = $02;
  SysFile   = $04;
  VolumeID  = $08;
  Directory = $10;
  Archive   = $20;
  AnyFile   = $3F;

  FCarry = $0001; FParity = $0004; FAuxiliary = $0010;
  FZero = $0040; FSign = $0080; FOverflow = $0800;

  fmClosed = $D7B0; fmInput = $D7B1; fmOutput = $D7B2; fmInOut = $D7B3;

type
  ComStr  = string[FileNameLen];
  PathStr = string[FileNameLen];
  DirStr  = string[FileNameLen];
  NameStr = string[FileNameLen];
  ExtStr  = string[FileNameLen];

  DateTime = packed record
    Year, Month, Day, Hour, Min, Sec: Word;
  end;

  SearchRec = record
    Fill: array[1..21] of Byte;
    Attr: Byte;
    Time: LongInt;
    Size: Int64;
    Name: string[FileNameLen];
    Handle: Pointer;           { the open search; FindClose, or the end, frees it }
  end;

  Registers = packed record
    case Integer of
      0: (ax, f1, bx, f2, cx, f3, dx, f4, bp, f5, si, f51, di, f6, ds, f7, es, f8, flags, fs, gs: Word);
      1: (al, ah, f9, f10, bl, bh, f11, f12, cl, ch, f13, f14, dl, dh: Byte);
      2: (eax, ebx, ecx, edx, ebp, esi, edi: LongInt);
  end;

var
  DosError: Integer;

function DosVersion: Word;
procedure GetDate(var Year, Month, MDay, WDay: Word);
procedure GetTime(var Hour, Minute, Second, Sec100: Word);
procedure SetDate(Year, Month, Day: Word);
procedure SetTime(Hour, Minute, Second, Sec100: Word);
procedure UnpackTime(P: LongInt; var T: DateTime);
procedure PackTime(var T: DateTime; var P: LongInt);

procedure Exec(const Path: PathStr; const ComLine: ComStr);
function DosExitCode: Word;

procedure FindFirst(const Path: PathStr; Attr: Word; var F: SearchRec);
procedure FindNext(var F: SearchRec);
procedure FindClose(var F: SearchRec);

procedure GetFAttr(var F; var Attr: Word);
procedure SetFAttr(var F; Attr: Word);
procedure GetFTime(var F; var Time: LongInt);
procedure SetFTime(var F; Time: LongInt);
function FSearch(Path: PathStr; DirList: string): PathStr;
function FExpand(const Path: PathStr): PathStr;
procedure FSplit(Path: PathStr; var Dir: DirStr; var Name: NameStr; var Ext: ExtStr);

function EnvCount: LongInt;
function EnvStr(Index: LongInt): string;
function GetEnv(EnvVar: string): string;

procedure GetCBreak(var BreakValue: Boolean);
procedure SetCBreak(BreakValue: Boolean);
procedure GetVerify(var Verify: Boolean);
procedure SetVerify(Verify: Boolean);
procedure SwapVectors;
procedure Intr(IntNo: Byte; var Regs: Registers);
procedure MSDos(var Regs: Registers);
procedure GetIntVec(IntNo: Byte; var Vector: Pointer);
procedure SetIntVec(IntNo: Byte; Vector: Pointer);
procedure Keep(ExitCode: Word);
function GetMsCount: Int64;

implementation

uses sysutils, textfile;

type
  PSearch = ^sysutils.TSearchRec;

var
  LastExit: Word;
  VerifyOn, BreakOn: Boolean;

function DosVersion: Word;
begin
  DosVersion := 7;
end;

procedure GetDate(var Year, Month, MDay, WDay: Word);
var y, m, d: Word; t: TDateTime;
begin
  t := Now;
  DecodeDate(t, y, m, d);
  Year := y; Month := m; MDay := d;
  WDay := DayOfWeek(t) - 1;
end;

procedure GetTime(var Hour, Minute, Second, Sec100: Word);
var h, m, s, ms: Word;
begin
  DecodeTime(Now, h, m, s, ms);
  Hour := h; Minute := m; Second := s; Sec100 := ms div 10;
end;

procedure SetDate(Year, Month, Day: Word);
begin
end;

procedure SetTime(Hour, Minute, Second, Sec100: Word);
begin
end;

procedure UnpackTime(P: LongInt; var T: DateTime);
begin
  T.Sec := (P and 31) shl 1;
  T.Min := (P shr 5) and 63;
  T.Hour := (P shr 11) and 31;
  T.Day := (P shr 16) and 31;
  T.Month := (P shr 21) and 15;
  T.Year := ((P shr 25) and 127) + 1980;
end;

procedure PackTime(var T: DateTime; var P: LongInt);
begin
  P := LongInt((LongWord(T.Year - 1980) shl 25) or (LongWord(T.Month) shl 21) or
               (LongWord(T.Day) shl 16) or (LongWord(T.Hour) shl 11) or
               (LongWord(T.Min) shl 5) or (LongWord(T.Sec) shr 1));
end;

function PackedOf(epoch: Int64): LongInt;
var t: DateTime; h, m, s, ms, y, mo, d: Word; dt: TDateTime; p: LongInt;
begin
  dt := FileDateToDateTime(epoch);
  DecodeDate(dt, y, mo, d);
  DecodeTime(dt, h, m, s, ms);
  t.Year := y; t.Month := mo; t.Day := d;
  t.Hour := h; t.Min := m; t.Sec := s;
  PackTime(t, p);
  PackedOf := p;
end;

procedure Exec(const Path: PathStr; const ComLine: ComStr);
var p, c: AnsiString; r: Integer;
begin
  p := Path; c := ComLine;
  DosError := 0;
  LastExit := 0;
  if not FileExists(p) then
  begin
    DosError := 2;
    Exit;
  end;
  try
    r := ExecuteProcess(p, c);
    LastExit := Word(r);
  except
    DosError := 8;
  end;
end;

function DosExitCode: Word;
begin
  DosExitCode := LastExit;
end;

procedure Take(var F: SearchRec);
var ps: PSearch;
begin
  ps := PSearch(F.Handle);
  F.Attr := Byte(ps^.Attr and $FF);
  F.Size := ps^.Size;
  F.Time := PackedOf(ps^.Time);
  F.Name := ps^.Name;
end;

procedure FindFirst(const Path: PathStr; Attr: Word; var F: SearchRec);
var ps: PSearch; s: AnsiString;
begin
  F.Handle := nil;
  F.Name := '';
  s := Path;
  if s = '' then
  begin
    DosError := 3;
    Exit;
  end;
  New(ps);
  if sysutils.FindFirst(s, Attr, ps^) = 0 then
  begin
    F.Handle := ps;
    Take(F);
    DosError := 0;
  end
  else
  begin
    sysutils.FindClose(ps^);
    Dispose(ps);
    DosError := 18;
  end;
end;

procedure FindNext(var F: SearchRec);
begin
  if F.Handle = nil then
  begin
    DosError := 18;
    Exit;
  end;
  if sysutils.FindNext(PSearch(F.Handle)^) = 0 then
  begin
    Take(F);
    DosError := 0;
  end
  else
  begin
    FindClose(F);
    DosError := 18;
  end;
end;

procedure FindClose(var F: SearchRec);
var ps: PSearch;
begin
  ps := PSearch(F.Handle);
  F.Handle := nil;
  DosError := 0;
  if ps = nil then Exit;
  sysutils.FindClose(ps^);
  Dispose(ps);
end;

procedure GetFAttr(var F; var Attr: Word);
var a: LongInt;
begin
  a := FileGetAttr(FileRec(F).Name);
  if a = -1 then
  begin
    Attr := 0;
    DosError := 3;
  end
  else
  begin
    Attr := Word(a and $FFFF);
    DosError := 0;
  end;
end;

procedure SetFAttr(var F; Attr: Word);
begin
  DosError := 0;
end;

procedure GetFTime(var F; var Time: LongInt);
var e: Int64;
begin
  e := FileAge(FileRec(F).Name);
  if e = -1 then
  begin
    Time := 0;
    DosError := 6;
  end
  else
  begin
    Time := PackedOf(e);
    DosError := 0;
  end;
end;

procedure SetFTime(var F; Time: LongInt);
var t: DateTime; dt: TDateTime;
begin
  UnpackTime(Time, t);
  DosError := 0;
  if (t.Month < 1) or (t.Month > 12) or (t.Day < 1) then
  begin
    DosError := 6;
    Exit;
  end;
  dt := EncodeDate(t.Year, t.Month, t.Day) + EncodeTime(t.Hour, t.Min, t.Sec, 0);
  if FileSetDate(FileRec(F).Name, DateTimeToFileDate(dt)) <> 0 then DosError := 3;
end;

function FSearch(Path: PathStr; DirList: string): PathStr;
var p: AnsiString; k: Integer;
begin
  p := Path;
  for k := 1 to Length(DirList) do
    if DirList[k] = ';' then DirList[k] := ':';
  FSearch := FileSearch(p, DirList);
end;

function FExpand(const Path: PathStr): PathStr;
var p: AnsiString; k: Integer;
begin
  p := Path;
  for k := 1 to Length(p) do
    if p[k] = '\' then p[k] := '/';
  if (p = '~') or (Copy(p, 1, 2) = '~/') then
    p := ExcludeTrailingPathDelimiter(GetEnvironmentVariable('HOME')) + Copy(p, 2, Length(p));
  FExpand := ExpandFileName(p);
end;

procedure FSplit(Path: PathStr; var Dir: DirStr; var Name: NameStr; var Ext: ExtStr);
var p: AnsiString; dirEnd, extStart, k: Integer;
begin
  p := Path;
  for k := 1 to Length(p) do
    if p[k] = '\' then p[k] := '/';
  dirEnd := Length(p);
  while (dirEnd > 0) and (p[dirEnd] <> '/') do Dec(dirEnd);
  extStart := Length(p);
  while (extStart > dirEnd) and (p[extStart] <> '.') do Dec(extStart);
  if (extStart = 0) or (p[extStart] <> '.') then extStart := Length(p) + 1;
  Dir := Copy(p, 1, dirEnd);
  Name := Copy(p, dirEnd + 1, extStart - dirEnd - 1);
  Ext := Copy(p, extStart, Length(p) - extStart + 1);
end;

function EnvCount: LongInt;
begin
  EnvCount := GetEnvironmentVariableCount;
end;

function EnvStr(Index: LongInt): string;
begin
  if (Index < 1) or (Index > GetEnvironmentVariableCount) then EnvStr := ''
  else EnvStr := GetEnvironmentString(Index);
end;

function GetEnv(EnvVar: string): string;
begin
  GetEnv := GetEnvironmentVariable(EnvVar);
end;

procedure GetCBreak(var BreakValue: Boolean);
begin
  BreakValue := BreakOn;
end;

procedure SetCBreak(BreakValue: Boolean);
begin
  BreakOn := BreakValue;
end;

procedure GetVerify(var Verify: Boolean);
begin
  Verify := VerifyOn;
end;

procedure SetVerify(Verify: Boolean);
begin
  VerifyOn := Verify;
end;

procedure SwapVectors;
begin
end;

procedure Intr(IntNo: Byte; var Regs: Registers);
begin
end;

procedure MSDos(var Regs: Registers);
begin
end;

procedure GetIntVec(IntNo: Byte; var Vector: Pointer);
begin
  Vector := nil;
end;

procedure SetIntVec(IntNo: Byte; Vector: Pointer);
begin
end;

procedure Keep(ExitCode: Word);
begin
end;

function GetMsCount: Int64;
begin
  GetMsCount := GetTickCount64;
end;

begin
  BreakOn := True;
  VerifyOn := True;
end.
