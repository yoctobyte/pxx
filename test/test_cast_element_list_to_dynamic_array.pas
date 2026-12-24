{$mode objfpc}{$H+}{$modeswitch arrayoperators}
type TI = array of Integer; TSt = array of string; TII = array of TI;
procedure P(a: TI); var i: Integer; begin for i in a do Write(i, ' '); WriteLn(Length(a)); end;
var a: TI; s: TSt; e: string;
begin
  a := TI([1, 2]); P(a); P(TI([3])); a := a + TI([4, 5]); P(a); s := TSt(['x', 'yy']); for e in s do Write(e); WriteLn(Length(s)); WriteLn(Length(TI([7, 8, 9]))); P(TI([])); 
end.
