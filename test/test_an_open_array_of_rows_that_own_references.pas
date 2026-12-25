{ An open array parameter of rows of strings or records: arrays, slices, lists, one row. }
{$mode objfpc}{$H+}
type TS = array[0..1] of string; TA = array of string; TW = array[1..2] of TA; TI = array[0..2] of Integer; TRec = record s: string; n: Integer; end; TRR = array[0..1] of TRec;
  TDS = array of TS;
procedure C(const a: array of TS); var i: Integer; begin Write(High(a), ':'); for i := 0 to High(a) do Write(a[i][0], a[i, 1], ' '); WriteLn; end;
procedure V(a: array of TS); begin a[0][1] := 'changed'; a[1] := a[0]; WriteLn(a[0][1], a[1][1], Length(a)); end;
procedure R(var a: array of TS); begin a[High(a)][0] := 'var' + a[0][1]; a[0] := a[High(a)]; end;
procedure W(const a: array of TW); var i: Integer; begin for i := 0 to High(a) do Write(Length(a[i][1]), Length(a[i][2]), ' '); WriteLn; end;
procedure Q(var a: array of TRR); begin a[1][1].s := a[0][0].s + '!'; a[1][1].n := 5; a[0] := a[1]; end;
procedure N(const a: array of TI); begin WriteLn(High(a), a[1][2]); end;
var s: array[0..2] of TS; d: TDS; w1: array[0..1] of TW; r1: array[3..4] of TRR; i, j: Integer; t2: array[0..1, 0..1] of string; x: TS;
begin
  for i := 0 to 2 do for j := 0 to 1 do s[i][j] := Chr(97 + i) + Chr(48 + j);
  C(s); V(s); C(s); R(s); C(s);
  SetLength(d, 2); d[0] := s[1]; d[1] := s[2]; C(d); V(d); R(d); C(d);
  t2[0, 0] := 'p'; t2[1, 1] := 'q'; C(t2); C([s[0], s[1]]); x := s[0]; C([x]);
  SetLength(w1[0][1], 2); SetLength(w1[1][2], 3); W(w1);
  r1[3][0].s := 'rec'; Q(r1); WriteLn(r1[4][1].s, r1[3][1].n, r1[3][1].s);
  C(Copy(d, 1, 1)); C(s[1..2]);
end.
