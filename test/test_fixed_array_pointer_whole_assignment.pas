{$mode objfpc}{$H+}
type TI = array[1..4] of LongInt; TB = array[0..9] of Byte; TS = array[0..2] of string; TR = array[0..1] of record x, y: LongInt; end; TD = array[0..1] of Double;
var i: TI; b: TB; s: TS; r: TR; d: TD; pi: ^TI; pb: ^TB; ps: ^TS; pr: ^TR; pd: ^TD; k: Integer; h: record p: ^TI; end; ap: array[0..1] of ^TI;
begin for k := 1 to 4 do i[k] := k; for k := 0 to 9 do b[k] := k; for k := 0 to 2 do s[k] := Chr(65 + k); r[1].y := 5; d[1] := 1.5;
  New(pi); New(pb); New(ps); New(pr); New(pd); pi^ := i; pb^ := b; ps^ := s; pr^ := r; pd^ := d;
  WriteLn(pi^[1], pi^[2], pi^[4], ' ', pb^[1], pb^[9], ' ', ps^[0], ps^[1], ps^[2], ' ', pr^[1].y, ' ', pd^[1]:0:1);
  New(h.p); h.p^ := i; WriteLn(h.p^[4]); New(ap[1]); ap[1]^ := i; WriteLn(ap[1]^[4]); i[4] := 9; ap[1]^ := h.p^; h.p^ := i; WriteLn(ap[1]^[4], h.p^[4]); i := ap[1]^; WriteLn(i[4]);
end.
