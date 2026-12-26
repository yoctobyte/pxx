{ sLineBreak and LineEnding in constants }
{$mode objfpc}{$H+}
const A = 'x' + sLineBreak + 'y'; B = LineEnding + 'q'; C = sLineBreak; M = 5;
procedure P; const S = 'a' + sLineBreak + 'b'; T: string = 'c' + LineEnding + S; begin WriteLn(S, T, Length(S), Length(T)); end;
begin WriteLn(A, B, C, Length(A), Length(B), Length(C)); P; end.
