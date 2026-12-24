{ A method pointer's Self is an argument its signature does not list: on i386,
  arm32 and riscv32 every parameter was marshalled as its left neighbour. A
  Single past the eighth argument on aarch64, and a two-dimensional array past
  the sixteenth parameter anywhere, were wrong too. }
{$mode objfpc}{$H+}
type
  TM = array[0..1, 1..3] of Integer;
  TR = packed record a, b: Integer; end;
  TS = set of (e0, e1, e2);
  C = class
    z: Integer;
    procedure DoD(a: Double);
    procedure DoS(a: Single);
    procedure DoL(a: Int64);
    procedure DoX(a: Integer; b: Int64; c: Single; d: AnsiString; e: Double);
    procedure DoR(a: Integer; r: TR; b: Int64);
    procedure DoQ(a: Integer; s: TS; b: Integer);
    function DoF(a: Double; b: Integer): AnsiString;
    procedure DoM(p0: Integer; p1: Integer; p2: Integer; p3: Integer; p4: Integer; p5: Integer; p6: Integer; p7: Integer; p8: Integer; p9: Integer; p10: Integer; p11: Integer; p12: Integer; p13: Integer; p14: Integer; p15: Integer; const m: TM);
    procedure DoN(const m: TM; p0: Integer; p1: Integer; p2: Integer; p3: Integer; p4: Integer; p5: Integer; p6: Integer; p7: Integer; p8: Integer; p9: Integer; p10: Integer; p11: Integer; p12: Integer; p13: Integer; p14: Integer; p15: Integer);
  end;
  TPD = procedure(a: Double) of object;
  TPS = procedure(a: Single) of object;
  TPL = procedure(a: Int64) of object;
  TPX = procedure(a: Integer; b: Int64; c: Single; d: AnsiString; e: Double) of object;
  TPR = procedure(a: Integer; r: TR; b: Int64) of object;
  TPQ = procedure(a: Integer; s: TS; b: Integer) of object;
  TPF = function(a: Double; b: Integer): AnsiString of object;
procedure C.DoD(a: Double); begin WriteLn(a:0:2, ' ', z); end;
procedure C.DoS(a: Single); begin WriteLn(a:0:2, ' ', z); end;
procedure C.DoL(a: Int64); begin WriteLn(a, ' ', z); end;
procedure C.DoX(a: Integer; b: Int64; c: Single; d: AnsiString; e: Double);
begin WriteLn(a, ' ', b, ' ', c:0:2, ' ', d, ' ', e:0:2, ' ', z); end;
procedure C.DoR(a: Integer; r: TR; b: Int64); begin WriteLn(a, ' ', r.a, ' ', r.b, ' ', b, ' ', z); end;
procedure C.DoQ(a: Integer; s: TS; b: Integer); begin WriteLn(a, ' ', e0 in s, ' ', e2 in s, ' ', b, ' ', z); end;
function C.DoF(a: Double; b: Integer): AnsiString; begin WriteLn(a:0:2, ' ', b, ' ', z); Result := 'res'; end;
procedure C.DoM(p0: Integer; p1: Integer; p2: Integer; p3: Integer; p4: Integer; p5: Integer; p6: Integer; p7: Integer; p8: Integer; p9: Integer; p10: Integer; p11: Integer; p12: Integer; p13: Integer; p14: Integer; p15: Integer; const m: TM); begin WriteLn(m[0,1], ' ', m[0,3], ' ', m[1,1], ' ', m[1,3], ' ', p15, ' ', z); end;
procedure C.DoN(const m: TM; p0: Integer; p1: Integer; p2: Integer; p3: Integer; p4: Integer; p5: Integer; p6: Integer; p7: Integer; p8: Integer; p9: Integer; p10: Integer; p11: Integer; p12: Integer; p13: Integer; p14: Integer; p15: Integer); begin WriteLn(m[0,1], ' ', m[0,3], ' ', m[1,1], ' ', m[1,3], ' ', p15, ' ', z); end;
procedure S8(a, b, c, d, e, f, g, h: Integer; s: Single; t: Double; u: Single);
begin WriteLn(h, ' ', s:0:2, ' ', t:0:2, ' ', u:0:2); end;
var
  o: C; m: TM; i, j: Integer; r: TR; v: Double;
  pd: TPD; ps: TPS; pl: TPL; px: TPX; pr: TPR; pq: TPQ; pf: TPF;
begin
  o := C.Create; o.z := 77;
  pd := @o.DoD; pd(1.5); v := 2.5; pd(v);
  ps := @o.DoS; ps(1.5); ps(v);
  pl := @o.DoL; pl(50000000001); pl(7);
  px := @o.DoX; px(5, 50000000001, 1.25, 'abc', 3.5); px(5, 7, v, 'd', 4);
  r.a := 11; r.b := 22;
  pr := @o.DoR; pr(1, r, 50000000002);
  pq := @o.DoQ; pq(1, [e0], 3);
  pf := @o.DoF; WriteLn(pf(6.5, 9));
  for i := 0 to 1 do for j := 1 to 3 do m[i, j] := i * 10 + 10 + j;
  o.DoM(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, m); o.DoN(m, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
  S8(1, 2, 3, 4, 5, 6, 7, 8, 8.25, 9.5, v);
end.
