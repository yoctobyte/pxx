{$mode objfpc}{$H+}
type TC = class eof, eoln: Boolean; pi, random, paramcount, ioresult, maxint: LongInt; procedure Go; end;
var c: TC;
procedure TC.Go;
begin
  eof := True; eoln := True; pi := 3; random := 4; paramcount := 5; ioresult := 6; maxint := 7;
  if eof then WriteLn('eof'); if eoln then WriteLn('eoln'); if not eof then WriteLn('bad');
  WriteLn(pi, random, paramcount, ioresult, maxint); eof := eof and eoln; WriteLn(eof, pi + random);
end;
begin c := TC.Create; c.Go; end.
