{ A specialization above the bodies. }
{$mode objfpc}{$modeswitch advancedrecords}
type generic TM<T> = record FD: T; procedure Create; class operator *(const a, b: TM): TM; end;
 TI = specialize TM<Integer>;
procedure TM.Create; begin FD := 1; end;
class operator TM.*(const a, b: TM): TM; begin Result.FD := 7; end;
var a, b: TI; begin b := a * a; WriteLn(b.FD); end.
