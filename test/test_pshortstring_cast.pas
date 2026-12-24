var s: ShortString; p: Pointer; q: PShortString;
begin s := 'hello'; p := @s; q := @s; WriteLn(Length(PShortString(p)^), PShortString(p)^, PShortString(p)^[2]); WriteLn(q^, Length(q^), q^[2]); PShortString(p)^[1] := 'J'; WriteLn(s); PShortString(p)^ := 'abc'; WriteLn(s); end.
