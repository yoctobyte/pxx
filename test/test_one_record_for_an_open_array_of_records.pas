{ One record is an array of one; an overload taking the record wins. }
{$mode objfpc}{$H+}
type TRec = record n: Integer; s: string; end; TP = record x, y: Integer; end; TW = record r: TRec; a: array[0..1] of TRec; end;
procedure R(const a: array of TRec); begin WriteLn('R', Length(a), a[0].n, a[0].s); end;
procedure RV(a: array of TRec); begin a[0].s := 'x'; WriteLn('RV', Length(a), a[0].n, a[0].s); end;
procedure RR(var a: array of TRec); begin a[0].s := 'x'; WriteLn('RR', Length(a), a[0].n, a[0].s); end;
procedure P(const a: array of TP); begin WriteLn('P', Length(a), a[High(a)].y); end;
procedure PV(var a: array of TP); begin a[0].y := 9; end;
procedure O(const a: array of TP); overload; begin WriteLn('Oarr', Length(a)); end;
procedure O(const a: TP); overload; begin WriteLn('Orec', a.y); end;
var q: TRec; t: TP; w: TW; d: array of TRec; u: array[1..2] of TP;
begin q.n := 1; q.s := 'q'; t.y := 6; w.r := q; w.a[1] := q; SetLength(d, 2); d[1] := q; u[2] := t;
  R(q); RV(q); WriteLn(q.s); RR(q); WriteLn(q.s); R(w.r); R(w.a[1]); R(w.a); R(d[1]); R(d); P(t); PV(t); P(t); P(u); P(u[2]); O(t); O(u); O([t]); O(u[1]); P([t, u[2]]); end.
