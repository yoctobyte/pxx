{ as arguments and targets }
{$mode objfpc}{$H+}
procedure Pr(var c: Boolean); begin c := not c; end;
procedure P; var continue: Boolean; begin continue := true; Pr(continue); if not continue then WriteLn('no'); end;
procedure Q; var break, exit: Integer; begin break := 3; exit := break + 1; WriteLn(break, exit); end;
procedure R; var i: Integer; begin for i := 1 to 5 do begin if i = 2 then continue; if i = 4 then break; Write(i); end; WriteLn; end;
begin P; Q; R; end.
