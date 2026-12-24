{$mode objfpc}{$H+}
type TI = array[1..4] of LongInt; TS = string[10]; TA = array[1..3] of TS; TM = array[0..1, 0..2] of LongInt; PI = ^TI;
  TC = class p: ^TI; m: ^TM; s: ^TA; end;
var h: record p: ^TI; end; a, b, c: Pointer; ap: array[0..1] of ^TI; q: ^TI; o: TC; m: ^TM; s: ^TA; d: array of ^TI; n: ^PI;
procedure Gap(const t: string; x: Pointer); begin GetMem(b, 8); WriteLn(t, ' ', Abs(PtrInt(b) - PtrInt(x)) >= 24); end;
begin
  New(h.p); Gap('field', h.p); New(ap[1]); Gap('elem', ap[1]); New(q); Gap('var', q); o := TC.Create; New(o.p); Gap('cls', o.p);
  New(o.m); o.m^[1, 2] := 7; GetMem(b, 8); PLongInt(b)^ := 1; WriteLn(o.m^[1, 2], ' ', SizeOf(o.m^), ' ', SizeOf(h.p^), ' ', SizeOf(ap[1]^), ' ', SizeOf(o.s^));
  New(m); m^[1, 2] := 8; GetMem(b, 8); PLongInt(b)^ := 1; WriteLn(m^[1, 2], ' ', SizeOf(m^)); New(s); s^[3] := 'last'; New(o.s); o.s^[3] := 'olast'; GetMem(b, 8); WriteLn(s^[3], o.s^[3], ' ', SizeOf(s^));
  SetLength(d, 2); New(d[1]); Gap('dyn', d[1]); WriteLn(SizeOf(d[1]^)); New(n); New(n^); Gap('pp', n^);
end.
