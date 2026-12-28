{ operator := from a string: Char, short string, PChar, as arguments too }
{$mode objfpc}{$H+}
type
  TR = record s: string; end;
  TD = record d: Double; end;
operator :=(const A: string): TR; begin Result.s := '<' + A + '>'; end;
operator :=(const A: Double): TD; begin Result.d := A * 2; end;
procedure P(const r: TR); begin WriteLn(r.s); end;
procedure P2(r: TR; n: Integer); begin WriteLn(r.s, n); end;
procedure P3(r: TD); begin WriteLn(r.d:0:2); end;
type TB = class procedure M(const r: TR); procedure N(r: TD); constructor C(r: TR); end;
procedure TB.M(const r: TR); begin WriteLn('m', r.s); end;
procedure TB.N(r: TD); begin WriteLn('n', r.d:0:2); end;
constructor TB.C(r: TR); begin WriteLn('c', r.s); end;
var r: TR; c: Char; ss: string[10]; pc: PChar; b: TB; i: Integer; sg: Single; cu: Currency;
begin
  c := 'k'; ss := 'sh'; pc := 'pch'; i := 3; sg := 1.5; cu := 2.5;
  r := 'a'; WriteLn(r.s); r := c; WriteLn(r.s); r := ss; WriteLn(r.s); r := pc; WriteLn(r.s); r := ''; WriteLn(r.s);
  P('a'); P(c); P(ss); P(pc); P(''); P(c + 'x'); P2('b', 1); P2(c, 2);
  P3(1); P3(i); P3(sg); P3(cu); P3(2.25);
  b := TB.C('q'); b.M('r'); b.M(c); b.M(ss); b.M(pc); b.N(i); b.N(sg); b.Free;
end.
