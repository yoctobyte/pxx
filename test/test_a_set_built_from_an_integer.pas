{ TSet(i) as argument, operand and function result. }
{$mode objfpc}
type TS = set of (Clubs, Diamonds, Hearts, Spades); var s: TS; i: Integer; procedure P(const x: TS); begin WriteLn(Clubs in x, Hearts in x); end; function F(k: Integer): TS; begin F := TS(k); end;
begin for i := 0 to 5 do begin P(TS(i)); if Diamonds in TS(i) then WriteLn('d'); s := TS(i) + [Hearts]; WriteLn(Integer(s), Integer(F(i))); if TS(i) = [Clubs] then WriteLn('one'); end; i := Integer(s) shl 2; WriteLn(i, Integer([Clubs, Spades])); end.
