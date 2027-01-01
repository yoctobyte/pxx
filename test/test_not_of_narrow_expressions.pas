program test_not_of_narrow_expressions; var w, v: Word; b, c: Byte; l: LongWord; i: Integer; s: SmallInt; sh: ShortInt; q: QWord;
begin w := 300; v := 7; b := 5; c := 9; l := 70000; i := 3; s := 4; sh := 2; q := 1;
writeln(not (w or v), ' ', not (w or 7), ' ', not (w and 7), ' ', not (b or c), ' ', not (b or 1), ' ', not (b and w), ' ', not (b or w), ' ', not (l or b), ' ', not (l or 1), ' ', not (w xor 1), ' ', not (b and 1), ' ', not (b and 300), ' ', not (w and $ffff), ' ', not (w and b and 1));
writeln(not (w and s), ' ', not (b and sh), ' ', not (l and i), ' ', not (w or s), ' ', not (s or 1), ' ', not (w shr 1), ' ', not (b shl 1), ' ', not (l shr 1), ' ', not (w div 2), ' ', not (b mod 3), ' ', not (b + c), ' ', not (w - 1), ' ', not (l * 1), ' ', not -w, ' ', not (i or 1), ' ', not (q or 1), ' ', not (q and i));
writeln(not ((w shr 1) and 7), ' ', not ((w shr 1) or 1), ' ', not ((l shr 1) xor w), ' ', not ((l shr 1) + 1), ' ', -(w or v), ' ', -(b and 1)); 
w := not (w or 1); b := not (b or 1); writeln(w, ' ', b); i := not (w or v); writeln(i); i := not (b or c); writeln(i); i := not ((w shr 1) and 7); writeln(i); end.
