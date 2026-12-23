program test_p_array_of_pointers_element_index;
{ P[k][i] over an array of typed pointers indexes the POINTEE, not the array:
  bug-p-indexing-an-array-of-pointers-element-indexes-the-array }
type TRow = array[0..3] of PByte;
var
  P: array[0..3] of PByte; buf: array[0..15] of Byte; k, i: Integer;
  M: array[0..1, 0..1] of PByte; MM: array[0..1] of TRow;
  D: array[0..1] of array of Integer;
  S: array[0..1] of PChar; W: array[0..1] of PInteger; ints: array[0..3] of Integer;
  s1: AnsiString; q: PByte;
begin
  for i := 0 to 15 do buf[i] := 0;
  P[0] := @buf[0]; P[1] := @buf[4]; P[2] := @buf[8]; P[3] := @buf[12];
  k := 1; i := 2;
  P[k][i] := 77; P[2][1] := 55; P[k][i+1] := 22;
  WriteLn(buf[6], ' ', buf[9], ' ', buf[7], ' ', P[1] = @buf[4], ' ', P[3] = @buf[12]);
  WriteLn(P[k][i], ' ', P[2][1]);
  M[1][0] := @buf[1]; M[0, 1] := @buf[2]; WriteLn(M[1][0] = @buf[1], ' ', M[0][1] = @buf[2], ' ', M[1][0][0]);
  MM[1][2] := @buf[3]; MM[1][2][0] := 99; WriteLn(buf[3]);
  SetLength(D[1], 3); D[1][2] := 42; WriteLn(D[1][2]);
  s1 := 'hello'; S[1] := PChar(s1); WriteLn(S[1][1], S[1][4]);
  ints[2] := 1234; W[0] := @ints[0]; W[0][2] := W[0][2] + 1; WriteLn(ints[2]);
  (P[k])[i] := 66; q := @buf[0]; (q)[1] := 67; WriteLn(buf[6], ' ', (P[k])[i], ' ', buf[1], ' ', P[3] = @buf[12]);
end.
