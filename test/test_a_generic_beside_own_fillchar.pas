{ the unit means its own names }
{$mode objfpc}{$H+}
uses genericown1;
procedure FillChar(var x; n: Integer; b: Byte); begin WriteLn('mine'); end;
type TI = specialize TG<string>;
var g: TI;
begin g := TI.Create; g.Add(#97); g.Add(#98); Write(g.Last, g.Dump, g.None); g.Clr; WriteLn(g.Sm); end.
