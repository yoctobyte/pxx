{$mode objfpc}{$H+}
type TS = string[7]; TC = (red, green, blue, black); TCs = set of TC; TCh = set of Char; TR = record t: array[1..2] of TS; s: string; a: array[0..1] of string; m: array[0..1] of TCs; end; PR = ^TR;
var r: TR; p: PR; c: Char; e: TC; s1, s2: TCs; c1: TCh; i, n: Integer; b: Byte; aa: array of array of string;
function Two: TCs; begin Inc(n); Result := [red, black]; end;
begin
  r.t[1] := 'short'; r.a[1] := 'long'; p := @r; for c in r.t[1] do Write(c, '.'); for c in p^.a[1] do Write(c, '-'); for c in p^.t[1] do Write(c); WriteLn;
  SetLength(aa, 1, 2); aa[0][1] := 'dyn'; for c in aa[0][1] do Write(c, ','); WriteLn; s1 := [red, green]; s2 := [green, blue]; r.m[1] := [blue];
  for e in s1 + s2 do Write(e, ' '); for e in s1 * s2 do Write(e, ' '); for e in s1 - s2 do Write(e, ' '); WriteLn; for e in TCs([black, red]) do Write(Ord(e), ' '); for e in r.m[1] do Write(e, ' '); for e in p^.m[1] + Two do Write(e, ' '); WriteLn(n);
  c1 := ['a'..'d']; for c in c1 - ['b'] + ['z'] do Write(c); for c in TCh(['q', 'p']) do Write(c); WriteLn; for b in [3, 1, 250] do Write(b, ' '); for i in [5..7] + [1] do begin if i = 6 then Continue; Write(i, ' '); end; WriteLn; for e in [red..blue] - [green] do Write(e, ' '); WriteLn;
end.
