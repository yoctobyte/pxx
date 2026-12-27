{ local and global arrays }
{$mode objfpc}
type PE = ^TE; TE = record a: SmallInt; b: Word; end; PL = ^LongInt;
procedure B(n: LongInt; f: PL; t: PE); begin WriteLn(n, ' ', f[1], ' ', t[1].b, ' ', t^.a); end;
type TA = array[0..3] of TE; var g: TA; q: array[0..2] of LongInt = (1, 2, 3); procedure R; var h: array[0..1] of TE; begin h[0].a := 7; h[1].b := 9; B(2, @q[0], h); B(1, q, @h[0]); end;
begin g[0].a := 3; g[1].b := 4; B(4, q, g); B(4, @q, @g); R; end.
