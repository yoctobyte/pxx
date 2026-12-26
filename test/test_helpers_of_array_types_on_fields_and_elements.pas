{ Helpers of array types on fields, elements, properties and results. }
{$mode objfpc}{$H+}{$modeswitch typehelpers}
uses SysUtils;
type TS = array of string; TI = array of Integer; TF = array[0..2] of Integer; TP = record X: Integer; end; TPs = array of TP; T2 = array of TI;
 HS = type helper for TS function Cat: string; procedure Add(const s: string); end; HI = type helper for TI function Sum: Integer; end; HF = type helper for TF function Top: Integer; end; HP = type helper for TPs function Xs: string; end; H2 = type helper for T2 function N: Integer; end; HN = type helper for Integer function Hx: string; end;
 TR = record S: TS; I: TI; F: TF; P: TPs; M: T2; K: Integer; end; PR = ^TR; TC = class R: TR; FS: TS; procedure Go; property PS: TS read FS; end;
function HS.Cat: string; var x: string; begin Result := ''; for x in Self do Result := Result + x; end; procedure HS.Add(const s: string); begin SetLength(Self, Length(Self) + 1); Self[High(Self)] := s; end; function HI.Sum: Integer; var x: Integer; begin Result := 0; for x in Self do Result := Result + x; end; function HF.Top: Integer; begin Result := Self[2]; end; function HP.Xs: string; var p: TP; begin Result := ''; for p in Self do Result := Result + IntToStr(p.X); end; function H2.N: Integer; begin Result := Length(Self); end; function HN.Hx: string; begin Result := IntToHex(Self, 2); end;
procedure TC.Go; begin R.S.Add('m'); FS.Add('f'); WriteLn(R.S.Cat, FS.Cat, Self.FS.Cat, PS.Cat); end;
var r: TR; p: PR; c: TC; x: TP; a: array[0..1] of TS;
begin r.S.Add('a'); r.S.Add('b'); SetLength(r.I, 2); r.I[1] := 9; r.F[2] := 4; x.X := 3; SetLength(r.P, 2); r.P[1] := x; SetLength(r.M, 3); r.M[1] := r.I; r.K := 255; WriteLn(r.S.Cat, r.I.Sum, r.F.Top, r.P.Xs, r.M.N, r.M[1].Sum, r.K.Hx, r.I[1].Hx, r.F[2].Hx); p := @r; p^.S.Add('p'); WriteLn(p^.S.Cat, p^.F.Top); c := TC.Create; c.Go; c.R.S.Add('z'); WriteLn(c.R.S.Cat); a[1].Add('q'); WriteLn(a[1].Cat, Length(a[0])); with r do WriteLn(S.Cat, I.Sum); end.
