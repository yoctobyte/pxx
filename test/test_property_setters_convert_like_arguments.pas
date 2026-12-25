{ Lists, implicit operators and PChars as the value of a setter method. }
{$mode objfpc}{$H+}
uses SysUtils;
type TW = record v: Integer; end; TI = array of Integer; TS = array of string;
 TC = class private FI: Integer; FS: string; FW: TW; FA: TI; FSA: TS; FD: Double; FCh: string[5];
  procedure SI(aV: Integer); procedure SS(const aV: string); procedure SW(const aV: TW); procedure SA(const aV: TI); procedure SSA(aV: TS); procedure SX(n: Integer; const aV: string); procedure SK(n: Integer; aV: TW); procedure SD(aV: Double);
  function GX(n: Integer): string; class procedure SCl(const aV: string); static;
 public property I: Integer read FI write SI; property S: string read FS write SS; property W: TW read FW write SW; property A: TI read FA write SA; property SR: TS read FSA write SSA;
  property X[n: Integer]: string read GX write SX; default; property KK: TW index 3 read FW write SK; property D: Double read FD write SD; class property CP: string write SCl;
  procedure T; procedure Pv(q: Integer; t2: string); constructor Create(n: Integer); end;
operator := (i: Integer) r: TW; begin r.v := i + 100; end;
operator := (const w: TW) r: Integer; begin r := w.v; end;
operator := (const w: TW) r: string; begin r := 'w' + IntToStr(w.v); end;
constructor TC.Create(n: Integer); begin FI := n; end;
procedure TC.SI(aV: Integer); begin FI := aV; end;
procedure TC.SS(const aV: string); begin FS := aV; end;
procedure TC.SW(const aV: TW); begin FW := aV; end;
procedure TC.SA(const aV: TI); begin FA := aV; end;
procedure TC.SSA(aV: TS); begin FSA := aV; end;
procedure TC.SX(n: Integer; const aV: string); begin FS := IntToStr(n) + aV; end;
procedure TC.SK(n: Integer; aV: TW); begin FW.v := aV.v + n; end;
procedure TC.SD(aV: Double); begin FD := aV; end;
function TC.GX(n: Integer): string; begin Result := FS; end;
class procedure TC.SCl(const aV: string); begin WriteLn('cl ', aV); end;
procedure TC.Pv(q: Integer; t2: string); begin WriteLn(q, t2); end;
var pc: PChar; w: TW; ch: Char; ga: array[0..5] of Char;
procedure TC.T; begin I := w; S := w; Self.W := 6; A := [7, 8]; SR := ['x', 'y' + 'z']; X[4] := pc; Self[5] := w; KK := 9; D := 3; CP := w; Pv(w, w); WriteLn(FI, FS, FW.v, FA[1], FSA[1], FD:0:1); end;
function F1(i: Integer): Integer; begin F1 := i * 2; end;
function F2(const s: string): string; begin F2 := s + '!'; end;
function F2(d: TI): string; begin F2 := 'ti'; end;
var c: TC;
begin pc := 'chars'; w.v := 42; ch := 'q'; ga := 'gar'; c := TC.Create(w);
 WriteLn(c.I); c.S := pc; WriteLn(c.S); c.S := ch; WriteLn(c.S); c.S := ga; WriteLn(c.S); c.W := 5; WriteLn(c.W.v); c.A := [4, 5]; WriteLn(Length(c.A), c.A[1]); c.SR := ['p', 'q' + 'r']; WriteLn(c.SR[1]);
 c.I := w; c.S := w; WriteLn(c.I, c.S); c[2] := pc; WriteLn(c[0]); c.X[3] := w; WriteLn(c[0]); c.KK := 7; WriteLn(c.W.v); c.D := 2; WriteLn(c.D:0:2); TC.CP := pc; c.T; c.Pv(w, w);
 WriteLn(F1(w), F2(w), F1(w) + 1); with c do begin S := pc; A := [1, 2, 3]; WriteLn(S, Length(A)); end; end.
