{ R+: rows of dynamic arrays, p^[i] }
{$mode objfpc}{$R+}
uses SysUtils;
type TRow = array[1..2] of Integer; PRow = ^TRow; TM = array[0..1, 5..7] of Integer; TR = record m: TM; n: array[0..1] of TRow; w: TRow; end; PR = ^TR; TC = class x: TRow; y: TM; z: array of TRow; procedure T(k: Integer); end;
var m: TM; n: array[0..1] of TRow; q: array of TRow; p: PRow; r: TR; pp: PR; i: Integer; c: TC; k: Integer = 0; e: array['a'..'c'] of Integer; ch: Char;
procedure R1(const s: string); begin Inc(k); WriteLn(k, s); end;
procedure TC.T(k: Integer); begin try x[k] := 1; WriteLn('x?'); except on ERangeError do WriteLn('t1'); end; try y[1, k] := 1; WriteLn('y?'); except on ERangeError do WriteLn('t2'); end; try z[0][k] := 1; WriteLn('z?'); except on ERangeError do WriteLn('t3'); end; end;
procedure O(a: array of TRow; const b: array of Integer; k: Integer); begin try WriteLn(b[k]); except on ERangeError do WriteLn('o1'); end; try if a[0][k] = -99 then; WriteLn('a?'); except on ERangeError do WriteLn('o2'); end; try if a[k][1] = -99 then; WriteLn('a?'); except on ERangeError do WriteLn('o3'); end; end;
begin
  i := 8; SetLength(q, 1); p := @n[0]; pp := @r;
  try m[0, i] := 1; R1('?'); except on ERangeError do R1(''); end;
  try m[i, 5] := 1; R1('?'); except on ERangeError do R1(''); end;
  try m[0][i] := 1; R1('?'); except on ERangeError do R1(''); end;
  try n[0][3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try n[2 + i - 8][1] := 1; R1('?'); except on ERangeError do R1(''); end;
  try q[0][3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try p^[3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try r.m[1, i] := 1; R1('?'); except on ERangeError do R1(''); end;
  try r.n[0][3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try r.w[3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try pp^.w[3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  try pp^.m[1][i] := 1; R1('?'); except on ERangeError do R1(''); end;
  try pp^.m[2 + i - 8][6] := 1; R1('?'); except on ERangeError do R1(''); end;
  try ch := 'd'; e[ch] := 1; R1('?'); except on ERangeError do R1(''); end;
  c := TC.Create; SetLength(c.z, 1); c.T(9); O(q, [1, 2], 5);
  try PRow(@n)^[3 + i - 8] := 1; R1('?'); except on ERangeError do R1(''); end;
  i := 6; m[1, i] := 4; n[1][2] := 5; q[0][1] := 6; r.m[1][7] := 7; pp^.n[1][2] := 8; WriteLn(m[1][6], n[1, 2], q[0, 1], r.m[1, 7], r.n[1][2]);
end.
