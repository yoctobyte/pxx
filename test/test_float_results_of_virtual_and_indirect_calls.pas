{ a Double or Single result of a virtual, an indirect and an interface call (32-bit targets) }
{$mode objfpc}
type
  IA = interface function M(a, b: Double): Double; function S(a: Single): Single; function Q(const a: array of Int64; d: Double): Double; end;
  TA = class(TInterfacedObject, IA) function M(a, b: Double): Double; virtual; function S(a: Single): Single; virtual; function Q(const a: array of Int64; d: Double): Double; virtual; function C(x: Currency): Currency; virtual; class function K(d: TDateTime): TDateTime; virtual; end;
  TB = class(TA) function M(a, b: Double): Double; override; end;
  TAC = class of TA;
  TM = function(a, b: Double): Double of object;

function TA.M(a, b: Double): Double; begin Result := a; if b > Result then Result := b; end;
function TA.S(a: Single): Single; begin Result := a * 2; if a > 5 then a := 1; end;
function TA.Q(const a: array of Int64; d: Double): Double; var x: Int64; t: Double; begin Result := d; for x in a do begin t := x; Result := Result + t; end; if t > 3 then t := 9; end;
function TA.C(x: Currency): Currency; begin Result := x + 1; if x > 1 then x := 0; end;
class function TA.K(d: TDateTime): TDateTime; begin Result := d + 0.5; if d > 0 then d := 7; end;
function TB.M(a, b: Double): Double; begin Result := inherited M(b, a) + 0.25; if a > b then b := a; end;
var o: TA; i: IA; m: TM; c: TAC; t: Double;
begin
  o := TB.Create; i := o; WriteLn(o.M(2, 1):0:2, ' ', o.S(6):0:1, ' ', o.Q([1, 2, 5], 0.5):0:1, ' ', o.C(3.5):0:2, ' ', o.K(1):0:1);
  WriteLn(i.M(2, 1):0:2, ' ', i.S(6):0:1, ' ', i.Q([1, 2, 5], 0.5):0:1); m := @o.M; WriteLn(m(5, 4):0:2); c := TB; WriteLn(c.K(2):0:1); t := o.M(1, 2) + o.M(4, 3) * i.M(0, 1); WriteLn(t:0:3);
end.
