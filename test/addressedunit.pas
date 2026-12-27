unit addressedunit;
{$mode objfpc}
interface
var V: Integer = 3;
function Dbl(x: Integer): Integer;
implementation
function Dbl(x: Integer): Integer; begin Result := 2 * x; end;
end.
