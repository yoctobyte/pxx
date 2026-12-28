program eqfail;
{$mode objfpc}
type TR = record A, B: Integer; end;
operator = (const x, y: TR): Boolean;
begin Result := x.A = y.A; end;
var r: TR;
begin r.A := 2; r.B := 0; writeln(r = 2); end.
