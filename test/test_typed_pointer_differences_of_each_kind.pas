{ differences of typed and untyped pointers under T+ }
{$mode objfpc}{$T+}
var a: array[0..9] of Integer; p, q: PInteger; u: Pointer; b: array[0..9] of Word; pw: PWord;
begin
  p := @a[1]; q := @a[5]; u := @a[5]; pw := @b[2];
  Write(q - p, ' ', @a[5] - p, ' ', p - @a[5], ' ', @a[5] - @a[1], ' ', u - p, ' ', p - u, ' ', u - u);
  WriteLn(' ', u - @a[1], ' ', @a[1] - u, ' ', PByte(q) - PByte(p), ' ', @b[4] - pw, ' ', pw - @b[4]);
end.
