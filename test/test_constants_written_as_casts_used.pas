program test_constants_written_as_casts_used;
{$mode objfpc}{$H+}
uses sysutils;
type TB = Byte; TSub = 1..9;
const A = Byte(3); B = Word(300); C = TB(7); D = Byte(2); H = Cardinal($FFFFFFFF); I = Int64(-5); Q = QWord(9); S = Single(0.1); SM = ShortInt(-3); W = Word(2); ZZ = Byte(250) ;
  AA: array[D..C] of Integer = (1, 2, 3, 4, 5, 6); BB = A + 1; CC: Byte = A; DD = [A, C]; EE = A * ZZ; FF = S * 2; TT = TSub(3);
type TR = D..C; TArr = array[0..A] of Byte; TE = (x1 = A, x2 = C); TC = class const K = Word(70000 and $FFFF); M = Byte(9); end;
var x: Integer; y: Byte; z: TArr; e: TR; s1: set of Byte; st: string[A]; i64: Int64; sg: Single; r: packed record case Byte of A: (p: Integer); C: (q: Byte); end;
function F(a1: Integer = A; b1: Int64 = H): Int64; begin Result := a1 + b1; end;
begin
  for x := D to C do begin case x of D: write('two '); A: write('three '); BB..C: write('rest '); end; end; writeln;
  for y := C downto A do write(y, ' '); writeln(Length(z), SizeOf(e), ' ', Ord(x1), Ord(x2), SizeOf(st), ' ', TT, EE, ' ', FF:0:6);
  s1 := [D..BB, ZZ]; writeln(A in s1, 4 in s1, C in s1, 250 in s1, 7 in DD, C in [A..C]);
  x := 100; writeln(x div A, ' ', x mod C, ' ', x shl A, ' ', x * B, ' ', -A, ' ', not A, ' ', x + I, ' ', x - H, ' ', A - C, ' ', B * B * B, ' ', H + 1, ' ', H * 2, ' ', SM * ZZ);
  writeln(F, ' ', F(C), ' ', TC.K, ' ', TC.M, ' ', Format('%d %d %x', [A, H, I]), ' ', IntToStr(H), ' ', High(AA), Low(AA), AA[A], AA[C]);
  i64 := x; i64 := i64 * H; sg := S; writeln(i64, ' ', sg = S, ' ', S:0:10, ' ', SizeOf(A), SizeOf(B), SizeOf(C), SizeOf(H), SizeOf(I), SizeOf(S), ' ', ZZ + ZZ, ' ', ZZ shl 4, ' ', W shl 3, ' ', A / D:0:3, ' ', Succ(A), Pred(C), Ord(A), Chr(65 + A), Abs(SM), Sqr(ZZ));
  if (A < SM) or (x > H) or (A > I) and (B <> 300 + 65536) then writeln('ok'); y := ZZ; y := y + D; writeln(y, ' ', Hi(B), Lo(B), ' ', Swap(B), ' ', A or C, A and C, A xor C); Str(B, st); writeln(st);
end.
