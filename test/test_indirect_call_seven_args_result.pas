program test_indirect_call_seven_args_result;
{ an indirect call with more than six arguments and a result the caller has
  to provide the place for }
type
  TR = record a, b, c: Int64; end;
  TF7 = function(a, b, c, d, e, f, g: Int64): TR;
  TS8 = function(a, b, c, d, e, f, g, h: Int64): AnsiString;
  TV7 = function(a, b, c, d, e, f, g: Int64): Variant;
function F7(a, b, c, d, e, f, g: Int64): TR;
begin F7.a := a + g; F7.b := b * f; F7.c := c - d + e; end;
function S8(a, b, c, d, e, f, g, h: Int64): AnsiString;
var s: AnsiString;
begin Str(a * 10000000 + b * 1000000 + c * 100000 + d * 10000 + e * 1000 + f * 100 + g * 10 + h, s); S8 := 'n' + s; end;
function V7(a, b, c, d, e, f, g: Int64): Variant;
begin V7 := a + b + c + d + e + f + g; end;
var p: TF7; q: TS8; v: TV7; r: TR; i: Integer; x: Variant; n: Int64;
begin
  p := @F7; q := @S8; v := @V7;
  for i := 1 to 3 do
  begin
    r := p(i, 2, 3, 4, 5, 6, 7);
    WriteLn(r.a, ' ', r.b, ' ', r.c);
    WriteLn(q(i, 2, 3, 4, 5, 6, 7, 8));
    x := v(i, 2, 3, 4, 5, 6, 7);
    n := x;
    WriteLn(n);
  end;
end.
