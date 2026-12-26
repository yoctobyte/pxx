{ Exit(x) with records that hold strings, lists and variants, and with a Copy operator. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, Variants;
type TS = record A: string; B: array of Integer; V: Variant; end; TBig = record A: array[0..9] of Integer; S: string; end; TC = record N: Integer; class operator Copy(constref a: TC; var b: TC); end;
 TM = procedure of object; TObj = class procedure P; function M: TM; end; TDA = array of string;
var g: TS; gb: TBig; v: Variant; c: TC; s: string; d: TDA;
class operator TC.Copy(constref a: TC; var b: TC); begin b.N := a.N + 1; end;
procedure TObj.P; begin WriteLn('P'); end; function TObj.M: TM; begin Exit(@P); end;
function F1: TS; begin Exit(g); end; function F2(const x: TBig): TBig; begin if x.S <> '' then Exit(x); Result.S := 'none'; end; function F3: Variant; begin Exit(v); end; function F4: string; begin Exit(s); end; function F5: TDA; begin Exit(d); end; function F6(k: Integer): TS; begin if k = 0 then Exit(F1); Exit(F6(k - 1)); end; function F7: TBig; var l: TBig; begin l.S := s + 'q'; l.A[3] := 9; Exit(l); end;
var i: Integer; r: TS; b: TBig; w: Variant; t: string; e: TDA; o: TObj; p: TM;
begin
  s := 'str'; s := s + IntToStr(1); g.A := s + 'g'; SetLength(g.B, 3); g.B[1] := 7; g.V := s + 'v'; gb.S := s + 'b'; v := s + 'w'; SetLength(d, 2); d[1] := s + 'd';
  for i := 1 to 50 do begin r := F1; r.A := ''; r.B := nil; r.V := 0; b := F2(gb); b.S := 'z'; w := F3; w := 1; t := F4; t := ''; e := F5; e := nil; r := F6(3); r := Default(TS); b := F7; end;
  WriteLn(g.A, g.B[1], g.V, gb.S, v, s, d[1], b.S, b.A[3]); r := F6(2); WriteLn(r.A, Length(r.B), r.V); o := TObj.Create; p := o.M; p; o.Free;
end.
