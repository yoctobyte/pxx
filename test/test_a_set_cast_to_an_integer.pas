{ Integer(aSet), LongWord(aSet) and TSet(i) carry the bits. }
{$mode objfpc}
type TSuit = (Clubs, Diamonds, Hearts, Spades); TS = set of TSuit; TB = set of 0..31;
var s: TS; b: TB; i: Integer; r: record F: TS; end; a: array[0..1] of TB; l: LongWord; p: ^TS;
function G: TS; begin G := [Hearts]; end; procedure Q(x: Integer); begin WriteLn('q', x); end;
begin i := 5; s := TS(i); WriteLn(Clubs in s, Diamonds in s, Hearts in s, Spades in s); l := $80000001; b := TB(l); WriteLn(0 in b, 1 in b, 31 in b); r.F := [Spades]; WriteLn(Integer(r.F)); a[1] := [3, 4]; WriteLn(LongInt(a[1])); p := @s; Inc(i, Integer(p^)); WriteLn(i); WriteLn(Integer(G)); Q(LongInt(s)); WriteLn(LongInt(s + [Spades])); if LongWord(b) = l then WriteLn('ok'); case Integer(r.F) of 8: WriteLn('eight'); end; WriteLn(Int64(LongWord(b))); WriteLn(LongInt(TB([1, 2]))); end.
