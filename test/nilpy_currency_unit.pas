unit nilpy_currency_unit;
interface
function Tax(c: Currency): Currency;
function Half(d: Double): Currency;
var Base: Currency;
type TAcc = class public Bal: Currency; procedure Dep(c: Currency); end;
implementation
function Tax(c: Currency): Currency; begin Tax := c * 0.21; end;
function Half(d: Double): Currency; begin Half := d / 2; end;
procedure TAcc.Dep(c: Currency); begin Bal := Bal + c; end;
initialization
  Base := 10.5;
end.
