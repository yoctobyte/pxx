{ x80num.inc -- x87 80-bit numbers at compile time, in integer arithmetic.

  A C `long double` literal and the constant expressions a static initializer
  is folded from need 64 mantissa bits; the compiler's own Double has 53.
  A number is (m, e): the 64-bit mantissa with its explicit leading one, and
  the 16-bit sign-and-exponent word, as the ten bytes in memory hold them.

  Everything is one correctly rounded quotient (nearest, ties to even):
  value = N / Q * 2^b, N and Q unsigned bignums of 32-bit limbs.
  feature-c-long-double-arithmetic-is-a-doubles }

type
  TX80Big = array of Int64;   { limbs 0..2^32-1, least significant first }

var
  { the long double constants of this compilation that are not exact doubles;
    an IR_CONST_INT of tyExtended names one by index + 1 in IRC }
  X80LitM: array of Int64;
  X80LitE: array of Integer;
  X80LitCount: Integer = 0;

function X80AddLit(m: Int64; e: Integer): Integer;
begin
  if X80LitCount >= Length(X80LitM) then
  begin
    SetLength(X80LitM, 2 * X80LitCount + 16);
    SetLength(X80LitE, 2 * X80LitCount + 16);
  end;
  X80LitM[X80LitCount] := m;
  X80LitE[X80LitCount] := e;
  Inc(X80LitCount);
  Result := X80LitCount;
end;

procedure X80BigSet(var a: TX80Big; v: Int64);
begin
  SetLength(a, 2);
  a[0] := v and $FFFFFFFF;
  a[1] := (v shr 32) and $FFFFFFFF;
end;

{ a := a * k + c, k and c below 2^31 }
procedure X80BigMulAdd(var a: TX80Big; k, c: Int64);
var i: Integer; t: Int64;
begin
  t := c;
  for i := 0 to Length(a) - 1 do
  begin
    t := a[i] * k + t;
    a[i] := t and $FFFFFFFF;
    t := (t shr 32) and $FFFFFFFF;
  end;
  if t <> 0 then
  begin
    SetLength(a, Length(a) + 1);
    a[Length(a) - 1] := t;
  end;
end;

function X80BigBits(const a: TX80Big): Integer;
var i, n: Integer; v: Int64;
begin
  Result := 0;
  i := Length(a) - 1;
  while (i >= 0) and (a[i] = 0) do Dec(i);
  if i < 0 then Exit;
  n := 0; v := a[i];
  while v <> 0 do begin Inc(n); v := v shr 1; end;
  Result := i * 32 + n;
end;

procedure X80BigShl(var a: TX80Big; n: Integer);
var w, b, i, len: Integer; t, carry: Int64;
begin
  if n <= 0 then Exit;
  w := n div 32; b := n mod 32;
  len := Length(a);
  SetLength(a, len + w + 1);
  for i := len to len + w do a[i] := 0;
  if w > 0 then
  begin
    for i := len - 1 downto 0 do a[i + w] := a[i];
    for i := 0 to w - 1 do a[i] := 0;
  end;
  if b > 0 then
  begin
    carry := 0;
    for i := w to len + w do
    begin
      t := (a[i] shl b) or carry;
      a[i] := t and $FFFFFFFF;
      carry := (t shr 32) and $FFFFFFFF;
    end;
  end;
end;

function X80BigCmp(const a, b: TX80Big): Integer;
var i: Integer; x, y: Int64;
begin
  Result := 0;
  i := Length(a);
  if Length(b) > i then i := Length(b);
  while i > 0 do
  begin
    Dec(i);
    x := 0; y := 0;
    if i < Length(a) then x := a[i];
    if i < Length(b) then y := b[i];
    if x < y then begin Result := -1; Exit; end;
    if x > y then begin Result := 1; Exit; end;
  end;
end;

{ a := a - b, a >= b }
procedure X80BigSub(var a: TX80Big; const b: TX80Big);
var i: Integer; t, borrow: Int64;
begin
  borrow := 0;
  for i := 0 to Length(a) - 1 do
  begin
    t := a[i] - borrow;
    if i < Length(b) then t := t - b[i];
    borrow := 0;
    if t < 0 then begin t := t + $100000000; borrow := 1; end;
    a[i] := t;
  end;
