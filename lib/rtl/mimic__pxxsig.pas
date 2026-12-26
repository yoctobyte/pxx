{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxsig;
{$MODE PXX}
{ The kernel's side of lib/rtl/mimic_signal.py.

  A signal can arrive in the middle of an allocation, so its handler here only
  notes the number. The Python function runs at the next safe point, on the main
  thread: a turn of a loop (PySubPolls in the compiler), and the calls that
  wait (platform.PalDrainPending). CPython does the same between bytecodes. }

interface

uses pylib, pyeval, platform;

{ kind 0: default, 1: ignore, 2: note it and run `fn` }
function sg_set(sig, kind: Int64; const fn: Variant): Int64;
{ the disposition the kernel has: 0 default, 1 ignore, 2 some handler }
function sg_kind(sig: Int64): Int64;
function sg_send(how, pid, sig: Int64): Int64;
{ until a signal handler ran }
function sg_pause: Int64;
{ [seconds left, interval] before; sec < 0 only reads }
function sg_timer(which: Int64; sec, every: Double): TPyList;
{ how < 0 only reads. The masks have bit sig-1 }
function sg_mask(how, bits: Int64): Int64;
function sg_pending: Int64;
{ [signo, code, errno, pid, uid, status, band]; empty after sec, sec < 0: no end }
function sg_wait(bits: Int64; sec: Double): TPyList;
function sg_wakeup(fd: Int64): Int64;
{ a program that only wants KeyboardInterrupt }
function sg_ctrl_c: Int64;

implementation

const
{$ifdef CPUX86_64}
  NR_action = 13; NR_pending = 127; NR_timedwait = 128; NR_getitimer = 36;
  NR_setitimer = 38; NR_gettid = 186; NR_tgkill = 234;
{$else}{$ifdef CPU_I386}
  NR_action = 174; NR_pending = 176; NR_timedwait = 177; NR_getitimer = 105;
  NR_setitimer = 104; NR_gettid = 224; NR_tgkill = 270;
{$else}{$ifdef CPU_ARM32}
  NR_action = 174; NR_pending = 176; NR_timedwait = 177; NR_getitimer = 105;
  NR_setitimer = 104; NR_gettid = 224; NR_tgkill = 268;
{$else}   { the asm-generic table: aarch64, riscv32 }
  NR_action = 134; NR_pending = 136; NR_timedwait = 137; NR_getitimer = 102;
  NR_setitimer = 103; NR_gettid = 178; NR_tgkill = 131;
{$endif}{$endif}{$endif}
  NR_pidfd_send = 424;
  EINTR = 4;
  EAGAIN = 11;

var
  Fns: array[1..64] of Variant;
  Noted: array[1..64] of Integer;
  AnyNoted: Integer;
  Ran: Int64;
  WakeFd: Integer;
  PlainInt: Boolean;
  Before: TPalDrainProc;

{ Two Ctrl-C with nothing run in between: the program is stuck where no safe
  point comes. The second one ends it, as it would without this module. }
procedure Note;
var n: Integer; b: Byte; act: array[0..7] of NativeInt;
begin
  n := __pxxSigNum;
  if (n < 1) or (n > 64) then Exit;
  if (n = 2) and (Noted[2] > 0) then
  begin
    for b := 0 to 7 do act[b] := 0;
    PalRawSyscall(NR_action, 2, NativeInt(@act[0]), 0, 8, 0, 0);
    PalKill(PalGetpid, 2);
    Exit;
  end;
  Noted[n] := 1;
  AnyNoted := 1;
  if WakeFd >= 0 then
  begin
    b := n;
    PalWrite(WakeFd, @b, 1);
  end;
end;

procedure Drain;
var n: Integer; fn, num, answer: Variant;
begin
  if AnyNoted <> 0 then
    if PalRawSyscall(NR_gettid, 0, 0, 0, 0, 0, 0) = PalGetpid then
    begin
      AnyNoted := 0;
      for n := 1 to 64 do
        if Noted[n] <> 0 then
        begin
          Noted[n] := 0;
          Inc(Ran);
          if pyvartag(Fns[n]) = 0 then
          begin
            if (n <> 2) or not PlainInt then Continue;
            for n := 3 to 64 do if Noted[n] <> 0 then AnyNoted := 1;
            raise KeyboardInterrupt.Create('');
          end;
          { the handler may raise: what else is noted waits for the next point }
          AnyNoted := 1;
          num := Int64(n);
          fn := Fns[n];
          answer := pyvar_callv2(fn, num, pynone);
        end;
      AnyNoted := 0;
      for n := 1 to 64 do if Noted[n] <> 0 then AnyNoted := 1;
    end;
  if Before <> nil then Before;
end;

procedure ReadWait(fd: Int64);
begin
  Drain;
  if PalPoll(fd, 1, 0) <> 0 then Exit;
  if (PalFcntl(fd, 3, 0) and $800) <> 0 then Exit;      { F_GETFL: O_NONBLOCK }
  while PalPoll(fd, 1, 200) <= 0 do Drain;
end;

procedure Fail(r: Int64);
begin
  if r < 0 then pyos_raise_oserror(r);
end;

function sg_set(sig, kind: Int64; const fn: Variant): Int64;
var act: array[0..7] of NativeInt; i: Integer;
begin
  Result := 0;
  if (sig = 9) or (sig = 19) then Fail(-22);
  if kind = 2 then
  begin
    Fns[sig] := fn;
    if not Assigned(PySigHook) then
    begin
      Before := PalPendingDrain;
      PalPendingDrain := @Drain;
      PySigHook := @Drain;
      {$if declared(PySigReadWait)}PySigReadWait := @ReadWait;{$endif}
    end;
    SetSignalHandler(Integer(sig), @Note);
    Exit;
  end;
  for i := 0 to 7 do act[i] := 0;
  act[0] := kind;
  Fail(PalRawSyscall(NR_action, sig, NativeInt(@act[0]), 0, 8, 0, 0));
  Fns[sig] := pynone;
end;

function sg_ctrl_c: Int64;
begin
  Result := sg_kind(2);
  { a program started with `&` in a script ignores it, and goes on doing so }
  if Result <> 1 then
  begin
    PlainInt := True;
    sg_set(2, 2, pynone);
  end;
end;

function sg_kind(sig: Int64): Int64;
var act: array[0..7] of NativeInt; i: Integer;
begin
  for i := 0 to 7 do act[i] := 0;
  Result := 0;
  if PalRawSyscall(NR_action, sig, 0, NativeInt(@act[0]), 8, 0, 0) < 0 then Exit;
  Result := act[0];
  if (Result < 0) or (Result > 1) then Result := 2;
end;

function sg_send(how, pid, sig: Int64): Int64;
begin
  Result := 0;
  case how of
    0: Fail(PalKill(PalGetpid, sig));
    1: Fail(PalRawSyscall(NR_tgkill, PalGetpid, pid, sig, 0, 0, 0));
    2: Fail(PalRawSyscall(NR_pidfd_send, pid, sig, 0, 0, 0, 0));
  end;
  Drain;
end;

function sg_pause: Int64;
var was: Int64;
begin
  Result := 0;
  was := Ran;
  Drain;
  while Ran = was do
  begin
    PalPoll(-1, 0, 200);
    Drain;
  end;
end;

function TimerList(const t: array of NativeInt): TPyList;
begin
  Result := TPyList.Create;
  Result.append(t[2] + t[3] / 1000000.0);
  Result.append(t[0] + t[1] / 1000000.0);
end;

function sg_timer(which: Int64; sec, every: Double): TPyList;
var new, old: array[0..3] of NativeInt;
begin
  if sec < 0 then
    Fail(PalRawSyscall(NR_getitimer, which, NativeInt(@old[0]), 0, 0, 0, 0))
  else
  begin
    new[0] := Trunc(every);
    new[1] := Trunc((every - Trunc(every)) * 1000000.0);
    new[2] := Trunc(sec);
    new[3] := Trunc((sec - Trunc(sec)) * 1000000.0);
    { a time under a microsecond must not switch the timer off }
    if (sec > 0) and (new[2] = 0) and (new[3] = 0) then new[3] := 1;
    Fail(PalRawSyscall(NR_setitimer, which, NativeInt(@new[0]), NativeInt(@old[0]), 0, 0, 0));
  end;
  Result := TimerList(old);
end;

function sg_mask(how, bits: Int64): Int64;
var old: Int64;
begin
  old := 0;
  if how < 0 then Fail(PalSigProcMask(0, nil, @old, 8))
  else Fail(PalSigProcMask(how, @bits, @old, 8));
  Result := old;
  Drain;
end;

function sg_pending: Int64;
var b: Int64;
begin
  b := 0;
  Fail(PalRawSyscall(NR_pending, NativeInt(@b), 8, 0, 0, 0, 0));
  Result := b;
end;

function sg_wait(bits: Int64; sec: Double): TPyList;
type PInt = ^Integer;
var info: array[0..31] of Integer; ts: array[0..1] of NativeInt; r: Int64; f: Integer; tp: Pointer;
    till: Int64;
begin
  Result := TPyList.Create;
  till := PalMonotonicMillis + Trunc(sec * 1000.0);
  repeat
    tp := nil;
    if sec >= 0 then
    begin
      ts[0] := Trunc(sec);
      ts[1] := Trunc((sec - Trunc(sec)) * 1000000000.0);
      tp := @ts[0];
    end;
    r := PalRawSyscall(NR_timedwait, NativeInt(@bits), NativeInt(@info[0]), NativeInt(tp), 8, 0, 0);
    if r = -EINTR then
    begin
      Drain;
      if sec >= 0 then
      begin
        sec := (till - PalMonotonicMillis) / 1000.0;
        if sec < 0 then sec := 0;
      end;
    end;
  until r <> -EINTR;
  if r = -EAGAIN then Exit;
  Fail(r);
  { the union starts on a word of the machine }
  f := 3;
  if SizeOf(Pointer) = 8 then f := 4;
  Result.append(Int64(info[0]));
  Result.append(Int64(info[2]));
  Result.append(Int64(info[1]));
  Result.append(Int64(info[f]));
  Result.append(Int64(info[f + 1]));
  Result.append(Int64(info[f + 2]));
end;

function sg_wakeup(fd: Int64): Int64;
begin
  Result := WakeFd;
  WakeFd := fd;
end;

begin
  WakeFd := -1;
end.
