{$mode objfpc}{$H+}
type R = record a: array[1..2] of string; n: array[5..7] of Integer; z: array[0..1] of Integer; m: array[-1..1] of Char; end;
 CC = class f: array[2..4] of Integer; g: R; procedure P; end;
procedure CC.P; var i: Integer; s: string; begin for i := 2 to 4 do f[i] := i * 3; for i in f do Write(i, ' '); for i in Self.f do Write(i, ' '); g.a[1] := 'k'; g.a[2] := 'l'; for s in g.a do Write(s); WriteLn; end;
var x: R; s: string; i: Integer; ch: Char; o: CC;
begin x.n[5] := 1; x.n[6] := 2; x.n[7] := 3; x.z[0] := 8; x.z[1] := 9; x.m := 'abc'; x.a[1] := 'p'; x.a[2] := 'q'; for s in x.a do Write(s); for i in x.n do Write(i); for i in x.z do Write(i); for ch in x.m do Write(ch); WriteLn;
with x do for i in n do Write(i); WriteLn; o := nil; o := CC.Create; o.P; o.Free; end.
