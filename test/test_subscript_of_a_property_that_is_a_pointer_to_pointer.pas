{ Obj.Prop^[i] over strings, read and written. }
{$mode objfpc}{$H+}
type PT = ^string; TTL = PT; PPT = ^TTL; TC = class F: array of string; function G: PPT; property L: PPT read G; end; PI = ^Integer; PPI = ^PI;
function TC.G: PPT; begin Result := PPT(@F); end;
var c: TC; q: PPT; i: Integer; a: array[0..1] of Integer = (4, 5); z: PI; y: PPI;
begin c := TC.Create; SetLength(c.F, 2); c.F[0] := 'zero'; c.F[1] := 'one'; q := c.G; WriteLn(q^[1]); WriteLn(q^^); z := @a; y := @z; WriteLn(y^[1]); WriteLn(c.G^[1]); WriteLn(c.L^[1]); WriteLn(Length(c.L^[1])); c.L^[0] := 'new'; WriteLn(c.F[0]); end.
