{ (Nm: "one"; C: TB2; I: 5), global, local, nested, in arrays. }
{$mode delphi}
type TB = class function N: string; virtual; end; TBC = class of TB; TB2 = class(TB) function N: string; override; end;
  TR = record Nm: string; C: TBC; I: Integer; end; TN = record A: Integer; R: TR; end;
const R1: TR = (Nm: 'one'; C: TB2; I: 5); A1: array[0..1] of TR = ((Nm: 'a'; C: TB; I: 1), (Nm: 'b'; C: nil; I: 2)); N1: TN = (A: 3; R: (Nm: 'n'; C: TB2; I: 4));
var V1: TR = (Nm: 'v'; C: TB; I: 6);
function TB.N: string; begin Result := 'B'; end; function TB2.N: string; begin Result := 'B2'; end;
procedure P; const L: array[0..1] of TR = ((Nm: 'x'; C: TB2; I: 7), (Nm: 'y'; C: TB; I: 8)); L1: TR = (Nm: 'z'; C: TB2; I: 9); var i: Integer; begin for i := 0 to 1 do Write(L[i].Nm, L[i].C.ClassName, L[i].I, ' '); WriteLn(L1.C.ClassName, L1.I); end;
begin WriteLn(R1.Nm, R1.C.ClassName, R1.I, R1.C.Create.N); WriteLn(A1[0].C.ClassName, A1[1].C = nil, A1[1].I); WriteLn(N1.R.C.ClassName, N1.R.I, V1.C.ClassName, V1.I); P; end.
