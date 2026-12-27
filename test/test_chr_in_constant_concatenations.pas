{ Chr($7F) + text }
{$mode objfpc}{$H+}
const M = chr($7f) + 'ELF'; A = Chr(65) + Chr(66); B = 'x' + Chr(10 + 57); C: array[0..1] of string = (Chr(65) + 'q', 'z' + Chr(48)); D = #65 + 'b' + Chr(67) + 'd'; E: string[4] = Chr(49) + '2'; F = Chr(70);
begin WriteLn(Length(M), M[2], ' ', A, B, C[0], C[1], D, E, F, Ord(M[1])); end.
