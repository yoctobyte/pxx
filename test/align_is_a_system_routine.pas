{ Align is a System routine in fpc, both overloads: the address rounded up to
  a multiple of the alignment, called with no `uses` (FPC machoutils.pas:505).
  A unit's own align (FPC cutils.pas declares three) still wins inside it.
  Output is fpc 3.2.2's. feature-b-align-in-the-system-surface }
program align_is_a_system_routine;
{$mode objfpc}
var
  p: PtrUInt;
  q: Pointer;
  buf: array[0..63] of byte;
  i, total: longint;

function align(i, a: longint): longint; overload;
begin
  Result := -(i + a);
end;

begin
  p := 13;
  writeln(System.Align(p, 4), ' ', System.Align(p, 8), ' ', System.Align(PtrUInt(16), 8), ' ',
          System.Align(PtrUInt(0), 16), ' ', System.Align(PtrUInt(1), 1), ' ', System.Align(PtrUInt(7), 3));
  q := @buf[3];
  writeln(PtrUInt(System.Align(q, 8)) mod 8, ' ',
          PtrUInt(System.Align(q, 8)) - PtrUInt(q) < 8);
  writeln(align(5, 3));
  total := 0;
  for i := 0 to 999 do
    total := total + longint(System.Align(PtrUInt(i), 16));
  writeln(total);
end.
