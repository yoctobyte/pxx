program test_rows_of_pointers_copy;
type TA = array[0..2] of Pointer; TN = array[0..1] of TA; TR = record z: Byte; n: TN; end; TO1 = array[1..2] of TR;
var ar: TO1; r: TR; x: TN; m: array[0..1, 0..1] of TA; i: Integer;
begin
  i := 1; ar[2].n[1][2] := Pointer(9); ar[2].n[1][0] := Pointer(7); ar[1].n[0] := ar[2].n[1]; WriteLn(PtrUInt(ar[1].n[0][2]), PtrUInt(ar[1].n[0][0]));
  r.n[1] := ar[2].n[1]; WriteLn(PtrUInt(r.n[1][2])); x[0] := r.n[1]; WriteLn(PtrUInt(x[0][2])); x[i] := x[0]; WriteLn(PtrUInt(x[1][2])); ar[i].n[i] := x[i]; WriteLn(PtrUInt(ar[1].n[1][2])); m[1][0] := x[1]; WriteLn(PtrUInt(m[1][0][2])); m[0] := m[1]; WriteLn(PtrUInt(m[0][0][2]));
end.
