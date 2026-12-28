{ constructors of a record helper by the name of the record }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TP = record X, Y: Integer; end; TPH = record helper for TP constructor Create(a: Integer); constructor Two(a, b: Integer); function S: Integer; class function Mk(a: Integer): TP; static; end;
constructor TPH.Create(a: Integer); begin X := a; Y := a; end; constructor TPH.Two(a, b: Integer); begin X := a; Y := b; end; function TPH.S: Integer; begin Result := X * 10 + Y; end; class function TPH.Mk(a: Integer): TP; begin Result.X := a; Result.Y := 0; end;
var p: TP; 
begin p := TP.Create(3); WriteLn(p.S); p := TP.Two(4, 5); WriteLn(p.S); WriteLn(TP.Two(6, 7).S); p.Create(8); WriteLn(p.S); p := TP.Mk(9); WriteLn(p.S, TP.Mk(2).S); end.
