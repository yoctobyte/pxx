{$mode objfpc}{$H+}
type TER = array[3..5] of Char; TI = array[1..3] of Integer;
var e: array of TER; x: array of TI; y: array of array[1..2] of string; c: Char; i, t: Integer; s: string;
begin SetLength(e, 2); e[1] := 'abc'; for c in e[1] do Write(c, '.'); WriteLn; SetLength(x, 1); for i := 1 to 3 do x[0][i] := i * i; t := 0; for i in x[0] do t := t * 10 + i; WriteLn(t);
SetLength(y, 1); y[0][1] := 'p'; y[0][2] := 'q'; for s in y[0] do Write(s); WriteLn; end.
