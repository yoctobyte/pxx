{ TIn and TA.TIn }
{$mode objfpc}{$H+}
type
  TA = class type TIn = class X: Integer; function G: Integer; end; var F: TIn; procedure Go; end;
  TIn = class Y: string; end;
  TB = class type TIn = class Z: Double; end; var F: TIn; end;
function TA.TIn.G: Integer; begin Result := X * 2; end;
procedure TA.Go; begin F := TIn.Create; F.X := 4; WriteLn(F.G); F.Free; end;
var a: TA; i: TIn; b: TB; q: TA.TIn;
begin a := TA.Create; a.Go; i := TIn.Create; i.Y := 'y'; WriteLn(i.Y); b := TB.Create; b.F := TB.TIn.Create; b.F.Z := 1.5; WriteLn(b.F.Z:0:1); q := TA.TIn.Create; q.X := 9; WriteLn(q.G); q.Free; i.Free; end.
