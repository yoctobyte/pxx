{ F[1], F3[1, 2][3] as values and arguments. }
{$mode objfpc}{$H+}
type TRow = array[1..3] of Integer; TM = array[0..1] of TRow; T3 = array[0..1, 0..2, 0..3] of Integer; TX = class function G: TM; end;
function F: TM; var i, j: Integer; begin for i := 0 to 1 do for j := 1 to 3 do Result[i][j] := i * 10 + j; end; function TX.G: TM; begin G := F; end; function F3: T3; var i: Integer; begin for i := 0 to 23 do PInteger(@Result)[i] := i; end;
function Sum(const a: array of Integer): Integer; var v: Integer; begin Result := 0; for v in a do Inc(Result, v); end;
function R(const a: TRow): Integer; begin R := a[1] * 100 + a[3]; end;
var w: TRow; x: TX;
begin
  WriteLn(Sum(F[1]), ' ', R(F[1])); w := F[1]; WriteLn(w[2]); w := F()[0]; WriteLn(w[3]);
  x := TX.Create; WriteLn(Sum(x.G[1]), High(x.G[1]), x.G[1][2], x.G[1, 2]); x.Free; 
  WriteLn(High(F3[1]), High(F3[1, 2]), High(F3[1][2]), F3[1, 2, 3], F3[1][2][3], F3[1, 2][3], F3[1][2, 3]); WriteLn(Sum(F3[1, 2]));
end.
