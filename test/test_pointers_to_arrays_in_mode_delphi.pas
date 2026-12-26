{ p[i] on a pointer to an array. }
{$mode objfpc}{$H+}
type TRow = array[1..3] of Integer; TM = array[0..1] of TRow; TDD = array of array of Integer; TX = class M: TM; D: TDD; function G: TM; end;
function F: TM; begin FillChar(Result, SizeOf(Result), 0); Result[1][3] := 9; end; function H: TDD; begin SetLength(Result, 2, 5); Result[1][4] := 8; end; function TX.G: TM; begin G := F; end;
var x: TX;
begin
  WriteLn(High(F[1]), Low(F[1]), Length(F[1]), High(F()), F[1][3], F()[1, 3]); WriteLn(High(H()[1]), Length(H()[0]), High(H()), H()[1][4]); x := TX.Create; x.M := F; x.D := H; WriteLn(High(x.M[1]), Length(x.M[0]), High(x.D[1]), High(x.G[1]), SizeOf(x.M[1]), High(x.M)); x.Free;
end.
