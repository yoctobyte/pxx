{ T+: @a[5] - @a[2] in elements }
{$mode objfpc}{$T+}
type TR = record a, b, c: Integer; end; PR = ^TR; var a: array[0..9] of Integer; p: PInteger; r: array[0..4] of TR; q: PR; begin p := @a[4]; WriteLn(p - @a[0], ' ', @a[5] - @a[2]); q := @r[3]; WriteLn(q - @r[1]); end.