end;

procedure X80BigAdd(var a: TX80Big; const b: TX80Big);
var i: Integer; t: Int64;
begin
  i := Length(a);
  if Length(b) > i then i := Length(b);
  t := Length(a);
  SetLength(a, i + 1);
  while t <= i do begin a[t] := 0; Inc(t); end;
  t := 0;
  for i := 0 to Length(a) - 1 do
  begin
    t := t + a[i];
    if i < Length(b) then t := t + b[i];
    a[i] := t and $FFFFFFFF;
    t := (t shr 32) and $FFFFFFFF;
  end;
end;

{ N / Q * 2^b, rounded; N and Q are used up }
procedure X80Round(var n, q: TX80Big; b: Integer; neg: Boolean; var m: Int64; var e: Integer);
var d, bits, i: Integer; up: Boolean;
begin
  m := 0; e := 0;
  if neg then e := $8000;
  if X80BigBits(n) = 0 then Exit;
  d := X80BigBits(n) - X80BigBits(q);
  if d > 0 then X80BigShl(q, d) else X80BigShl(n, -d);
  if X80BigCmp(n, q) < 0 then begin X80BigShl(n, 1); Dec(d); end;
  d := d + b;                          { value = (n/q in [1,2)) * 2^d }
  bits := 64;
  if d < -16382 then bits := 64 - (-16382 - d);
  if bits < 0 then Exit;
  for i := 1 to bits do
  begin
    m := m shl 1;
    if X80BigCmp(n, q) >= 0 then begin X80BigSub(n, q); m := m or 1; end;
    X80BigShl(n, 1);
  end;
  i := X80BigCmp(n, q);
  up := (i > 0) or ((i = 0) and ((m and 1) <> 0));
  if up then
  begin
    Inc(m);
    if m = 0 then begin m := Int64(1) shl 63; Inc(d); end;
  end;
  if d < -16382 then
  begin
    if m < 0 then e := e or 1;         { a subnormal rounded up to normal }
    Exit;
  end;
  if d > 16383 then begin m := Int64(1) shl 63; e := e or $7FFF; end
  else e := e or (d + 16383);
end;

{ The text of a C floating constant (no suffix, no sign), decimal or hex.
  False when it is not one. }
function X80FromText(const s: AnsiString; var m: Int64; var e: Integer): Boolean;
var n, q: TX80Big; i, d, x, xs, frac, b: Integer; hex, dot, any: Boolean; c: AnsiChar;
begin
  Result := False;
  X80BigSet(n, 0); X80BigSet(q, 1);
  i := 1;
  hex := (Length(s) > 2) and (s[1] = '0') and ((s[2] = 'x') or (s[2] = 'X'));
  if hex then i := 3;
  dot := False; any := False; frac := 0; x := 0; b := 0;
  while i <= Length(s) do
  begin
    c := s[i];
    d := -1;
    if (c >= '0') and (c <= '9') then d := Ord(c) - 48
    else if hex and (c >= 'a') and (c <= 'f') then d := Ord(c) - 87
    else if hex and (c >= 'A') and (c <= 'F') then d := Ord(c) - 55;
    if d >= 0 then
    begin
      any := True;
      if hex then X80BigMulAdd(n, 16, d) else X80BigMulAdd(n, 10, d);
      if dot then Inc(frac);
    end
    else if (c = '.') and not dot then dot := True
    else Break;
    Inc(i);
  end;
  if not any then Exit;
  if i <= Length(s) then
  begin
    c := s[i];
    if hex and (c <> 'p') and (c <> 'P') then Exit;
    if not hex and (c <> 'e') and (c <> 'E') then Exit;
    Inc(i);
    xs := 1;
    if (i <= Length(s)) and (s[i] = '-') then begin xs := -1; Inc(i); end
    else if (i <= Length(s)) and (s[i] = '+') then Inc(i);
    while i <= Length(s) do
    begin
      if (s[i] < '0') or (s[i] > '9') then Exit;
      if x < 100000 then x := x * 10 + (Ord(s[i]) - 48);
      Inc(i);
    end;
    x := x * xs;
  end;
  if hex then b := x - 4 * frac
  else
  begin
    x := x - frac;
    { far outside the range: an infinity or a zero, without the bignum }
    if x > 6000 then x := 6000;
    if (x < 0) and (Length(s) < 1000) and (x < -7000) then x := -7000;
    while x > 0 do begin X80BigMulAdd(n, 10, 0); Dec(x); end;
    while x < 0 do begin X80BigMulAdd(q, 10, 0); Inc(x); end;
  end;
  X80Round(n, q, b, False, m, e);
  Result := True;
