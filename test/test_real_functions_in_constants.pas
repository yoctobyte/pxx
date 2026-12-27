{ ln, exp, sin, cos, arctan }
{$mode objfpc}
const L10 = ln(10); E1 = exp(1); S = sqrt(2.0); T = arctan(1) * 4; U = sin(0.5) + cos(0.5); D = 1 / ln(2); I = Trunc(ln(1000));  A = Abs(-2.5); Q = Sqr(1.5); F = Frac(2.75); G = Int(2.75); R = Round(2.6);
procedure P; const M = ln(2) * 3; K: Double = ln(5); begin WriteLn(M:0:10, ' ', K:0:10); end;
begin WriteLn(L10:0:12, ' ', E1:0:12, ' ', S:0:12, ' ', T:0:12, ' ', U:0:12, ' ', D:0:12, ' ', I, ' ', A:0:2, ' ', Q:0:2, ' ', F:0:2, ' ', G:0:2, ' ', R); P; end.
