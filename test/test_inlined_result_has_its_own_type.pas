{$mode objfpc}
program test_inlined_result_has_its_own_type;
var s: ShortInt; b: Byte; i: LongInt; w: LongWord; bo: Boolean;
function F1: Byte; begin F1 := s; end;
function F2: Byte; begin Result := s; end;
function F3: Byte; begin if b = 0 then Exit(s); Result := s; end;
function F4: ShortInt; begin F4 := b; end;
function F5(x: LongInt): SmallInt; begin F5 := x; end;
function F6: LongInt; begin F6 := w; end;
function F7: LongWord; begin F7 := i; end;
function F8: LongBool; begin F8 := bo; end;
function F9(x: LongInt): Byte; begin F9 := x + 1; end;
var r: Byte; q: Int64;
begin s := -1; b := 200; i := -7; w := 3000000000; bo := True;
WriteLn(F1, ' ', F2, ' ', F3, ' ', F4, ' ', F5(70000), ' ', F6, ' ', F7, ' ', Ord(F8), ' ', F9(255));
r := F1; q := F1; WriteLn(r, ' ', q, ' ', F1 + 1, ' ', F1 = 255, ' ', F4 < 0); q := F7; WriteLn(q); q := F6; WriteLn(q);
end.
