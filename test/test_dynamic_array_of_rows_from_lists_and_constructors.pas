{ element lists for rows, and TDyn.Create }
{$mode objfpc}{$H+}
type TRow = array[1..2,1..2] of LongInt; TDR = array of TRow; TR1 = array[1..2] of LongInt; TD1 = array of TR1;
  TRec = record a: LongInt; s: string; end; TRD = array of TRec; TX = array[0..1] of TD1; TDX = array of TX;
var d: TDR = (((1,2),(3,4)),((5,6),(7,8))); x: TDX = ((((1,2),(3,4)),((5,6))),(((7,8)),((9,10)))); a, b: TR1; e: TD1; r1, r2: TRec; rr: TRD;
procedure L; var z: TD1 = ((11,12),(13,14)); begin WriteLn(z[1][1], z[0][2]); end;
begin WriteLn(d[1][2][1], d[0][1][2], Length(d)); WriteLn(x[0][0][1][2], x[1][1][0][1], Length(x[0][1]));
a[1] := 1; a[2] := 2; b[1] := 3; b[2] := 4; e := TD1.Create(a, b); WriteLn(e[1][1], e[0][2], Length(e)); L; L;
r1.a := 5; r1.s := 'q'; r2 := r1; r2.s := 'w'; rr := TRD.Create(r1, r2); WriteLn(rr[0].s, rr[1].s, rr[1].a); end.
