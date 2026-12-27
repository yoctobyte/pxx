{ specialized in the program }
{$mode objfpc}{$H+}
uses genericconstbase;
type TI = specialize TV<Integer>;
var a: TI;
begin a := TI.Create; WriteLn(a.NC); a.FC := 5; WriteLn(a.NC); a.Free; end.
