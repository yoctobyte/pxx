{ A descendant's own field or method of the same name does not take over an inherited property. }
{$mode objfpc}{$H+}
uses uprop_private_fields;
type TB = class(TA) private F: string; FS: Integer; FP: Double; function GX: string; public property Y: string read GX write F; procedure T; end;
 TC = class(TB) public property X; property Fx; property S; end;
function TB.GX: string; begin Result := '<' + F + '>'; end;
procedure TB.T; var q: TP; begin F := 'own'; FS := 77; FP := 1.5; Fx := 5; X := X + 1; S := 'str'; q.x := 8; q.y := 9; P := q; WriteLn(Fx, X, S, P.x, PX, F, FS, FP:0:1, Y); Self.S := 'q'; Self.Fx := 3; inherited S := S + 'z'; PX := 4; WriteLn(Self.S, Self.Fx, Self.PX, inherited Fx, inherited S); Show; end;
var b: TB; c: TC;
begin b := TB.Create; b.T; b.Fx := 6; b.S := 'mn'; b.Y := 'yy'; b.PX := 2; WriteLn(b.Fx, b.X, b.S, b.Y, b.P.x, b.PX); b.Show; with b do begin Fx := 1; S := 'w'; Y := 'v'; PX := 3; WriteLn(Fx, S, Y, P.x, PX); end; b.Show; c := TC.Create; c.T; c.Fx := 4; c.S := 'cc'; c.X := c.X * 2; WriteLn(c.Fx, c.S, c.X, c.Y); c.Show; b.Free; c.Free; end.
