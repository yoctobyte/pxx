{$mode objfpc}{$H+}{$modeswitch advancedrecords}
{ Exit(value) stores what `Result := value` stores: arrays, lists, interfaces,
  implicit operators, char arrays, class references. }
type TE = (ea, eb, ec); TSet = set of TE; TDI = array of Integer; TDSS = array of string; TR = record a, b, c: Integer; s: string; end; TP = record x, y: Byte; end; IFoo = interface function V: Integer; end; TFoo = class(TInterfacedObject, IFoo) function V: Integer; end; TF = function(k: Integer): Integer; TM = procedure of object; TSh = string[5]; TAE = array[TE] of Integer; TAB = array[Boolean] of Char; TAC = array['a'..'c'] of string;
function TFoo.V: Integer; begin Exit(5); end;
function Dbl(k: Integer): Integer; begin Exit(k * 2); end;
function E1(k: Integer): TDI; begin if k = 0 then Exit(nil); if k = 1 then Exit([1, 2, 3]); Exit(TDI.Create(k, k)); end;
function E2(k: Integer): TDSS; begin if k = 0 then Exit(['a', 'b' + 'c']); Exit(Copy(E2(0), 1, 1)); end;
function E3(k: Integer): TR; var r: TR; begin r.a := 1; r.c := 3; r.s := 'rec'; Exit(r); end;
function E4: TP; begin Result.x := 4; Result.y := 5; Exit(Result); end;
function E5(k: Integer): TSet; begin if k = 0 then Exit([]); Exit([ea, ec]); end;
function E6: IFoo; begin Exit(TFoo.Create); end;
function E7: TF; begin Exit(@Dbl); end;
function E8(k: Integer): TSh; begin if k = 0 then Exit('toolong'); Exit('c'); end;
function E9: string; begin Exit('x'); end;
function E10: Integer; begin Exit(12); end;
function E11: Double; begin Exit(3); end;
function E12: Int64; begin Exit(-1); end;
function E13: PChar; begin Exit('pch'); end;
function E14: Char; begin Exit('q'); end;
function E15: TAE; var v: TAE; begin v[eb] := 6; Exit(v); end;
function E16: ShortInt; begin Exit(-7); end;
function E17: TE; begin try Exit(ec); finally WriteLn('fin'); end; end;
function E18: string; var s: string; begin s := 'loc'; try s := s + 'al'; Exit(s); finally s := 'changed'; end; end;
function E19: WideString; begin Exit('wide'); end;
function E20: Single; begin Exit(1.5); end;
function E21: TDI; begin SetLength(Result, 2); Result[1] := 4; try Exit(Result); finally Result[1] := 9; end; end;
type TW = record v: Integer; class operator :=(k: Integer): TW; class operator :=(const w: TW): string; end;
 T2 = array[0..1, 0..2] of Integer; TS = array[0..1] of string; TAD = array[0..1] of TDI;
class operator TW.:=(k: Integer): TW; begin Result.v := k + 100; end;
class operator TW.:=(const w: TW): string; begin WriteStr(Result, 'w', w.v); end;
var gc: array[0..5] of Char = 'chars'; gw: TW; g2: T2; gs: TS; gd: TAD;
function X1: TW; begin Exit(5); end;
function X2: string; begin Exit(gw); end;
function X3: string; begin Exit(gc); end;
function X4: T2; begin Exit(g2); end;
function X5(k: Integer): TS; begin if k = 0 then Exit(gs) else Exit(X5(0)); end;
function X6: TAD; begin Exit(gd); end;
function X7: IInterface; begin Exit(nil); end;
var d: TDI; b: TAB; c: TAC; e: TE; s: TSet; ch: Char; i: Integer; a: TAE;
begin
  gw := 7; g2[1, 2] := 8; gs[1] := 'gs'; SetLength(gd[1], 2); gd[1][1] := 9;
  WriteLn(X1.v, X2, X3, Length(X3), X4[1, 2], X5(1)[1], X6[1][1], X7 = nil);
  WriteLn(Length(E1(0)), Length(E1(1)), E1(1)[2], E1(7)[1]); WriteLn(E2(0)[1], Length(E2(1)), E2(1)[0]); WriteLn(E3(1).c, E3(1).s, E4.y); WriteLn(ea in E5(1), eb in E5(1), E5(0) = []); WriteLn(E6.V, E7()(4)); WriteLn(E8(0), E8(1), E9, E10, E11:0:1, E12, E13, E14, Ord(E17), E18, E19, E20:0:1, E16); WriteLn(E21[1]);
  a[ea] := 1; a[ec] := 3; for i in a do Write(i, ' '); WriteLn; for e in TE do Write(Ord(e)); WriteLn; b[True] := 't'; b[False] := 'f'; for ch in b do Write(ch); WriteLn(b[i > 5], b[1 > 0]); c['b'] := 'cb'; for ch := 'a' to 'c' do Write(Length(c[ch])); WriteLn; s := [eb]; Include(s, ec); Exclude(s, eb); for e in s do Write(Ord(e)); WriteLn;
  d := E1(1); d := Concat(d, [4, 5]); WriteLn(Length(d), d[4]); d := Concat(d, [6], E1(3)); WriteLn(Length(d), d[5], d[7]);
end.
