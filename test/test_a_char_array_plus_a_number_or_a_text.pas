{ Address or text, by the other operand. }
{$mode objfpc}{$H+}
type TR = record b: array[0..7] of Char; end; TE = (e0, e1); 
var r: TR; bf: array[0..9] of Char; s: string; c: Char; w: Word; p: PChar; e: TR;
begin r.b := 'ab'; bf := 'xy'; c := '!'; s := bf + c; Write(s, Length(s)); s := r.b + 'z' + c; Write(s); s := bf + r.b; WriteLn(s, Length(s)); if r.b = 'ab' then WriteLn('eq'); w := 1; p := r.b + w; WriteLn(p, (r.b + 1)^, (bf + w)[0]); p := bf + SizeOf(w); WriteLn(Ord(p^), p > bf, p - w = bf + 1); if (p <> bf) and (p <> nil) then WriteLn('ne'); s := string(bf) + string(r.b); WriteLn(s); end.
