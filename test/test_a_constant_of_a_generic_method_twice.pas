{ two specializations }
{$mode objfpc}{$H+}
uses genericconstbase;
procedure P; type TI = specialize TV<Integer>; var a: TI; begin a := TI.Create; a.FC := 5; WriteLn(a.NC); a.Free; end;

begin P; end.
