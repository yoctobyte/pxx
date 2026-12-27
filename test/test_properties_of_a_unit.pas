{ read, write, indexed, qualified, hidden }
{$mode objfpc}{$H+}
uses unitproperties;
type TC = class Num: Integer; procedure P; end;
procedure TC.P; begin Num := 40; WriteLn(Num); end;
function GetN: Integer; begin GetN := 99; end;
procedure L; var Num: Integer; begin Num := 8; WriteLn(Num); end;
var c: TC;
begin WriteLn(Num); Num := Num + 1; if Num > 3 then Num := 10 else Num := 11; WriteLn(unitproperties.Num * 2); unitproperties.Num := 6; WriteLn(Rec.b, Rec.a);
 Items[2] := Items[1] + '!'; WriteLn(Items[2], Length(Items[1])); c := TC.Create; c.Num := 2; WriteLn(c.Num); c.P; with c do WriteLn(Num); c.Free; L; repeat Num := Num + 2 until Num > 9; WriteLn(Num); end.
