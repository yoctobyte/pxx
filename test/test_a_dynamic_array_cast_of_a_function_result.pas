{ for i in TArr(F), TArr(F)[2], High(TArr(F)). }
{$mode objfpc}{$H+}
type TArr = array of Integer; TS = array of string; TFix = array[0..2] of Integer; TSet = set of Byte;
function F: TArr; begin Result := TArr.Create(3, 1, 2); end; function G(n: Integer): TS; begin SetLength(Result, n); if n > 0 then Result[0] := 'g'; end; function H: TFix; begin Result[0] := 5; Result[1] := 6; Result[2] := 7; end; function K: TSet; begin Result := [2, 9]; end;
var i: Integer; s: string; p: Pointer; b: Byte;
begin for i in F do Write(i); for i in TArr(F) do Write(i); for s in G(2) do Write('<', s, '>'); for s in TS(G(1)) do Write(s); for i in H do Write(i); for b in K do Write(b); p := Pointer(F); for i in TArr(p) do Write(i); WriteLn; for i in Copy(F, 1, 2) do Write(i); WriteLn(Length(F), High(TArr(F)), F[1], TArr(F)[2]); end.
