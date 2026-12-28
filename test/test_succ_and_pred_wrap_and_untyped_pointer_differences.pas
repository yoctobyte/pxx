{ Pred of a Byte 0 is 255; p - u in bytes }
{$mode objfpc}{$H+}
var a: array[0..9] of Integer; p, q: PInteger; u: Pointer; pc: PChar; s: string; b: Byte; si: ShortInt; w: Word; i: Integer; l: LongWord; q8: QWord; sb: 3..9; sm: SmallInt; i6: Int64;
begin p := @a[4]; q := @a[1]; u := @a[1]; WriteLn(p - q, ' ', p - u, ' ', p - @a[0], ' ', u - Pointer(@a[0]), ' ', @a[5] - @a[2], ' ', p - PInteger(@a[0]));
s := 'hello'; pc := @s[3]; WriteLn(pc - @s[1], ' ', pc - PChar(s)); pc := PChar(s) + 2; WriteLn(pc - PChar(s));
b := 0; WriteLn(Pred(b), ' ', Succ(b)); b := 255; WriteLn(Succ(b), ' ', Pred(b)); i := Succ(b); WriteLn(i); si := -128; WriteLn(Pred(si)); si := 127; WriteLn(Succ(si)); w := 0; WriteLn(Pred(w)); w := 65535; WriteLn(Succ(w)); l := 0; WriteLn(Pred(l)); l := $FFFFFFFF; WriteLn(Succ(l)); i := MaxInt; WriteLn(Succ(i)); q8 := 0; WriteLn(Pred(q8)); sm := 32767; WriteLn(Succ(sm)); i6 := High(Int64); WriteLn(Succ(i6)); if Pred(b) = 254 then WriteLn('ok'); b := 0; if Pred(b) = 255 then WriteLn('w') else WriteLn('n'); a[Pred(1)] := 3; WriteLn(a[0]); end.
