{ arrays, records, strings; no leak }
{$mode objfpc}{$H+}
type TR = record s: string; n: Integer; end; TA = array of string;
procedure P(const a: TA; r: TR; v: string); var b: TA absolute a; q: TR absolute r; w: string absolute v; begin WriteLn(Length(b), b[1], q.s, q.n, w); w := w + '!'; q.s := q.s + v; WriteLn(v, r.s); end;
var a: TA; r: TR; i: Integer; u: string; begin SetLength(a, 2); for i := 1 to 200000 do begin a[1] := Copy('hello', 1, 3); r.s := Copy('world', 2, 3); r.n := i; u := Copy('zz', 1, 2); if i mod 100000 = 0 then P(a, r, u + 'k'); end; WriteLn(a[1], r.s, u, GetFPCHeapStatus.CurrHeapUsed > 9999999); end.
