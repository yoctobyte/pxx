{ Integer(o.P^) through a field, a property, a result and an element. }
{$mode objfpc}{$H+}
type T = class F: Pointer; function G(i: Integer): Pointer; property P[i: Integer]: Pointer read G; default; property Q: Pointer read F; end; function T.G(i: Integer): Pointer; begin Result := F; end; function H: Pointer; begin H := nil; end;
var o: T; a: array[0..1] of Integer = (7, 8); ar: array[0..0] of Pointer; begin o := T.Create; o.F := @a; ar[0] := @a; WriteLn(Integer(o[0]^)); WriteLn(Integer(o.G(0)^)); WriteLn(Integer(o.Q^)); WriteLn(Integer(o.F^)); WriteLn(Integer(ar[0]^)); WriteLn(Byte(o[0]^), Word(o.P[1]^)); Integer(o[0]^) := 5; WriteLn(a[0], a[1]); end.
