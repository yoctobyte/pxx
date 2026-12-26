{ @x.L[2]^[0].B. }
{$mode delphi}{$H+}
type PR = ^TR; TR = record A, B: Integer; end; TRow = array[0..99] of TR; PRow = ^TRow; TX = class F: TRow; function GetL(i: Integer): PRow; function GetP: PRow; function GetE(i: Integer): PR; property L[i: Integer]: PRow read GetL; property P: PRow read GetP; property E[i: Integer]: PR read GetE; end;
function TX.GetL(i: Integer): PRow; begin Result := @F[i]; end; function TX.GetP: PRow; begin Result := @F; end; function TX.GetE(i: Integer): PR; begin Result := @F[i]; end;
var x: TX; q: PR; r: PRow;
begin x := TX.Create; x.F[2].B := 7; x.F[3].A := 8;
q := @x.L[2]^[0].B; WriteLn(q.A); end.
