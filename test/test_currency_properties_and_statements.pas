program test_currency_properties_and_statements;
{$mode objfpc}{$H+}
uses sysutils, classes, variants, typinfo;
type
  TA = array of Currency; TSA = array[1..3] of Currency; PR = ^TR; TR = packed record b: Byte; c: Currency; end;
  TP = class(TPersistent) private FC: Currency; FA: TSA; function GI(i: Integer): Currency; procedure SI(i: Integer; v: Currency); procedure SC(v: Currency);
    public property It[i: Integer]: Currency read GI write SI; default; published property C: Currency read FC write SC; end;

  TE = (e1, e2);
const K = 12.5; KC: Currency = K * 2; KI = 7;
function TP.GI(i: Integer): Currency; begin Result := FA[i]; end;
procedure TP.SI(i: Integer; v: Currency); begin FA[i] := v; end;
procedure TP.SC(v: Currency); begin FC := v + 0.5; end;
function SumO(const a: array of Currency): Currency; var i: Integer; begin Result := 0; for i := 0 to High(a) do Result := Result + a[i]; end;
function SumC(const a: array of const): string; var i: Integer; begin Result := ''; for i := 0 to High(a) do if a[i].VType = vtCurrency then Result := Result + CurrToStr(a[i].VCurrency^) + ';' else Result := Result + '?;'; end;
function Ov(a: Currency): string; begin Ov := 'cur'; end;
function Ov(a: string): string; begin Ov := 'str'; end;
function Ov2(a: Double): string; begin Ov2 := 'dbl'; end;
function Ov2(a: Int64): string; begin Ov2 := 'i64'; end;
function Inl(a, b: Currency): Currency; inline; begin Result := a * b - a; end;
function Two(out q: Currency): Boolean; begin q := 3.75; Two := True; end;
function Arr(n: Integer): TA; var i: Integer; begin SetLength(Result, n); for i := 0 to n - 1 do Result[i] := i / 4; end;
var c, d: Currency; t: TP; r: TR; p: PR; a: TA; sa: TSA; m: array[0..1, 0..1] of Currency; i: Integer; v: Variant; x: Double; b: Boolean; q: Int64; w: Word; u: QWord; s: string; st: array[TE] of Currency; o: TObject;
begin
  t := TP.Create; t.C := 2; t[1] := 1.1; t[2] := t[1] * 3; t[3] := i; writeln(t.C:0:4, ' ', t[2]:0:4, ' ', t[3]:0:4); SetFloatProp(t, 'C', 8.25); writeln(t.C:0:4, ' ', GetFloatProp(t, 'C'):0:4);
  writeln(SumO([1, 2.5, t.C, KI, K]):0:4, ' ', SumO(Arr(5)):0:4, ' ', SumO([]):0:4); c := 1.5; writeln(SumC([c, t.C, 1]));
  writeln(Ov(c), ' ', Ov(c * 2), ' ', Ov2(c), ' ', Inl(2.5, c):0:4, ' ', Inl(c, 3):0:4); b := Two(d); writeln(b, ' ', d:0:4);
  New(p); p^.c := 5.5; p^.b := 1; r := p^; r.c := r.c * p^.c; writeln(r.c:0:4, ' ', p^.c:0:4, ' ', SizeOf(TR)); with r do begin c := c + 1; writeln(c:0:4); end; Dispose(p);
  m[0, 1] := 1.25; m[1, 0] := m[0, 1] * 2; m[1, 1] := m[1, 0] - m[0, 1] / 3; writeln(m[1, 1]:0:4); sa[2] := 9; sa[1] := sa[2] / 7; writeln(sa[1]:0:4); st[e2] := 4; st[e1] := st[e2] / 3; writeln(st[e1]:0:4);
  a := Arr(3); a[2] := a[1] + 1; for i := Low(a) to High(a) do write(a[i]:0:3, ','); writeln; writeln(KC:0:4);
  v := c; d := v; writeln(d:0:4); v := 2.5; c := v; writeln(c:0:4); v := 7; c := v + 1; writeln(c:0:4); v := c; v := v * 2; writeln(Double(v):0:4); v := '3.5'; c := v; writeln(c:0:4);
  w := 65535; c := w; writeln(c:0:4); q := -3000000000; c := q; writeln(c:0:4); u := 5000000000; c := u; writeln(c:0:4); c := c - u; writeln(c:0:4);
  c := 2.00005; writeln(c:0:4); c := 2.00015; writeln(c:0:4); c := -2.00005; writeln(c:0:4); x := 2.00015; c := x; writeln(c:0:4);
  c := 10; x := c; writeln(x:0:2); x := x * c; writeln(x:0:2); x := c + 0.00001; writeln(x:0:5); writeln((c + x) / 2:0:4); writeln(Trunc(c / 3), ' ', Round(c / 3 * 2), ' ', Frac(c / 4):0:2, ' ', Int(c / 4):0:2);
  writeln(c > 9.99999, ' ', c = 10, ' ', 10 = c, ' ', c < x, ' ', c >= q, ' ', (c > 1) and (c < 11)); if c <> 0 then writeln('nz');
  c := 922337203685477.5807; writeln(c:0:4); c := c - 0.0001; writeln(c:0:4, ' ', CurrToStr(c)); c := -c; writeln(c:0:4); c := 900719925474.0993; writeln(c * 10:0:4); d := c; writeln(d = c, ' ', d - c:0:4); s := CurrToStrF(c, ffCurrency, 2); writeln(s); writeln(Format('%.3n %m', [c, c]));
  c := 1; for i := 1 to 20 do c := c * 1.05; writeln(c:0:4); c := 100; i := 3; c := c * i / 7 + i; writeln(c:0:4); c := (i + 1) * 2; writeln(c:0:4); c := i; writeln(c:0:4); c := i * 1.5; writeln(c:0:4); try c := StrToCurr('abc'); except on e: EConvertError do writeln('conv'); end;
  try d := 0; c := c / d; writeln('none'); except on e: Exception do writeln('div'); end; t.Free;
end.
