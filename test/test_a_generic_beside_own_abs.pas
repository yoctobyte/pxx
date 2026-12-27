{ the unit means its own names }
{$mode objfpc}{$H+}
uses genericown1;
function Abs(n: Integer): Integer; begin Result := 1000; end;
type TI = specialize TG<string>;
var g: TI;
begin g := TI.Create; g.Add(#97); g.Add(#98); Write(g.Last, g.Dump, g.None); g.Clr; WriteLn(g.Sm); end.
