{$mode objfpc}{$H+}
program test_finalize_arrays_of_short_string_arrays;
type E0 = string[7]; E1 = array of E0; D = array of E1; A1 = array[5..7] of D; A2 = array[1..3] of A1; S1 = array[1..2] of string; S2 = array[1..2] of S1; R = record a: A2; s: S2; d: D; end; DS = array of array[0..1] of string; I1 = array[0..1] of IInterface; I2 = array[0..1] of I1; M = array[0..1, 0..1] of D; MS = array[0..1, 0..1] of string;
  V1 = array[0..1] of Variant; V2 = array[0..1] of V1; Q = array[0..1] of R;
var g1: A1; g2: A2; h2: S2; r1: R; r2: R; m1: M; m2: MS; j2: I2; w2: V2; q1: Q; i: Integer; h1: S1; ds1: array[0..1] of DS;
function cnt(const x; n: Integer): Integer; var k: Integer; begin cnt := 0; for k := 0 to n div SizeOf(Pointer) - 1 do if PPointer(@x)[k] <> nil then inc(cnt); end;
procedure loc; var l2: A2; ls: S2; lr: R; i: Integer; begin for i := 1 to 2 do begin SetLength(l2[2][6], 3); ls[1][2] := StringOfChar('x', i + 3); lr.a[3][7] := l2[2][6]; lr.s[2][2] := ls[1][2]; write(cnt(l2, sizeof(l2)), cnt(ls, sizeof(ls)), cnt(lr, sizeof(lr))); finalize(l2); finalize(ls); finalize(lr); writeln(cnt(l2, sizeof(l2)), cnt(ls, sizeof(ls)), cnt(lr, sizeof(lr))); end; end;
procedure par(var x: A2; var y: S2; var z: R); begin SetLength(x[1][5], 2); y[1][1] := StringOfChar('q', 5); z.s := y; finalize(x); finalize(y); finalize(z); writeln(cnt(x, sizeof(x)), cnt(y, sizeof(y)), cnt(z, sizeof(z))); end;
begin
 for i := 1 to 2 do begin
  SetLength(g1[6], 4); SetLength(g2[2][6], 4); h1[2] := StringOfChar('a', 4); h2[2][1] := h1[2]; r1.a := g2; r1.s := h2; r1.d := g1[6]; r2 := r1; m1[1, 1] := g1[6]; m2[1, 0] := h1[2]; j2[1][1] := TInterfacedObject.Create; w2[1][0] := h1[2]; q1[1] := r1; SetLength(ds1[1], 2); ds1[1][1][1] := h1[2];
  finalize(g1); finalize(g2); finalize(h1); finalize(h2); finalize(r1); finalize(r2); finalize(m1); finalize(m2); finalize(j2); finalize(q1); finalize(ds1); writeln(cnt(g1, sizeof(g1)), ' ', cnt(g2, sizeof(g2)), ' ', cnt(h1, sizeof(h1)), ' ', cnt(h2, sizeof(h2)), ' ', cnt(r1, sizeof(r1)), ' ', cnt(r2, sizeof(r2)), ' ', cnt(m1, sizeof(m1)), ' ', cnt(m2, sizeof(m2)), ' ', cnt(j2, sizeof(j2)), ' ', cnt(q1, sizeof(q1)), ' ', cnt(ds1, sizeof(ds1))); end;
  loc; par(g2, h2, r1); par(g2, h2, r1); finalize(w2); writeln('end');
end.
