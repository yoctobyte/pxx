{ The const and the value parameter. }
{$mode objfpc}{$H+}
type TR = record A: Integer; B: Integer; end; TA = array[1..5] of TR;
function Mk(n: Integer): TA; var i: Integer; begin for i := 1 to 5 do Result[i].A := i; end;
function Sum(const a: TA): Integer; var i: Integer; x: TR; begin Result := 0; for i := 1 to 5 do Inc(Result, Length('x') + Ord(a[i].A = a[1].A)); for x in a do Inc(Result); end;
function SumV(a: TA): Integer; var i: Integer; begin Result := 0; for i := 1 to 5 do Inc(Result, Ord(a[i].A = a[1].A)); a[1] := a[2]; end;
begin WriteLn(Sum(Mk(3))); WriteLn(SumV(Mk(4))); end.
