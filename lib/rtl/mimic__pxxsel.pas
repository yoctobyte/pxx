{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxsel;
{$MODE PXX}
{ The system calls under lib/rtl/mimic_select.py. }

interface

uses pylib, platform;

{ poll(2) over [fd, events, fd, events ...]: [fd, revents ...] of the ready }
function sl_poll(entries: TPyList; ms: Int64): TPyList;
function sl_epoll(flags: Int64): Int64;
function sl_ctl(ep, op, fd, events: Int64): Int64;
function sl_wait(ep, ms, most: Int64): TPyList;
function sl_close(fd: Int64): Int64;

implementation

const
{$ifdef CPUX86_64}
  NR_create1 = 291; NR_ctl = 233; NR_pwait = 281; EV_WORDS = 3;
{$else}{$ifdef CPU_I386}
  NR_create1 = 329; NR_ctl = 255; NR_pwait = 319; EV_WORDS = 3;
{$else}{$ifdef CPU_ARM32}
  NR_create1 = 357; NR_ctl = 251; NR_pwait = 346; EV_WORDS = 4;
{$else}   { the asm-generic table: aarch64, riscv32 }
  NR_create1 = 20; NR_ctl = 21; NR_pwait = 22; EV_WORDS = 4;
{$endif}{$endif}{$endif}
  { struct epoll_event is packed on x86: events, then the 8 bytes of data; it is
    aligned to 8 elsewhere }
  EV_DATA = EV_WORDS - 2;

type
  TPollFd = record
    fd: LongInt;
    events, revents: Word;
  end;

procedure Fail(r: Int64);
begin
  if r < 0 then pyos_raise_oserror(r);
end;

{ after a signal: its handler, and what is left of the time }
function Again(ms, till: Int64): Int64;
begin
  PalDrainPending;
  Result := ms;
  if ms < 0 then Exit;
  Result := till - PalMonotonicMillis;
  if Result < 0 then Result := 0;
end;

function sl_poll(entries: TPyList; ms: Int64): TPyList;
var fds: array of TPollFd; i, n: Integer; r, till: Int64;
begin
  n := entries.count div 2;
  SetLength(fds, n + 1);
  for i := 0 to n - 1 do
  begin
    fds[i].fd := pyvar_to_int(entries.at(2 * i));
    fds[i].events := pyvar_to_int(entries.at(2 * i + 1));
    fds[i].revents := 0;
  end;
  till := PalMonotonicMillis + ms;
  repeat
    r := PalPollSet(@fds[0], n, ms);
    if r = -4 then ms := Again(ms, till);
  until r <> -4;
  Fail(r);
  Result := TPyList.Create;
  for i := 0 to n - 1 do
    if fds[i].revents <> 0 then
    begin
      Result.append(Int64(fds[i].fd));
      Result.append(Int64(fds[i].revents));
    end;
end;

function sl_epoll(flags: Int64): Int64;
begin
  Result := PalRawSyscall(NR_create1, flags or $80000, 0, 0, 0, 0, 0);
  Fail(Result);
end;

function sl_ctl(ep, op, fd, events: Int64): Int64;
var ev: array[0..3] of LongWord;
begin
  ev[0] := LongWord(events);
  ev[1] := 0; ev[2] := 0; ev[3] := 0;
  ev[EV_DATA] := LongWord(fd);
  Result := PalRawSyscall(NR_ctl, ep, op, fd, NativeInt(@ev[0]), 0, 0);
  Fail(Result);
end;

function sl_wait(ep, ms, most: Int64): TPyList;
var ev: array of LongWord; i: Integer; r, till: Int64;
begin
  SetLength(ev, most * EV_WORDS);
  till := PalMonotonicMillis + ms;
  repeat
    r := PalRawSyscall(NR_pwait, ep, NativeInt(@ev[0]), most, ms, 0, 8);
    if r = -4 then ms := Again(ms, till);
  until r <> -4;
  Fail(r);
  Result := TPyList.Create;
  for i := 0 to r - 1 do
  begin
    Result.append(Int64(LongInt(ev[i * EV_WORDS + EV_DATA])));
    Result.append(Int64(ev[i * EV_WORDS]));
  end;
end;

function sl_close(fd: Int64): Int64;
begin
  Result := PalClose(fd);
end;

end.
