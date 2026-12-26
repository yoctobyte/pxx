{ Fields that point at integers, enums, sets, short strings, functions, matrices. }
{$mode objfpc}{$H+}
type
  PB = ^TB; PW = ^TW; PE = ^TE; PST = ^TST; PSS = ^TSS; PI6 = ^TI6; PF = ^TF;
  TR = record B: PB; W: PW; E: PE; S: PST; C: PSS; I: PI6; F: PF; K: array[0..1] of PSS; end;
  TB = array[1..5] of Int64; TW = Word; TE = (e0, e1, e2); TST = set of TE; TSS = string[10]; TI6 = Int64; TF = function(a: Integer): Integer;
  PM = ^TM; TM = array[0..2, 0..3] of Word; TH = record M: PM; end;
function Dbl(a: Integer): Integer; begin Result := a * 2; end;
var r: TR; b: TB; w: array[0..2] of Word; e: TE; st: TST; ss: array[0..1] of TSS; i6: Int64; f: TF; i, j: Integer; m: TM; h: TH;
begin
  for i := 1 to 5 do b[i] := i; w[0] := 1; w[1] := 2; e := e2; st := [e1]; ss[0] := 'abcdefghij'; ss[1] := 'xyz'; i6 := Int64(5) shl 40; f := @Dbl;
  r.B := @b; r.W := @w; r.E := @e; r.S := @st; r.C := @ss; r.I := @i6; r.F := @f; r.K[1] := @ss[1];
  WriteLn(r.B^[4], ' ', High(r.B^), Low(r.B^), ' ', SizeOf(r.B^), ' ', r.W^, ' ', r.W[1], ' ', Ord(r.E^), ' ', e1 in r.S^, ' ', r.C^, ' ', r.C[1], ' ', r.I^, ' ', 4, ' ', r.K[1]^);
  WriteLn(SizeOf(r.W^), SizeOf(r.I^), SizeOf(r.C^)); Inc(r.W); WriteLn(r.W^); r.I^ := -1; WriteLn(i6); r.C^ := 'q'; WriteLn(ss[0], Length(r.C^));
  for i := 0 to 2 do for j := 0 to 3 do m[i, j] := i * 10 + j; h.M := @m; WriteLn(h.M^[1, 2], h.M^[2][3]); for i in r.B^ do Write(i); WriteLn;
end.
