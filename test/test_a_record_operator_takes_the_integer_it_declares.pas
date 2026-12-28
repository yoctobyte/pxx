program w4;
{$mode objfpc}
type TR = record A, B: Integer; end;
operator * (const x, y: TR): TR;
begin Result.A := x.A * y.A; Result.B := x.B * y.B; end;
operator * (const x: TR; n: Integer): TR;
begin Result.A := x.A * n; Result.B := x.B * n; end;
operator + (const x: TR; d: Double): TR;
begin Result.A := x.A + Round(d); Result.B := x.B; end;
var r, s: TR; b: Byte;
begin
  r.A := 3; r.B := 5; b := 3;
  s := r * 2; writeln(s.A, ' ', s.B);
  s := r * b; writeln(s.A, ' ', s.B);
  s := r * r; writeln(s.A, ' ', s.B);
  s := r + 2; writeln(s.A, ' ', s.B);
  s := r + 1.6; writeln(s.A, ' ', s.B);
end.
