{ array elements, parameter defaults, own constants of the names }
{$mode objfpc}{$H+}
const A = 'x' + sLineBreak + 'y' + LineEnding + 'z'; B: string = 'q' + sLineBreak; D: array[0..1] of string = ('a' + LineEnding, sLineBreak + 'b');
procedure Q(const s: string = 'k' + sLineBreak + 'm'); begin Write(s, Length(s), ';'); end;
procedure R; const LineEnding = '<'; sLineBreak = '>'; X = LineEnding + 'i' + sLineBreak; begin WriteLn(X); end;
begin Q; WriteLn(A, B, D[0], D[1], Length(A + B)); R; end.
