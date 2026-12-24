{$mode objfpc}{$H+}
type TS = string[10]; TA = array[1..3] of TS; TM = array[0..1, 0..2] of LongInt; TV = array[0..2] of LongInt; TMS = array[0..1, 0..1] of string;
  TPr = procedure(var x: TV); TW = array[1..3] of string[20];
var a, b: TA; p, q: ^TA; m: TM; s: TMS; v: TV; pr: TPr; r: record z: TA; e: LongInt; end; pm: ^TM;
procedure V1(y: TM); begin y[0, 0] := 9; WriteLn(m[0, 0], ' ', y[0, 0]); end;
procedure V2(y: TMS); begin y[0, 0] := 'chg'; WriteLn(s[0, 0], ' ', y[0, 0]); end;
procedure V3(var x: TV); begin x[0] := 4; WriteLn(v[0]); end;
procedure V5(const y: TM); begin m[1, 1] := 3; WriteLn(y[1, 1]); end;
procedure V6(var x: TA); begin WriteLn(Length(x[1])); end;
begin
  a[1] := 'aa'; a[2] := 'bb'; a[3] := 'cc'; New(p); New(q); p^ := a; WriteLn(p^[1], p^[2], p^[3]); q^ := p^; WriteLn(q^[1], q^[2], q^[3]); b := q^; WriteLn(b[1], b[2], b[3]);
  r.e := 5; r.z := p^; WriteLn(r.z[3], r.e); p^ := r.z;
  V1(m); V1(m); WriteLn(m[0, 0]); s[0, 0] := 'org'; V2(s); WriteLn(s[0, 0]); V5(m); pr := @V3; pr(v); New(pm); pm^ := m; V1(pm^); WriteLn(pm^[0, 0]); V6(a);
end.
