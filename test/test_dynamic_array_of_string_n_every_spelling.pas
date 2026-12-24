{$mode objfpc}{$H+}
type TF = string[10]; TDF = array of TF; PDF = ^TDF; TDD = array of TDF; TR = record d: TDF; p: PDF; q: ^TDF; end; TC = class d: TDF; function G: TDF; end;
var d, e: TDF; q: ^TDF; p: PDF; r: TR; pr: ^TR; dd: TDD; pdd: ^TDD; ap: array[0..1] of PDF; c: TC; i: LongInt; s: string;
function Mk: TDF; begin SetLength(Result, 3); Result[0] := 'mk0'; Result[1] := 'mk1'; Result[2] := 'mk2'; end;
function TC.G: TDF; begin Result := d; end;
procedure Sh(const t: string; const x: array of TF); var j: LongInt; begin Write(t); for j := 0 to High(x) do Write(' ', x[j]); WriteLn; end;
procedure V(var x: TDF); begin x[1] := 'vv'; SetLength(x, Length(x) + 1); x[High(x)] := 'end'; end;
begin
  SetLength(d, 3); d[0] := 'zero'; d[1] := '0123456789'; d[2] := 'two'; q := @d; p := @d; r.d := d; r.p := @d; r.q := @d; pr := @r; ap[1] := @d;
  WriteLn(q^[0], p^[1], r.p^[2], r.q^[1], pr^.p^[1], pr^.q^[2], pr^.d[1], ap[1]^[1]); q^[1] := 'aa'; p^[2] := 'bb'; r.p^[0] := 'cc'; Sh('d', d); r.q^[1] := 'dd'; ap[1]^[2] := 'ee'; Sh('d', d); Sh('q', q^); Sh('rp', r.p^);
  for i := 0 to High(q^) do Write(q^[i], ' '); for s in q^ do Write(s, ' '); WriteLn; V(q^); V(r.p^); Sh('v', d); e := Copy(q^, 1, 2); Sh('copy', e); e := q^; Sh('asg', e);
  WriteLn(Mk[1], Mk()[2]); e := Mk; Sh('mk', e); Sh('mkd', Mk); c := TC.Create; c.d := e; WriteLn(c.d[1], c.G[2], c.G()[1]); Sh('g', c.G);
  SetLength(dd, 2, 2); dd[1][1] := 'x11'; dd[1][0] := 'x10'; pdd := @dd; pdd^[0][1] := 'x01'; WriteLn(pdd^[1][1], pdd^[1][0], dd[0][1]); SetLength(pdd^[1], 3); pdd^[1][2] := 'x12'; Sh('dd', dd[1]); Sh('pdd', pdd^[1]);
  Insert('ins', q^, 1); Sh('ins', d); Delete(q^, 0, 1); Sh('del', d); e := Concat(d, Mk); Sh('cat', e);
end.
