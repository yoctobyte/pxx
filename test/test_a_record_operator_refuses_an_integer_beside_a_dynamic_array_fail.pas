program w3fail;
{$mode objfpc}
type TR = record D: array of Integer; N: Boolean; end;
operator + (const x, y: TR): TR;
begin writeln('y.D length ', Length(y.D)); Result := x; end;
var r, s: TR;
begin
  SetLength(r.D, 1);
  s := r + 4;
end.
