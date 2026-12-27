{ type T = specialize G<X> inside a routine }
{$mode objfpc}{$H+}
type generic TB<T> = class F: T; function G: T; end;
function TB.G: T; begin Result := F; end;
procedure P;
type TIL = specialize TB<Integer>;
var l: TIL;
begin l := TIL.Create; l.F := 5; WriteLn(l.G); l.Free; end;
begin P; end.
