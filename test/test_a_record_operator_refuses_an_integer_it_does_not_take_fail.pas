program w2fail;
{$mode objfpc}
type TR = record A, B: Integer; end;
operator * (const x, y: TR): TR;
begin Result.A := x.A * y.A; Result.B := x.B * y.B; end;
var r, s: TR;
begin
  r.A := 3; r.B := 5;
  s := r * 2;
  writeln(s.A, ' ', s.B);
end.
