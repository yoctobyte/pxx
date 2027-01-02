program test_currency_in_records_and_files;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses sysutils, classes, math;
function TmpDir: string; begin Result := GetEnvironmentVariable('TESTMGR_TMP'); if Result = '' then Result := GetEnvironmentVariable('TESTTMP'); if Result = '' then Result := '/tmp'; end;
type
  TF = function(a: Currency; b: Double): Currency; TM = function(c: Currency): Double of object;
  II = interface ['{11111111-2222-3333-4444-555555555555}'] function G(c: Currency; d: Currency = 1.25): Currency; end;
  TB = class(TInterfacedObject, II) V: Currency; class var S: Currency; function G(c: Currency; d: Currency = 1.25): Currency; virtual; function M(c: Currency): Double; constructor Create(c: Currency); end;
  TD = class(TB) function G(c: Currency; d: Currency = 1.25): Currency; override; end;
  TR = record n: Integer; a: array[0..2] of Currency; case Boolean of True: (c: Currency); False: (q: Int64); end;
  TR2 = record x: Currency; class operator + (const a, b: TR2): TR2; class operator := (c: Currency): TR2; end;
  generic TL<T> = class F: array of T; procedure Add(const v: T); function Sum: T; end;
const CR: TR = (n: 1; a: (1.5, -2.25, 123456789012345.6789); c: 9.9999);
  CA: array[Boolean, 0..1] of Currency = ((1, 2.5), (-3.00005, 4e2));
