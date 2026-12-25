{ Every field was read at offset 0. }
{$mode objfpc}{$H+}
type PRec = ^TRec; TRec = record N: Integer; S: string; end; PPRec = ^PRec;
var r: TRec; pr: array[0..1] of PRec; ppr: PPRec; t: string;
begin
  r.N := 9; r.S := 'str'; pr[0] := @r; pr[1] := @r; ppr := @pr[0];
  WriteLn(ppr[1][0].N); t := ppr[1]^.S; WriteLn(t); t := pr[0][0].S; WriteLn(t); t := ppr[1][0].S; WriteLn(t);
  ppr[1][0].S := 'new'; WriteLn(r.S);
end.
