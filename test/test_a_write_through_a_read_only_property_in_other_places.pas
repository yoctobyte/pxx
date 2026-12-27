{ with, Self and call chains }
{$mode objfpc}{$H+}
type TArr = array of Integer; PI = ^Integer;
 TL = class A: array[0..3] of Integer; function G(i: Integer): Integer; procedure S(i, v: Integer); property X[i: Integer]: Integer read G write S; default; end;
 TU = class
  F: TL; FA: TArr; class var CF: TL; 
  function GD: TL; function GA: TArr; procedure SD(v: TL);
  procedure Go;
  property D: TL read F; property E: TL read GD; property W: TL read F write F; property M: TL read GD write SD; property AR: TArr read FA; property AG: TArr read GA; class property CP: TL read CF;
 end;
function TL.G(i: Integer): Integer; begin Result := A[i]; end; procedure TL.S(i, v: Integer); begin A[i] := v; end;
function TU.GD: TL; begin Write('g'); Result := F; end; function TU.GA: TArr; begin Result := FA; end; procedure TU.SD(v: TL); begin Write('s'); F := v; end;
procedure TU.Go;
begin F := TL.Create; CF := F; SetLength(FA, 3); D[0] := 1; E[1] := 2; W[2] := 3; M[3] := 4; WriteLn(D[0], E[1], W[2], M[3]);
 FA[0] := 5; AR[1] := 7; AG[2] := 8; WriteLn(FA[0], FA[1], FA[2], ' ', F.A[0], ' ', F.A[1]); CP[2] := 9; WriteLn(CP[2], Self.D[2]); Self.D[2] := 4; Self.E[1] := 6; WriteLn(D[2], D[1]); M := F; W := F; F.Free; end;
var u: TU;
begin u := TU.Create; u.Go; u.Free; end.
