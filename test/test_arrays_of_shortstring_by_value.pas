program test_arrays_of_shortstring_by_value;
{$mode objfpc}{$H+}
type S7 = string[7]; TS = array[1..4] of ShortString; T7 = array[1..4] of S7; TM = array[1..3] of TS; TR = record b: Byte; f: TS; end; TC = class c: TS; r: TR; end; TD = array of TS;
function Same(x: TS): TS; begin Result := x; end;
function SameC(const x: TS): TS; begin Result := x; end;
function Same7(x: T7): T7; begin Result := x; end;
function SameR(x: TR): TR; begin Result := x; end;
procedure Put(var d: TS; const s: TS); begin d := s; end;
procedure W(const n: string; const a: TS); begin WriteLn(n, ' ', a[1], '|', a[2], '|', a[3], '|', a[4]); end;
var a, b: TS; m: TM; r, q: TR; c: TC; d: TD; p: ^TM; u, v: T7; i: Integer;
procedure Loc; var a, b: TS; m: TM; r: TR; i: Integer; begin i := 1; for i := 1 to 4 do a[i] := 'loc' + Chr(48 + i); b := a; W('L1', b); b := Same(a); W('L2', b); m[2] := Same(b); W('L3', m[2]); m[3] := m[2]; W('L4', m[3]); r.f := Same(m[3]); W('L5', r.f); r := SameR(r); W('L6', r.f); b := SameC(r.f); W('L7', b); a := Same(a); W('L8', a); end;
begin
  for i := 1 to 4 do begin a[i] := 'glob' + Chr(48 + i); u[i] := 'u' + Chr(48 + i); end; i := 1;
  b := a; W('1', b); b := Same(a); W('2', b); m[2] := Same(a); W('3', m[2]); m[i] := m[i + 1]; W('4', m[1]); r.f := Same(m[1]); W('5', r.f); q := SameR(r); W('6', q.f);
  c := TC.Create; c.c := Same(q.f); W('7', c.c); c.c := Same(c.c); W('8', c.c); c.r := q; W('9', c.r.f); c.r.f := Same(c.r.f); W('10', c.r.f); New(p); p^[2] := Same(c.c); W('11', p^[2]); c.c := p^[2]; W('12', c.c); p^[i] := Same(p^[i + 1]); W('13', p^[1]); a := Same(a); W('14', a);
  SetLength(d, 2); d[1] := Same(a); W('15', d[1]); d[0] := d[1]; W('16', d[0]); v := u; WriteLn(v[1], v[4]); v := Same7(u); WriteLn(v[1], v[4]); Put(b, m[1]); W('17', b); Put(m[3], c.c); W('18', m[3]); W('19', Same(m[3])); b[2] := b[1] + 'z' + b[2]; W('20', b); a[i] := a[i + 1]; W('21', a); m[1][2] := a[3]; W('22', m[1]); m[2][i] := m[2][i] + 'z' + m[2][i + 2]; W('23', m[2]); Loc;
end.
