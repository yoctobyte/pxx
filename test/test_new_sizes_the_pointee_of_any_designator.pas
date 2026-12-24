{$mode objfpc}{$H+}
type TBig = record a: array[0..24] of Int64; end; PBig = ^TBig; TSmall = record x: LongInt; end; PSmall = ^TSmall; TI = array[1..40] of LongInt; TMat = array[0..9, 0..4] of LongInt; TSA = array[0..9] of string[20];
  PHold = ^THold; THold = record next: PHold; b: PBig; ib: ^TBig; ia: ^TI; m: ^TMat; sa: ^TSA; i64: ^Int64; s: PSmall; bs: array[0..1] of PBig; ibs: array[0..1] of ^TBig; pad: array[0..9] of Int64; end;
  TC = class b: PBig; ia: ^TI; h: THold; procedure Go; end;
var h: THold; ph: PHold; ps: PSmall; c: TC; pb: PBig; bs: array[0..1] of PBig; ibs: array[0..1] of ^TBig; ias: array[0..1] of ^TI; d: array of PBig; ppb: ^PBig; psa: ^TSA; pm: ^TMat; sz: PtrUInt;
procedure Chk(const n: string; p: Pointer; want: PtrUInt); begin if (PPtrUInt(PtrUInt(p) - 8)^ and not PtrUInt(7)) >= want then WriteLn(n, ' ok') else WriteLn(n, ' SHORT '); end;
procedure TC.Go; begin New(b); Chk('self.b', b, 200); New(ia); Chk('self.ia', ia, 160); New(h.b); Chk('self.h.b', h.b, 200); New(h.ia); Chk('self.h.ia', h.ia, 160); end;
procedure VP(var p: PBig; var q: PHold); begin New(p); Chk('var p', p, 200); New(q); Chk('var q', q, SizeOf(THold)); New(q^.b); Chk('q^.b', q^.b, 200); end;
begin
  New(h.next); Chk('h.next', h.next, SizeOf(THold)); New(h.b); Chk('h.b', h.b, 200); New(h.ib); Chk('h.ib', h.ib, 200); New(h.ia); Chk('h.ia', h.ia, 160); New(h.m); Chk('h.m', h.m, 200); New(h.sa); Chk('h.sa', h.sa, 210); New(h.i64); Chk('h.i64', h.i64, 8);
  New(h.bs[1]); Chk('h.bs', h.bs[1], 200); New(h.ibs[1]); Chk('h.ibs', h.ibs[1], 200); New(ph); Chk('ph', ph, SizeOf(THold)); New(ph^.next); Chk('ph^.next', ph^.next, SizeOf(THold)); New(ph^.b); Chk('ph^.b', ph^.b, 200); New(ph^.ia); Chk('ph^.ia', ph^.ia, 160); New(ph^.bs[0]); Chk('ph^.bs', ph^.bs[0], 200); New(ph^.next^.b); Chk('ph^.next^.b', ph^.next^.b, 200); New(ph^.sa); Chk('ph^.sa', ph^.sa, 210);
  c := TC.Create; New(c.b); Chk('c.b', c.b, 200); New(c.ia); Chk('c.ia', c.ia, 160); c.Go; New(bs[1]); Chk('bs', bs[1], 200); New(ibs[1]); Chk('ibs', ibs[1], 200); New(ias[1]); Chk('ias', ias[1], 160); SetLength(d, 2); New(d[1]); Chk('d', d[1], 200); New(ppb); New(ppb^); Chk('ppb^', ppb^, 200); New(psa); Chk('psa', psa, 210); New(pm); Chk('pm', pm, 200); VP(pb, ph);
  with h do begin New(b); Chk('with b', b, 200); New(ia); Chk('with ia', ia, 160); New(next); Chk('with next', next, SizeOf(THold)); end; ps := nil;
end.
