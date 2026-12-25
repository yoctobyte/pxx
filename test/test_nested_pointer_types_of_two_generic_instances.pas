{ PTL = ^PT in two instances of one generic, and Prop[i]. }
{$mode objfpc}{$H+}
type generic TB<T> = class type PT = ^T; TTL = PT; PTL = ^TTL; private F: array of T; function G: PTL; function H: PT; public property L: PTL read G; property M: PT read H; end; TS = specialize TB<string>; TI = specialize TB<Integer>;
function TB.G: PTL; begin Result := PTL(@F); end; function TB.H: PT; begin Result := @F[0]; end;
var c: TS; s: string; d: TI;
begin c := TS.Create; SetLength(c.F, 2); c.F[0] := 'a'; c.F[1] := 'x'; d := TI.Create; SetLength(d.F, 2); d.F[1] := 7; WriteLn(d.M[1]); WriteLn(c.M[1]); WriteLn(d.L^[1]); s := c.L^[1]; WriteLn(s); WriteLn(c.G^[1]);  WriteLn(c.L^[1]);  end.
