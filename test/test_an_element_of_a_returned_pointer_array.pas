{ It is the pointer, not what it points at. }
{$mode delphi}
type PR = ^Integer; TArr = array[0..2] of PR; var p: PR; i: Integer;
function G: TArr; begin Result[1] := @i; end;
begin p := G[1]; WriteLn(p = @i); p := G()[1]; WriteLn(p = @i);  end.
