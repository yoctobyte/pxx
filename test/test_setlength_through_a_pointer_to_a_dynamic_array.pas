{$mode objfpc}{$H+}
type TD = array of LongInt; PD = ^TD; TDS = array of string; PDS = ^TDS; TDD = array of TD; PDD = ^TDD; PStr1 = ^string; TH = record d: ^TD; p: PD; s: ^string; end;
var d: TD; p: PD; q: ^TD; s: TDS; ps: PDS; dd: TDD; pdd1: PDD; st: string; pst: PStr1; h: TH; ap: array[0..1] of PD; hp: ^TH; i: LongInt; e: TD;
procedure T(x: PD); begin SetLength(x^, Length(x^) + 1); x^[High(x^)] := 77; end;
begin
  p := @d; SetLength(p^, 3); p^[2] := 5; WriteLn(Length(d), d[2], High(p^)); q := @d; SetLength(q^, 5); WriteLn(Length(q^), q^[2]);
  ps := @s; SetLength(ps^, 2); ps^[1] := 'hi'; SetLength(ps^, 4); WriteLn(Length(s), s[1]);
  pdd1 := @dd; SetLength(pdd1^, 2, 3); pdd1^[1][2] := 8; WriteLn(Length(dd), Length(dd[1]), dd[1, 2]); SetLength(pdd1^[0], 9); WriteLn(Length(dd[0]));
  pst := @st; SetLength(pst^, 3); pst^[1] := 'a'; WriteLn(Length(st)); h.d := @d; h.p := @d; h.s := @st; SetLength(h.d^, 6); SetLength(h.p^, 7); SetLength(h.s^, 1); WriteLn(Length(d), st);
  ap[1] := @d; SetLength(ap[1]^, 8); WriteLn(Length(d)); hp := @h; SetLength(hp^.p^, 9); SetLength(hp^.d^, 10); WriteLn(Length(d)); T(@d); WriteLn(Length(d), d[10]);
  e := p^; SetLength(p^, 2); WriteLn(Length(e), Length(d)); e := Copy(p^, 0, 1); WriteLn(Length(e)); for i in p^ do Write(i, ' '); WriteLn; p^ := nil; WriteLn(Length(d));
  Insert(4, p^, 0); Insert(5, p^, 1); Delete(p^, 0, 1); WriteLn(Length(d), d[0]); d := Concat(p^, p^); WriteLn(Length(p^));
end.
