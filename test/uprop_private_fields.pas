{$mode objfpc}{$H+}
{ unit of test_a_property_keeps_its_own_classs_field }
unit uprop_private_fields;
interface
type TP = record x, y: Integer; end; TA = class private F: Integer; FS: string; FP: TP; FA: array[0..2] of Integer; function GX: Integer; procedure SX(n: Integer); public G: Integer; property X: Integer read GX write SX; property Fx: Integer read F write F; property S: string read FS write FS; property P: TP read FP write FP; property PX: Integer read FP.x write FP.x; procedure Show; end;
implementation
function TA.GX: Integer; begin Result := F; end; procedure TA.SX(n: Integer); begin F := n; end;
procedure TA.Show; begin WriteLn(F, FS, FP.x, X, Fx, S, PX); end;
end.
