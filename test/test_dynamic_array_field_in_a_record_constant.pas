{$mode objfpc}{$H+}
type R = record n: Integer; e: array of Integer; s: array of string; end;
var a: R = (n: 5; e: (1, 2, 3); s: ('a', 'bc'));
    b: array[0..1] of R = ((n: 1; e: (4, 5); s: nil), (n: 2; e: nil; s: ('zz')));
const c: R = (n: 7; e: (9); s: ('x', 'y'));
procedure L; var z: R = (n: 6; e: (7, 8); s: ('l')); begin WriteLn(z.n, z.e[1], Length(z.e), z.s[0]); SetLength(z.e, 5); end;
begin WriteLn(a.n, a.e[2], a.s[1], Length(a.e)); WriteLn(b[0].e[1], Length(b[0].s), Length(b[1].e), b[1].s[0]); WriteLn(c.e[0], c.s[1]); L; L; end.
