{ PPChar(p)^ }
var a: array[0..2] of PChar; q: PPChar; p: Pointer;
begin a[0] := 'x'; a[1] := 'yy'; p := @a; q := PPChar(p); WriteLn(q[1], PPChar(p)^); Inc(q); WriteLn(q^); WriteLn(SizeOf(PPChar)); end.
