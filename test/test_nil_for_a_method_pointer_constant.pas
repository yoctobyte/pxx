{ constants, fields, arrays, variables }
{$mode objfpc}{$H+}
type TF = function(x: Integer): Integer of object; TG = function(x: Integer): Integer; TN = procedure;
const F: TF = nil; G: TG = nil; N: TN = nil;
type TR = record A: TF; B: TG; end; const R: TR = (A: nil; B: nil); AF: array[0..1] of TF = (nil, nil);
var V: TF = nil; i: Integer;
type TC = class K: Integer; function H(x: Integer): Integer; end;
function TC.H(x: Integer): Integer; begin Result := x + K; end;
var c: TC;
procedure P; const L: TF = nil; begin WriteLn(Assigned(L)); L := @c.H; WriteLn(L(1)); end;
begin WriteLn(Assigned(F), Assigned(G), Assigned(N), Assigned(R.A), Assigned(AF[1]), Assigned(V)); c := TC.Create; c.K := 5; F := @c.H; WriteLn(F(2)); AF[1] := F; WriteLn(AF[1](3)); P; c.Free; end.
