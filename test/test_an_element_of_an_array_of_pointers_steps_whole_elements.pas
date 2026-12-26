{ q[1] + 3, Inc(d[1]), pp^ + 1. }
{$mode objfpc}{$H+}{$POINTERMATH ON}
type TC = class P: array[0..3] of PInteger; end; var a: array[0..9] of Integer; q: array[0..2] of PInteger; i: Integer; c: TC; d: array of PInteger; m: array[0..1, 0..1] of PInteger; pp: ^PInteger;
begin for i := 0 to 9 do a[i] := i; q[1] := @a[1]; q[1] := q[1] + 3; WriteLn(q[1]^); Inc(q[1]); WriteLn(q[1]^); c := TC.Create; c.P[2] := @a[2]; c.P[2] := c.P[2] + 2; WriteLn(c.P[2]^); Inc(c.P[2], 2); WriteLn(c.P[2]^); SetLength(d, 2); d[1] := @a[3]; Inc(d[1]); d[1] := d[1] + 1; WriteLn(d[1]^); m[1, 1] := @a[1]; Inc(m[1, 1], 2); WriteLn(m[1, 1]^); pp := @q[1]; Inc(pp^); WriteLn(q[1]^); pp^ := pp^ + 1; WriteLn(q[1]^, ' ', (q[1] - 1)^); end.
