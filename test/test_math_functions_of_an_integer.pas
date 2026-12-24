uses Math;
var i: Integer; l: Int64; s: Single; d: Double; w: Word;
begin i := 7; l := 16777217; s := 0.7; d := 0.5; w := 3;
 WriteLn(Sqrt(i):0:12, ' ', Exp(i):0:9, ' ', Ln(i):0:12, ' ', Sin(i):0:12, ' ', Cos(i):0:12, ' ', Tan(i):0:12); WriteLn(ArcTan(i):0:12, ' ', Sinh(w):0:12, ' ', Cosh(w):0:12, ' ', Tanh(w):0:12, ' ', Log10(i):0:12, ' ', Log2(i):0:12);
 WriteLn(Hypot(i, w):0:12, ' ', Power(i, w):0:9, ' ', Power(d, w):0:12, ' ', Floor(l), ' ', Ceil(l)); WriteLn(Sin(s):0:12, ' ', Power(s, 2):0:12, ' ', ArcSin(s):0:12, ' ', Tan(s):0:12, ' ', Log10(s):0:12, ' ', Hypot(s, s):0:12); WriteLn(Abs(s):0:9, ' ', Abs(i), ' ', Abs(-l)); s := Sin(s); WriteLn(s:0:8); WriteLn(ArcTan2(i, w):0:12, LogN(i, w):0:12, IntPower(s, w):0:12, Max(s, i):0:3);
end.
