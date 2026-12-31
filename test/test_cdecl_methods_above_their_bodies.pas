program test_cdecl_methods_above_their_bodies;
{$mode objfpc}{$H+}
type
  TR2 = record a, b: Double; end;
  TR3 = record a, b, c: LongInt; end;
  TR1 = record a: Byte; b: Single; end;
  TBig = record a, b, c, d: Int64; end;
  ICalc = interface
    function Mul(a: Double; n: Integer; b: Single): Double; cdecl;
    function Rec(const x: TR2; y: TR3; z: TR1): Double; cdecl;
  end;
  TA = class(TInterfacedObject, ICalc)
    k: Double;
    function Mul(a: Double; n: Integer; b: Single): Double; virtual; cdecl;
    function Rec(const x: TR2; y: TR3; z: TR1): Double; cdecl;
    function Big(x: TBig; d: Double; y: TBig): Int64; cdecl;
    function Get(d: Double): TR2; cdecl;
    function Get3(d: Double; i: Integer): TR3; cdecl;
    function Txt(const s: string; d: Double): string; cdecl;
    class function CF(d: Double; r: TR2): Double; cdecl;
    class function SF(d: Double; r: TR2; i: Integer): Double; static; cdecl;
    procedure Many(a, b, c, d, e, f, g, h: Double; i, j, k1, l, m, n: Integer; var o: Double); cdecl;
  end;
  TB = class(TA)
    function Mul(a: Double; n: Integer; b: Single): Double; override;
  end;
  TSF = function(d: Double; r: TR2; i: Integer): Double; cdecl;
  TMF = function(a: Double; n: Integer; b: Single): Double of object; cdecl;

procedure Above;
var o: TA; r2: TR2; r3: TR3; r1: TR1; b: TBig; i: ICalc; f: TSF; m: TMF; q: Double; x: TR2; y: TR3;
begin
  r2.a := 1.5; r2.b := 2.25; r3.a := 1; r3.b := 2; r3.c := 3; r1.a := 7; r1.b := 0.5;
  b.a := 10; b.b := 20; b.c := 30; b.d := 40;
  o := TB.Create; o.k := 100;
  WriteLn(o.Mul(1.5, 3, 0.25):0:3);
  WriteLn(o.Rec(r2, r3, r1):0:3);
  WriteLn(o.Big(b, 2.5, b));
  x := o.Get(4.5); WriteLn(x.a:0:3, ' ', x.b:0:3);
  y := o.Get3(4.5, 8); WriteLn(y.a, ' ', y.b, ' ', y.c);
  WriteLn(o.Txt('abc', 2.5));
  WriteLn(o.CF(1.25, r2):0:3, ' ', TB.CF(1.25, r2):0:3);
  WriteLn(TA.SF(1.25, r2, 4):0:3);
  o.Many(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, q); WriteLn(q:0:3);
  f := @TA.SF; WriteLn(f(1.25, r2, 4):0:3);
  i := o; WriteLn(i.Mul(1.5, 3, 0.25):0:3, ' ', i.Rec(r2, r3, r1):0:3);
end;

function TA.Mul(a: Double; n: Integer; b: Single): Double; cdecl;
begin Result := a * n + b end;
function TB.Mul(a: Double; n: Integer; b: Single): Double; cdecl;
begin Result := inherited Mul(a, n, b) + k end;
function TA.Rec(const x: TR2; y: TR3; z: TR1): Double; cdecl;
begin Result := x.a + x.b * 10 + y.a * 100 + y.b * 200 + y.c * 300 + z.a * 1000 + z.b end;
function TA.Big(x: TBig; d: Double; y: TBig): Int64; cdecl;
begin Result := x.a + x.d + Trunc(d * 100) + y.b * 1000 + y.c * 10000 end;
function TA.Get(d: Double): TR2; cdecl;
begin Result.a := d; Result.b := d * 2 + k end;
function TA.Get3(d: Double; i: Integer): TR3; cdecl;
begin Result.a := Trunc(d); Result.b := i; Result.c := Trunc(k) end;
function TA.Txt(const s: string; d: Double): string; cdecl;
begin Str(d:0:2, Result); Result := s + Result end;
class function TA.CF(d: Double; r: TR2): Double; cdecl;
begin Result := d + r.a + r.b end;
class function TA.SF(d: Double; r: TR2; i: Integer): Double; cdecl;
begin Result := d + r.a * i + r.b end;
procedure TA.Many(a, b, c, d, e, f, g, h: Double; i, j, k1, l, m, n: Integer; var o: Double); cdecl;
begin o := a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + i * 9 + j + k1 + l + m + n * 1000 end;

begin
  Above;
end.
