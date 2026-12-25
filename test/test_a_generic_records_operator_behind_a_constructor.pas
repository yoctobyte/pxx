{ A specialization above the bodies. }
{$mode objfpc}{$modeswitch advancedrecords}
type generic TM<T> = record FD: array of array of T; constructor Create(r, c: Integer); class operator *(const a, b: TM): TM; end;
 TI = specialize TM<Integer>;
constructor TM.Create(r, c: Integer); begin SetLength(FD, r, c); end;
class operator TM.*(const a, b: TM): TM; begin Result := TM.Create(1, 2); Result.FD[0, 1] := 7; end;
var a, b: TI; begin b := a * a; WriteLn(b.FD[0, 1]); end.
