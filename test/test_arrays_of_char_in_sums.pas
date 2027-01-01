program test_arrays_of_char_in_sums; {$mode objfpc}{$H+} uses sysutils;
var kase: Integer; type S7 = string[7]; CA = array[0..9] of Char; CG = array[1..4] of Char; R = record n: Integer; f: CA; g: CG; end; PR = ^R; T = class f: CA; end; PCA = ^CA;
var x: R; p: PR; o: T; pc: PCA; a: array[0..1] of CA; b: array[0..1] of R; s: string; ss: S7; sh: ShortString; v: CA; w: WideString;
function f7(const q: string): S7; begin result := q; end; function fs(q: ShortString): ShortString; begin result := q; end; function fr: R; begin result := x; end; function fca: CA; begin result := x.f; end;
procedure c0; begin s := '<'; s := s + x.f; writeln(s, '|'); s := '<' + x.f; writeln(s, '|'); s := x.f + '>'; writeln(s, '|'); s := x.g + '>'; writeln(s, '|'); s := s + x.g; writeln(s, '|'); end;
procedure c1; begin s := '<'; s := s + p^.f; writeln(s, '|'); s := s + o.f + pc^; writeln(s, '|'); s := s + a[1] + b[1].f; writeln(s, '|'); s := v + s; writeln(s, '|'); s := s + v; writeln(s, '|'); end;
procedure c2; begin sh := '<'; sh := sh + x.f; writeln(sh, '|'); ss := ''; ss := ss + x.f + p^.g; writeln(ss, '|'); sh := x.f; writeln(sh, '|'); s := x.f; writeln(s, '|'); s := p^.f; writeln(s, '|', x.f = 'hello', x.f = s, x.f + 'x' = s + 'x', s = x.f, p^.f > 'hallo'); end;
procedure c3; begin s := copy(string(f7('hello world')), 3, 4); writeln(s, '|'); s := copy(f7('hello world'), 3, 4); writeln(s, '|'); s := copy(string(fs('hello world')), 3, 4); writeln(s, '|'); s := upcase(string(f7('hello'))); writeln(s, '|', length(string(f7('hel'))), pos('l', string(f7('hel')))); s := string(f7('abc')) + string(ss) + string(fs('xy')); writeln(s, '|'); s := copy(string(ss), 2, 3); writeln(s, '|', copy(string(sh), 2, 3)); w := f7('wide'); s := copy(string(f7(w)), 1, 9); writeln(s, '|'); end;
procedure c4; begin s := copy(x.f, 2, 3); writeln(s, '|'); s := copy(string(x.f), 2, 3); writeln(s, '|', length(string(x.f)), pos('l', x.f), ' ', upcase(string(p^.f))); w := x.f; writeln(w, '|'); w := w + x.f; writeln(w, '|'); s := inttostr(3) + x.f + inttostr(4) + o.f; writeln(s, '|'); s := 'a' + x.f + 'b'; writeln(s, '|'); if s + x.f = 'ahellobhello' then writeln('eq'); end;
procedure c5; begin s := '<'; s := s + fca; writeln(s, '|'); s := s + fr.f; writeln(s, '|'); s := fca; writeln(s, '|'); s := s + x.f + v; writeln(s, '|'); writeln('<' + x.f + '>', x.f, '<', p^.g); s := format('%s-%s', [x.f, p^.f]); writeln(s, '|'); s := concat(s, x.f, 'z'); writeln(s, '|'); insert(x.f, s, 2); writeln(s, '|'); end;
procedure main;
begin case kase of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; end;
end;
begin x.f := 'hello'; x.g := 'full'; x.n := 1; p := @x; o := T.Create; o.f := 'obj'; pc := @o.f; a[1] := 'arr'; b[1] := x; v := 'vv'; ss := 'short7'; sh := 'shortstr';
  for kase := 0 to 5 do main;
end.
