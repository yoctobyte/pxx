{ packed array in every place a type can stand. }
{$mode objfpc}
type T = packed array[0..3] of Byte; T2 = array[0..1] of packed array[0..2] of Byte; TD = packed array of Byte; R = packed record a: Byte; b: packed array[1..2] of Word; end;
const c: packed array[0..1] of Byte = (1, 2);
var a: T; b: T2; d: TD; e: packed array['a'..'c'] of Char;
begin a[1] := 2; b[1][2] := 3; SetLength(d, 3); e['b'] := 'x'; WriteLn(SizeOf(T), a[1], SizeOf(T2), b[1, 2], Length(d), c[1], SizeOf(R), e['b']); end.
