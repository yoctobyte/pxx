{ stores, arguments, results, constants and arithmetic round }
{$mode objfpc}
uses SysUtils;
type TMoney = Currency; TArr = array[0..2] of Currency; TDyn = array of Currency; PCur = ^Currency;
  TR = record A: array[1..2] of Currency; M: TMoney; end;
  TC = class private FP: Currency; procedure SetQ(v: Currency); function GetQ: Currency; public D: TDyn; property P: Currency read FP write FP; property Q: Currency read GetQ write SetQ; end;
  generic TBox<T> = class V: T; end;
  TB = specialize TBox<Currency>;
const K: Currency = 1.23456; KA: array[0..1] of Currency = (1.11111, 2.22222); KR: TR = (A: (3.33333, 4); M: 5.55555);
procedure TC.SetQ(v: Currency); begin WriteLn('set ', v:0:6); FP := v; end;
function TC.GetQ: Currency; begin Exit(FP / 7); end;
function Sum(const a: array of Currency): Currency; var i: Integer; begin Result := 0; for i := 0 to High(a) do Result += a[i]; end;
procedure ByVar(var c: Currency; out d: Currency); begin c := c / 7; d := 1 / 7; end;
function Def(c: Currency = 0.33333): Currency; begin Def := c; end;
var a: TArr; d: TDyn; p: PCur; r: TR; c: TC; m, n: TMoney; b: TB; x: Double; s: string; cl: array[1..2, 1..2] of Currency; ab: array[0..1] of ByteBool;
begin
  x := 1 / 7; a[1] := x; WriteLn(a[1]:0:6); SetLength(d, 2); d[0] := x; d[1] := 2.5; WriteLn(d[0]:0:6); New(p); p^ := x; WriteLn(p^:0:6); p^ += x; WriteLn(p^:0:6); Dispose(p);
  r.A[2] := x; r.M := x; WriteLn(r.A[2]:0:6, ' ', r.M:0:6); m := x; n := m * x; WriteLn(m:0:6, ' ', n:0:6);
  c := TC.Create; c.P := x; WriteLn(c.P:0:6); c.Q := x; WriteLn(c.Q:0:6); c.D := d; c.D[1] := x; WriteLn(c.D[1]:0:6); c.Free;
  WriteLn(Sum([x, x, 1]):0:6, ' ', Sum(d):0:6); ByVar(m, n); WriteLn(m:0:6, ' ', n:0:6); WriteLn(Def:0:6, Def(x):0:6);
  b := TB.Create; b.V := x; WriteLn(b.V:0:6); b.Free; WriteLn(K:0:6, KA[0]:0:6, KA[1]:0:6, KR.M:0:6, KR.A[1]:0:6);
  cl[1, 2] := x; WriteLn(cl[1, 2]:0:6); m := Currency(x); WriteLn(m:0:6, ' ', Currency(x):0:6, ' ', (m * x):0:6, ' ', (x / m):0:6, ' ', (1 + m):0:6); WriteLn(CurrToStr(x), ' ', CurrToStrF(1234.5678, ffFixed, 2), ' ', FloatToCurr(x):0:6); m := StrToCurr('2.34567'); WriteLn(m:0:6); Str(m:0:6, s); WriteLn(s);
  WriteLn(Round(m * 100), ' ', Trunc(m), ' ', Frac(m):0:6, ' ', Abs(-m):0:6, ' ', (-m):0:6); if m = 2.3457 then WriteLn('eq'); if m >= 1.2348 then WriteLn('ge'); m := 5; ab[0] := True; WriteLn(m:0:2, ab[0]);
end.