end;

{ A double's bits, exactly. }
procedure X80FromDoubleBits(v: Int64; var m: Int64; var e: Integer);
var sg: Integer;
begin
  sg := Integer((v shr 63) and 1) shl 15;
  e := Integer((v shr 52) and $7FF);
  m := (v and ((Int64(1) shl 52) - 1)) shl 11;
  if e = $7FF then begin e := $7FFF; m := m or (Int64(1) shl 63); end
  else if e <> 0 then begin e := e - 1023 + 16383; m := m or (Int64(1) shl 63); end
  else if m <> 0 then
  begin
    e := 16383 - 1022;
    while m > 0 do begin m := m shl 1; Dec(e); end;
  end;
  e := e or sg;
end;

{ A 64-bit integer, exactly. }
procedure X80FromInt(v: Int64; uns: Boolean; var m: Int64; var e: Integer);
var sg: Integer;
begin
  sg := 0;
  if (v < 0) and not uns then begin sg := $8000; v := -v; end;
  m := v; e := 0;
  if v = 0 then Exit;
  e := 16383 + 63;
  while m > 0 do begin m := m shl 1; Dec(e); end;
  e := e or sg;
end;

{ a op b for + - * / on finite numbers. False (nothing is folded) for an
  infinity, a NaN, a zero divisor and a zero sum, whose sign depends on the
  rounding mode. }
function X80Arith(op: TTokenKind; ma: Int64; ea: Integer; mb: Int64; eb: Integer;
  var m: Int64; var e: Integer): Boolean;
var a, b, q, t: TX80Big; xa, xb, i: Integer; na, nb, neg: Boolean;
begin
  Result := False;
  xa := ea and $7FFF; xb := eb and $7FFF;
  if (xa = $7FFF) or (xb = $7FFF) then Exit;
  if xa = 0 then xa := 1;
  if xb = 0 then xb := 1;
  na := (ea and $8000) <> 0; nb := (eb and $8000) <> 0;
  X80BigSet(a, ma); X80BigSet(b, mb); X80BigSet(q, 1);
  if op = tkStar then
  begin
    { a * b, by b's 16-bit pieces }
    X80BigSet(t, 0);
    for i := 3 downto 0 do
    begin
      X80BigShl(t, 16);
      q := Copy(a, 0, Length(a));
      X80BigMulAdd(q, (mb shr (16 * i)) and $FFFF, 0);
      X80BigAdd(t, q);
    end;
    X80BigSet(q, 1);
    X80Round(t, q, xa + xb - 2 * (16383 + 63), na <> nb, m, e);
  end
  else if op = tkSlash then
  begin
    if mb = 0 then Exit;
    X80Round(a, b, xa - xb, na <> nb, m, e);
  end
  else if (op = tkPlus) or (op = tkMinus) then
  begin
    if op = tkMinus then nb := not nb;
    if xa > xb then begin X80BigShl(a, xa - xb); xa := xb; end
    else X80BigShl(b, xb - xa);
    neg := na;
    if na = nb then X80BigAdd(a, b)
    else
    begin
      i := X80BigCmp(a, b);
      if i = 0 then Exit;
      if i > 0 then X80BigSub(a, b)
      else begin X80BigSub(b, a); a := Copy(b, 0, Length(b)); neg := nb; end;
    end;
    X80Round(a, q, xa - (16383 + 63), neg, m, e);
  end
  else Exit;
  Result := True;
end;
