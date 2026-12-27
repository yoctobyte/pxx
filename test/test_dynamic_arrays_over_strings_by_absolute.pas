{ and over arrays }
{$mode objfpc}{$H+}
function U(const s: AnsiString): LongWord; var b: array of Byte absolute s; begin Result := (b[0] shl 8) or b[1]; end;
var a: array of LongInt; c: array of LongInt absolute a; begin WriteLn(U('AB')); SetLength(a, 3); a[2] := 8; WriteLn(c[2], ' ', Length(c)); end.
