{ Comparisons, in, Trunc, Round, Abs, Sqr, Odd, Length in constants and case labels. }
program ce1;
{$mode objfpc}{$H+}
uses SysUtils, Math;
const
  Ver = '3.1'; Major = 3; Eps = 1e-6; Big = 2.5e3; IsNew = (Major > 2) and (Ver <> '2.0'); IsOld = Ver < '3'; Half = 1 / 2; H2 = Abs(-Half) * 4; Sq = Sqr(1.5) + Sqr(2); TwoPi = 2 * Pi; Deg = Pi / 180;
  N1 = Trunc(Big / 7) mod 10; N2 = Round(TwoPi) + Length(Ver); Tl = Length('abc' + Ver); Od = Odd(Major); Vow = 'e' in ['a', 'e', 'i']; Digits = ['0'..'9']; InD = '5' in Digits; NotD = not ('x' in Digits); Small = (Eps < 1e-3) = True; Cmp = 'abc' = 'ab' + 'c'; Sm: Single = Half + 1; Dd: Double = Major; Bo: Boolean = Eps > 1; Ar: array[0..Trunc(Half * 6)] of Integer = (1, 2, 3, Round(3.7)); Rt = Sqrt(2.0) * Sqrt(2.0); Fr = Frac(2.75); In1 = Int(-2.75); Neg = -Eps; Mx = 7 div 2 + Trunc(1.9); Ps: array[Boolean] of string[3] = ('no', 'yes'); W = 10; Mask = (1 shl W) - 1; Flag = Mask and $F0 = $F0; Cc = Chr(Ord('A') + 2); Ls = 'x' + Cc; Le = Ls + #13#10; Empty = ''; IsE = Empty = '';
  {$if Major > 2} Cond = 'new'; {$else} Cond = 'old'; {$endif}
type TB = array[1..Length(Ver)] of Char; TS = 1..Round(2.6); TE = (a, b, c); const Es = [a, c]; HasB = b in Es; Nx = Succ(a) = b; Lb = Low(TB); Hb = High(TB) * 2;
var x: Double; t: TB; s: TS; procedure P(d: Double = Half * 2; n: Integer = Trunc(TwoPi); const z: string = Ver + '!'; q: Boolean = Major = 3); begin WriteLn(d:0:2, n, z, q); end;
begin
  WriteLn(IsNew, IsOld, Half:0:2, H2:0:2, Sq:0:3, TwoPi:0:5, Deg:0:5); WriteLn(N1, ' ', N2, ' ', Tl, Od, Vow, InD, NotD, Small, Cmp); WriteLn(Sm:0:2, Dd:0:1, Bo, Ar[3], High(Ar), Rt:0:4, Fr:0:2, In1:0:1, Neg:0:7, Mx); WriteLn(Ps[Major = 3], Mask, Flag, Cc, Ls, Length(Le), IsE, Cond); WriteLn(SizeOf(t), High(TS), HasB, Nx, Lb, Hb, High(s)); P; P(2, 3); x := TwoPi; case Trunc(x) of Trunc(TwoPi): WriteLn('case'); end; case Length(Ver) + 63 of Ord('A') + 1: WriteLn('B'); Ord('B') - 1..Ord('A'): WriteLn('A'); Sqr(3), Abs(-7): WriteLn('n'); end; 
end.
