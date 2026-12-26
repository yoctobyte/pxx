{ The body of a class operator uses operators whose bodies come later. }
program opf;
{$mode objfpc}{$modeswitch advancedrecords}
{ operators whose bodies use operators defined later }
type
  TFrac = record
    N, D: Int64;
    class function Make(an, ad: Int64): TFrac; static;
    class operator +(const a, b: TFrac): TFrac;
    class operator -(const a, b: TFrac): TFrac;
    class operator *(const a, b: TFrac): TFrac;
    class operator /(const a, b: TFrac): TFrac;
    class operator -(const a: TFrac): TFrac;
    class operator =(const a, b: TFrac): Boolean;
    class operator <(const a, b: TFrac): Boolean;
    class operator >(const a, b: TFrac): Boolean;
    class operator :=(i: Integer): TFrac;
    class operator Explicit(const a: TFrac): Double;
    class operator Inc(const a: TFrac): TFrac;
  end;
  TBox = record
    V: TFrac;
    class operator +(const a: TBox; const f: TFrac): TBox;
    class operator +(const f: TFrac; const a: TBox): TBox;
    class operator not(const a: TBox): Boolean;
  end;

class operator TBox.+(const f: TFrac; const a: TBox): TBox;
begin
  Result := a + f;
end;

class operator TFrac.-(const a, b: TFrac): TFrac;
begin
  Result := a + (-b);
end;

class operator TFrac./(const a, b: TFrac): TFrac;
var r: TFrac;
begin
  r.N := b.D; r.D := b.N;
  if r < 0 then r := -(-r);
  Result := a * r;
end;

class operator TFrac.>(const a, b: TFrac): Boolean;
begin
  Result := not ((a < b) or (a = b));
end;

class operator TFrac.Inc(const a: TFrac): TFrac;
begin
  Result := a + 1;
end;

class function TFrac.Make(an, ad: Int64): TFrac;
var x, y, t: Int64;
begin
  x := Abs(an); y := Abs(ad);
  while y <> 0 do begin t := x mod y; x := y; y := t; end;
  if ad < 0 then x := -x;
  Result.N := an div x; Result.D := ad div x;
end;

class operator TFrac.+(const a, b: TFrac): TFrac;
begin
  Result := Make(a.N * b.D + b.N * a.D, a.D * b.D);
end;

class operator TFrac.*(const a, b: TFrac): TFrac;
begin
  Result := Make(a.N * b.N, a.D * b.D);
end;

class operator TFrac.-(const a: TFrac): TFrac;
begin
  Result.N := -a.N; Result.D := a.D;
end;

class operator TFrac.=(const a, b: TFrac): Boolean;
begin
  Result := (a.N = b.N) and (a.D = b.D);
end;

class operator TFrac.<(const a, b: TFrac): Boolean;
begin
  Result := a.N * b.D < b.N * a.D;
end;

class operator TFrac.:=(i: Integer): TFrac;
begin
  Result.N := i; Result.D := 1;
end;

class operator TFrac.Explicit(const a: TFrac): Double;
begin
  Result := a.N / a.D;
end;

class operator TBox.+(const a: TBox; const f: TFrac): TBox;
begin
  Result.V := a.V + f;
  if not Result then Result.V := Result.V + 100;
end;

class operator TBox.not(const a: TBox): Boolean;
begin
  Result := a.V = 0;
end;

procedure Show(const f: TFrac);
begin
  Write(f.N, '/', f.D, ' ');
end;

var a, b: TFrac; x: TBox;
begin
  a := TFrac.Make(1, 2); b := TFrac.Make(1, 3);
  Show(a + b); Show(a - b); Show(a * b); Show(a / b); Show(-a); Show(b - 1);
  Inc(a); Show(a);
  WriteLn;
  WriteLn(a > b, ' ', b > a, ' ', a > a, ' ', Double(a):0:3);
  x.V := b;
  x := b + x; Show(x.V);
  x := x + (-x.V); Show(x.V);
  WriteLn;
end.
