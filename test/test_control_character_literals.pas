{ ^M, ^[, and mixed with quotes. }
{$mode objfpc}{$H+}
{ ^M beside pointers and pointer types }
const CR = ^M; Tab = ^I; Esc = ^[; Line = 'a'^I'b'^M^J; Ctl: set of Char = [^A..^Z, ^[]; Bel: Char = ^G; Both = #9^J'x';
type T = Integer; P = ^T; PP = ^P; R = record X: ^T; N: ^R; end; A = array[0..1] of ^T; F = function: P;
const Z = ^Z; type Q = ^A; var i, j: T; x: P; y: ^T; r1: R; ar: array[1..2] of ^T; c: Char; s: string; q1: Q; a1: A;
type FC = function(const a, b: T): Integer; Q2 = ^T; FV = procedure(var c: T); Q3 = ^T;
procedure K(var z: T); begin Inc(z); end; const W = ^W; var q2v: Q2; q3v: Q3;
function Kind(c: Char): string; begin case c of ^M, ^J: Kind := 'eol'; ^I: Kind := 'tab'; ^[: Kind := 'esc'; ^A..^F: Kind := 'low'; else Kind := 'other'; end; end;
function G: P; begin G := @i; end;
begin i := 5; j := 6; x := @i; y := @j; r1.X := x; r1.N := @r1; ar[1] := y; a1[1] := x; q1 := @a1; WriteLn(x^, y^, r1.X^, r1.N^.X^, ar[1]^, G^, q1^[1]^, x^*y^, (x)^+1); WriteLn(Ord(CR), Ord(Tab), Ord(Esc), Length(Line), Ord(Line[5]), Ord(Bel), Ord(Z), Length(Both), Ord(Both[2])); for c in [^C, ^I, ^M, ^[, 'z'] do Write(Kind(c), ' '); WriteLn; s := 'q'^I; s := s + ^M + ^J'r'; WriteLn(Length(s), Pos(^M, s)); if s[2] = ^I then WriteLn('t'); if (s[3] <> ^J) and (s[4] = ^J) then WriteLn('j'); c := ^h; WriteLn(Ord(c), ^M in Ctl, ' ' in Ctl); s := StringOfChar(^A, 3); WriteLn(Ord(s[3])); x^ := x^ - y^; WriteLn(i); q2v := @j; q3v := q2v; K(q3v^); WriteLn(q2v^, Ord(W)); end.
