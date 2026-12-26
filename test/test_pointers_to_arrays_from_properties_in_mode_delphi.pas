{ h.Q[1].A with a getter. }
{$mode delphi}{$H+}
uses SysUtils;
type TR = record A: Integer; S: string; end; TRow = array[1..3] of Double; TM = array[0..1, 0..2] of Integer; PM = ^TM; PRow = ^TRow; TRA = array[1..2] of TR; PRA = ^TRA; TDyn = array of TR; PDyn = ^TDyn; TAP = array[0..1] of PRA; PI = ^Integer;
 TH = class private FP: PRA; function GetP: PRA; public property P: PRA read FP; property Q: PRA read GetP; function M: PRA; end;
function TH.GetP: PRA; begin Result := FP; end; function TH.M: PRA; begin Result := FP; end;
procedure Fill(p: PRA; n: Integer); var i: Integer; begin for i := 1 to n do begin p[i].A := i; p[i].S := IntToStr(i * i); end; end;
var m: TM; pm1: PM; row: TRow; pr: PRow; ra: TRA; pa: PRA; dy: TDyn; pd1: PDyn; ap: TAP; h: TH; raw: Pointer; b: PByteArray; w: PWordArray; x: Integer;
begin
  m[1, 2] := 6; pm1 := @m; WriteLn(pm1[1, 2], pm1[1][2]); pm1[0][1] := 4; pm1[1, 0] := 5; WriteLn(m[0, 1], m[1, 0]);
  row[3] := 1.5; pr := @row; WriteLn(pr[3]:0:2); pr[1] := 2.25; WriteLn(row[1]:0:2);
  pa := @ra; Fill(pa, 2); WriteLn(ra[1].S, ra[2].S, pa[2].A); with pa[1] do begin A := 9; S := 'w'; end; WriteLn(ra[1].A, ra[1].S); Inc(pa[2].A, 5); WriteLn(ra[2].A);
  SetLength(dy, 2); dy[1].S := 'd'; pd1 := @dy; WriteLn(pd1[1].S, Length(pd1^)); pd1[0].A := 3; WriteLn(dy[0].A);
  ap[1] := pa; WriteLn(ap[1][2].S, ap[1]^[2].A); h := TH.Create; h.FP := pa; WriteLn(h.P[2].S, h.Q[1].A, h.M[2].A, h.P^[1].S); h.P[1].A := 77; WriteLn(ra[1].A);
  raw := @ra; WriteLn(PRA(raw)[2].S, PRA(raw)[1].A); PRA(raw)[1].A := 78; WriteLn(ra[1].A); x := $01020304; b := @x; WriteLn(b[0], b[3], PByteArray(@x)[1]); w := @x; WriteLn(w[1]); b[0] := 9; WriteLn(x and $FF); h.Free;
end.
