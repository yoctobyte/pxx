program test_virtual_class_methods_take_string_literals;
{ A string literal or an expression handed to a VIRTUAL class method, through
  the class, an instance, a class reference and Self.
  bug-p-a-virtual-class-method-gets-a-string-literal-unconverted }
{$mode objfpc}{$H+}
type
  TB = class
    constructor Create(const s: string); virtual;
    class procedure M(const s: string); virtual;
    class procedure V(s: string; n: Integer); virtual;
    class procedure P(x: PChar); virtual;
    class procedure Q(x: Pointer); virtual;
    class function F(const a, b: string): string; virtual;
    class procedure W(const w: WideString); virtual;
    class procedure All;
  end;
  TD = class(TB)
    class procedure M(const s: string); override;
    class function F(const a, b: string): string; override;
  end;
  TBC = class of TB;
constructor TB.Create(const s: string); begin WriteLn('c ', s, ' ', Length(s)); end;
class procedure TB.M(const s: string); begin WriteLn('m ', s, ' ', Length(s)); end;
class procedure TB.V(s: string; n: Integer); begin s := s + '!'; WriteLn('v ', s, ' ', n); end;
class procedure TB.P(x: PChar); begin WriteLn('p ', x); end;
class procedure TB.Q(x: Pointer); begin WriteLn('q ', PChar(x)); end;
class function TB.F(const a, b: string): string; begin Result := a + '-' + b; end;
class procedure TB.W(const w: WideString); begin WriteLn('w ', Length(w)); end;
class procedure TB.All;
begin
  M('x'); M('xyz'); M(''); V('q', 1); V('qrs', 2); WriteLn(F('a', 'bcd'));
end;
class procedure TD.M(const s: string); begin WriteLn('dm ', s, ' ', Length(s)); inherited M(s + '+'); inherited M('lit'); end;
class function TD.F(const a, b: string): string; begin Result := '<' + inherited F(b, 'z') + '>'; end;
var c: TBC; b: TB; s, t: string; i, n: Integer;
begin
  c := TD; s := 'var';
  TB.M('a'); TB.M('abc'); TB.M(s); TB.M(s + 'd'); TB.M('l' + s);
  c.M('a'); c.M('abc'); c.M(s + 'd');
  b := c.Create('new'); b.M('i'); b.M('inst'); b.V('byval', 3); b.All; b.Free;
  c.P('pch'); c.P(PChar(s)); c.Q(PChar(s + 'x')); c.W('wide'); TB.All; c.All;
  WriteLn(c.F('1', '22'), c.F(s, 'k' + s), TB.F('1', s));
  n := 0;
  for i := 1 to 100000 do begin t := c.F('lit', s); n := n + Length(t); end;
  WriteLn(n);
end.
