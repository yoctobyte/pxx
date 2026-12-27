{ 0.299 * (1 shl 16) }
{$mode objfpc}{$H+}
const SB = 16; A = Round(0.29900 * (1 shl SB)); B = LongInt(Round(1.402 * (LongInt(1) shl SB))); C = (7 div 2) * 1.5; D = 2.5 * (17 mod 5) + (1 shl 3); E = (256 shr 2) * 0.5; F = 1.0 / (3 and 2); G = Trunc((1 shl 4) / 3); H = (1 shl 2) + 0.5;
begin WriteLn(A, ' ', B, ' ', C:0:2, ' ', D:0:2, ' ', E:0:2, ' ', F:0:2, ' ', G, ' ', H:0:2); end.
