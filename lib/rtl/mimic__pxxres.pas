{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxres;
{$MODE PXX}
{ The system calls under lib/rtl/mimic_resource.py. }

interface

uses pylib, platform;

{ user and system time in microseconds, then the 14 counts }
function rs_usage(who: Int64): TPyList;
{ [soft, hard] before; a new pair is set when set is 1 }
function rs_limit(pid, which, doSet, soft, hard: Int64): TPyList;

implementation

const
{$ifdef CPUX86_64}
  NR_getrusage = 98; NR_prlimit = 302;
{$else}{$ifdef CPU_I386}
  NR_getrusage = 77; NR_prlimit = 340;
{$else}{$ifdef CPU_ARM32}
  NR_getrusage = 77; NR_prlimit = 369;
{$else}   { the asm-generic table: aarch64, riscv32 }
  NR_getrusage = 165; NR_prlimit = 261;
{$endif}{$endif}{$endif}

function rs_usage(who: Int64): TPyList;
var u: array[0..17] of NativeInt; i: Integer; r: Int64;
begin
  for i := 0 to 17 do u[i] := 0;
  r := PalRawSyscall(NR_getrusage, who, NativeInt(@u[0]), 0, 0, 0, 0);
  if r < 0 then pyos_raise_oserror(r);
  Result := TPyList.Create;
  Result.append(Int64(u[0]) * 1000000 + u[1]);
  Result.append(Int64(u[2]) * 1000000 + u[3]);
  for i := 4 to 17 do Result.append(Int64(u[i]));
end;

function rs_limit(pid, which, doSet, soft, hard: Int64): TPyList;
var new, old: array[0..1] of Int64; p: Pointer; r: Int64;
begin
  new[0] := soft;
  new[1] := hard;
  p := nil;
  if doSet <> 0 then p := @new[0];
  r := PalRawSyscall(NR_prlimit, pid, which, NativeInt(p), NativeInt(@old[0]), 0, 0);
  if r < 0 then pyos_raise_oserror(r);
  Result := TPyList.Create;
  Result.append(old[0]);
  Result.append(old[1]);
end;

end.
