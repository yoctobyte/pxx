{$mode objfpc}
type TRec = record A: Integer; B: string; end; TF = array[0..2] of Integer; TS = array[0..1] of string; TD = array of TRec;
 TCol = (cRed, cGreen); TCs = set of TCol; TDD = array of array of Byte;
 II = interface function D: TD; function F(i: Integer): TF; function S: TS; function C: TCs; end;
 TC = class(TInterfacedObject, II) procedure Q; virtual; function D: TD; function F(i: Integer): TF; function S: TS; function C: TCs; function DD: TDD; function P: PChar; function W: WideString; function T10: string; end;
procedure TC.Q; var a: TD; b: TF; c1: TS; begin a := D; WriteLn(a[1].B, Length(D), D[0].A); b := F(4); WriteLn(b[2], F(7)[1]); c1 := S; WriteLn(c1[1], S[0]); WriteLn(cGreen in C, Length(DD[1]), P[1], W, T10); end;
function TC.D: TD; begin SetLength(Result, 2); Result[0].A := 5; Result[1].B := 'b1'; end;
function TC.F(i: Integer): TF; begin Result[0] := i; Result[1] := i+1; Result[2] := i+2; end;
function TC.S: TS; begin Result[0] := 's0'; Result[1] := 's1'; end;
function TC.C: TCs; begin Result := [cGreen]; end;
function TC.DD: TDD; begin SetLength(Result, 2, 3); end;
function TC.P: PChar; begin Result := 'xyz'; end;
function TC.W: WideString; begin Result := 'wide'; end;
function TC.T10: string; begin Result := 'ten'; end;
var i: II; o: TC; a: TD; f: TF; s: TS;
begin o := TC.Create; i := o; o.Q; a := i.D; WriteLn(a[1].B, i.D[0].A); f := i.F(1); WriteLn(f[2], i.F(8)[2]); s := i.S; WriteLn(s[1], i.S[0], cRed in i.C); end.
