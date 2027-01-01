program test_for_in_while_its_container_changes; {$mode objfpc}{$H+} var kase: Integer; type S7 = string[7]; TS = set of 1..9; R = record s: string; ss: S7; st: TS; d: array of Integer; end; PR = ^R; TT = class s: string; d: array of Integer; st: TS; procedure go; end;
var s: string; ss: S7; c: Char; da: array of Integer; i, n: Integer; a: array[0..2] of Integer; st: TS; x: R; p: PR; o: TT; cs: set of Char; ds: array of string; t: string;
procedure grow; begin s := s + '+'; include(st, 9); setlength(da, length(da) + 1); x.s := x.s + '-'; end;
procedure TT.go; var c: Char; i, n: Integer; begin for c in s do begin write(c); if length(s) < 20 then s := s + c; end; writeln(' ', s); n := 0; for i in d do begin write(i, ' '); inc(n); if n < 9 then setlength(d, length(d) + 1); end; writeln(length(d)); for i in st do begin write(i, ' '); st := [9]; end; writeln; end;
procedure loc(s: string; const k: S7); var c, e: Char; l: string; n: Integer; procedure nes; begin l := l + '*'; end; begin l := s; for c in l do begin write(c); nes; end; writeln(' ', l); for c in s do for e in s do begin write(c, e, ' '); s := s + 'q'; end; writeln(s); for c in k do write(c); n := 0; for c in 'lit' do begin inc(n); if c = 'i' then continue; write(c); end; writeln(n); end;
procedure main;
begin case kase of
 0: begin s := 'abc'; for c in s do begin write(c); if length(s) < 9 then s := s + 'x'; end; writeln(' ', s); s := 'abcd'; for c in s do begin write(c); s[3] := 'Z'; end; writeln(' ', s); end;
 1: begin ss := 'abc'; for c in ss do begin write(c); ss := ss + 'x'; end; writeln(' ', ss); ss := 'abcd'; for c in ss do begin write(c); ss[3] := 'Z'; end; writeln(' ', ss); end;
 2: begin setlength(da, 3); for i := 0 to 2 do da[i] := i; n := 0; for i in da do begin write(i, ' '); inc(n); if n < 9 then begin setlength(da, length(da) + 1); da[high(da)] := 7; end; end; writeln(n, ' ', length(da)); end;
 3: begin setlength(da, 3); n := 0; for i in da do begin write(i, ' '); da[2] := 9; end; writeln; for i := 0 to 2 do a[i] := i; for i in a do begin write(i, ' '); a[2] := 9; end; writeln; end;
 4: begin st := [1, 3]; for i in st do begin write(i, ' '); include(st, 5); exclude(st, 3); end; writeln; for i in st do begin write(i, ' '); st := []; end; writeln; end;
 5: begin s := 'xy'; st := [2, 4]; setlength(da, 2); x.s := 'ab'; for c in s do begin write(c); grow; end; for i in st do begin write(i); grow; end; for i in da do begin write(i); grow; end; for c in x.s do begin write(c); grow; end; writeln(s, x.s, length(da)); end;
 6: begin x.s := 'abc'; x.ss := 'def'; x.st := [1, 2]; p := @x; for c in x.s do begin write(c); x.s := x.s + c; end; for c in p^.ss do begin write(c); p^.ss := 'zzz'; end; for i in p^.st do begin write(i); p^.st := [3, 4]; end; writeln(x.s, x.ss); end;
 7: begin o := TT.Create; o.s := 'hey'; setlength(o.d, 2); o.st := [1, 2]; o.go; for c in o.s do begin write(c); o.s := ''; end; writeln('|', o.s); end;
 8: loc('ab', 'key');
 9: begin setlength(ds, 2); ds[0] := 'pq'; ds[1] := 'r'; for t in ds do begin write(t, ' '); ds[1] := 'changed'; end; writeln; for c in ds[1] do begin write(c); ds[1] := 'zz'; end; writeln; n := 0; for i := 1 to 50000 do for c in ds[0] do begin inc(n, ord(c)); ds[1] := ds[0] + c; end; writeln(n, ' ', ds[1]); end;
 10: begin cs := ['a'..'c']; for c in cs do begin write(c); cs := cs + [succ(c), 'z']; end; for c in cs do write(c); writeln; s := 'abcabc'; for c in s do begin if c = 'b' then continue; if c = 'c' then break; write(c); s := ''; end; writeln(s, '|'); end;
 end; end;
begin for kase := 0 to 10 do main; end.
