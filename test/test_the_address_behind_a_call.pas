{ @F(x)^[2], @(x.GetL(2)^[0]). }
{$mode objfpc}{$H+}
type PR = ^TR; TR = record A, B: Integer; end; TRow = array[0..99] of TR; PRow = ^TRow; TX = class F: TRow; function GetL(i: Integer): PRow; end;
function TX.GetL(i: Integer): PRow; begin Result := @F[i]; end;
function Q0(x: TX): PRow; begin Result := @x.F; end;
var x: TX; q: PR;
begin x := TX.Create; x.F[2].B := 7;
 q := @Q0(x)^[2]; WriteLn(q^.B); q := @(x.GetL(2)^[0]); WriteLn(q^.B);
end.
