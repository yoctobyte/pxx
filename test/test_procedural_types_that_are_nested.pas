{ a nested routine as a value: captures, Self, recursion, arrays of them }
{$mode objfpc}{$H+}{$modeswitch nestedprocvars}{$modeswitch advancedrecords}
uses SysUtils, Classes;
type
  TIntFn = function(x: Integer): Integer is nested; TProc = procedure is nested; TStrFn = function(const s: string; n: Integer): string is nested; TCmp = function(const a, b: string): Integer is nested;
  TRec = record A, B, C: Int64; S: string; end; TRecFn = function(const r: TRec): TRec is nested;
  TArr = array of Integer; TArrFn = function(const a: TArr; var k: Integer; d: Double): TArr is nested;
  TObj = class F: Integer; N: string; procedure Go; procedure Each(p: TIntFn); property Num: Integer read F write F; end;
  TR = record V: Integer; procedure Go; end;
function Apply(f: TIntFn; n: Integer): Integer; var i: Integer; begin Result := 0; for i := 1 to n do Result := Result + f(i); end;
procedure Twice(p: TProc); begin p; p(); end;
procedure TObj.Each(p: TIntFn); begin F := p(F); end;
procedure TObj.Go; var k: Integer; s: string; function Add(x: Integer): Integer; begin Inc(k, x); F := F + 1; s := s + N; Result := Num + k; end; begin k := 10; WriteLn(Apply(@Add, 3), ' ', k, ' ', F, ' ', s); Each(@Add); WriteLn(F, ' ', k, ' ', s); end;
procedure TR.Go; var t: Integer; procedure P; begin Inc(V, t); Inc(t); end; begin t := 5; Twice(@P); WriteLn(V, ' ', t); end;
function Outer(a: Integer; const s: string; var o: Integer): string;
var arr: array[3..5] of Integer; dyn: TArr; r: TRec; d: Double; b: Boolean; st: set of Char; ch: Char; f: TIntFn; l: TStringList;
  function Sum(x: Integer): Integer; var i: Integer; begin Result := a + x; for i := 3 to 5 do Inc(Result, arr[i]); arr[3] := x; Inc(o); SetLength(dyn, Length(dyn) + 1); dyn[High(dyn)] := x; d := d + 0.5; b := not b; Include(st, Chr(65 + x)); end;
  function Fact(x: Integer): Integer; begin Inc(o, 100); if x <= 1 then Result := 1 else Result := x * Fact(x - 1); end;
  function Again(x: Integer): Integer; begin if x > 2 then Result := Again(2) + a else Result := x; end;
  function Fix(const t: string; n: Integer): string; begin Result := s + t + IntToStr(n) + r.S; r.S := r.S + '!'; Outer := Result; end;
  function Neg(const q: TRec): TRec; begin Result := q; Result.A := -q.A + a; Result.S := q.S + s; r.B := 7; end;
  function Mk(const x: TArr; var k: Integer; e: Double): TArr; var i: Integer; begin SetLength(Result, Length(x) + 1); for i := 0 to High(x) do Result[i] := x[i] * 2; Result[High(Result)] := Round(e * a); k := Length(Result); end;
  procedure Sib; var z: Integer; function In2(x: Integer): Integer; begin Inc(z, x); Result := z + a; end; begin z := 0; WriteLn('sib ', Apply(@Sum, 1), ' ', Apply(@In2, 3), ' ', z); end;
  function Same(x: Integer): Integer; begin Result := x * x; end;
var g: TStrFn; h: TRecFn; m: TArrFn; q: TRec; k: Integer; ar: array[0..1] of TIntFn;
begin arr[3] := 1; arr[4] := 2; arr[5] := 3; d := 0; b := False; st := []; r.S := '?'; r.A := 1; r.B := 2; r.C := 3; WriteLn(Apply(@Sum, 3), ' ', Sum(1), ' ', arr[3], ' ', o, ' ', Length(dyn), ' ', d:0:1, ' ', b); for ch in st do Write(ch); WriteLn;
  WriteLn(Apply(@Fact, 5), ' ', o, ' ', Apply(@Again, 4)); g := @Fix; WriteLn(g('x', 1), g('y', 2)); h := @Neg; q := h(r); WriteLn(q.A, q.B, q.C, q.S, r.B); m := @Mk; dyn := m(dyn, k, 1.5); WriteLn(k, ' ', dyn[0], ' ', dyn[High(dyn)]); Sib; WriteLn(Apply(@Same, 4)); f := @Sum; ar[0] := f; ar[1] := @Fact; WriteLn(ar[0](2), ' ', ar[1](3)); f := nil; WriteLn(f = nil, Assigned(ar[1])); end;
procedure Sort(l: TStringList; c: TCmp); var i, j: Integer; begin for i := 0 to l.Count - 2 do for j := i + 1 to l.Count - 1 do if c(l[i], l[j]) > 0 then l.Exchange(i, j); end;
procedure SortTest; var n: Integer; l: TStringList; function C(const a, b: string): Integer; begin Inc(n); Result := CompareStr(b, a); end; begin n := 0; l := TStringList.Create; l.CommaText := 'b,c,a,d'; Sort(l, @C); WriteLn(l.CommaText, ' ', n); l.Free; end;
var o: Integer; t: TObj; r: TR;
begin o := 0; WriteLn(Outer(10, 'ab', o)); WriteLn(o); t := TObj.Create; t.N := 'n'; t.Go; t.Free; r.V := 1; r.Go; SortTest; end.
