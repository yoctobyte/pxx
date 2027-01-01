program test_short_string_defaults_in_every_spelling_of_a_call; {$mode objfpc}{$H+}
var kase: Integer;
type S5 = string[5];
type T = class procedure m(const e: S5 = 'mm'); virtual; procedure n(a: Integer; e: S5 = 'nn'; const f: ShortString = 'ff'); procedure c(const e: S5 = 'call'); procedure i(const e: Integer = 4); procedure z(const e: string = 'zz'); end;
procedure T.m(const e: S5 = 'mm'); begin writeln(e); end;
procedure T.n(a: Integer; e: S5; const f: ShortString); begin writeln(a, e, length(e), f, length(f)); end;
procedure T.c(const e: S5); begin writeln(e, length(e)); i; z; m; n(3); end;
procedure T.i(const e: Integer); begin writeln(e); end; procedure T.z(const e: string); begin writeln(e); end;
procedure p(a: Integer; const e: S5 = 'abcdefgh'; f: S5 = 'abcdefgh'; g: ShortString = 'sh'); begin writeln(a, e, f, length(f), g); f := 'x'; g := g + 'y'; end;
var o: T;
procedure main;
begin o := T.Create; case kase of 0: o.i; 1: o.z; 2: o.m('q'); 3: o.m; 4: o.m(); 5: o.n(1); 6: o.n(1, 'k'); 7: o.c; 8: with o do m; 9: with o do n(2); 10: p(1); 11: begin p(2, 'x'); p(2, 'y', 'z'); p(3); end; 12: with T.Create do begin m('e'); free; end; end; end;
begin for kase := 0 to 12 do main; end.
