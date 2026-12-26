{ p += 2 is two elements on. }
{$mode objfpc}{$H+}{$COPERATORS ON}{$POINTERMATH ON}
var a: array[0..9] of Integer; p: PInteger; q: array[0..2] of PInteger; r: record P: PInteger; end; i, n: Integer; pc: PChar; function Nx: Integer; begin Inc(n); Nx := n; end;
begin for i := 0 to 9 do a[i] := i; p := @a[1]; p += 2; WriteLn(p^); p -= 1; WriteLn(p^); q[1] := @a[1]; q[1] += 3; WriteLn(q[1]^); r.P := @a[5]; r.P -= 2; WriteLn(r.P^); pc := 'hello'; pc += 2; WriteLn(pc); i := 3; r.P += i; WriteLn(r.P^); end.
