{ G(Integer) against G(array of Integer) }
{$mode objfpc}{$H+}
function G(x: Integer): Integer; begin Result := x; end;
function G(const a: array of Integer): Integer; begin Result := Length(a) * 1000; end;
procedure P(x: Integer); begin WriteLn('int ', x); end;
procedure P(const a: array of string); begin WriteLn('arr ', Length(a)); end;
begin WriteLn(G([1, 2])); P(['a', 'bc']); P(['x']); P(3); end.
