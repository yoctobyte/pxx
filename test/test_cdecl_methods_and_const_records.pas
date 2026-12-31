program test_cdecl_methods_and_const_records;
{ cdecl methods, called by a gcc library and from above their bodies, and const
  records of cdecl routines: C is given the value; constref is the address. }
{$mode objfpc}{$packrecords c}
const LIB = 'pxxcdeclmeth';
type
  I2 = record a, b: LongInt; end; L3 = record a, b, c: Int64; end; D2 = record a, b: Double; end;
  F3 = record a, b, c: Single; end; DI = record a: Double; b: LongInt; end; C3 = record a: array[0..2] of ShortInt; end;
function c2(k: LongInt; const x: I2; l: LongInt): LongInt; cdecl; external LIB;
function c3f(k: LongInt; const x: L3; l: LongInt): LongInt; cdecl; external LIB name 'c3';
function c4(k: LongInt; const x: D2; l: LongInt): LongInt; cdecl; external LIB;
function c5(k: LongInt; const x: F3; l: LongInt): LongInt; cdecl; external LIB;
function c6(k: LongInt; const x: DI; l: LongInt): LongInt; cdecl; external LIB;
function c7(k: LongInt; const x: C3; l: LongInt): LongInt; cdecl; external LIB;
function cp(k: LongInt; constref x: L3; const y: D2; constref z: D2): LongInt; cdecl; external LIB;
type
  TC4 = function(k: LongInt; const x: D2; l: LongInt): LongInt; cdecl;
  TBase = class
    k: Double;
    function M1(d: Double; i: LongInt; const s: Single): LongInt; virtual; abstract; cdecl;
    function M2(const x: D2; y: L3; i: LongInt): Double; virtual; cdecl;
    function M3(d: Double): D2; cdecl;
    class function S1(d: Double; const x: I2; s: Single): LongInt; static; cdecl;
  end;
  TDer = class(TBase)
    function M1(d: Double; i: LongInt; const s: Single): LongInt; override;
    function M2(const x: D2; y: L3; i: LongInt): Double; override; cdecl;
  end;
  TS1 = function(d: Double; const x: I2; s: Single): LongInt; cdecl;
function m1(f, self: Pointer): LongInt; cdecl; external LIB;
function m2(f, self: Pointer): LongInt; cdecl; external LIB;
function m3(f, self: Pointer): LongInt; cdecl; external LIB;
function s1(f: TS1): LongInt; cdecl; external LIB;

procedure Above;
var o: TBase; x2: I2; x3: L3; x4: D2; r: D2; f: TC4;
begin
  x2.a := 3; x2.b := 4; x3.a := 5; x3.b := 6; x3.c := 7; x4.a := 2; x4.b := 4;
  o := TDer.Create;
  o.k := 100;
  WriteLn(o.M1(2.5, 3, 0.5));
  WriteLn(o.M2(x4, x3, 9):0:2);
  r := o.M3(1.5); WriteLn(r.a:0:2, ' ', r.b:0:2);
  WriteLn(TBase.S1(1.5, x2, 0.5));
  WriteLn(m1(CodePointer(@TDer.M1), o));
  WriteLn(m2(CodePointer(@TDer.M2), o));
  WriteLn(m3(CodePointer(@TBase.M3), o));
  WriteLn(s1(@TBase.S1));
  f := @c4; WriteLn(f(1, x4, 3));
  o.Free;
end;

function TBase.M2(const x: D2; y: L3; i: LongInt): Double; cdecl;
begin Result := x.a + x.b * 10 + y.a * 100 + y.c * 1000 + i * 10000 + k; end;
function TBase.M3(d: Double): D2; cdecl;
begin Result.a := d; Result.b := d * 2 + k; end;
class function TBase.S1(d: Double; const x: I2; s: Single): LongInt; cdecl;
begin Result := Round(d * 2) + x.a * 10 + x.b * 100 + Round(s * 2) * 1000; end;
function TDer.M1(d: Double; i: LongInt; const s: Single): LongInt; cdecl;
begin Result := Round(d * 2) + i * 10 + Round(s * 2) * 100 + Round(k) * 1000; end;
function TDer.M2(const x: D2; y: L3; i: LongInt): Double; cdecl;
begin Result := inherited M2(x, y, i) + 0.5; end;

var v2: I2; v3: L3; v4: D2; v5: F3; v6: DI; v7: C3;
begin
  v2.a := 2; v2.b := 4; v3.a := 2; v3.b := 0; v3.c := 4; v4.a := 2; v4.b := 4; v5.a := 2; v5.b := 0; v5.c := 4;
  v6.a := 2; v6.b := 4; v7.a[0] := 2; v7.a[1] := 0; v7.a[2] := 4;
  WriteLn(c2(1, v2, 3)); WriteLn(c3f(1, v3, 3)); WriteLn(c4(1, v4, 3));
  WriteLn(c5(1, v5, 3)); WriteLn(c6(1, v6, 3)); WriteLn(c7(1, v7, 3));
  WriteLn(cp(1, v3, v4, v4));
  Above;
end.
