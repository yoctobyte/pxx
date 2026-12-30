program test_local_arrays_of_single;
{$mode objfpc}{$H+}
type TS = array of Single; T2 = array of TS; TR = record s: string; a: TS; end;
var g, h: TS; m: T2; i: Integer;
function Make(n: Integer): TS; var i: Integer; begin SetLength(Result, n); for i := 0 to n - 1 do Result[i] := i + 0.5; end;
procedure Swap2(var a, b: TS); var t: TS; begin t := a; a := b; b := t; end;
function Sum(const a: array of Single): Double; var i: Integer; begin Sum := 0; for i := 0 to High(a) do Sum := Sum + a[i]; end;
procedure Val1(a: TS); begin SetLength(a, 5); a[4] := 9; WriteLn(Sum(a):0:2); end;
procedure Loc;
var a, b, c, d, e, f: TS; pad: array[0..99] of Double; k: TS; r: TR;
begin
  a := Make(3); b := a; b[1] := 7; WriteLn(Sum(a):0:2, ' ', Sum(b):0:2); Swap2(a, c); WriteLn(Length(a), ' ', Length(c)); c := Copy(c, 1, 2); WriteLn(Sum(c):0:2, ' ', Sum(b):0:2);
  k := Make(4); pad[3] := 1; d := k; e := Copy(d); f := Make(1); e[0] := 100; WriteLn(Sum(k):0:2, ' ', Sum(e):0:2, ' ', Sum(f):0:2); r.a := e; r.s := 'x' + r.s; e := nil; WriteLn(Sum(r.a):0:2, r.s); Val1(k); WriteLn(Length(k));
end;
begin
  for i := 1 to 3 do Loc; g := Make(2); h := g; g := nil; WriteLn(Sum(h):0:2); SetLength(m, 2); m[1] := h; m[0] := Make(6); h := m[0]; WriteLn(Sum(h):0:2, ' ', Sum(m[1]):0:2); m := nil; WriteLn(Sum(h):0:2); Swap2(g, h); WriteLn(Length(g), Length(h));
end.
