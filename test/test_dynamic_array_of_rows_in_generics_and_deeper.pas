{$mode objfpc}{$H+}{$modeswitch arrayoperators}
type TRow = array[0..2] of LongInt; TDR = array of TRow; TSR = array[1..2] of string; TDS = array of TSR; TW = array[0..1] of TDR; TDD = array of TDR;
type generic G<T> = class a: array of array[0..1] of T; procedure P(x: T); end; TGS = specialize G<string>; TGI = specialize G<Integer>;
 TA = array of array of array[1..2] of Byte; TB = array of array[0..1, 0..2] of string[5]; TC = array[0..1] of array of array[0..1] of Double;
 TE = (e1, e2); TER = array of array[TE] of Char;
procedure G.P(x: T); begin SetLength(a, Length(a) + 1); a[High(a)][1] := x; WriteLn(a[High(a)][1], Length(a)); end;
var s: TGS; i: TGI; a: TA; b: TB; c: TC; e: TER; ch: Char; z: array of array[0..1, 0..1] of string;
begin s := TGS.Create; s.P('x'); s.P('y'); i := TGI.Create; i.P(4); SetLength(a, 2, 2); a[1][1][2] := 200; WriteLn(a[1][1][2], SizeOf(a[0][0])); SetLength(b, 2); b[1][1][2] := 'hello'; b[1][0, 2] := 'x'; b[1, 1, 0] := 'w'; WriteLn(b[1][1][2], b[1, 0, 2], b[1][1, 0], SizeOf(b[0])); SetLength(c[1], 1); c[1][0][1] := 1.5; WriteLn(c[1][0][1]:0:1); SetLength(e, 1); e[0][e1] := 'a'; e[0][e2] := 'b'; for ch in e[0] do Write(ch); WriteLn(e[0]); SetLength(z, 2); z[1][1][0] := 'zz'; WriteLn(z[1][1][0], z[1, 1, 0], Length(z[1]), Length(z[1][0])); end.
