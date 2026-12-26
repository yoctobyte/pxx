{ Mode delphi under R+ and Q+. }
{$mode delphi}{$R+,Q+}
uses SysUtils, Classes, Generics.Collections, StrUtils;
type TIdx = 0..7; TCnt = 0..8; TBits8 = set of TIdx; TRing = class private FBuf: array[TIdx] of Integer; FHead, FTail: TIdx; FCount: TCnt; public procedure Put(V: Integer); function Get: Integer; property Count: TCnt read FCount write FCount; end; TBoard = array[1..8] of string[8];
procedure TRing.Put(V: Integer); begin if FCount = 8 then raise Exception.Create('full'); FBuf[FTail] := V; if FTail = High(TIdx) then FTail := 0 else Inc(FTail); Inc(FCount); end;
function TRing.Get: Integer; begin if FCount = 0 then raise Exception.Create('empty'); Result := FBuf[FHead]; FHead := (FHead + 1) mod 8; Dec(FCount); end;
function Rot13(const S: string): string; var I: Integer; begin Result := S; for I := 1 to Length(Result) do case Result[I] of 'a'..'m', 'A'..'M': Result[I] := Chr(Ord(Result[I]) + 13); 'n'..'z', 'N'..'Z': Result[I] := Chr(Ord(Result[I]) - 13); end; end;
function Rle(const S: string): string; var I, N: Integer; begin Result := ''; I := 1; while I <= Length(S) do begin N := 1; while (I + N <= Length(S)) and (S[I + N] = S[I]) do Inc(N); Result := Result + IntToStr(N) + S[I]; Inc(I, N); end; end;
function Unrle(const S: string): string; var I, N: Integer; begin Result := ''; N := 0; for I := 1 to Length(S) do if S[I] in ['0'..'9'] then N := N * 10 + Ord(S[I]) - Ord('0') else begin Result := Result + StringOfChar(S[I], N); N := 0; end; end;
function Crc(const S: AnsiString): Cardinal; var C: AnsiChar; K: Integer; begin Result := $FFFFFFFF; for C in S do begin Result := Result xor Ord(C); for K := 1 to 8 do if Odd(Result) then Result := (Result shr 1) xor $EDB88320 else Result := Result shr 1; end; Result := not Result; end;
procedure QSort(var A: array of Integer; L, R: Integer); var I, J, P, T: Integer; begin I := L; J := R; P := A[(L + R) div 2]; repeat while A[I] < P do Inc(I); while A[J] > P do Dec(J); if I <= J then begin T := A[I]; A[I] := A[J]; A[J] := T; Inc(I); Dec(J); end; until I > J; if L < J then QSort(A, L, J); if I < R then QSort(A, I, R); end;
var R: TRing; I: Integer; A: array of Integer; B: TBoard; Bs: TBits8; X, Y: Integer; M: TObjectDictionary<string, TStringList>; W: string; SL: TStringList; L: TList<Integer>; Sq: TIdx; By: Byte;
begin
 R := TRing.Create; for I := 1 to 8 do R.Put(I * I); try R.Put(0); except on E: Exception do Write(E.Message, ' '); end; for I := 1 to 5 do Write(R.Get, ' '); R.Put(100); WriteLn(R.Count, R.FHead, R.FTail); R.Free;
 WriteLn(Rot13('Hello, World'), Rot13(Rot13('abc')), ' ', Rle('aaabbc'), Unrle(Rle('xxxyzz')), ' ', Crc('123456789'));
 SetLength(A, 12); for I := 0 to High(A) do A[I] := (I * 7919) mod 101; QSort(A, 0, High(A)); for I in A do Write(I, ' '); WriteLn;
 for Y := 1 to 8 do begin B[Y] := StringOfChar('.', 8); for X := 1 to 8 do if Odd(X + Y) then B[Y][X] := '#'; end; B[1][1] := 'R'; WriteLn(B[1], B[8], Length(B[3]));
 Bs := []; for I := 0 to 7 do if I mod 3 = 0 then Include(Bs, I); for Sq in Bs do Write(Sq); Exclude(Bs, 3); WriteLn(3 in Bs, Bs * [0..3] = [0]);
 M := TObjectDictionary<string, TStringList>.Create([doOwnsValues]); for W in SplitString('ape,bat,ant,cow,bee', ',') do begin if not M.TryGetValue(W[1], SL) then begin SL := TStringList.Create; M.Add(W[1], SL); end; SL.Add(W); end; WriteLn(M['a'].CommaText, M['b'].Count, M.Count); M.Free;
 L := TList<Integer>.Create; L.AddRange([3, 1, 2]); L.Sort; L.Insert(1, 9); L.Exchange(0, 3); L.Reverse; for I in L do Write(I); WriteLn(L.IndexOf(9), L.Contains(7)); try I := L[10]; except on E: Exception do WriteLn(E.ClassName); end; L.Free;
 By := 250; try Inc(By, 10); except on E: ERangeError do WriteLn('range'); end; I := MaxInt; try I := I + 1; except on E: Exception do WriteLn('too large'); end;
end.
