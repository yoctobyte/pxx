{ A short string field, result or cast in a Variant and back; and, or, xor, not of Boolean Variants. }
{$mode objfpc}{$H+}
uses Variants;
type TS = string[20]; TR = record N: TS; W: WordBool; A: array[0..5] of Char; end; PS = ^TS;
function FS: TS; begin FS := 'res'; end;
procedure T(const x: Variant); begin WriteLn('T ', x); end;
var v, w: Variant; r: TR; s: TS; p: PS; a: array[0..1] of TS; o: array of Variant; ss: ShortString; b: Boolean;
begin
  r.N := 'field'; s := 'var'; p := @a[1]; a[1] := 'elem'; ss := 'short'; r.W := True; r.A := 'abc'; SetLength(o, 2);
  v := r.N; WriteLn(v); v := FS; WriteLn(v); v := p^; WriteLn(v); v := string(s); WriteLn(v); v := string(r.N); WriteLn(v);
  v := r.A; WriteLn(v); v := r.W; WriteLn(v); T(r.N); T(FS); T(string(s)); T(ss); T(r.W);
  v := VarArrayOf([s, r.N, FS]); WriteLn(v[0], ' ', v[1], ' ', v[2]);
  v := 'abc'; r.N := v; a[0] := v; p^ := v; WriteLn(r.N, Length(r.N), a[0], a[1]); v := 5; r.N := v; WriteLn(r.N);
  r.N := 'x'; o[0] := r.N; o[1] := o[0]; WriteLn(o[1] = r.N, r.N = o[1], o[1] + r.N, r.N + o[1], o[0] < FS);
  v := True; w := False; WriteLn(v and w, ' ', v or w, ' ', v xor w, ' ', not v, ' ', not w);
  WriteLn(VarType(v and w) = varBoolean, VarType(not v) = varBoolean); b := v and not w; WriteLn(b);
  v := 6; WriteLn(not v, ' ', v and 3, ' ', v or 1); v := not v; WriteLn(v);
end.
