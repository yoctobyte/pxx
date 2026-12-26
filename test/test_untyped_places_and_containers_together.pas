{ A larger program over untyped parameters. }
program hb1;
{$mode objfpc}{$H+}
uses SysUtils, Classes;
{ generic-by-hand containers with untyped memory and callbacks }
type
  TElemProc = procedure(var Elem; Ctx: Pointer); TElemCmp = function(const A, B): Integer; TS10 = string[10];
  TDyn = class private FData: PByte; FSize, FCount, FCap: SizeInt; function At(i: SizeInt): Pointer; procedure Need(n: SizeInt); public constructor Create(ASize: SizeInt); destructor Destroy; override; procedure Add(const E); procedure Get(i: SizeInt; out E); procedure Put(i: SizeInt; const E); procedure ForEach(p: TElemProc; c: Pointer); procedure Sort(cmp: TElemCmp); function Find(const E; cmp: TElemCmp): SizeInt; property Count: SizeInt read FCount; property Items[i: SizeInt]: Pointer read At; default; end;
  TPt = record X, Y: Integer; N: TS10; end; PPt = ^TPt; TDays = set of 1..31;
constructor TDyn.Create(ASize: SizeInt); begin FSize := ASize; end; destructor TDyn.Destroy; begin FreeMem(FData); inherited; end;
function TDyn.At(i: SizeInt): Pointer; begin if (i < 0) or (i >= FCount) then raise ERangeError.CreateFmt('index %d', [i]); Result := FData + i * FSize; end;
procedure TDyn.Need(n: SizeInt); begin if n > FCap then begin FCap := n * 2; ReallocMem(FData, FCap * FSize); end; end;
procedure TDyn.Add(const E); begin Need(FCount + 1); Move(E, FData[FCount * FSize], FSize); Inc(FCount); end;
procedure TDyn.Get(i: SizeInt; out E); begin Move(At(i)^, E, FSize); end; procedure TDyn.Put(i: SizeInt; const E); begin Move(E, At(i)^, FSize); end;
procedure TDyn.ForEach(p: TElemProc; c: Pointer); var i: SizeInt; begin for i := 0 to FCount - 1 do p(At(i)^, c); end;
procedure TDyn.Sort(cmp: TElemCmp); var i, j: SizeInt; t: Pointer; begin t := GetMem(FSize); for i := 1 to FCount - 1 do begin j := i; Move(At(i)^, t^, FSize); while (j > 0) and (cmp(At(j - 1)^, t^) > 0) do begin Move(At(j - 1)^, At(j)^, FSize); Dec(j); end; Move(t^, At(j)^, FSize); end; FreeMem(t); end;
function TDyn.Find(const E; cmp: TElemCmp): SizeInt; begin for Result := 0 to FCount - 1 do if cmp(E, Self[Result]^) = 0 then Exit; Result := -1; end;
procedure Dbl(var E; C: Pointer); begin Integer(E) := Integer(E) * 2; Inc(PInteger(C)^, Integer(E)); end;
procedure Up(var E; C: Pointer); begin TS10(E) := UpCase(TS10(E)); if TS10(E)[1] = 'B' then TS10(E)[1] := 'b'; TStrings(C).Add(TS10(E) + IntToStr(Length(TS10(E)))); end;
procedure Mv(var E; C: Pointer); begin with TPt(E) do begin Inc(X); N := N + '!'; end; Inc(TPt(E).Y, TPt(C^).Y); end;
function CI(const A, B): Integer; begin Result := Integer(A) - Integer(B); end;
function CS(const A, B): Integer; begin Result := CompareStr(TS10(A), TS10(B)); end;
function CP(const A, B): Integer; begin if TPt(A).Y <> TPt(B).Y then Result := TPt(A).Y - TPt(B).Y else Result := CompareText(TPt(A).N, TPt(B).N); end;
function DaysStr(const D): string; var i: Integer; begin Result := ''; for i in TDays(D) do Result += IntToStr(i) + ','; if 5 in TDays(D) then Result += '*'; end;
procedure AppendTo(var S; const T: string); begin string(S) := string(S) + T; if Length(string(S)) > 3 then SetLength(string(S), 3); UniqueString(string(S)); end;
procedure Swap(var A, B; Size: Integer); var t: array of Byte; begin SetLength(t, Size); Move(A, t[0], Size); Move(B, A, Size); Move(t[0], B, Size); end;
var d: TDyn; i, sum: Integer; s: TS10; l: TStringList; p, o: TPt; dd: TDays; st, s2: string; r1, r2: Double; q: Pointer;
begin
  d := TDyn.Create(SizeOf(Integer)); for i := 5 downto 1 do d.Add(i); d.Sort(@CI); sum := 0; d.ForEach(@Dbl, @sum); for i := 0 to d.Count - 1 do Write(PInteger(d[i])^, ' ', Integer(d[i]^), ';'); i := 6; WriteLn(sum, ' ', d.Find(i, @CI)); d.Get(1, i); d.Put(0, i); WriteLn(i, Integer(d[0]^)); try d[9]; except on e: Exception do WriteLn(e.Message); end; d.Free;
  l := TStringList.Create; d := TDyn.Create(SizeOf(TS10)); s := 'pear'; d.Add(s); s := 'banana'; d.Add(s); s := 'kiwi'; d.Add(s); d.Sort(@CS); d.ForEach(@Up, l); WriteLn(l.CommaText, TS10(d[1]^), Length(TS10(d[1]^))); s := TS10(d[2]^); WriteLn(s, d.Find(s, @CS), Copy(TS10(d[2]^), 2, 2)); d.Free; l.Free;
  d := TDyn.Create(SizeOf(TPt)); p.X := 1; p.Y := 9; p.N := 'n1'; d.Add(p); p.Y := 3; p.N := 'zz'; d.Add(p); p.N := 'AA'; d.Add(p); o := p; o.Y := 100; d.ForEach(@Mv, @o); d.Sort(@CP); for i := 0 to 2 do with TPt(d[i]^) do Write(X, Y, N, ' '); WriteLn(PPt(d[0])^.N, TPt(d[0]^).N[1]); p := TPt(d[2]^); WriteLn(p.N, p.Y); d.Free;
  dd := [1, 5, 31]; WriteLn(DaysStr(dd)); st := 'ab'; s2 := st; AppendTo(st, 'cdef'); WriteLn(st, s2); Swap(st, s2, SizeOf(string)); WriteLn(st, s2); r1 := 1.5; r2 := 2.5; Swap(r1, r2, 8); q := @r1; WriteLn(r1:0:1, r2:0:1, Double(q^):0:1); Double(q^) := 7; WriteLn(r1:0:0);
end.
