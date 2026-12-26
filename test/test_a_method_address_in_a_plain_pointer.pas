{$mode objfpc}
{ the Code half alone goes into a plain pointer: storing Data too overwrote the
  pointer behind it. fpc asks for a cast here. }
type TO1 = class F: Integer; procedure M(x: Integer); end; TH = class P: Pointer; Z: Pointer; end;
procedure TO1.M(x: Integer); begin F := F + x; end;
procedure Go; var q: array[0..2] of Pointer; o: TO1; h: TH; begin o := TO1.Create; q[0] := nil; q[2] := nil; q[1] := @o.M; h := TH.Create; h.Z := nil; h.P := @o.M; WriteLn(q[0] = nil, q[2] = nil, h.Z = nil, h.P = q[1]); end;
begin Go; end.
