program test_planes_of_managed_rows_to_open_arrays; {$mode objfpc}{$H+}
uses variants;
var kase: Integer;
type R = record s: string; n: Integer; end; IA = interface function n: Integer; end; TI = class(TInterfacedObject, IA) k: Integer; function n: Integer; end; TD = array of Word;
 VS = array[0..1] of string; VV = array[0..1] of Variant; VR = array[0..1] of R; VI = array[0..1] of IA; VD = array[0..1] of TD; VH = array[0..1] of string[5];
 S2 = array[2..4] of VS; V2 = array[2..4] of VV; R2 = array[2..4] of VR; I2 = array[2..4] of VI; D2 = array[2..4] of VD; H2 = array[2..4] of VH;
 TAll = record s: array[0..1] of S2; v: array[0..1] of V2; r: array[0..1] of R2; i: array[0..1] of I2; d: array[0..1] of D2; h: array[0..1] of H2; end; PA = ^TAll; PS = ^S2; C = class a: TAll; end;
function TI.n: Integer; begin result := k; end;
procedure os(const x: array of VS); begin write(length(x), x[high(x)][1], x[0][0], ' '); end; procedure ov(const x: array of VV); begin write(length(x), string(x[high(x)][1]), ' '); end; procedure orr(const x: array of VR); begin write(length(x), x[high(x)][1].s, x[0][1].n, ' '); end; procedure oi(const x: array of VI); begin write(length(x), x[high(x)][1].n, ' '); end; procedure od(const x: array of VD); begin write(length(x), x[high(x)][1][0], ' '); end; procedure oh(const x: array of VH); begin write(length(x), x[high(x)][1], ' '); end;
procedure ws(var x: array of VS); begin x[1][1] := x[1][1] + 'w'; x[0] := x[2]; end; procedure wv(var x: array of VV); begin x[1][1] := x[1][1] + 1; x[0] := x[2]; end; procedure bs(x: array of VS); begin x[0][0] := 'chg'; write(length(x), x[0][0]); end; procedure bv(x: array of VV); begin x[0][0] := 'chg'; write(length(x), string(x[0][0])); end; procedure br(x: array of VR); begin x[0][0].s := 'chg'; write(length(x), x[0][0].s); end;
procedure fil(out a: TAll); var i, j, k, m: Integer; t: TI; begin for i := 0 to 1 do for j := 2 to 4 do for k := 0 to 1 do begin m := i * 100 + j * 10 + k; str(m, a.s[i][j][k]); a.v[i][j][k] := m; str(m, a.r[i][j][k].s); a.r[i][j][k].n := m; t := TI.Create; t.k := m; a.i[i][j][k] := t; setlength(a.d[i][j][k], 1); a.d[i][j][k][0] := m; str(m, a.h[i][j][k]); end; end;
function fs(const a: TAll): S2; begin result := a.s[1]; end; function fv(const a: TAll): V2; begin result := a.v[1]; end; function fd(const a: TAll): D2; begin result := a.d[1]; end; function fr(const a: TAll): R2; begin result := a.r[1]; end;
var a: TAll; p: PA; o: C; s: array[0..1] of S2; v: array[0..1] of V2; s2v: S2; q: PS;
procedure c0; begin os(a.s[1]); ov(a.v[1]); orr(a.r[1]); oi(a.i[1]); od(a.d[1]); oh(a.h[1]); end; procedure c1; begin os(p^.s[1]); ov(p^.v[1]); orr(o.a.r[1]); oi(o.a.i[0]); od(o.a.d[0]); oh(p^.h[0]); end; procedure c2; begin os(s[0]); ov(v[1]); os(s2v); os(q^); end;
procedure c3; begin ws(a.s[1]); write(a.s[1][3][1], a.s[1][2][0], ' '); wv(a.v[0]); write(string(a.v[0][3][1]), string(a.v[0][2][0])); ws(s[1]); write(s[1][3][1], s[1][2][0], s[0][3][1]); end; procedure c4; begin bs(a.s[1]); write(a.s[1][2][0]); bv(a.v[1]); write(string(a.v[1][2][0])); br(a.r[1]); write(a.r[1][2][0].s); end;
procedure c5; begin os(fs(a)); ov(fv(a)); od(fd(a)); orr(fr(a)); bs(fs(a)); end; procedure c6; begin os(s2v[2..3]); os(a.s[1][3]); ov(a.v[1][3]); orr(a.r[1, 4]); od(a.d[0][2]); oh(a.h[1][3]); end;
procedure c7; procedure n; begin os(a.s[1]); ws(s[0]); write(s[0][2][0]); ov(v[0]); bv(v[1]); write(string(v[1][2][0])); end; begin n; end;
var h0: PtrUInt; k, n: Integer;
procedure main;
begin case kase of 0: c0; 1: c1; 2: c2; 3: c3; 4: c4; 5: c5; 6: c6; 7: c7; 8: begin c4; c5; for n := 1 to 3 do begin h0 := getheapstatus.totalallocated; for k := 1 to 10 do begin c0; c4; c5; c6; end; end; write(getheapstatus.totalallocated - h0); end; end; writeln;
end;
begin fil(a); p := @a; o := C.Create; o.a := a; s[0] := a.s[0]; s[1] := a.s[1]; v[0] := a.v[0]; v[1] := a.v[1]; s2v := s[1]; q := @s2v;
  for kase := 0 to 8 do main;
end.
