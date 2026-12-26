{ Two and three dimensions, named row types, a var table. }
{$mode objfpc}{$H+}
type T = record n: Integer; s: string; end; TE = (a, b); T2 = array[TE, 0..1] of T; TR = array[0..1] of T; TV = record x, y: Byte; end;
const A1: array[0..1, 0..1] of TV = (((x: 1; y: 2), (x: 3; y: 4)), ((x: 5; y: 6), (x: 7; y: 8))); A2: array[TE, 0..1] of T = (((n: 1; s: 'p'), (n: 2; s: 'q')), ((n: 3; s: 'r'), (n: 4; s: 't'))); A3: T2 = (((n: 1; s: 'p'), (n: 2; s: 'q')), ((n: 3; s: 'r'), (n: 4; s: 'u'))); A4: array[0..1] of TR = (((n: 1; s: 'p'), (n: 2; s: 'q')), ((n: 3; s: 'r'), (n: 4; s: 'v'))); A5: array[0..1, 0..0, 0..1] of TV = ((((x: 1; y: 2), (x: 3; y: 4))), (((x: 5; y: 6), (x: 7; y: 9))));
var V1: array[0..1, 0..1] of T = (((n: 1; s: 'p'), (n: 2; s: 'q')), ((n: 3; s: 'r'), (n: 4; s: 'w')));
begin WriteLn(A1[1, 0].x, A1[1][1].y, A2[b, 1].s, A2[a][1].n, A3[b, 1].s, A3[a, 1].s, A4[1][1].s, A4[0, 1].n, A5[1, 0, 1].y, A5[0][0][1].x, V1[1, 1].s, V1[0, 1].n); V1[1, 0] := A2[b, 0]; WriteLn(V1[1, 0].s); end.
