program test_signs_of_div_mod_and_shr; {$mode objfpc} uses sysutils;
var kase: Integer;
var q: QWord; i, k: Integer; s: SmallInt; w, w2: Word; l, l2: LongWord; n: Int64; b, b2: Byte; d: Double; c: Char; u: PtrUInt; r: record w: Word; l: LongWord; end; a: array[0..1] of Byte;
procedure p(x: Boolean); begin write(ord(x), ' '); end;
procedure main;
begin q := QWord(-5); i := -3; s := -7; w := 65535; w2 := 4; l := 4000000000; l2 := 4; n := 5; b := 200; b2 := 4; c := 'z'; u := 9; r.w := 7; r.l := 9; a[0] := 7; a[1] := 2; k := 2;
  case kase of
0: begin writeln(l div 16, ' ', l div 3, ' ', l mod 7, ' ', l mod 16, ' ', l div l2, ' ', w div 16, ' ', w div 10, ' ', b div 8, ' ', b mod 10, ' ', l div 4000000000, ' ', 4000000000 div l2, ' ', l div i, ' ', w div s, ' ', w mod s, ' ', q div 10, ' ', q mod 10, ' ', q div l2, ' ', q div w, ' ', 7 div b2, ' ', 1000 div w2, ' ', 1000 mod w2, ' ', ord(c) div 10, ' ', ord(c) mod 10); end;
1: begin writeln(-(w div w2), ' ', -(l shr 1), ' ', -(w shr 1), ' ', -(b shl 1), ' ', abs(i * (w div w2)), ' ', i * (w shr 1), ' ', i * (b shl 1), ' ', i + (w shr 1), ' ', (w shr 1) - w, ' ', (w shr 1) - 40000, ' ', 5 - (b shr 1), ' ', 5 - (b shr k), ' ', i * (l shr 4), ' ', i * (w and 7), ' ', i * (w and w2)); end;
2: begin p(q > (l shr 1)); p(q > (w shr 1)); p((w shr 1) < q); p(q > (l div 2)); p((w shr 1) > i); p(i < (b shl 1)); p((l shr 1) >= n); p((l shr 1) > -1); p((l shr 1) = i); p((l shr 1) = 2000000000); p((w and $ff) > i); p((l and $ffff0000) > i); p((l mod 10) >= i); p(c > 'a'); p((q shr 1) > i); p((r.w div 2) - 5 < 0); p((a[0] mod a[1]) - 2 < 0); p((a[0] shr a[1]) - 2 < 0); writeln; end;
3: begin d := i * (w div 2); write(d:0:1, ' '); d := (w shr 1) * i; write(d:0:1, ' '); d := (b mod 7) - 10; write(d:0:1, ' '); n := (w shr 1) - w; write(n, ' '); i := (w shr 1) - w; write(i, ' ', (w shr 1) - w, ' ', inttostr((w div 2) - w), ' ', format('%d %d', [(w div 2) - w, i * (w mod 9)]), ' ', (l div 2) * (l div 2), ' ', (l shr 1) * (l shr 1), ' ', (l shr 1) + l, ' ', (l shr 1) xor l, ' ', (l and $ff00ff00) shr 8, ' ', ((l shr 24) and $ff) - 255); writeln; end;
4: begin for i := (b mod 7) - 5 to (b shr 6) - 1 do write(i, ' '); k := 0; while (k div 2) - 3 < 0 do inc(k); write(k, ' '); w := 0; while (w div 2) - 3 < 0 do inc(w); write(w, ' '); w := 0; while (w shr 1) - 3 < 0 do inc(w); write(w, ' '); if (w mod 4) - 3 in [0..5] then write('in'); case (w div 2) - 5 of -2: write('m2'); else write('el'); end; writeln; end;
5: begin writeln((w shr 1) mod 10 - 9, ' ', (w shr 1) div 1000 - 99, ' ', (w div 10) mod 10 - 9, ' ', (l shr 1) div i, ' ', i div (w shr 12), ' ', i mod (w shr 14), ' ', (b shl 2) div i, ' ', (w shr 1) div (b shr 1) - 1000, ' ', ((l shr 2) shr 2) - l, ' ', (w shr 1 + 1), ' ', w shr 1 - 1, ' ', i - w div 2, ' ', w div 2 - w mod 7 * 20000); end;
end;
end;
begin
  for kase := 0 to 5 do main;
end.
