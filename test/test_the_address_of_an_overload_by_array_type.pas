{ p := @F }
{$mode objfpc}
type T3 = array[0..2] of LongInt; TV = array of LongInt; T4 = array[0..3] of LongInt;
procedure F(a: T3); overload; begin WriteLn('T3 ', a[1]); end;
procedure F(a: TV); overload; begin WriteLn('TV ', Length(a)); end;
procedure F(const a: T4); overload; begin WriteLn('T4 ', a[3]); end;
procedure F(x: LongInt); overload; begin WriteLn('int ', x); end;
type TP = procedure(a: TV); T3P = procedure(a: T3); T4P = procedure(const a: T4);
  TC = class procedure M(a: T3); overload; procedure M(a: TV); overload; end; TM = procedure(a: TV) of object; TM3 = procedure(a: T3) of object;
procedure TC.M(a: T3); begin WriteLn('M3'); end; procedure TC.M(a: TV); begin WriteLn('MV'); end;
procedure Run(p: TP; v: TV); begin p(v); end;
var p: procedure(a: TV); q: TP; t: T3P; v: TV; a3: T3; a4: T4; f4: T4P; m: TM; m3: TM3; c: TC;
begin SetLength(v, 5); a3[1] := 7; a4[3] := 9; p := @F; p(v); q := @F; q(v); t := @F; t(a3); f4 := @F; f4(a4);
 c := TC.Create; m := @c.M; m(v); m3 := @c.M; m3(a3); c.Free; end.
