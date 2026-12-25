{ Not that of the last parameter. }
{$mode objfpc}{$H+}
type R = record V: Integer; end; PR = ^R; L = array[2..9] of PR; PL = ^L; D = array of Integer; PD = ^D; S5 = string[5]; PS = ^S5; PI = ^Integer; M = array[0..1, 0..2] of Integer; PM = ^M;
type TC = class procedure W(p: PL; q: PI; m: PM; n: Integer); end;
procedure A(p: PL; i: Integer); begin WriteLn(p^[i]^.V, ' ', High(p^), Low(p^)); end;
procedure B(p: PI; q: PL); begin WriteLn(p^, ' ', p[1], ' ', SizeOf(p^)); if q = nil then WriteLn('nil'); end;
procedure C(d: PD; s: PS; x: PM; k: PI); begin WriteLn(d^[1], Length(d^), ' ', Length(s^), s^, ' ', x^[1, 2], ' ', k^); s^ := 'abcdefgh'; end;
procedure TC.W(p: PL; q: PI; m: PM; n: Integer); begin WriteLn(p^[3]^.V, q^, m^[0, 1], n); end;
var x: R; a1: L; ar: array[0..1] of Integer = (4, 5); dd: D; s: S5; mm: M; o: TC;
begin x.V := 7; a1[3] := @x; A(@a1, 3); B(@ar[0], nil); SetLength(dd, 3); dd[1] := 8; s := 'hey'; mm[1, 2] := 6; mm[0, 1] := 3; C(@dd, @s, @mm, @ar[1]); WriteLn(s); o := TC.Create; o.W(@a1, @ar[1], @mm, 2); o.Free; end.
