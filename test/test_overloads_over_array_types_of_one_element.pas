{ Overloads over a matrix, a vector, a pair and dynamic arrays, all of Integer; the argument a variable, field, row, dereference or result. }
{$mode objfpc}{$H+}
type T3 = array[1..3, 1..3] of Integer; TVec = array[1..3] of Integer; T2 = array[1..2] of Integer; TD = array of Integer; TDD = array of TD; TS = array[1..3] of string; TB = array[1..3] of Byte; TR = record x: Integer; end; TRA = array[0..1] of TR; TV = array of TVec; TFD = array[0..1] of TD;
function M(const a: T3): string; overload; begin M := 'T3'; end;
function M(const a: TVec): string; overload; begin M := 'TVec'; end;
function M(const a: T2): string; overload; begin M := 'T2'; end;
function M(const a: TD): string; overload; begin M := 'TD'; end;
function M(const a: TDD): string; overload; begin M := 'TDD'; end;
function M(const a: TS): string; overload; begin M := 'TS'; end;
function M(const a: TB): string; overload; begin M := 'TB'; end;
function M(const a: TRA): string; overload; begin M := 'TRA'; end;
function M(const a: TV): string; overload; begin M := 'TV'; end;
function M(const a: TFD): string; overload; begin M := 'TFD'; end;
function M(const a: Integer): string; overload; begin M := 'Integer'; end;
function N(const a, b: T3): string; overload; begin N := '33'; end;
function N(const a: T3; const v: TVec): string; overload; begin N := '3v'; end;
function N(const a: TVec; const v: T3): string; overload; begin N := 'v3'; end;
function N(const a: T3; k: Integer): string; overload; begin N := '3i'; end;
function K(var a: TVec): string; overload; begin K := 'v'; end;
function K(var a: T3): string; overload; begin K := '3'; end;
function G3: T3; begin FillChar(Result, SizeOf(Result), 0); end; function GV: TVec; begin FillChar(Result, SizeOf(Result), 0); end; function GD: TD; begin Result := nil; end;
type TC = class f3: T3; fv: TVec; fd: TD; fdd: TDD; end; P3 = ^T3; PV = ^TVec;
var a: T3; v: TVec; b: T2; d: TD; dd: TDD; s: TS; y: TB; r: TRA; tvv: TV; fd: TFD; c: TC; p: P3; q: PV; ar: array[0..1] of T3; 
begin SetLength(dd, 1); SetLength(tvv, 1); c := TC.Create; p := @a; q := @v;
WriteLn(M(a), ' ', M(v), ' ', M(b), ' ', M(d), ' ', M(dd), ' ', M(s), ' ', M(y), ' ', M(r), ' ', M(tvv), ' ', M(fd), ' ', M(v[1]));
WriteLn(M(a[1]), ' ', M(dd[0]), ' ', M(tvv[0]), ' ', M(fd[1]), ' ', M(ar[1]), ' ', M(ar[1][2]), ' ', M(a[1, 2]));
WriteLn(M(c.f3), ' ', M(c.fv), ' ', M(c.fd), ' ', M(c.fdd), ' ', M(p^), ' ', M(q^), ' ', M(G3), ' ', M(GV), ' ', M(GD), ' ', M(p^[1]), ' ', M(c.f3[2]));
WriteLn(N(a, a), ' ', N(a, v), ' ', N(v, a), ' ', N(a, 1), ' ', N(a, a[1]), ' ', N(a[2], a), ' ', N(G3, GV), ' ', N(c.f3, p^), ' ', N(p^, q^), ' ', K(a), ' ', K(v), ' ', K(a[1]), ' ', K(c.f3), ' ', K(p^)); end.
