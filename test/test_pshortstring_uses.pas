{$mode objfpc}{$H+}
type TRow = record N: PShortString; I: Integer; end; TBuf = record S: ShortString; Guard: LongWord; end;
var b: TBuf; r: TRow; q: PShortString; a: array[0..2] of ShortString; long: string; i: Integer;
procedure V(var x: ShortString); begin x := x + '!'; end;
function F: PShortString; begin Result := @a[1]; end;
begin
  b.Guard := $CAFE; q := @b.S; SetLength(long, 300); for i := 1 to 300 do long[i] := 'x'; q^ := long; WriteLn(Length(q^), ' ', b.Guard = $CAFE);
  a[0] := 'zero'; a[1] := 'one'; a[2] := 'two'; q := @a[0]; Inc(q); WriteLn(q^, ' ', q[1], ' ', F^, Length(F^), ' ', SizeOf(q^));
  r.N := @a[2]; WriteLn(r.N^, r.N^[1]); V(r.N^); V(PShortString(@a[0])^); WriteLn(a[2], a[0]); New(q); q^ := 'heap'; q^[1] := 'H'; WriteLn(q^); Dispose(q);
  if PShortString(@a[1])^ = 'one' then WriteLn('eq'); long := F^ + 'x'; WriteLn(long); for i := 1 to Length(F^) do Write(F^[i], '.'); WriteLn;
end.
