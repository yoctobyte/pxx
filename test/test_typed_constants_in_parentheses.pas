{ const a: Integer = (3 * 3), concatenated texts }
{$mode objfpc}{$H+}
type TE = (e1, e2, e3); TS = set of TE;
const a: Integer = (3 * 3); c: string = ('a' + 'b'); d: Double = (1 / 4) + 1; p: Pointer = (nil); f: TE = (e2); g: TS = ([e1, e3]); q: ^Integer = (@a); ch: PChar = ('pc');
begin WriteLn(a, c, d:0:2, p = nil, f, e3 in g, q^, ch); end.
