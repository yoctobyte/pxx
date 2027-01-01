program test_stores_to_short_string_parameters; {$mode objfpc}{$H+}
var kase: Integer;
type S20 = string[20]; S5 = string[5]; TC3 = array[0..2] of Char; R = record a: S20; end;
procedure p0(a: S20); begin a := 'q'; writeln(a); end; procedure p1(a: S20); begin a := 'qq'; writeln(a); end; procedure p2(a: S20); begin a[1] := 'z'; writeln(a); end; procedure p3(a: S20; b: S5); begin b := 'qq'; writeln(a, b); b := a; writeln(b); end;
procedure p4(a: S5); begin a := 'qqqqqqq'; writeln(a); end; procedure p5(a: ShortString); begin a := 'qq'; writeln(a); end; procedure p6(i: Integer; a: S20); begin a := 'qq'; writeln(a, i); end; procedure p7(a: S20); var z: S20; begin z := a; a := z; writeln(a); end; procedure p8(a: S20); begin a := a + 'k'; writeln(a); end; procedure p9(const a: S20; var b: S20); begin b := a; writeln(b); end;
procedure pa(a: S20); procedure n; begin a := 'nest'; a := a + 'ed'; end; begin n; writeln(a); end; procedure pb(a: S20; s: string); begin a := s; s := a; writeln(a, s); end; procedure pc(a: S20; c: Char); begin a := c; writeln(a); str(5, a); writeln(a); setlength(a, 1); insert('i', a, 1); delete(a, 1, 1); writeln(a); end;
procedure pd(a: S20; b: S20); var t: S20; begin t := a; a := b; b := t; writeln(a, b); end; function pe(a: S20): S20; begin a := 'r' + a; result := a; end; procedure pf(a: array of S5); begin a[0] := 'of'; writeln(a[0]); end; function f: S20; begin result := 'utt'; end; function f5: S5; begin result := 'hij'; end;
var z: S20; c: TC3; b: Boolean; q: R; ch: Char; x: array[0..1] of S5;
procedure main;
begin z := 'abc'; q.a := 'abd'; c := 'hik'; ch := 'i'; x[0] := 'x0'; case kase of 0: p0(z); 1: p1(z); 2: p2(z); 3: p3(z, 'x'); 4: p4(z); 5: p5(z); 6: p6(4, z); 7: p7(z); 8: p8(z); 9: p9('hh', z); 10: pa(z); 11: pb(z, 'man'); 12: pc(z, 'c'); 13: pd(z, 'two'); 14: writeln(pe(z), pe(pe(f))); 15: pf([z, 'k']); 16: pf(x);
17: writeln(f < c, f5 < c, c < f5, f5 = c, c = f5, f5 <> c, f5 + c, c + f5); 18: writeln(f5 < ch, ch < f5, ch <= f5, f5 > 'h', 'h' < f5, 'h' = f5, f5 >= 'i'); 19: begin z := c; q.a := c; x[1] := c; writeln(z, q.a, x[1]); end; 20: begin if f5 < 'i' then writeln('lt'); while f5 > 'i' do halt(1); b := not (f5 < 'i'); writeln(b); end; 21: begin p1(f); p1(f5); p8(f); p8(f5 + 'm'); p8(ch); end; end; writeln(z); end;
begin for kase := 0 to 21 do main; end.
