{ A dynamic array of fixed arrays as an array element and a record field }
{$mode objfpc}{$H+}
type TRow = array[0..2] of LongInt; TDR = array of TRow;
  TSR = array[1..2] of string; TDS = array of TSR;
  TRec = record e: TDR; f: array[0..1] of TDR; g: array of array[1..2] of string; s: TDS; end;
  C = class x: TDR; procedure Fill; end;
procedure C.Fill; var i, j: Integer; begin SetLength(x, 2); for i := 0 to 1 do for j := 0 to 2 do x[i][j] := i * 10 + j; WriteLn(x[1, 2], ' ', Length(x), ' ', Length(x[0]), ' ', High(x[1])); end;
var w: array[0..1] of TDR; a: array of array of TRow; m: array of array[0..1] of string; d: TDS; r: TRec; i, j, k: Integer; o: C; t: TRow; q: TSR; v: TDR;
begin
  for i := 0 to 1 do begin SetLength(w[i], 2 + i); for j := 0 to High(w[i]) do for k := 0 to 2 do w[i][j][k] := i * 100 + j * 10 + k; end;
  WriteLn(w[0][1][2], ' ', w[1][2][1], ' ', w[1, 0, 2], ' ', Length(w[0]), Length(w[1]));
  t := w[1][2]; WriteLn(t[0], ' ', t[2]); t[1] := 7; w[0][0] := t; WriteLn(w[0][0][1], ' ', w[0][1][0]);
  SetLength(a, 2, 3); a[1][2][1] := 5; a[1, 2, 0] := 6; WriteLn(a[1][2][0] + a[1][2][1], ' ', Length(a), Length(a[0]), Length(a[0][0]));
  SetLength(m, 3); m[1][0] := 'ab'; m[1, 1] := m[1][0] + 'c'; WriteLn(m[1][1], ' ', Length(m[1][1]), ' ', m[1][1][2]); SetLength(m, 5); WriteLn(m[1][1], '|', m[4][0], '|');
  SetLength(d, 2); d[0][1] := 'x'; d[1] := d[0]; d[0][1] := 'y'; WriteLn(d[1][1], d[0][1]); q := d[1]; WriteLn(q[1]);
  SetLength(r.e, 2); r.e[1][2] := 9; r.f[1] := r.e; WriteLn(r.f[1][1][2]); SetLength(r.g, 1); r.g[0][2] := 'gg'; WriteLn(r.g[0][2]);
  r.s := d; WriteLn(r.s[1][1]);
  o := C.Create; o.Fill;
  v := o.x; WriteLn(v[1][2], ' ', Length(v)); v[1][2] := 44; WriteLn(o.x[1][2]); r.e := v; WriteLn(r.e[1][2]); w[0] := v; WriteLn(w[0][1][2]);
  for t in w[1] do Write(t[1], ' '); WriteLn; for q in d do Write(q[1]); WriteLn;
  WriteLn(SizeOf(w) div SizeOf(Pointer), ' ', SizeOf(r.e[0]), ' ', SizeOf(d[0]) div SizeOf(Pointer), ' ', SizeOf(TRow));
end.
