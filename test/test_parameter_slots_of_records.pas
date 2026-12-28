{ a record or method pointer parameter before a narrower one; 32-bit too }
{$mode objfpc}{$H+}
type TProc = procedure(const n: string) of object; R3 = record a: Byte; b: Word; end; R8 = record a, b: LongInt; end; R16 = record a, b: Int64; end; R6 = packed record a: LongInt; b: Word; end;
TIt = class S: string; procedure O(const n: string); end;
TC = class F: array of string; V: LongInt; procedure Iter(p: TProc; d: TObject); procedure A(r: R3; q: R8; d: TObject); procedure B(d: TObject; r: R16; q: R3); procedure C(q: R6; r: R8; s: R3); function G(r: R8; o: TObject): R16; end;
procedure TIt.O(const n: string); begin WriteLn(n, S); end;
procedure TC.Iter(p: TProc; d: TObject); begin p(F[0]); WriteLn(V, d = nil); end;
procedure TC.A(r: R3; q: R8; d: TObject); begin r.b := r.b + 1; q.b := q.b + 1; WriteLn(r.a, ' ', r.b, ' ', q.a, ' ', q.b, ' ', V, d = nil); end;
procedure TC.B(d: TObject; r: R16; q: R3); begin r.b := r.b + 1; q.a := 9; WriteLn(r.a, ' ', r.b, ' ', q.a, ' ', q.b, ' ', V, d = Self); end;
procedure TC.C(q: R6; r: R8; s: R3); begin q.b := 7; r.a := 8; s.b := 6; WriteLn(q.a, q.b, r.a, r.b, s.a, s.b, V); end;
function TC.G(r: R8; o: TObject): R16; begin r.b := 5; Result.a := r.a; Result.b := V + Ord(o = Self); end;
var a: TIt; c: TC; x3: R3; x8: R8; x16: R16; x6: R6;
begin a := TIt.Create; a.S := '!'; c := TC.Create; c.V := 42; SetLength(c.F, 2); c.F[0] := 'x'; c.Iter(@a.O, nil); x3.a := 1; x3.b := 2; x8.a := 3; x8.b := 4; x16.a := 5; x16.b := 6; x6.a := 7; x6.b := 8; c.A(x3, x8, nil); c.B(c, x16, x3); c.C(x6, x8, x3); x16 := c.G(x8, c); WriteLn(x16.a, x16.b, x8.b); end.
