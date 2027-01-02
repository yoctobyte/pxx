program test_qword_constants_below_zero;
{$mode objfpc}
const Q = QWord(1); N = QWord(1) - 2; P = High(QWord) - 1; R = QWord(3) + -4; U = High(QWord);
var a: QWord = 1;
begin writeln(N, ' ', P, ' ', R, ' ', QWord(1) - 2, ' ', a - 2, ' ', U - 1, ' ', Q + -4, ' ', U div 2, ' ', U shr 1, ' ', U mod 10); if Q - 2 < 0 then writeln('neg'); end.
