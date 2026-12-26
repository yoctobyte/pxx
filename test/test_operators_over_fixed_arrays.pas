{ Results, two array types under one operator, rows, fields, compound assignment. }
{$mode objfpc}{$H+}
{ operators over fixed arrays: the result, the choice between two array types,
  rows, fields, dereferences and compound assignment }
type TV = array[1..3] of Integer; TM = array[1..2, 1..2] of Integer;
  TR = record A: TV; end; PV = ^TV;
operator + (const a, b: TV) c: TV;
var i: Integer; begin for i := 1 to 3 do c[i] := a[i] + b[i]; end;
operator * (const a, b: TM) c: TM;
begin c[1, 1] := a[1, 1] * b[1, 1]; c[2, 2] := 7; c[1, 2] := 5; c[2, 1] := 6; end;
operator * (const a: TV; n: Integer) r: TV;
begin r[1] := a[1] * n; r[2] := a[2] * n; r[3] := 0; end;
operator * (n: Integer; const a: TV) r: TV;
begin r := a * n; r[3] := n; end;
operator - (const a: TV): TV;
begin Result[1] := -a[1]; Result[2] := 0; Result[3] := -a[3]; end;
operator = (const a, b: TV): Boolean;
begin Result := a[1] = b[1]; end;
operator * (const a, b: TV): Integer;
begin Result := a[1] * b[1] + a[2] * b[2]; end;
function F(const a: TV): TV; begin Result := a + a; end;
function G(const a: TV): Integer; begin Result := a[1] + a[2] + a[3]; end;
procedure W(const a: TV); begin WriteLn(a[1], ' ', a[2], ' ', a[3]); end;
const K: TV = (1, 2, 3); KM: TM = ((2, 3), (4, 5));
var v, u: TV; m: TM; r: TR; p: PV; x: array[0..1] of TV; i: Integer;
begin
  v := K; u := K; m := KM; r.A := K; p := @u; x[1] := K;
  W(v + v); W(v + K + v); W(v * 3); W(3 * v); W(-v); W(F(v) + v);
  u := v + v; W(u); u := K;
  m := m * m; WriteLn(m[1, 1], m[1, 2], m[2, 1], m[2, 2]);
  WriteLn(v * v, ' ', v = v, v = u, r.A = v, v + v = v, v <> v + v);
  WriteLn(G(v + v), ' ', G(F(v)), ' ', G(v * 2 + v), ' ', (v + v)[2]);
  W(r.A + p^); W(x[1] + r.A * 2);
  x[0] := x[1] + v; W(x[0]); r.A := r.A + v; W(r.A); p^ := p^ + v; W(u);
  v := K; v += u; W(v); r.A += u; W(r.A); x[1] *= 2; W(x[1]);
  WriteLn(x[1] * x[1], ' ', x[1][1] * 5, ' ', m[1, 1] * m[1, 2]);
  for i in v + v do Write(i, ' '); WriteLn;
end.
