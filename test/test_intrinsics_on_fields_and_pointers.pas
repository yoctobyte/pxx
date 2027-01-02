{ Str, Val, Inc, SetLength, ReadLn on fields and p^. }
{$mode objfpc}{$H+}
uses SysUtils;
function TmpDir: string; begin Result := GetEnvironmentVariable('TESTMGR_TMP'); if Result = '' then Result := GetEnvironmentVariable('TESTTMP'); if Result = '' then Result := '/tmp'; end;
type TE = (eA, eB, eC); TR = record D: Double; S: Single; Q: QWord; N: string[10]; A: string; E: TE; C: Char; B: Boolean; I: Integer; W: Word; end;
var r: TR; p: ^TR; a: array[0..1] of TR; s: string; c: Integer; f: Text; o: Char; pi1: ^Integer; ps: ^string; q: QWord;
begin
  p := @r; Str(1.5:0:2, r.N); Str(2.5:0:1, r.A); WriteLn(r.N, r.A); Str(77, p^.N); Str(eB, p^.A); WriteLn(r.N, r.A); Str(3, a[1].A); Str(4:3, a[1].N); WriteLn(a[1].A, a[1].N); ps := @s; Str(9, ps^); WriteLn(s);
  Val('18446744073709551615', r.Q, c); WriteLn(r.Q, c); Val('eC', r.E, c); WriteLn(Ord(r.E), c); Val('$ff', p^.W, c); WriteLn(r.W);
  Inc(r.I, 5); Inc(p^.I); pi1 := @r.I; Inc(pi1^, 2); Dec(a[1].I); WriteLn(r.I, a[1].I); Inc(r.E); Dec(p^.E); r.C := 'a'; Inc(r.C); Inc(p^.C, 2); WriteLn(r.C, Pred(r.C), Succ(r.C)); 
  SetLength(r.A, 3); SetLength(p^.N, 1); WriteLn(Length(r.A), Length(r.N)); Insert('zz', r.A, 1); Delete(p^.A, 2, 1); Insert('q', a[1].N, 2); Delete(a[1].N, 1, 1); WriteLn(Copy(r.A, 1, 1), a[1].N);
  Assign(f, TmpDir + '/pxx_vl2.txt'); Rewrite(f); WriteLn(f, '1.25 2.5 7'); WriteLn(f, 'text'); WriteLn(f, 'x'); Close(f); Reset(f); ReadLn(f, r.D, p^.S, a[1].I); ReadLn(f, r.A); Read(f, r.C); Close(f); Erase(f); WriteLn(r.D:0:2, r.S:0:2, a[1].I, r.A, r.C);
  r.D := 2; r.D := r.D * 2; WriteLn(Sqr(r.D):0:1, Trunc(p^.D), Abs(-r.S):0:1); q := r.Q; WriteLn(q div 2, High(r.Q) = q, Low(r.W), High(a), SizeOf(r.S), SizeOf(p^.N));
end.
