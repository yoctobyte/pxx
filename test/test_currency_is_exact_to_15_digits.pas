program test_currency_is_exact_to_15_digits;
{$mode objfpc}{$H+}
uses sysutils, variants;
type TR = packed record a: byte; c: Currency; end;
procedure O(c: Currency); overload; begin writeln('cur'); end;
procedure O(d: Double); overload; begin writeln('dbl'); end;
procedure O(d: Int64); overload; begin writeln('i64'); end;
function F(c: Currency): Currency; begin Result := c + 0.0001; end;
procedure V(var c: Currency); begin c := c * 2; end;
procedure A(const x: array of const);
begin if x[0].VType = vtCurrency then writeln('vtcur ', PInt64(x[0].VCurrency)^) else writeln('vt ', x[0].VType); end;
const K: Currency = 123456789012345.6789;
  KA: array[0..1] of Currency = (-900000000000000.0001, 7);
var c, e: Currency; d: Double; i: Integer; q: Int64; r: TR; s: string; w: Variant; ar: array of Currency;
begin
  c := 123456789012345.6789; writeln(c:0:4); writeln(c); writeln(c:30:2);
  writeln(PInt64(@c)^); writeln(PInt64(@K)^, ' ', PInt64(@KA[0])^, ' ', PInt64(@KA[1])^);
  e := c + 0.0001; writeln(e:0:4); e := c - 1; writeln(e:0:4); e := -c; writeln(e:0:4);
  i := 3; e := c * i; writeln(e:0:4); e := c / i; writeln(e:0:4); e := c * 1.5; writeln(e:0:4);
  e := 12345678.1234; e := e * 2345.6789; writeln(e:0:4);
  e := 12345678.1234; writeln((e * 2345.6789):0:8);
  q := 900000000000001; e := q; writeln(e:0:4); e := q + c - c; writeln(e:0:4);
  writeln(c = K, c > e, c < 5, c <> 123456789012345.6788);
  writeln(Trunc(c), ' ', Round(c), ' ', Int(c):0:0, ' ', Frac(c):0:4, ' ', Abs(-c):0:4);
  O(c); O(d); O(c + 1); O(c * 2); O(c / 2); O(1.5); O(3); O(c * d);O(-c);
  e := F(c); writeln(e:0:4); V(e); writeln(e:0:4);
  r.c := c; writeln(SizeOf(r), ' ', PInt64(@r.c)^);
  A([c]); s := CurrToStr(c); writeln(s); writeln(StrToCurr('900000000000000.1234'):0:4);
  writeln(Format('%m %n %f', [c, c, c])); writeln(CurrToStrF(c, ffFixed, 4));
  Str(c:0:4, s); writeln(s); Str(c, s); writeln(s);
  SetLength(ar, 2); ar[0] := c; ar[1] := ar[0]; e := 0; for c in ar do e := e + c; writeln(e:0:4);
  i := 7; e := i; writeln(e:0:4); e := i / 2; writeln(e:0:4);
  e := ar[0]; e += 0.0001; writeln(e:0:4); e *= 2; writeln(e:0:4);
  q := Trunc(e); writeln(q);
  val('123456789012345.6789', e, i); writeln(e:0:4, ' ', i);
  c := Currency(q); writeln(c:0:4); writeln(Sqr(Currency(1000000.0001)):0:4); writeln((c+c):0:4, ' ', (e - c):0:4);
end.
