program test_constants_written_as_casts;
{$mode objfpc}{$H+}
const A = Word(1); B = Byte(1); C = Int64(1); D = ShortInt(-1); E = LongWord(1); F = QWord(1); G = 1; H = 70000; I = 3000000000; J = 5000000000; K = -1; L = SmallInt(5); M = Cardinal(5) + 1; N = Byte(200) + Byte(100); O = 200; Q = Char(65); R = 'a'; S = 'ab'; T = #65#66; U = Single(1.5); V = Double(1.5); W = 1.5; X = not Word(1); Y = Word(7) div 2; Z = -Byte(5);
procedure P(x: Byte); overload; begin write('byte '); end; procedure P(x: ShortInt); overload; begin write('short '); end; procedure P(x: Word); overload; begin write('word '); end; procedure P(x: SmallInt); overload; begin write('small '); end;
procedure P(x: LongWord); overload; begin write('dword '); end; procedure P(x: LongInt); overload; begin write('long '); end; procedure P(x: QWord); overload; begin write('qword '); end; procedure P(x: Int64); overload; begin write('int64 '); end;
procedure P(x: Char); overload; begin write('char '); end; procedure P(const x: string); overload; begin write('string '); end; procedure P(x: Single); overload; begin write('single '); end; procedure P(x: Double); overload; begin write('double '); end;
var w1: Word = 1; b1: Byte = 2;
begin
  P(A); P(B); P(C); P(D); P(E); P(F); writeln; P(G); P(H); P(I); P(J); P(K); P(L); P(M); P(N); P(O); writeln; P(Q); P(R); P(S); P(T); P(U); P(V); writeln; P(Y); P(Z); writeln;
  P(w1); P(b1); P(w1 + 1); P(b1 * b1); P(w1 and 3); P(-b1); P(not b1); P(b1 shl 1); P(Word(5)); P(w1 div b1); writeln;
end.
