{$mode objfpc}{$H+}
type TF = string[10]; TH = record f: ^TF; s: ^ShortString; end; TDF = array of TF; TR = record a: string; b: LongInt; end; TDR = array of TR; IA = array of IInterface;
var f: TF; p: ^TF; h: TH; ss: ShortString; d: TDF; q: ^TDF; r: TDR; pr: ^TDR; i: LongInt; hh: record q: ^TDF; r: ^TDR; end;
begin
  f := 'abcdef'; p := @f; SetLength(p^, 3); WriteLn(f); h.f := @f; SetLength(h.f^, 2); WriteLn(f); ss := 'hello'; h.s := @ss; SetLength(h.s^, 4); WriteLn(ss);
  q := @d; SetLength(q^, 2); q^[0] := 'zero'; q^[1] := '0123456789'; SetLength(q^, 3); q^[2] := 'two'; WriteLn(d[0], d[1], d[2]); hh.q := @d; SetLength(hh.q^, 4); hh.q^[3] := 'three'; WriteLn(d[0], d[1], d[2], d[3]);
  pr := @r; hh.r := @r; SetLength(pr^, 2); for i := 0 to 1 do begin pr^[i].a := 's' + Chr(48 + i); pr^[i].b := i; end; SetLength(hh.r^, 3); WriteLn(r[0].a, r[1].a, r[1].b, r[2].a, Length(r)); SetLength(hh.r^, 0); WriteLn(Length(r));
end.
