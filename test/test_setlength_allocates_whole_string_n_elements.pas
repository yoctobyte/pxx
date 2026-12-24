{$mode objfpc}{$H+}
{ the block SetLength allocates holds every element: its neighbours are filled
  after it, and nothing of the array may change }
type TF = string[10]; TDF = array of TF; TDW = array of string[40];
var d: TDF; w: TDW; g: array[0..7] of Pointer; i: LongInt;
procedure Fill(size: LongInt);
var j: LongInt;
begin for j := 0 to 7 do begin GetMem(g[j], size); FillChar(g[j]^, size, 64); end; end;
begin
  SetLength(d, 3); for i := 0 to 2 do d[i] := '012345678' + Chr(48 + i); Fill(24);
  for i := 0 to 2 do WriteLn(d[i]);
  SetLength(w, 2); w[0] := 'first of the wide ones'; w[1] := 'second of the wide ones, all 40 of it 789'; Fill(16);
  WriteLn(w[0], '|', w[1]); for i := 0 to 7 do Write(PByte(g[i])^, ' '); WriteLn;
end.
