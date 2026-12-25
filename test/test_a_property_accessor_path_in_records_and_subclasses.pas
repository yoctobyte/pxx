{ ...in advanced records, through managed fields, inherited. }
program a4;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
type TIn = record s: string; k: array[1..3] of Word; e: (red, green); d: array of Integer; p: procedure(x: Integer); end;
 TR = record In1: TIn; A: array[0..2] of TIn; property S: string read In1.s write In1.s; property S2: string read A[2].s write A[2].s; end;
 TB = class private FI: TIn; FA: array[-1..1] of TIn; FC: array[0..2] of string; FD: array[0..1] of Double; procedure SetK(v: Word); public property S: string read FI.s write FI.s; property C1: string read FC[1] write FC[1]; property K2: Word read FI.k[2] write SetK; property AK: Word read FA[-1].k[3] write FA[-1].k[3]; property D: Double read FD[1] write FD[1]; end;
 TD = class(TB) FZ: Integer; procedure Go; property ZZ: string read FI.s; end;
procedure TB.SetK(v: Word); begin FI.k[2] := v + 1; end;
procedure TD.Go; begin S := S + '!'; C1 := C1 + '?'; K2 := K2 + 1; AK := AK + 2; D := D / 2; FZ := 5; WriteLn(S, C1, K2, AK, D:0:2, ZZ, FZ); with Self do WriteLn(S, AK); end;
var b: TD; i: Integer; r: TR;
begin for i := 1 to 3 do begin b := TD.Create; b.S := 's' + IntToStr(i); b.C1 := 'c' + IntToStr(i); b.K2 := 4; b.AK := 5; b.D := 3; b.Go; WriteLn(b.S); b.Free; end; r.S := 'q'; r.S2 := 'w'; WriteLn(r.S, r.A[2].s, SizeOf(r) = SizeOf(TIn) * 4); end.
