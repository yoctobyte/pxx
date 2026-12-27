{ PGuid, IUnknown, PMethod, UCS4String, Boolean8 }
{$mode objfpc}
var p: PGuid; g: TGuid; u: IUnknown; m: PMethod; cs: TRTLCriticalSection; b: Boolean8; s4: UCS4String;
begin
  p := @g; g.D1 := 5; writeln(p^.D1); u := nil; writeln(u = nil); m := nil; writeln(m = nil);
  InitCriticalSection(cs); EnterCriticalSection(cs); LeaveCriticalSection(cs); DoneCriticalSection(cs);
  b := True; writeln(b);  SetLength(s4, 2); s4[0] := 65; writeln(Length(s4));
end.
