{ from a unit }
{$mode objfpc}{$H+}
uses localspecunit;
procedure P;
type TIL = specialize TB<Integer>;
var l: TIL;
begin l := TIL.Create; l.F := 5; WriteLn(l.G); l.Free; end;
begin P; end.
