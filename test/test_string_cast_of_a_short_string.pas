program test_string_cast_of_a_short_string; {$mode objfpc}{$H+} var kase: Integer; type S7 = string[7]; var s: string; ss: S7; sh: ShortString; p: ^S7; r: record f: S7; end; a: array[0..1] of S7;
function f7(const q: string): S7; begin result := q; end; function id(const q: string): string; begin result := q; end;
procedure main;
begin case kase of 0: s := 'x' + string(ss); 1: s := string(ss) + 'x'; 2: s := s + string(ss); 3: s := 'abc' + string(ss) + string(sh); 4: s := string(ss); 5: s := id(string(ss)) + string(r.f) + string(a[1]) + string(p^); 6: s := string(f7('q')) + 'z'; 7: s := 'z' + string(f7('q')); 8: s := string(f7('q')) + string(f7('w')); 9: s := 'a' + string(f7('q')) + string(f7('w')) + 'e'; 10: s := string(ss) + string(sh); 11: s := AnsiString(f7('q')) + AnsiString(ss); 12: s := id('a') + string(ss); 13: s := string(f7('abc')) + string(ss); 14: s := string(f7('abc')) + ss; 15: s := string(ss) + id('b') + string(sh); 16: if string(ss) + 'x' = string(f7('short7')) + 'x' then s := 'eq'; 17: begin s := id('k'); s := s + string(f7('w')) + string(ss); end; 18: s := id(string(ss) + string(sh)); end; writeln(s);
end;
begin ss := 'short7'; sh := 'sh'; r.f := 'rf'; a[1] := 'a1'; p := @ss;
  for kase := 0 to 18 do main;
end.
