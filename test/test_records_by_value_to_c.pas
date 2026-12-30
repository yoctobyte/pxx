program test_records_by_value_to_c;
{ Records by value in cdecl routines go as C passes them, to a gcc library and
  back through callbacks. }
{$mode objfpc}{$packrecords c}
const LIB = 'pxxrecbyval';
type I1 = record a: LongInt; end; I2 = record a, b: LongInt; end; I3 = record a, b, c: LongInt; end; L3 = record a, b, c: Int64; end; D2 = record a, b: Double; end; F3 = record a, b, c: Single; end; C3 = record a: array[0..2] of ShortInt; end; DI = record a: Double; b: LongInt; end;
function a1(k: LongInt; x: I1; l: LongInt): LongInt; cdecl; external LIB;
function a2(k: LongInt; x: I2; l: LongInt): LongInt; cdecl; external LIB;
function a3(k: LongInt; x: I3; l: LongInt): LongInt; cdecl; external LIB;
function a4(k: LongInt; x: L3; l: LongInt): LongInt; cdecl; external LIB;
function a5(k: LongInt; x: D2; l: LongInt): LongInt; cdecl; external LIB;
function a6(k: LongInt; x: F3; l: LongInt): LongInt; cdecl; external LIB;
function a7(k: LongInt; x: C3; l: LongInt): LongInt; cdecl; external LIB;
function a8(k: LongInt; x: DI; l: LongInt): LongInt; cdecl; external LIB;
function r1(k: LongInt): I1; cdecl; external LIB;
function r2(k: LongInt): I2; cdecl; external LIB;
function r3(k: LongInt): I3; cdecl; external LIB;
function r4(k: LongInt): L3; cdecl; external LIB;
function r5(k: LongInt): D2; cdecl; external LIB;
function r6(k: LongInt): F3; cdecl; external LIB;
function r7(k: LongInt): C3; cdecl; external LIB;
function r8(k: LongInt): DI; cdecl; external LIB;
type G2 = function(k: LongInt; x: I2; l: LongInt): LongInt; cdecl; G4 = function(k: LongInt; x: L3; l: LongInt): LongInt; cdecl; G5 = function(k: LongInt; x: D2; l: LongInt): LongInt; cdecl;
H2 = function(k: LongInt): I2; cdecl; H4 = function(k: LongInt): L3; cdecl; H5 = function(k: LongInt): D2; cdecl;
function b2(f: G2): LongInt; cdecl; external LIB; function b4(f: G4): LongInt; cdecl; external LIB; function b5(f: G5): LongInt; cdecl; external LIB;
function e2(f: H2): LongInt; cdecl; external LIB; function e4(f: H4): LongInt; cdecl; external LIB; function e5(f: H5): LongInt; cdecl; external LIB;
function p2(k: LongInt; x: I2; l: LongInt): LongInt; cdecl; begin Result := k + x.a * 10 + l * 100 + x.b * 1000; end;
function p4(k: LongInt; x: L3; l: LongInt): LongInt; cdecl; begin Result := k + x.a * 10 + l * 100 + x.c * 1000; end;
function p5(k: LongInt; x: D2; l: LongInt): LongInt; cdecl; begin Result := k + Round(x.a) * 10 + l * 100 + Round(x.b) * 1000; end;
function q2(k: LongInt): I2; cdecl; begin Result.a := k; Result.b := k + 1; end;
function q4(k: LongInt): L3; cdecl; begin Result.a := k; Result.b := 0; Result.c := k + 1; end;
function q5(k: LongInt): D2; cdecl; begin Result.a := k; Result.b := k + 1; end;
var v1: I1; v2: I2; v3: I3; v4: L3; v5: D2; v6: F3; v7: C3; v8: DI;
begin
v1.a := 2; v2.a := 2; v2.b := 4; v3.a := 2; v3.c := 4; v4.a := 2; v4.c := 4; v5.a := 2; v5.b := 4; v6.a := 2; v6.c := 4; v7.a[0] := 2; v7.a[2] := 4; v8.a := 2; v8.b := 4;
WriteLn('a1 ', a1(1, v1, 3)); WriteLn('a2 ', a2(1, v2, 3)); WriteLn('a3 ', a3(1, v3, 3)); WriteLn('a4 ', a4(1, v4, 3)); WriteLn('a5 ', a5(1, v5, 3)); WriteLn('a6 ', a6(1, v6, 3)); WriteLn('a7 ', a7(1, v7, 3)); WriteLn('a8 ', a8(1, v8, 3));
v1 := r1(8); WriteLn('r1 ', v1.a); v2 := r2(8); WriteLn('r2 ', v2.a, v2.b); v3 := r3(8); WriteLn('r3 ', v3.a, v3.c); v4 := r4(8); WriteLn('r4 ', v4.a, v4.c); v5 := r5(8); WriteLn('r5 ', v5.a:0:0, v5.b:0:0); v6 := r6(8); WriteLn('r6 ', v6.a:0:0, v6.c:0:0); v7 := r7(8); WriteLn('r7 ', v7.a[0], v7.a[2]); v8 := r8(8); WriteLn('r8 ', v8.a:0:0, v8.b);
WriteLn('b2 ', b2(@p2)); WriteLn('b4 ', b4(@p4)); WriteLn('b5 ', b5(@p5)); WriteLn('e2 ', e2(@q2)); WriteLn('e4 ', e4(@q4)); WriteLn('e5 ', e5(@q5));
end.
