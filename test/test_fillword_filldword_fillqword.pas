{ and the Index functions }
var w: array[0..5] of Word; d: array[0..5] of LongWord; q: array[0..2] of QWord; i: Integer;
begin FillWord(w, 5, $1234); FillDWord(d[1], 3, $DEADBEEF); FillQWord(q, 2, 77); for i := 0 to 5 do Write(w[i], ' ', d[i], ' '); WriteLn(q[0], q[1], q[2]);
 WriteLn(IndexWord(w, 6, 0), ' ', IndexDWord(d, 6, $DEADBEEF), ' ', IndexByte(w, 12, 0), ' ', CompareWord(w, w[1], 3), ' ', IndexChar('hello', 5, 'l')); end.
