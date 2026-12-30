program test_copies_through_pointers_to_arrays_of_dynamic_arrays;
{$mode objfpc}{$H+}
type TI = array of LongInt; TT = array[0..1] of TI; TA = array of string; TTA = array[1..2] of TA; TR = record z: Byte; n: TT; s: TTA; end;
var p: ^TT; a: ^TTA; q: ^TR; g, h: TT; r: TR; v: TI; x: TTA; i: Integer;
procedure Fill(var d: TT); begin SetLength(d[1], 3); d[1][2] := 33; d[0] := Copy(d[1], 1, 2); end;
function Get(const d: TT; i: Integer): Integer; begin Get := d[1][i]; end;
function Make: TT; begin SetLength(Result[0], 1); Result[0][0] := 12; Result[1] := Result[0]; end;
begin
  i := 1; p := @g; SetLength(g[1], 3); g[1][0] := 1; g[1][1] := 2; g[1][2] := 3; WriteLn(p^[1][2], Length(p^[i]), High(p^[1]), p^[0] = nil, p^[1] = nil);
  p := @h; p^ := g; g[1] := nil; WriteLn(h[1][2], Length(g[1])); g := p^; WriteLn(g[1][0]); Inc(p^[1][1], 5); WriteLn(h[1][1], g[1][1]); New(p); r.n := g; p^ := r.n; WriteLn(p^[1][2]);
  New(q); q^.n := p^; WriteLn(q^.n[1][2]); q^ := r; p^ := q^.n; WriteLn(p^[1][0]); v := Copy(p^[1], 1, 2); WriteLn(v[1], Length(v)); Fill(p^); WriteLn(Get(p^, 2), p^[0][1]); p^ := Make; WriteLn(p^[1][0], Length(p^[0]));
  New(a); SetLength(a^[2], 2); a^[2][1] := 'text' + Chr(65 + i); r.s := a^; x := a^; a^[2][1] := a^[2][1] + '!'; WriteLn(r.s[2][1], x[2][1]); a^[1] := a^[2]; a^[2] := nil; WriteLn(a^[1][1], Length(a^[1][1]), Length(a^[2])); q^.s := x; a^ := q^.s; WriteLn(a^[2][1][5]);
  Dispose(a); Dispose(p); Dispose(q);
end.
