{ property X: T read FP.X write FL[1]. }
{$mode objfpc}{$H+}
type TP = record X, Y: Integer; Q: record z: string; end; end;
 TC = class FP: TP; FL: array[0..3] of Integer; FA: array[1..2] of TP; FS: string[9]; property X: Integer read FP.X write FP.X; property Z: string read FP.Q.z write FP.Q.z; property L1: Integer read FL[1] write FL[1]; property A2: Integer read FA[2].Y write FA[2].Y; procedure T; end;
procedure TC.T; begin X := X + 1; L1 := L1 * 2; WriteLn(X, L1, Z); end;
var c: TC;
begin c := TC.Create; c.X := 4; c.Z := 'zz'; c.L1 := 7; c.A2 := 8; c.T; WriteLn(c.FP.X, c.FP.Q.z, c.FL[1], c.FA[2].Y, c.A2); Inc(c.FP.X); WriteLn(c.X); end.
