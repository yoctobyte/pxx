{$mode objfpc}{$H+}
type R = record v: LongInt; s: string; end; TC = class h: R; st: string; n: LongInt; e: set of Byte; procedure Go; end;
var h: R; st: string; n: LongInt; e: set of Byte; code: Word; c: TC;
procedure TC.Go; begin Str(12, h.s); Str(13, st); Val('44', n, code); Val('45', h.v, code); Include(e, 3); Inc(n); Inc(h.v, 2); Insert('x', st, 1); Delete(h.s, 1, 1); SetLength(st, 2); n := n + 0; h.v := h.v; end;
begin c := TC.Create; c.Go; WriteLn('[', h.s, st, n, h.v, 3 in e, ']', c.h.s, c.st, c.n, c.h.v, 3 in c.e); end.
