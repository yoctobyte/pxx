{ Dos, Strings, BlockRead, {$I-} in a switch list. }
program Phone;
{$R-,S-,I-,V-}
uses Dos, Strings;
const MaxRec = 5; FName = 'ja1.dat'; Magic : Array[0..3] of Char = 'PHN1'; Menu : Array[1..3] of String[10] = ('Add', 'List', 'Quit');
type Str20 = String[20]; PersonPtr = ^Person; Person = Record Name : Str20; Tel : String[12]; Age : Byte; Next : PersonPtr; End; Buf = Array[0..255] of Byte; NumSet = Set of 1..100; DayT = (Mon,Tue,Wed,Thu,Fri,Sat,Sun);
Var First, P, Q : PersonPtr; F : File; T : Text; B : Buf; I, J, Err : Integer; S : String; R : Real; NS : NumSet; L : LongInt; D : DayT; W, W2 : Word; CP : Array[0..40] of Char; Rec : Record Case Boolean of True : (L : LongInt); False : (Lo, Hi : Word); End; Fun : Function(X : Integer) : Integer;
Function Pad(S : String; N : Byte) : String; Begin While Length(S) < N Do S := S + '.'; Pad := S; End;
Function Hex(B : Byte) : Str20; Const H : Array[0..15] of Char = '0123456789ABCDEF'; Begin Hex := H[B shr 4] + H[B And 15]; End;
Procedure Add(N, Tl : String; A : Byte); Begin New(P); P^.Name := N; P^.Tel := Tl; P^.Age := A; P^.Next := First; First := P; End;
{$F+} Function Dbl(X : Integer) : Integer; Begin Dbl := X * 2; End; {$F-}
Procedure Sort(Var Head : PersonPtr); Var A, B : PersonPtr; Tmp : Person; Nx : PersonPtr; Begin A := Head; While A <> Nil Do Begin B := A^.Next; While B <> Nil Do Begin If B^.Name < A^.Name Then Begin Tmp := A^; Nx := A^.Next; A^ := B^; A^.Next := Nx; Nx := B^.Next; B^ := Tmp; B^.Next := Nx; End; B := B^.Next; End; A := A^.Next; End; End;
Begin
 First := Nil; Add('Zoe', '555-1', 30); Add('Al', '555-22', 41); Add('Moe', '1', 7); Sort(First); P := First; While P <> Nil Do Begin With P^ Do WriteLn(Pad(Name, 6), Tel : 8, Age : 4, ' ', Hex(Age)); P := P^.Next; End;
 Assign(F, FName); Rewrite(F, 1); BlockWrite(F, Magic, SizeOf(Magic)); P := First; While P <> Nil Do Begin BlockWrite(F, P^, SizeOf(Person) - SizeOf(Pointer)); P := P^.Next; End; WriteLn(FilePos(F) = 4 + 3 * (SizeOf(Person) - SizeOf(Pointer))); Close(F); Reset(F, 1); BlockRead(F, B, 4, W); WriteLn(W, Chr(B[0]), Chr(B[3])); New(Q); BlockRead(F, Q^, SizeOf(Person) - SizeOf(Pointer), W2); WriteLn(Q^.Name, Q^.Age); Close(F); Erase(F); Assign(F, 'nosuch.fil'); Reset(F, 1); Err := IOResult; WriteLn(Err, IOResult);
 Val('12x', I, Err); WriteLn(Err); Val('3.25', R, Err); WriteLn(R:6:2, Err); Val(' $1F', L, Err); WriteLn(L, Err); Str(R:8:3, S); WriteLn('[', S, ']'); S := 'Hello World'; Delete(S, 1, 6); Insert('My ', S, 1); WriteLn(S, Pos('W', S), Copy(S, 4, 99)); S[1] := UpCase('q'); S[0] := Chr(4); WriteLn(S, Length(S)); FillChar(S[1], 3, '*'); WriteLn(S); Move(S[1], S[3], 2); WriteLn(S);
 NS := [1, 5..8]; NS := NS + [50] - [6]; J := 0; For I := 1 to 100 Do If I In NS Then J := J + I; WriteLn(J, 7 In NS); For D := Mon to Sun Do Case D of Mon..Fri : Write('w'); Sat, Sun : Write('W'); End; WriteLn; Rec.L := $12345678; WriteLn(Hex(Hi(Rec.Lo)), Hex(Lo(Rec.Hi))); Fun := @Dbl; WriteLn(Fun(21)); StrPCopy(CP, 'abc'); StrCat(CP, 'def'); WriteLn(CP, StrLen(CP), StrPas(StrScan(CP, 'c')), StrComp(CP, 'abd') < 0); FSplit('/a/b/c.txt', S, S, S); WriteLn(S);
 I := 10; While True Do Begin Dec(I); If I = 5 Then Break; If Odd(I) Then Continue; Write(I, ' '); End; WriteLn; For I := 3 DownTo 1 Do Write(Menu[I], ' ', Menu[I][1], ' '); WriteLn(Menu[2] = 'List'); W := 65535; Inc(W); WriteLn(W, ' ', MaxInt > 0, ' ', Ord(Fri), Succ(Mon) = Tue, Pred(Sun) = Sat); R := Sqrt(2) * Pi + Exp(1) - Ln(10) + ArcTan(1) * 4; WriteLn(R:0:4, Round(R), Trunc(R)); End.
