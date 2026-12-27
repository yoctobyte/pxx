{$mode objfpc}{$H+}
unit genericnestedbase;
interface
type generic TV<T> = class F: T; function Mx(a, b: Integer): Integer; end;
implementation
function TV.Mx(a, b: Integer): Integer;
  function Min(x, y: Integer): Integer; begin if x < y then Result := x else Result := y; end;
begin Result := Min(a, b) + Min(3, 9); end;
end.
