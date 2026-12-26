{$mode objfpc}{$H+}
uses {$ifdef FPC}cthreads,{$endif} Classes, SysUtils, SyncObjs;
type
  TWorker = class(TThread) FGo, FDone: TEvent; FLock: TCriticalSection; FBusy: Boolean; procedure Execute; override; end;
  TMine = class(TCriticalSection) N: Integer; procedure Acquire; override; procedure Release; override; end;
var total: Integer;
procedure TMine.Acquire; begin inherited; Inc(N); end;
procedure TMine.Release; begin Dec(N); inherited; end;
procedure TWorker.Execute;
var i: Integer;
begin
  FGo.WaitFor(INFINITE);
  FBusy := not FLock.TryEnter; if not FBusy then FLock.Leave;
  FDone.SetEvent;
  FLock.Enter; FLock.Enter; Inc(total); FLock.Leave; FLock.Leave;
  for i := 1 to 2000 do begin FLock.Acquire; try FLock.Acquire; Inc(total); FLock.Release; finally FLock.Release; end; end;
end;
var c: TCriticalSection; m: TMine; e, go, done: TEvent; s: TSimpleEvent; w: array[0..2] of TWorker; i, n: Integer; h: TSynchroObject; l: TThreadList; q: QWord;
begin
  c := TCriticalSection.Create; WriteLn(c.TryEnter, c.TryEnter); c.Leave; c.Leave;
  m := TMine.Create; m.Enter; m.Enter; WriteLn(m.N); h := m; h.Release; m.Leave; WriteLn(m.N); m.Free;
  e := TEvent.Create(nil, False, True, ''); WriteLn(e.WaitFor(0) = wrSignaled, e.WaitFor(0) = wrTimeout, e.WaitFor(20) = wrTimeout, e.ManualReset);
  e.SetEvent; WriteLn(e.WaitFor(INFINITE) = wrSignaled, Ord(e.WaitFor(1)) = Ord(wrTimeout)); e.Free;
  s := TSimpleEvent.Create; q := GetTickCount64; WriteLn(s.WaitFor(50) = wrTimeout, GetTickCount64 - q >= 45); s.SetEvent; WriteLn(s.WaitFor(5) = wrSignaled, s.WaitFor(5) = wrSignaled); s.ResetEvent; WriteLn(s.WaitFor(1) = wrTimeout); s.Free;
  go := TEvent.Create(nil, True, False, ''); done := TEvent.Create(nil, False, False, ''); c.Enter;
  for i := 0 to 2 do begin w[i] := TWorker.Create(True); w[i].FGo := go; w[i].FDone := done; w[i].FLock := c; w[i].Start; end;
  go.SetEvent; n := 0; while n < 3 do begin if done.WaitFor(20000) = wrSignaled then Inc(n) else Break; end;
  c.Leave; for i := 0 to 2 do begin w[i].WaitFor; Write(w[i].FBusy, ' '); w[i].Free; end; WriteLn(total);
  l := TThreadList.Create; l.Add(Pointer(l)); with l.LockList do try l.Add(Pointer(c)); WriteLn(Count, l.LockList.Count); l.UnlockList; finally l.UnlockList; end; l.Free;
  go.Free; done.Free; c.Free;
end.
