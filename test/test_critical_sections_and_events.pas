{ A section entered twice by its holder, and the events of SyncObjs. }
{$mode objfpc}{$H+}
uses {$ifdef FPC}cthreads,{$endif} SysUtils, SyncObjs;
type
  TMine = class(TCriticalSection) N: Integer; procedure Acquire; override; procedure Release; override; end;
procedure TMine.Acquire; begin inherited; Inc(N); end;
procedure TMine.Release; begin Dec(N); inherited; end;
var c: TCriticalSection; m: TMine; e: TEvent; s: TSimpleEvent; h: TSynchroObject; q: QWord;
begin
  { the holder may enter again }
  c := TCriticalSection.Create; WriteLn(c.TryEnter, c.TryEnter); c.Enter; c.Leave; c.Leave; c.Leave; c.Free;
  m := TMine.Create; m.Enter; m.Enter; WriteLn(m.N); h := m; h.Release; m.Leave; WriteLn(m.N); m.Free;
  { an event that resets itself, and one that does not }
  e := TEvent.Create(nil, False, True, ''); WriteLn(e.WaitFor(0) = wrSignaled, e.WaitFor(0) = wrTimeout, e.WaitFor(20) = wrTimeout, e.ManualReset);
  e.SetEvent; WriteLn(e.WaitFor(INFINITE) = wrSignaled, e.WaitFor(1) = wrTimeout); e.Free;
  s := TSimpleEvent.Create; q := GetTickCount64; WriteLn(s.WaitFor(50) = wrTimeout, GetTickCount64 - q >= 45);
  s.SetEvent; WriteLn(s.WaitFor(5) = wrSignaled, s.WaitFor(INFINITE) = wrSignaled); s.ResetEvent; WriteLn(s.WaitFor(1) = wrTimeout); s.Free;
end.
