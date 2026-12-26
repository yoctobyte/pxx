{ With SysUtils, which has a string Copy. }
{$mode delphi}{$H+}
uses SysUtils;
type TR = record A: TArray<string>; B: array of array of string; C: TArray<Integer>; end; TC = class A: TArray<string>; end;
procedure Show(const x: array of string); var s: string; begin Write(Length(x), ':'); for s in x do Write(s, ' '); WriteLn; end;
var r: TR; c: TC; p: ^TArray<string>; f: array[0..1] of TArray<string>; i: Integer; s: string;
begin
  c := TC.Create; SetLength(r.A, 4); for i := 0 to 3 do r.A[i] := 'v' + IntToStr(i); c.A := Copy(r.A, 1, 2); Show(c.A);
  SetLength(r.B, 2); r.B[1] := Copy(r.A, 2, 9); Show(r.B[1]); p := @r.A; f[0] := Copy(p^, 1, 1); Show(f[0]); f[1] := Copy(f[0]); Show(f[1]); Show(Copy(c.A, 1, 1));
  Delete(r.A, 0, 1); Show(r.A); Insert('new', r.A, 1); Show(r.A); Delete(r.B[1], 0, 1); Show(r.B[1]); Insert('q', r.B[1], 0); Show(r.B[1]); r.A := Concat(r.A, c.A); Show(r.A); Insert(['a', 'b'], c.A, 1); Show(c.A);
  s := r.A[0]; WriteLn(Copy(s, 1, 1), Copy(r.A[1], 2, 1), Copy(c.A[0], 1, 9)); r.C := [3, 1, 2]; r.C := Copy(r.C, 1, 2); WriteLn(r.C[0], r.C[1], Length(r.C)); c.Free;
end.
