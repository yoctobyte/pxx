{ var a: Integer = (3 * 3), concatenated texts }
{$mode objfpc}{$H+}
type TE = (e1, e2, e3); TS = set of TE; PI = ^Integer;
var a: Integer = (3 * 3); b: Integer = (3) * 3; c: string = ('a' + 'b'); d: Double = (1 / 4) + 1; e: Boolean = (1 < 2) and (2 < 3); p: Pointer = (nil); f: TE = (e2); g: TS = [e1, e3]; h: Char = ('x'); i: Byte = (Ord('a')) + 1; j: Int64 = (Int64(1) shl 40); k: PI = (@a); l: string = 'x' + 'y' + #10; m: Single = (-0.5); q: Boolean = (e1 = e2); ch: PChar = ('pc');
procedure T; var a: Integer = (3 * 3) - 1; c: string = ('a' + 'b') + 'c'; d: Double = (1 / 4) + 1; e: Boolean = (1 < 2) and (2 < 3); p: Pointer = (nil); f: TE = (e2); g: TS = [e1, e3]; h: Char = ('x'); k: PI = (@b); begin WriteLn(a); WriteLn(c); WriteLn(d:0:2, e, p = nil, f, e3 in g, h, k^); Inc(a); end;
begin T; T; WriteLn(a, b, c, d:0:2, e, p = nil, f, e3 in g, e2 in g, h, i, ' ', j, ' ', k^, Length(l), m:0:1, q, ch); end.
