{ q^[i], (q[k])[i], (q + 1)^[i]. }
{$mode objfpc}{$H+}
type PPC = ^PChar;
var a: array[0..1] of PChar; q: PPC;
begin
  a[0] := 'abc'; a[1] := 'xyz'; q := @a[0];
  WriteLn(q^[1]);
  WriteLn((q[1])[1]);
  WriteLn((q + 1)^[2]);
end.
