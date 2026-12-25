{ A body may leave out the parameters and the result type its declaration gave. }
program h1;
{$mode delphi}{$H+}
type
 TA = array of Integer; TR = record a, b: Integer; end; TF = array[0..2] of Byte; PI = ^Integer; TE = (x1, x2);
 I = interface function Z: string; end;
 T = class(TInterfacedObject, I) F: Integer; function Z: string; function A(n: Integer): TA; function R(n: Integer): TR; function Fx: TF; function P: PI; function E: TE; function S(const q: string; k: Integer = 3): string; class function C(d: Double): Double; function O: T; function V(x: Integer): Integer; overload; function V(const x: string): string; overload; function It: I; constructor Create(n: Integer); end;
function Fwd(a: Integer; const b: string): string; forward;
function Fwd2: Integer; forward;
function T.Z; begin Result := 'z'; end;
function T.A; begin SetLength(Result, n); Result[n - 1] := n * 2; end;
function T.R; begin Result.a := n; Result.b := n + 1; end;
function T.Fx; begin Result[1] := 7; end;
function T.P; begin Result := @F; end;
function T.E; begin Result := x2; end;
function T.S; begin Result := q + Chr(48 + k); end;
class function T.C; begin Result := d / 2; end;
function T.O; begin Result := Self; end;
function T.V(x: Integer): Integer; begin Result := x + 1; end;
function T.V(const x: string): string; begin Result := x + '!'; end;
function T.It; begin Result := Self; end;
constructor T.Create; begin F := n; end;
function Fwd; begin Result := b + b; if a > 1 then Result := Result + 'x'; end;
function Fwd2; begin Fwd2 := 12; end;
var o: T; k: I;
begin o := T.Create(5); k := o; WriteLn(o.Z, Length(o.A(4)), o.A(4)[3], o.R(2).b, o.Fx[1], o.P^, Ord(o.E), o.S('q'), o.S('w', 5), T.C(5):0:2, o.O.F, o.V(1), o.V('v'), o.It.Z, Fwd(2, 'ab'), Fwd2); end.
