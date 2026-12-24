{$mode objfpc}
function Default(a: Integer): Integer;
begin Default := a + 1; end;
procedure Show; begin WriteLn(Default(4)); end;
var i: Integer;
begin i := Default(7); WriteLn(i); Default(3); Show; end.
