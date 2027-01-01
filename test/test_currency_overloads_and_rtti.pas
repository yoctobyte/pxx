program test_currency_overloads_and_rtti;
{$mode objfpc}{$H+}
uses typinfo, sysutils;
procedure O(c: Currency); overload; begin writeln('cur ', c:0:4); end;
procedure O(d: Double); overload; begin writeln('dbl ', d:0:6); end;
procedure O(d: Int64); overload; begin writeln('i64 ', d); end;
procedure P(d: Double); begin writeln('P ', d:0:9); end;
procedure PS(d: Single); begin writeln('PS ', d:0:4); end;
procedure PV(const v: array of Currency); var i: Integer; begin for i := 0 to High(v) do write(v[i]:0:4, ' '); writeln; end;
type TC = class private FC: Currency; procedure SetC(v: Currency); published property C: Currency read FC write SetC; end;
  TE = type Currency; TS = record case byte of 0: (c: Currency); 1: (q: Int64); end;
procedure TC.SetC(v: Currency); begin FC := v + 1; end;
generic function G<T>(a, b: T): T; begin Result := a + b; end;
var a, b, e: Currency; d: Double; s: Single; i: Integer; q: Int64; o1: TC; p1: PCurrency; t: TE; r: TS; c2: Comp; dt: TDateTime;
const K = 1.23456; KK: Currency = K * 2; KN: array[1..3] of Currency = (1, -2.5, K);
function Def(x: Currency = 2.5): Currency; begin Exit(x / 3); end;
begin
  a := 12.3456; b := 7; d := 1.5; i := 3; q := 11; s := 0.1;
  O(a / b); O(i / a); O(a / i); O(1.5 * a); O(a / 1.5); O(-a); O(a * s); O(a - d); O(d - a); O(q * a); O(q / i); O((a)); O(a + b * 2); O(Sqr(a)); O(Int(a)); O(Frac(a));
  P(a); P(a / b); P(a * b); P(a * 1.00001); PS(a); PV([a, 1, 2.5, a * b, d]);
  writeln(Int64(a), ' ',  Double(a):0:5, ' ', Currency(d):0:4, ' ', Currency(i):0:4, ' ', Currency(a / b):0:6);
  o1 := TC.Create; o1.C := 5; o1.C := o1.C * 2; writeln(o1.C:0:4, ' ', GetFloatProp(o1, 'C'):0:4); SetFloatProp(o1, 'C', 3.25); writeln(o1.C:0:4);
  writeln(GetTypeData(TypeInfo(Currency))^.FloatType, ' ', PTypeInfo(TypeInfo(Currency))^.Name);
  p1 := @a; p1^ := p1^ + 1; writeln(a:0:4); t := a; t := t * 2; writeln(t:0:4); r.c := 1.5; writeln(r.q);
  writeln(KK:0:4, ' ', KN[2]:0:4, ' ', KN[3]:0:4); e := Def; writeln(e:0:4, ' ', Def(1):0:4);
  writeln(specialize G<Currency>(a, b):0:4); e := a; d := e; writeln(d:0:6); s := e; writeln(s:0:4);
  e := Round(a); writeln(e:0:4); i := Trunc(a * 100); writeln(i); writeln(a > b, a >= 13.3456, a = 13.3456, b = 7, b > i, 7 = b, a < d, d < a);
  case a > 1 of true: writeln('yes'); end; if (a <> 0) and (b < 8) then writeln('ok'); writeln(a); writeln(a:12); writeln(a + b); writeln(a:12:1, '|', a * b:0:2);
  writeln(SizeOf(a * b), ' ', SizeOf(a + b), ' ', SizeOf(a / d)); writeln(a = b);
end.