var g: Currency = 77.7777; gv: array[0..1] of Currency = (0.1, 0.2); ab: Int64 absolute g;
var tv: Currency;
class operator TR2.+ (const a, b: TR2): TR2; begin Result.x := a.x + b.x; end;
class operator TR2.:= (c: Currency): TR2; begin Result.x := c; end;
procedure TL.Add(const v: T); begin SetLength(F, Length(F) + 1); F[High(F)] := v; end;
function TL.Sum: T; var v: T; begin Result := Default(T); for v in F do Result := Result + v; end;
constructor TB.Create(c: Currency); begin V := c; S := S + c; end;
function TB.G(c: Currency; d: Currency): Currency; begin Result := V * c + d; end;
function TB.M(c: Currency): Double; begin Result := c / 3; end;
function TD.G(c: Currency; d: Currency): Currency; begin Result := inherited G(c, d) - 1; end;
function FF(a: Currency; b: Double): Currency; begin FF := a * b; end;
procedure Swp(var a, b: Currency); var t: Currency; begin t := a; a := b; b := t; end;
procedure Ou(out a: Currency; const b: Currency; c: Currency); begin a := b - c; end;
function Many(a, b, c, d, e, f, h, i, j: Currency; n: Integer; x: Double): Currency; begin Result := a - b + c - d + e - f + h - i + j * n + x; end;
procedure Nest; var loc: Currency; i: Integer; procedure Inn; begin loc := loc * 2 + i; end; begin loc := 1.1; for i := 1 to 4 do Inn; writeln('nest ', loc:0:4); end;
function Rec(n: Integer): Currency; begin if n = 0 then Exit(0.0001); Result := Rec(n - 1) * 3; end;
var f: TF; m: TM; b: TB; i1: II; r, r1: TR; x2: TR2; l: specialize TL<Currency>; c, d, e: Currency; p: PCurrency; da: array of Currency; i: Integer; s: string; dd: Double; st: TMemoryStream; fl: file of Currency; k: Int64; si: Single;
begin
  f := @FF; writeln(f(2.5, 1.1):0:4); b := TD.Create(3.3333); writeln(b.G(2):0:4, ' ', b.G(2, 0.0001):0:4); i1 := b; writeln(i1.G(1.5):0:4); m := @b.M; writeln(m(10):0:6); writeln(TB.S:0:4);
  r := CR; writeln(r.n, ' ', r.a[0]:0:4, ' ', r.a[1]:0:4, ' ', r.a[2]:0:4, ' ', r.c:0:4, ' ', r.q); r1 := r; r1.a[1] := r1.a[1] * 2; writeln(r1.a[1]:0:4, r.a[1]:8:2);
  writeln(CA[False, 1]:0:4, ' ', CA[True, 0]:0:4, ' ', CA[True, 1]:0:4, ' ', g:0:4, ' ', gv[1]:0:4, ' ', ab);
  x2 := 5.5; x2 := x2 + x2; writeln(x2.x:0:4); l := specialize TL<Currency>.Create; l.Add(1.1); l.Add(2); l.Add(c); l.Add(900000000000000.0001); writeln(l.Sum:0:4);
  c := 1; d := 2.5; Swp(c, d); writeln(c:0:4, ' ', d:0:4); Ou(e, c, d); writeln(e:0:4); writeln(Many(1, 2.5, 3, 4.25, 5, 6, 7.125, 8, 9.0001, 3, 0.5):0:4); Nest; writeln(Rec(12):0:4);
  p := @gv[0]; Inc(p); p^ := p^ + 1; writeln(gv[1]:0:4, ' ', SizeOf(p^)); da := nil; SetLength(da, 3); da[1] := 4.5; Insert(1.25, da, 1); Insert(3, da, 0); Insert(c, da, 5); for c in da do write(c:0:4, ' '); writeln; da := [1, 2.5, d]; writeln(Length(da), ' ', da[1]:0:4, ' ', da[2]:0:4); da := Concat(da, da); Delete(da, 0, 2); writeln(Length(da), ' ', da[0]:0:4);
  tv := 3.5; tv := tv - 10; writeln(tv:0:4); i := 5; c := i; c := c + i; c := c - 0.5; writeln(c:0:4); c := i / 3; writeln(c:0:4); c := 1 / 3; writeln(c:0:4); dd := c; writeln(dd:0:6); si := c; writeln(si:0:4);
  if c > 0 then writeln('pos'); if not (c = 0) and (c <> d) then writeln('ne'); c := IfThen(i > 3, 2.5, 1.5); writeln(c:0:4); c := Max(d, 7.5); writeln(c:0:4); writeln(Min(c, d):0:4); writeln(Format('%8.2f|%-9.3f|%n|%m|%g|%s', [c, c, c * 1000, -c, c, 'x']));
  c := 12.5; c += 1; c -= 0.25; c *= 2; c /= 4; writeln(c:0:4); r.c := 1; r.c += 2.5; writeln(r.c:0:4); da[1] += 1.5; writeln(da[1]:0:4); b.V := b.V + 1; b.V *= 3; writeln(b.V:0:4);
  st := TMemoryStream.Create; st.Write(c, SizeOf(c)); st.Position := 0; st.Read(k, 8); writeln(k); Assign(fl, TmpDir + '/test_currency_in_records_and_files.tmp'); Rewrite(fl); write(fl, c, d); Write(fl, 1.5); Reset(fl); while not eof(fl) do begin read(fl, c); write(c:0:4, ' '); end; writeln; Close(fl); Erase(fl);
  s := FloatToStr(c); writeln(s); writeln(CurrToStr(-0.5), ' ', CurrToStr(100), ' ', CurrToStr(0)); writeln(StrToCurr('-1.23455'):0:4, ' ', StrToCurrDef('x', 5):0:4, ' ', TryStrToCurr('1e2', c), ' ', c:0:4);
  str(c, s); writeln('[', s, ']'); str(c:10:1, s); writeln('[', s, ']'); val('abc', c, i); writeln(c:0:4, ' ', i); writeln(-c:0:2, ' ', -d:0:2, ' ', (-d * 2):0:2); writeln(c = 0, ' ', d = d, ' ', -d < 0); writeln(0.005:0:2, ' ', Currency(0.005):0:2, ' ', Currency(-0.00004):0:2);
  repeat c := c + 0.1 until c >= 1; writeln(c:0:4); i := 0; while d > 0 do begin d := d - 0.3; inc(i); end; writeln(i, ' ', d:0:4); case i of 1..4: writeln('few'); else writeln('many'); end; Randomize;
end.
