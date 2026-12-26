{ Variant records, typed constants, procedure variables, goto, absolute. }
program Shapes;
{$N+,E+,X+,F+}
type PShape = ^TShape; TKind = (kCircle, kRect, kTri); TShape = record Next: PShape; case Kind: TKind of kCircle: (R: Double); kRect: (W, H: Double); kTri: (A, B, C: Double) end;
  Matrix = array[1..3, 1..3] of Real; Vec = array[1..3] of Real; CharSet = set of Char; Str8 = string[8]; NameTab = array[TKind] of Str8; PVec = ^Vec; Op = procedure(var V: Vec; K: Real);
const Names: NameTab = ('circle', 'rect', 'tri'); Ident: Matrix = ((1, 0, 0), (0, 1, 0), (0, 0, 1)); Vowels: CharSet = ['a', 'e', 'i', 'o', 'u']; Crlf = #13#10; Bell = ^G; Hex: string[16] = '0123456789ABCDEF'; Counter: Integer = 5;
var Head: PShape; M: Matrix; V: Vec; I, J: Integer; S: string; Ops: array[1..2] of Op; Buf: array[0..15] of Byte; W: Word absolute Buf; L: LongInt absolute Buf; C: Char; T: Real;
procedure Push(K: TKind; X, Y, Z: Double); var P: PShape; begin New(P); with P^ do begin Kind := K; Next := Head; case K of kCircle: R := X; kRect: begin W := X; H := Y end; kTri: begin A := X; B := Y; C := Z end end end; Head := P end;
function Area(var S: TShape): Double; var P: Double; begin with S do case Kind of kCircle: Area := 3.0 * R * R; kRect: Area := W * H; kTri: begin P := (A + B + C) / 2; Area := Sqrt(P * (P - A) * (P - B) * (P - C)) end end end;
procedure Scale(var V: Vec; K: Real); far; var I: Integer; begin for I := 1 to 3 do V[I] := V[I] * K end;
procedure Shift(var V: Vec; K: Real); far; var I: Integer; begin for I := 1 to 3 do V[I] := V[I] + K end;
procedure Mul(const A: Matrix; const B: Vec; var R: Vec); var I, J: Integer; begin for I := 1 to 3 do begin R[I] := 0; for J := 1 to 3 do R[I] := R[I] + A[I, J] * B[J] end end;
function HexW(W: Word): Str8; begin HexW := Hex[Hi(W) shr 4 + 1] + Hex[Hi(W) and 15 + 1] + Hex[Lo(W) shr 4 + 1] + Hex[Lo(W) and $F + 1] end;
function Next: Integer; begin Inc(Counter); Next := Counter end;
procedure Swap2(var A, B); var X: Integer absolute A; Y: Integer absolute B; T: Integer; begin T := X; X := Y; Y := T end;
function Fact(N: Integer): LongInt; begin if N < 2 then Fact := 1 else Fact := N * Fact(N - 1) end;
label Done;
begin
  Push(kCircle, 2, 0, 0); Push(kRect, 3, 4, 0); Push(kTri, 3, 4, 5);
  while Head <> nil do begin WriteLn(Names[Head^.Kind]:8, Area(Head^):8:2, Ord(Head^.Kind):3); Head := Head^.Next end;
  M := Ident; M[1, 3] := 2; M[2][1] := -1; for I := 1 to 3 do V[I] := I; Ops[1] := @Scale; Ops[2] := @Shift; for I := 1 to 2 do Ops[I](V, 2); Mul(M, V, PVec(@M[3])^); for I := 1 to 3 do Write(M[3, I]:6:1); WriteLn;
  FillChar(Buf, SizeOf(Buf), $5A); W := $BEEF; WriteLn(HexW(W), ' ', HexW(L shr 16), ' ', Buf[0], Buf[2]);
  S := 'the quick brown fox'; J := 0; for I := 1 to Length(S) do if S[I] in Vowels then Inc(J) else if S[I] = ' ' then S[I] := '_'; WriteLn(S, J, Length(Crlf), Ord(Bell)); I := Next; J := Next; Swap2(I, J); WriteLn(I, J, Counter);
  I := 0; repeat Inc(I); if I * I > 50 then goto Done until False; Done: WriteLn(I, ' ', Fact(10)); T := 1.5E3; WriteLn(T:10:1, T / 7:0:3, Round(2.5), Round(3.5), Trunc(-2.7), Int(2.7):5:1, Frac(2.75):5:2); for C := 'a' to 'e' do Write(UpCase(C), Pred(C), Succ(C), ' '); WriteLn; WriteLn(5 div -2, -5 mod 3, 7 and not 2, 1 shl 4 or 1, 6 xor 3, not True or (3 > 2)); WriteLn('It''s'#9'ok', #65#66, '':3, 1.0:0:0, True:6);
end.
