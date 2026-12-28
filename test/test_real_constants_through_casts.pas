{ TDateTime(1) / 24, Single(0.5) as constants; no unit used }
{$mode objfpc}{$H+}
const H = TDateTime(1) / 24; M = Double(2) * 3; S = Single(0.5); X = Extended(1) / 4; K = Integer(3.0 > 2.0); D2 = TDateTime(1); Q = -Double(1); Z = Int64(7) * 2; W: Double = TDateTime(1) / 48; A: array[0..1] of Double = (Double(1) / 2, 3);
begin WriteLn(H:0:6, M:0:1, S:0:1, X:0:2, K, D2:0:1, Q:0:1, Z, W:0:6, A[0]:0:1); end.
