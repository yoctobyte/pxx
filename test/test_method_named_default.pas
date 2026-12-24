{$mode objfpc}
type T = class n: Integer; class procedure Default; procedure A; function B: Integer; function B1(i: Integer): Integer; property X[i: Integer]: Integer read B1; default; end;
class procedure T.Default; begin WriteLn('d'); end;
procedure T.A; begin Default; end;
function T.B: Integer; begin Result := n; end;
function T.B1(i: Integer): Integer; begin Result := i * 2; end;
var t1: T;
begin T.Default; t1 := T.Create; t1.A; WriteLn(Default(Integer)); WriteLn(t1[4]); end.
